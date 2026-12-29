/*
 * MidiGate -- USB MIDI <-> midibus gateway. Firmware: G1on family (G1Xon 1.21 = B1Xon 1.30
 * layout), MS-70CDR 2.10, MS-50G 3.10, MS-60B 2.10 (one table row each, mg_fws).
 *
 * USB IN -> bus: the OS's USB driver decodes every USB-MIDI packet (cable 0) into raw MIDI
 * bytes and a writer task copies them into a 4096-byte ring in OS RAM. MidiGate keeps its
 * own read index and follows the write index (only loads from OS memory), parses the bytes
 * (running status, SysEx skipped, real-time anywhere) and sends the messages on its own
 * midibus port, channels unchanged. The OS's MIDI task ignores notes and real-time bytes.
 *
 * Bus -> USB OUT: every message MidiGate hears from the other effects' ports (all channels,
 * real-time too; its own port is skipped, so USB IN is never echoed back) goes into a
 * queue of USB-MIDI packets. Up to 16 packets go out in one CPPI host descriptor, sent as
 * the OS sends: pop a free descriptor (queue 28), fill it, push it to queue 22 (bulk IN,
 * endpoint 4), then add the TX entry of endpoint 4 to the DMA scheduler (table word, then
 * control word, both built from the OS's endpoint records as its own rebuild (G1Xon
 * 0xC007DF8C) does: the table register is not readable). Once queue 22 has been empty for a few calls
 * the idle words are written back, unless the OS rebuilt meanwhile. One descriptor in
 * flight at a time; a send is skipped (retried next call, never waited for) while the OS
 * sends itself or the scheduler is not at its idle value. No host configured (no receive
 * entry armed): the queue is dropped.
 *
 * Knobs: In (USB -> bus) and Out (bus -> USB), Off / On. Off, or the effect switched off,
 * stops Note On only: Note Off and the other messages still pass, so no note hangs. A
 * sender that leaves the bus (removed, replaced) gets All Notes Off (CC 123) on the
 * channels it played on, sent to USB. PC (Block / Pass): Block makes the OS ignore a
 * Program Change from USB (see mg_pcset); Pass, or the effect switched off, restores it.
 *
 * Ch1 / Vol1: the instrument and volume of MIDI channel 1 (a USB keyboard's usual channel;
 * our own senders keep off it). The other slots' info blocks (fxinfo.h) are looked at a slot
 * per call: the first live one that plays channel 1 and has a sound list (SndBank, SndBank2) is
 * the source: its list gives Ch1's names and its run-time max. The values go to it on the own
 * midibus port as Program Change + CC 7: when a knob turns, when the source appears and once per
 * round of looks (it may have restarted). A Program Change / CC 7 on channel 1 from USB takes
 * over until the knob turns or the patch is loaded again: the last change wins. No source:
 * "---", nothing sent. (The own port is never sent to USB.)
 *
 * Runs only on the firmwares it was read from: the words of the OS code it relies on are
 * checked once per state set-up and pick the table row; on any other firmware it does nothing.
 * Never writes once its own slot record no longer holds MidiGate (the slot is being
 * replaced). Audio passes through untouched.
 *
 * Memory: midibus port = the arena's last 128 B; the state right below it (MG_STATE B,
 * magic at both ends, cleared at set-up). Probe build (MG_PROBE): counters out through
 * Floppy's record row (qread.py in _private/probes/midigate/).
 *
 * Rules (ZDL): no stack arrays, no divide, no globals; loops storing into state UNROLL(1).
 */

#include <stdint.h>
#include <c6x.h>                        /* TSCL */
#define MB_MSG_CALLED                   /* mb_out_msg: one called copy */
#include "midibus.h"
#define ZM_STREAM      1
#define ZM_DESC        _Fx_SFX_MidiGate_Desc
#define ZM_MAGIC       0x4D475A31u      /* "MGZ1" (unused: no Floppy access) */
#define ZM_FLOPPY_FXID 530u
#define MG_CDP(x) _Pragma(#x)
#define MG_CEX(x) MG_CDP(x)
#define ZM_COLD(f) MG_CEX(FUNC_CANNOT_INLINE(f)) MG_CEX(CODE_SECTION(f, ".text")) MG_CEX(FUNC_INTERRUPT_THRESHOLD(f, 1)) \
    MG_CEX(FUNCTION_OPTIONS(f, "--opt_for_space=3"))
#include "zmenu.h"
#include "fxinfo.h"

#define MG_AUDIO_FUNC Fx_SFX_MidiGate
#define MG_DO_PRAGMA(x) _Pragma(#x)
#define MG_EXPAND_PRAGMA(x) MG_DO_PRAGMA(x)
MG_EXPAND_PRAGMA(CODE_SECTION(MG_AUDIO_FUNC, ".audio"))

#define MG_REG(a) (*(volatile uint32_t *)(uintptr_t)(a))

#define MG_ID         ((7u << 24) | 529u)   /* own slot record word +4 (gid 7, fxid 529) */
#define MG_MAGIC      0x4D474133u           /* "MGA3"; new value on any state layout change */
#define MG_BAD        0x4D474130u           /* unknown firmware: do nothing */
#define MG_STATE      2048u                 /* state bytes below the midibus port */

/* USB IN: the OS's receive ring (address: mg_fws) */
#define MG_RMASK      4095u
#define MG_PER_CALL   32u                   /* ring bytes per call (below the bus budget of 64) */

/* USB OUT: CPPI queues, DMA scheduler (the same on every known pedal) */
#define MG_POP28      0x01E061CCu           /* free descriptor pool */
#define MG_PUSH22     0x01E0616Cu           /* bulk IN endpoint 4 */
#define MG_PEND0      0x01E04090u           /* queue pending bits 0..31 */
#define MG_PEND_Q22   0x00400000u
#define MG_PEND_Q28   0x10000000u
#define MG_SCHED_CTL  0x01E02000u           /* enable (31), last entry (7..0) */
#define MG_SCHED_TAB  0x01E02800u           /* table word 0: 4 entries, bit 7 = RX */
#define MG_L2WBAR     0x01844000u           /* block write-back: start */
#define MG_L2WWC      0x01844004u           /* block write-back: word count (0 = idle) */
#define MG_POOL_BASE  0xC87D4000u           /* OS descriptor pool, 4096 x 32 B */
#define MG_POOL_SIZE  0x00020000u
#define MG_STRIDE     680u                  /* endpoint records (MgFw.tx), B per channel */
#define MG_RXOFF      0xAA0u                /* RX record of channel 0 = TX record + this */
#define MG_TX3        (f->tx + 3u * MG_STRIDE)        /* TX ch3 = endpoint 4 = q22 */
#define MG_SETTLE     8u                    /* calls with q22 empty before the TX entry goes */
#define MG_TIMEOUT    256u                  /* calls (~46 ms): give up waiting for q22 */
#define MG_IDLE       165000u               /* calls (~30 s) without traffic: one Active Sensing byte */
#define MG_STUCK      11000u                /* calls (~2 s) with data waiting and q22 still full: reclaim */
#define MG_NPK        16u                   /* packets per descriptor (64 B) */
#define MG_NQ         64u                   /* packet queue (power of 2) */

/* channel 1's sound */
#define MG_K_SND      3u                    /* knobs Ch1, Vol1 (0-based) */
#define MG_K_VOL      4u
#define MG_MAXSND     127u                  /* sounds used of a list */
#define MG_MAXVOL     100u
#define MG_KSTEP      64u                   /* mg_ch1 runs every 64th call (~12 ms; every call: +1.7 % of a call) */
#define MG_ROUND      (1024u / MG_KSTEP)    /* its runs between two rounds of looks (~0.19 s) */
#define MG_ROUND0     8u                    /* ... while there is no source (~93 ms; > MB_NSLOT, >= FI_LOOK calls) */
#define MG_PGAP       4u                    /* its runs between redraw posts (~46 ms) */
#define MG_AWAY_CYC   9000000u              /* a TSCL gap between calls that means away (~50 ms) */

typedef struct {
    uint32_t magic;                     /* MG_MAGIC / MG_BAD */
    uint32_t key;                       /* ctx[3] at set-up (another slot = new state) */
    uint32_t calls;
    uint32_t rd, rs, nd, d0, sx;        /* USB IN: own ring read index, running status, data held, SysEx */
    uint32_t kick, empty, tab, cnt, ctl, buf;   /* USB OUT: calls since the kick (0 = none), q22-empty calls,
                                                 * scheduler table / entries, control we wrote, packet buffer */
    uint32_t qh, qt;                    /* packet queue */
    uint32_t chs[MB_NSLOT];             /* per sender slot: channels with a Note On sent to USB */
    uint32_t nin, nout, ndesc, drops, flush, osrb, tmo, alive;  /* counters (probe export) */
    uint32_t npc, pcw;                  /* host Program Changes seen in the ring (probe), PC word applied (+1); MbIn at +128 */
    MbIn in;                            /* 256 B */
    MbOut out;                          /* 28 B */
    uint32_t stuck;                     /* calls with data waiting while a descriptor sits in q22 */
    uint32_t infl;                      /* packets of the descriptor in flight (resent when it is reclaimed) */
    uint32_t forced;                    /* sends made while the OS endpoint records were empty */
    uint32_t wait, lat;                 /* probe: calls with data waiting and nothing sent; gate bits latched at 1024 */
    uint32_t fail;                      /* reclaims in a row (host not reading): the second one drops the queue */
    uint32_t idle;                      /* calls with nothing to send (Active Sensing timer) */
    uint32_t fw;                        /* index into mg_fws */
    uint32_t pad1;                      /* q at +448 */
    uint32_t q[MG_NQ];
    uint32_t pk[2][MG_NPK];
    ZmStream zm;                        /* own slot, OS row, redraw posts (zmenu.h) */
    uint32_t tick, t0, patch;           /* mg_ch1's runs into the round; TSCL at the last one; the patch then */
    uint32_t fiok, fihb[MB_NSLOT];      /* bit s: slot s had a valid info block at the last look; its heartbeat */
    uint32_t src, ns, sum;              /* the source: slot + 1 (0 = none), sounds, its block's sum */
    uint32_t ks, kv;                    /* knobs Ch1 / Vol1 as last seen (+1, 0 = not yet) */
    uint32_t snd, cc, send;             /* channel 1 now: sound, CC 7; 1 = to be sent */
    uint8_t  last[64];                  /* last program / bank MSB / volume / bank LSB (+1) per channel */
    uint32_t magic2;
} MgState;

static volatile MgState *mg_g = 0;      /* for the knob text (it gets no ctx) */

/* One known OS. sig: address, word pairs of the OS code MidiGate relies on, in this order:
 * Event_post, the OS version, the scheduler rebuild (endpoint records), the MIDI task's
 * receive loop, the ring writer, B14 and the USB-MIDI packet decoder. pc..: see mg_pcset. */
#define MG_NFW        4u
#define MG_NSIG       24u
typedef struct {
    uint32_t rec;                       /* slot records, 44 B each */
    uint32_t ring, wr;                  /* USB IN ring, its write index */
    uint32_t tx;                        /* TX record of channel 0; +4 second word; stride MG_STRIDE */
    uint32_t pc, stock, skip, nb[4];  /* Program Change branch: address, words; two neighbours */
    uint32_t sig[MG_NSIG][2];
} MgFw;
static const MgFw mg_fws[MG_NFW] = {
    /* G1on family (G1on / G1Xon 1.21, B1on / B1Xon 1.30). HW: B1Xon 1.30. */
    { 0x1181B160u, 0xC0072490u, 0xC00DEA94u, 0xC0070F00u,
      0xC0084744u, 0x40B8A120u, 0x40DCA120u, { 0xC0084728u, 0x20ECA120u, 0xC0084738u, 0x00009B1Eu }, {
        { 0xC00B05C0u, 0x27773577u }, { 0xC00B05C4u, 0x85778677u }, { 0xC00B05C8u, 0xB64631F7u },
        { 0xC00B05CCu, 0x02C53A2Bu }, { 0xC00B05D0u, 0x01C50628u },
        { 0xC009B278u, 0x0200736Du }, { 0xC009B280u, 0x10089013u }, { 0xC008B318u, 0x02C65A28u },
        { 0xC008B320u, 0x02104CA0u },
        { 0xC007DF8Cu, 0x00C56C28u }, { 0xC007DF90u, 0x02078028u }, { 0xC007DF98u, 0x00E006E8u },
        { 0xC007DFA0u, 0x026003E9u }, { 0xC007DFF0u, 0x00055028u },
        { 0xC00846D0u, 0x05124828u }, { 0xC00846D4u, 0x056003E8u }, { 0xC00846ECu, 0x0000256Eu },
        { 0xC00846F0u, 0x0200246Cu },
        { 0xC00B3468u, 0x05124828u }, { 0xC00B354Cu, 0x0080257Eu },
        { 0xC00C3638u, 0x0775002Au }, { 0xC00C363Cu, 0x076006EAu },
        { 0xC00C5804u, 0x00900FD8u }, { 0xC00C5808u, 0x000489A0u },
    } },
    /* MS-70CDR 2.10 */
    { 0xC009BF58u, 0xC0096B90u, 0xC00EF824u, 0xC0095604u,
      0xC00AED24u, 0x40B8A120u, 0x40E0A120u, { 0xC00AED08u, 0x20F0A120u, 0xC00AED18u, 0x0000E31Eu }, {
        { 0xC00CBF40u, 0x27773577u }, { 0xC00CBF44u, 0x85778677u }, { 0xC00CBF48u, 0xB64631F7u },
        { 0xC00CBF4Cu, 0x02E7442Bu }, { 0xC00CBF50u, 0x01E74228u },
        { 0xC00BB168u, 0x1021BC13u }, { 0xC00BB16Cu, 0x0200A46Du }, { 0xC00BADA8u, 0x033CFFA9u },
        { 0xC00A212Cu, 0x00DBC028u }, { 0xC00A2130u, 0x022B0228u }, { 0xC00A2138u, 0x00E00768u },
        { 0xC00A2140u, 0x026004E9u }, { 0xC00A2190u, 0x00055028u }, { 0xC00A21E4u, 0x02815450u },
        { 0xC00AECB4u, 0x0535C828u }, { 0xC00AECB8u, 0x056004E8u }, { 0xC00AECCCu, 0x0000376Eu },
        { 0xC00AECD0u, 0x0200366Cu },
        { 0xC00CEEA8u, 0x0535C828u }, { 0xC00CEF8Cu, 0x0080377Eu },
        { 0xC00DD818u, 0x077BA42Au }, { 0xC00DD81Cu, 0x0760076Au },
        { 0xC00DF764u, 0x00900FD8u }, { 0xC00DF768u, 0x000489A0u },
    } },
    /* MS-50G 3.10 */
    { 0xC009BF58u, 0xC0096B90u, 0xC00EFDA4u, 0xC0095604u,
      0xC00AEF38u, 0x40C6A120u, 0x40ECA120u, { 0xC00AEF20u, 0x20ECA120u, 0xC00AEF30u, 0x0000EB1Eu }, {
        { 0xC00CC680u, 0x27773577u }, { 0xC00CC684u, 0x85778677u }, { 0xC00CC688u, 0xB64631F7u },
        { 0xC00CC68Cu, 0x02E9C02Bu }, { 0xC00CC690u, 0x01E9BE28u },
        { 0xC00AB784u, 0x1041E013u }, { 0xC00AB788u, 0x0200A96Cu }, { 0xC00BA650u, 0x033CFFA9u },
        { 0xC00A212Cu, 0x00DE2828u }, { 0xC00A2130u, 0x022B0228u }, { 0xC00A2138u, 0x00E00768u },
        { 0xC00A2140u, 0x026004E9u }, { 0xC00A2190u, 0x00055028u }, { 0xC00A21E4u, 0x02815450u },
        { 0xC00AEE9Cu, 0x0535C828u }, { 0xC00AEEA0u, 0x056004E8u }, { 0xC00AEEE8u, 0x0000396Eu },
        { 0xC00AEEECu, 0x0200386Cu },
        { 0xC00CF2E8u, 0x0535C828u }, { 0xC00CF3CCu, 0x0080397Eu },
        { 0xC00DDCD8u, 0x077E602Au }, { 0xC00DDCDCu, 0x0760076Au },
        { 0xC00DFCA4u, 0x00900FD8u }, { 0xC00DFCA8u, 0x000489A0u },
    } },
    /* MS-60B 2.10 */
    { 0xC008C6A0u, 0xC0086CA0u, 0xC00DFDD4u, 0xC0085714u,
      0xC009EBC4u, 0x40B8A120u, 0x40E0A120u, { 0xC009EBA8u, 0x20F0A120u, 0xC009EBB8u, 0x0000EB1Eu }, {
        { 0xC00BC500u, 0x27773577u }, { 0xC00BC504u, 0x85778677u }, { 0xC00BC508u, 0xB64631F7u },
        { 0xC00BC50Cu, 0x02EA982Bu }, { 0xC00BC510u, 0x01EA9628u },
        { 0xC009B5E4u, 0x1041E413u }, { 0xC009B5E8u, 0x0200A66Cu }, { 0xC00AA664u, 0x033CFFA9u },
        { 0xC009200Cu, 0x00DF3428u }, { 0xC0092010u, 0x022B8A28u }, { 0xC0092018u, 0x00E006E8u },
        { 0xC0092020u, 0x02600469u }, { 0xC0092070u, 0x00055028u }, { 0xC00920C4u, 0x02815450u },
        { 0xC009EB54u, 0x05365028u }, { 0xC009EB58u, 0x05600468u }, { 0xC009EB6Cu, 0x0000396Eu },
        { 0xC009EB70u, 0x0200386Cu },
        { 0xC00BF708u, 0x05365028u }, { 0xC00BF7ECu, 0x0080397Eu },
        { 0xC00CDEB8u, 0x077E782Au }, { 0xC00CDEBCu, 0x076006EAu },
        { 0xC00CFF24u, 0x00900FD8u }, { 0xC00CFF28u, 0x000489A0u },
    } },
};

/* Which known OS is this (index + 1, 0 = unknown)? Only reads. */
MG_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(mg_fw_find))
MG_EXPAND_PRAGMA(CODE_SECTION(mg_fw_find, ".text"))
static uint32_t mg_fw_find(void)
{
    uint32_t k, i;
    for (k = 0u; k < MG_NFW; k++) {
        for (i = 0u; i < MG_NSIG && MG_REG(mg_fws[k].sig[i][0]) == mg_fws[k].sig[i][1]; i++) { }
        if (i == MG_NSIG) return k + 1u;
    }
    return 0u;
}

/* Scheduler table word 0 and entry count as the OS rebuild makes them from its endpoint
 * records (per channel i = 0..3: TX entry i, then RX entry i | 0x80); addtx adds the TX
 * entry of endpoint 4 as if the OS were sending. */
MG_EXPAND_PRAGMA(FUNC_ALWAYS_INLINE(mg_sched))
static inline void mg_sched(MgState *g, const MgFw *f, uint32_t addtx)
{
    uint32_t i, n = 0u, t = 0u, tx;
#pragma UNROLL(1)
    for (i = 0u; i < 4u; i++) {
        tx = MG_REG(f->tx + MG_STRIDE * i) | MG_REG(f->tx + 4u + MG_STRIDE * i);
        if (i == 3u && addtx) tx = 1u;
        if (tx) {
            if (n < 4u) t |= i << (n << 3);
            n++;
        }
        if (MG_REG(f->tx + MG_RXOFF + MG_STRIDE * i)) {
            if (n < 4u) t |= (i | 0x80u) << (n << 3);
            n++;
        }
    }
    g->tab = t;
    g->cnt = n;
}

/* One USB-MIDI packet (cable 0) into the queue; 0 = full. */
MG_EXPAND_PRAGMA(FUNC_ALWAYS_INLINE(mg_put))
static inline uint32_t mg_put(MgState *g, uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t cin = st >= 0xF8u ? 0xFu : st >> 4;
    if (g->qt - g->qh >= MG_NQ) { g->drops++; return 0u; }
    g->q[g->qt & (MG_NQ - 1u)] = cin | st << 8 | d1 << 16 | d2 << 24;
    g->qt++;
    return 1u;
}

/* Program Change from USB: the OS's MIDI parser picks its Program Change path with one
 * predicated branch (MgFw.pc; G1Xon 0xC0084744, stock word = BNOP 0xC00848B0, "status =
 * 0xC0"). The patched word (skip) jumps to the parser's own skip path (0xC00848F8) instead,
 * so the OS ignores the message (no patch switch); the bytes still pass the ring. Only these
 * two words are ever written, and only when two neighbouring words of the parser (nb) are
 * the known ones. The OS keeps the patched word until it is written back or the pedal
 * restarts. */
#define MG_L1DWB      0x01845040u
#define MG_L1PINV     0x01845028u
MG_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(mg_pcset))
MG_EXPAND_PRAGMA(CODE_SECTION(mg_pcset, ".text"))
static void mg_pcset(const MgFw *f, uint32_t want)
{
    uint32_t cur = MG_REG(f->pc), n;
    if ((cur != f->stock && cur != f->skip) || cur == want) return;
    if (MG_REG(f->nb[0]) != f->nb[1] || MG_REG(f->nb[2]) != f->nb[3]) return;
    MG_REG(f->pc) = want;
    MG_REG(MG_L1DWB) = 1u;
    for (n = 0u; n < 4096u && MG_REG(MG_L1DWB); n++) { }
    MG_REG(MG_L1PINV) = 1u;
    for (n = 0u; n < 4096u && MG_REG(MG_L1PINV); n++) { }
}

/* Slot s's info block, once per round: live = valid at the last look too and the heartbeat
 * moved since. */
ZM_COLD(mg_look)
static void mg_look(MgState *g, uint32_t me, uint32_t s)
{
    uint32_t a, hb, live, p, n = 0u, w, sum = 0u;
    a = s == me ? 0u : fi_at_slot(g->key, me, s);
    hb = a ? ((const FiHdr *)(uintptr_t)a)->hb : g->fihb[s];
    live = a && (g->fiok >> s & 1u) && hb != g->fihb[s];
    g->fiok = (g->fiok & ~(1u << s)) | (uint32_t)(a != 0u) << s;
    g->fihb[s] = hb;
    if (live) {
        p = fi_item(a, FI_CHANNELS);
        if (p && (MG_REG(p) & 0xFFFFFFu) == FI_ITEM(FI_CHANNELS, 1u, 4u) && (MG_REG(p + 4u) & 1u)) {
            p = fi_item(a, FI_SOUNDS);
            w = p ? MG_REG(p) : 0u;
            if ((w >> 16 & 255u) - 2u <= 2u) n = w >> 8 & 255u;     /* entries of 2, 3 or 4 bytes */
            if (n > MG_MAXSND) n = MG_MAXSND;
            sum = ((const FiHdr *)(uintptr_t)a)->sum;
        }
    }
    if (n) {
        if (g->src && g->src < s + 1u) return;      /* a source before it in the chain */
        if (g->src == s + 1u && g->sum == sum) return;
        g->src = s + 1u;
        g->send = 1u;
    } else {
        if (g->src != s + 1u) return;
        g->src = 0u;                                /* gone */
    }
    g->ns = n;
    g->sum = sum;
    g->zm.posts = ZM_POSTS;                         /* Ch1's text changed */
    g->zm.postWait = 0u;
}

/* The redraw posts. Not at --opt_for_space=3 (ZM_COLD): the firmware call through a pointer
 * would become __c6xabi_call_stub. */
MG_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(mg_post))
MG_EXPAND_PRAGMA(CODE_SECTION(mg_post, ".text"))
static void mg_post(MgState *g)
{
    zm_s_post(&g->zm);
    if (g->zm.postWait > MG_PGAP) g->zm.postWait = MG_PGAP;     /* (zmenu's gap is in calls) */
}

/* Knobs Ch1 / Vol1, every MG_KSTEP calls: the source, the values to it (the own port's budget: before the
 * USB bytes of the call). */
ZM_COLD(mg_ch1)
static void mg_ch1(MgState *g, unsigned int *ctx, MbOut *mo)
{
    const float *params = (const float *)(uintptr_t)ctx[1];
    uint32_t t = TSCL, me = (uint32_t)ctx[0], v, p;
    zm_s_keep(&g->zm, ctx);
    p = g->zm.ft ? ZM_U32(g->zm.ft->patch) : 0u;
    if (t - g->t0 > MG_AWAY_CYC || p != g->patch) { /* back after a gap, another patch: all from the knobs */
        g->patch = p;
        g->fiok = g->src = g->ns = g->ks = g->kv = g->tick = 0u;
        g->zm.posts = ZM_POSTS;
        g->zm.postWait = 0u;
    }
    g->t0 = t;
    v = zm_knob(params[5u + MG_K_SND], MG_MAXSND - 1u) + 1u;
    if (v != g->ks) { g->ks = v; g->snd = v - 1u; g->send = 1u; }
    v = zm_knob(params[5u + MG_K_VOL], MG_MAXVOL) + 1u;
    if (v != g->kv) { g->kv = v; g->cc = ((v - 1u) * 325u + 128u) >> 8; g->send = 1u; }   /* 0..100 -> 0..127 */

    v = g->tick;
    g->tick = v + 1u < (g->src ? MG_ROUND : MG_ROUND0) ? v + 1u : 0u;
    if (v < MB_NSLOT) mg_look(g, me, v);
    else if (v == MB_NSLOT) {
        /* Ch1's max follows the list (own descriptor +0x0C, as SongBox's) */
        volatile unsigned int *d = (volatile unsigned int *)ZM_DESC + 12u * (2u + MG_K_SND) + 3u;
        v = g->ns > 1u ? g->ns - 1u : MG_MAXSND - 1u;
        if (d[0] != v) d[0] = v;
        g->send = 1u;                               /* once per round */
    }
    if (g->send && g->src && mb_out_room(mo) >= 5u) {
        g->send = 0u;
        mb_out_msg(mo, 0xC0u, g->snd < g->ns ? g->snd : g->ns - 1u, 0u);
        mb_out_msg(mo, 0xB0u, 7u, g->cc);
    }
    if (g->zm.posts) mg_post(g);
}

#ifdef MG_PROBE
/* send gate now: bit 0 queue non-empty, 1 hosts (cnt != 0), 2 q28 has a descriptor, 3 q22 pending,
 * 4 L2 write-back busy, 5 TX3 record set, 6 scheduler control = ours, 7 kick running, 8..10 cnt,
 * 11.. stuck count */
static uint32_t mg_gate(const MgState *g, const MgFw *f)
{
    return (g->qt != g->qh) | (g->cnt != 0u) << 1 | !!(MG_REG(MG_PEND0) & MG_PEND_Q28) << 2 |
           !!(MG_REG(MG_PEND0) & MG_PEND_Q22) << 3 | !!MG_REG(MG_L2WWC) << 4 |
           !!(MG_REG(MG_TX3) | MG_REG(MG_TX3 + 4u)) << 5 |
           (MG_REG(MG_SCHED_CTL) == (0x80000000u | (g->cnt - 1u))) << 6 | (g->kick != 0u) << 7 |
           (g->cnt & 7u) << 8 | g->stuck << 11;
}
#endif

void MG_AUDIO_FUNC(unsigned int *ctx)
{
    unsigned int *magicSrc = (unsigned int *)(uintptr_t)ctx[12];
    unsigned int *magicDst = (unsigned int *)(uintptr_t)(*(unsigned int *)(uintptr_t)ctx[11]);
    const float *params = (const float *)(uintptr_t)ctx[1];
    uint32_t d3 = (uint32_t)ctx[3], slot = (uint32_t)ctx[0];
    uint32_t fc, end, i, n, b, rs, hi, wr, rd, st, d1, d2, on, gin, gout, gpc, dv;
    volatile uint32_t *w;
    MgState *g;
    const MgFw *f;
    MbIn *mi;
    MbOut *mo;

    *magicDst = *magicSrc;

    if (d3 < 0xC0000000u || d3 >= 0xC7FFFFF0u || (d3 & 3u) || slot > 5u) return;
    end = *(const volatile uint32_t *)(uintptr_t)(d3 + 4u) & ~7u;
    if (end < 0xC0001000u || end > 0xC8000000u ||
        end - *(const volatile uint32_t *)(uintptr_t)d3 < 0x1000u) return;
    g = (MgState *)(uintptr_t)((end - MB_PORT - MG_STATE) & ~63u);

    /* set-up: firmware check once, full clear, start the ring at the present */
    if (g->magic != MG_MAGIC || g->magic2 != MG_MAGIC || g->key != d3) {
        if (g->magic == MG_BAD && g->key == d3) return;
        w = (volatile uint32_t *)g;
#pragma UNROLL(1)
        for (i = 0u; i < sizeof(MgState) / 4u; i++) w[i] = 0u;
        g->key = d3;
        i = mg_fw_find();
        if (!i) { g->magic = MG_BAD; return; }
        g->fw = i - 1u;
        g->zm.fw = zm_fw_ok();
        g->zm.fwx = ~g->zm.fw;
        g->rd = MG_REG(mg_fws[i - 1u].wr) & MG_RMASK;
        g->in.chmask = MB_ALLCH;
        g->magic2 = MG_MAGIC;
        g->magic = MG_MAGIC;
    }
    if (g->fw >= MG_NFW) return;
    f = &mg_fws[g->fw];
    /* the slot is being replaced: write nothing more */
    if (MG_REG(f->rec + 44u * slot + 4u) != MG_ID) return;
    g->calls++;
    mg_g = g;
    mi = &g->in;
    mo = &g->out;

    on = params[0] >= 0.5f;
    gin = on && params[5] > 0.005f;
    gout = on && params[6] > 0.005f;
    /* Program Change from USB ignored: the parser word follows the knob, written once per
     * change (Pass or the effect off writes the stock word back) */
    gpc = on && params[7] > 0.005f;
    if (g->pcw != gpc + 1u) {
        mg_pcset(f, gpc ? f->skip : f->stock);
        g->pcw = gpc + 1u;
    }

    /* ---- bus -> USB queue ---- */
    mb_in_poll(mi, ctx);
    n = mb_in_gone(mi);
    if (n) {                            /* senders gone: All Notes Off on their channels */
#pragma UNROLL(1)
        for (i = 0u; i < 64u; i++) g->last[i] = 0u;     /* a new sender's sound select goes out again */
#pragma UNROLL(1)
        for (i = 0u; i < MB_NSLOT; i++) {
            if (!(n >> i & 1u)) continue;
            b = g->chs[i];
            g->chs[i] = 0u;
#pragma UNROLL(1)
            for (hi = 0u; b; hi++, b >>= 1)
                if (b & 1u) mg_put(g, 0xB0u | hi, 123u, 0u);
        }
    }
#pragma UNROLL(1)
    while (mb_in_next(mi, &st, &d1, &d2)) {
        hi = st & 0xF0u;
        if (hi == 0x90u && d2) {
            if (!gout) continue;
            g->chs[mi->from] |= 1u << (st & 15u);
        }
        /* sound select (program, bank, volume): senders repeat it all the time, USB gets it
         * only when it changes */
        if (hi == 0xC0u || (hi == 0xB0u && (d1 == 0u || d1 == 7u || d1 == 32u))) {
            b = hi == 0xC0u ? 0u : d1 == 0u ? 1u : d1 == 7u ? 2u : 3u;
            dv = (hi == 0xC0u ? d1 : d2) + 1u;
            b = b * 16u + (st & 15u);
            if (g->last[b] == dv) continue;
            g->last[b] = (uint8_t)dv;
        }
        if (mg_put(g, st, d1, d2)) g->nout++;
    }

    /* idle link: one Active Sensing byte (FE) now and then, so the pedal keeps sending on USB
     * (as with notes); not while a reclaim says the host does not read */
    if (g->qt != g->qh) g->idle = 0u;
    else if (gout && !g->kick && !g->fail && ++g->idle >= MG_IDLE) {
        g->idle = 0u;
        mg_put(g, 0xFEu, 0u, 0u);
    }

    /* ---- USB IN -> bus ---- */
    mb_out_tick(mo, ctx, MB_F_OUT | MB_F_IN);
    if (!(g->calls & (MG_KSTEP - 1u))) mg_ch1(g, ctx, mo);
    wr = MG_REG(f->wr);
    if (wr <= MG_RMASK) {
        const volatile uint8_t *ring = (const volatile uint8_t *)(uintptr_t)f->ring;
        rd = g->rd;
        rs = g->rs;
#pragma UNROLL(1)
        for (i = 0u; rd != wr && i < MG_PER_CALL; i++) {
            b = ring[rd];
            rd = (rd + 1u) & MG_RMASK;
            if (b >= 0xF8u) {                   /* real-time: running status stays */
                if (gin && mb_out_msg(mo, b, 0u, 0u)) g->nin++;
            } else if (b >= 0x80u) {
                g->nd = 0u;
                g->sx = b == 0xF0u;             /* SysEx (our tools' requests): skipped */
                rs = b < 0xF0u ? b : 0u;        /* system common ends running status */
            } else if (!g->sx && rs) {
                hi = rs & 0xF0u;
                if (hi != 0xC0u && hi != 0xD0u && !g->nd) {
                    g->d0 = b;
                    g->nd = 1u;
                    continue;
                }
                g->nd = 0u;
                if (hi == 0xC0u || hi == 0xD0u) { d1 = b; d2 = 0u; }
                else { d1 = g->d0; d2 = b; }
#ifdef MG_PROBE
                if (hi == 0xC0u) g->npc++;
#endif
                if (hi == 0x90u && d2 && !gin) continue;
                if (mb_out_msg(mo, rs, d1, d2)) {
                    g->nin++;
                    /* channel 1's sound / volume from the keyboard: takes over from the knobs */
                    if (rs == 0xC0u && d1 < g->ns) g->snd = d1;
                    if (rs == 0xB0u && d1 == 7u) g->cc = d2;
                }
            }
        }
        g->rd = rd;
        g->rs = rs;
    }

    /* ---- USB OUT: the kick of the descriptor in flight ends ---- */
    if (g->kick) {
        g->kick++;
        if (MG_REG(MG_PEND0) & MG_PEND_Q22) g->empty = 0u;
        else g->empty++;
        if (g->empty >= MG_SETTLE || g->kick > MG_TIMEOUT) {
            if (g->empty < MG_SETTLE) g->tmo++;
            else g->fail = 0u;                  /* the host collected it */
            if (MG_REG(MG_SCHED_CTL) == g->ctl && !(MG_REG(MG_TX3) | MG_REG(MG_TX3 + 4u))) {
                mg_sched(g, f, 0u);
                MG_REG(MG_SCHED_TAB) = g->tab;
                MG_REG(MG_SCHED_CTL) = g->cnt ? 0x80000000u | (g->cnt - 1u) : 0u;
                (void)MG_REG(MG_SCHED_CTL);
            } else
                g->osrb++;                      /* the OS rebuilt meanwhile: its values stand */
            g->kick = 0u;
        }
    } else if (g->qt != g->qh) {
        /* ---- USB OUT: send the queue (gates: never wait, retry next call) ---- */
        mg_sched(g, f, 0u);
#ifdef MG_PROBE
        if (++g->wait == 1024u) g->lat = mg_gate(g, f);
#endif
        if (MG_REG(MG_PEND0) & MG_PEND_Q22) {
            /* a descriptor nobody collects (the host was not reading bulk IN when it went in, or
             * reopened the port since): take it back to the pool and start over */
            if (++g->stuck >= MG_STUCK) {
                g->stuck = 0u;
#pragma UNROLL(1)
                for (i = 0u; i < 4u && (MG_REG(MG_PEND0) & MG_PEND_Q22); i++) {
                    dv = MG_REG(MG_PUSH22) & ~31u;      /* pop */
                    if (dv - MG_POOL_BASE < MG_POOL_SIZE) MG_REG(MG_POP28) = dv;    /* push back */
                }
                if (g->infl && g->fail < 1u && g->qt - g->qh + g->infl <= MG_NQ)
                    g->qh -= g->infl;                   /* send them again once */
                else {                                  /* nobody reads: old notes are worth nothing */
                    g->qh = g->qt;
#pragma UNROLL(1)
                    for (i = 0u; i < 64u; i++) g->last[i] = 0u;
                }
                g->fail++;
                g->infl = 0u;
                if (!(MG_REG(MG_TX3) | MG_REG(MG_TX3 + 4u))) {
                    MG_REG(MG_SCHED_TAB) = g->tab;
                    MG_REG(MG_SCHED_CTL) = g->cnt ? 0x80000000u | (g->cnt - 1u) : 0u;
                    (void)MG_REG(MG_SCHED_CTL);
                }
                g->tmo++;
            }
        } else
            g->stuck = 0u;
        /* empty endpoint records (a host that closed and reopened its USB connection: the OS
         * drops them and does not rebuild): send anyway with the TX entry of endpoint 4 only */
        fc = !g->cnt;
        if (fc) mg_sched(g, f, 1u);
        if ((MG_REG(MG_PEND0) & (MG_PEND_Q28 | MG_PEND_Q22)) == MG_PEND_Q28 &&
                   !MG_REG(MG_L2WWC) && !(MG_REG(MG_TX3) | MG_REG(MG_TX3 + 4u)) &&
                   g->cnt < 4u && (fc || MG_REG(MG_SCHED_CTL) == (0x80000000u | (g->cnt - 1u)))) {
            volatile uint32_t *pk = g->pk[g->buf];
            n = g->qt - g->qh;
            if (n > MG_NPK) n = MG_NPK;
#pragma UNROLL(1)
            for (i = 0u; i < n; i++) pk[i] = g->q[(g->qh + i) & (MG_NQ - 1u)];
            MG_REG(MG_L2WBAR) = (uint32_t)(uintptr_t)pk;    /* packets out of the cache */
            MG_REG(MG_L2WWC) = n;
#pragma UNROLL(1)
            for (i = 0u; i < 512u && MG_REG(MG_L2WWC); i++) { }
            if (!MG_REG(MG_L2WWC)) {
                dv = MG_REG(MG_POP28) & ~31u;
                if (dv - MG_POOL_BASE < MG_POOL_SIZE) {     /* only a descriptor from the OS pool */
                    w = (volatile uint32_t *)(uintptr_t)dv;
                    w[0] = 0x80000000u | 4u * n;            /* host packet */
                    w[1] = 0x20000000u;                     /* port 4 = bulk IN */
                    w[2] = 0x14000018u;                     /* return queue 24, flags as the OS's */
                    w[3] = 4u * n;
                    w[4] = (uint32_t)(uintptr_t)pk;
                    w[5] = 0u;
                    w[6] = 4u * n;
                    w[7] = (uint32_t)(uintptr_t)pk;
                    (void)w[7];                             /* descriptor out before the push */
                    MG_REG(MG_PUSH22) = dv;
                    mg_sched(g, f, 1u);                        /* kick: table, then control */
                    MG_REG(MG_SCHED_TAB) = g->tab;
                    g->ctl = 0x80000000u | (g->cnt - 1u);
                    MG_REG(MG_SCHED_CTL) = g->ctl;
                    (void)MG_REG(MG_SCHED_CTL);
                    g->kick = 1u;
                    g->empty = 0u;
                    g->qh += n;
                    g->infl = n;
#ifdef MG_PROBE
                    g->wait = 0u;
#endif
                    g->buf ^= 1u;
                    g->ndesc++;
                    g->forced += fc;
                }
            }
        }
    }

#ifdef MG_PROBE
    /* export into Floppy's record row, fixed layout (knob widths 13,13,13,8,8,8,8,27,8):
     * knob 1 descriptors sent, 2 flushed (no host), 3 timeouts + reclaims, 4 messages to USB,
     * 5 TX records 0..3 non-empty (binary, bit 0 = TX3), 6 RX records 0..3 non-empty (binary, bit 0 =
     * RX3) + 16 when sending stands still now (data waiting >= 1024 calls), 7 sends made with empty
     * endpoint records, 9 q22 pending (1) + q28 pending (2) + TX3 (4) + scheduler entries x 8,
     * knob 8 = the send gate bits latched at the last stall, one
     * decimal digit per bit, left to right: 1 queue non-empty, 2 host present, 3 q28 holds a
     * descriptor, 4 q22 pending, 5 L2 write-back busy, 6 TX3 record set, 7 scheduler control
     * is ours, 8 kick running (0 = nothing latched yet) */
#pragma UNROLL(1)
    for (i = 0u; i < 5u; i++)
        if (MG_REG(f->rec + 44u * i + 4u) == 0x07000212u) break;
    if (i < 5u) {
        volatile uint32_t *r = (volatile uint32_t *)(uintptr_t)(f->rec + 44u * i);
        dv = 0u;
#pragma UNROLL(1)
        for (b = 0u; b < 8u; b++) dv = dv * 10u + (g->lat >> b & 1u);
        r[2] = g->ndesc & 8191u;
        r[3] = g->flush & 8191u;
        r[4] = g->tmo & 8191u;
        r[5] = g->nout & 255u;
        d1 = 0u;
#pragma UNROLL(1)
        for (b = 0u; b < 4u; b++) d1 = d1 * 2u + !!(MG_REG(f->tx + MG_STRIDE * b) | MG_REG(f->tx + 4u + MG_STRIDE * b));
        r[6] = d1;                      /* knob 5: TX records 0..3 non-empty, binary (bit 0 = TX3) */
        d1 = 0u;
#pragma UNROLL(1)
        for (b = 0u; b < 4u; b++) d1 = d1 * 2u + !!MG_REG(f->tx + MG_RXOFF + MG_STRIDE * b);
        r[7] = d1 + (g->wait >= 1024u) * 16u;   /* knob 6: RX records 0..3 (bit 0 = RX3), +16 = stuck now */
        r[8] = g->forced & 255u;
        r[10] = !!(MG_REG(MG_PEND0) & MG_PEND_Q22) | !!(MG_REG(MG_PEND0) & MG_PEND_Q28) * 2u |
                !!(MG_REG(MG_TX3) | MG_REG(MG_TX3 + 4u)) * 4u | (g->cnt & 7u) * 8u;
        r[9] = dv;
    }
#endif
}

MG_EXPAND_PRAGMA(CODE_SECTION(GetString_MgOnOff, ".text"))
MG_EXPAND_PRAGMA(FUNCTION_OPTIONS(GetString_MgOnOff, "--opt_for_space=3"))
int GetString_MgOnOff(unsigned int v, char *s)
{
    if (v) { s[0] = 'O'; s[1] = 'n'; s[2] = 0; return 2; }
    s[0] = 'O'; s[1] = 'f'; s[2] = 'f'; s[3] = 0;
    return 3;
}

MG_EXPAND_PRAGMA(CODE_SECTION(GetString_MgPc, ".text"))
MG_EXPAND_PRAGMA(FUNCTION_OPTIONS(GetString_MgPc, "--opt_for_space=3"))
int GetString_MgPc(unsigned int v, char *s)
{
    if (v) { s[0] = 'B'; s[1] = 'l'; s[2] = 'o'; s[3] = 'c'; s[4] = 'k'; s[5] = 0; return 5; }
    s[0] = 'P'; s[1] = 'a'; s[2] = 's'; s[3] = 's'; s[4] = 0;
    return 4;
}

/* Ch1: the sound's name from the source's list (read where it is published, checked first);
 * past the list: the last one, as sent. */
MG_EXPAND_PRAGMA(CODE_SECTION(GetString_MgSnd, ".text"))
MG_EXPAND_PRAGMA(FUNCTION_OPTIONS(GetString_MgSnd, "--opt_for_space=3"))
int GetString_MgSnd(unsigned int v, char *s)
{
    const volatile MgState *g = mg_g;
    const volatile uint8_t *q;
    uint32_t a, p = 0u, w, n;
    int i = 0;
    if (g && g->magic == MG_MAGIC && g->magic2 == MG_MAGIC && g->src) {
        a = fi_at_slot(g->key, g->zm.slot, g->src - 1u);
        if (a) p = fi_item(a, FI_SOUNDS);
    }
    if (p) {
        w = MG_REG(p) >> 16 & 255u;
        n = MG_REG(p) >> 8 & 255u;
        if (n && w - 2u <= 2u) {
            if (v >= n) v = n - 1u;
            q = (const volatile uint8_t *)(uintptr_t)(p + 4u + w * v);
            if (w == 4u) { q++; w = 3u; }           /* the kind byte */
            for (; (uint32_t)i < w && q[i] >= 0x20u && q[i] < 0x7Fu; i++) s[i] = (char)q[i];
        }
    }
    if (!i) { s[0] = s[1] = s[2] = '-'; i = 3; }
    s[i] = 0;
    return i;
}
