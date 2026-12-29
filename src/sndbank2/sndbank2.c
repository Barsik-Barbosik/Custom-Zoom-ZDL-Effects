/*
 * SndBank 2 (size probe): SndBank with a bank of 127 sounds (GM programs,
 * instruments/gm.py, and own voices, own.py; order.py) on its own engine copy (engine2.c: SongBox's
 * wavetable voice + pitch envelope, FM / ring mod, noise). Everything else
 * is SndBank's (sndbank.c: MIDI in channels 1-8 from every sender, 8 shared
 * voices, 9 locked storage knobs "Data", the sound list as an info block).
 * Differences: the sound (Program Change 0..SS_NSND - 1) picks a record, a
 * wavetable and a level directly (sndbank2_instr.h, gen.py); all wavetables
 * are built at a fresh state (a size probe: a playable bank builds a
 * channel's tables on demand); the info record has the 127 names as 3-byte
 * entries (3 characters each; SongBox and MelodyBox read them) and the short
 * DATA item (its area is FI_AREA 416: no room for the 36 entry bytes).
 */

#include <stdint.h>

#define ZM_STREAM      1
#define ZM_DESC        _Fx_SFX_SndBank2_Desc
#define ZM_MAGIC       0x53423231u      /* "SB21" */
#define ZM_FLOPPY_FXID 530u             /* unused (no Floppy access) */
#include "zmenu.h"
#include "midibus.h"
/* the info block: 127 names of 3 bytes need 400 B + the 16-B header */
#define FI_AREA 416u
/* the own info header: the area's end (checked at the entry) */
#define FI_OWN_HDR(d) ((*(const volatile uint32_t *)(uintptr_t)((d) + 4u) & ~7u) - FI_TOP - FI_HDR)
#include "fxinfo.h"
#ifdef CH_STAMP
#include "chainmeter.h"                 /* chain meter stamp, probe builds only */
#endif
#ifdef CP_FIELD
#include "cpuprobe.h"                   /* load meter, probe builds only */
#endif

/* rarely run engine code: one copy in .text, called (as SongBox's SS_COLD) */
#define SB_DO_PRAGMA(x) _Pragma(#x)
#define SB_EXPAND_PRAGMA(x) SB_DO_PRAGMA(x)
#define SS_COLD(f) SB_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(f)) SB_EXPAND_PRAGMA(CODE_SECTION(f, ".text")) SB_EXPAND_PRAGMA(FUNC_INTERRUPT_THRESHOLD(f, 1))

#pragma CODE_SECTION(Fx_SFX_SndBank2, ".audio")

#define SB_MAGIC  0x5342324Au           /* "SB2J"; new value on any state layout change */
#define SB_ID     ((7u << 24) | 532u)  /* own record word (SFX, FXID in build.py) */
#define SB_WT_STEP 1u                   /* wavetable rows per call (SongBox: SS_WT_STEP 3, ~4,000 cycles, in its
                                         * count-in); 1 keeps the peak low when SndBank moves to another slot
                                         * while all play (a delete before it: fresh arena, rebuild) */
#define SB_LOOK   64u                   /* calls between looks (~12 ms) */
#define SB_LWAIT  16u                   /* looks before the shadow is taken (~190 ms) */
#define SB_NK     9u                    /* knobs (columns 2..10) */
#define SB_NCH    8u                    /* MIDI channels 1..8 */
#define SB_COL    2u                    /* knob 1's column in the slot rows */
#define SB_LVL    640u                  /* channel level without CC 7: x1 (levels in 1/640) */
#define SB_CC_G0  (640.0f * 0.13466f)   /* CC 7 -> level: 640 x 0.9 x 10^((cc - 66) / 80), i.e. 0.25 dB per step: */
#define SB_CC_R   1.0292f               /* the senders' volume steps 13 % .. 100 % (CC 13 .. 127) = x0.2 .. x5.2, 50 % (CC 66) x0.9 */
#define SB_NV     8u                    /* voices (one pool) */
#define SB_NONE   255u                  /* no sender / no Program Change or CC 7 setting */
#define SB_QUIET  0.0001f               /* envelope below this, gate closed: the voice is silent (-80 dB) */
#define SB_DLY    1u                    /* calls a new message waits (off the senders' note-start call) */
#define SB_Q      16u                   /* queued messages (power of 2): one note on is started per call */
#define SS_INC0   0.000185392266f       /* note 0's phase step per sample (songbox_sound.h) */
#define SS_SEMI   1.05946309f           /* one semitone up (songbox_sound.h) */

/* One voice (SongBox's SsVoice, songbox.c). gate: open while > 0 (SongBox
 * counts it down in 16ths; here no countdown). */
typedef struct {
    float inc, p, p2, p3, env, menv, lp, lp2, bp, att, gate;
    uint32_t trig;
    uint32_t ip, ip2, ip3;              /* integer phases (2^32 = a cycle) */
    uint32_t nz;                        /* noise generator state */
    float nl;                           /* noise low-pass state */
    float vel, vsl, vsb, dk, bq, tp;    /* velocity 0..1; level / brightness factors (ss_run); key-follow factor; mid band decay; one-shot position */
    uint32_t reg;                       /* 1: the upper register's tables */
} SsVoice;
#define SS_VCOPY(d, s) ((d).inc = (s).inc, (d).p = (s).p, (d).p2 = (s).p2, (d).p3 = (s).p3, \
    (d).env = (s).env, (d).menv = (s).menv, (d).lp = (s).lp, (d).lp2 = (s).lp2, (d).bp = (s).bp, \
    (d).att = (s).att, (d).gate = (s).gate, (d).trig = (s).trig, (d).ip = (s).ip, (d).ip2 = (s).ip2, (d).ip3 = (s).ip3, \
    (d).nz = (s).nz, (d).nl = (s).nl, (d).vel = (s).vel, (d).vsl = (s).vsl, (d).vsb = (s).vsb, \
    (d).dk = (s).dk, (d).bq = (s).bq, (d).tp = (s).tp, (d).reg = (s).reg)

/* ss_run's copies: only what it reads / changes (the note's constants inc, vel, dk stay in the voice) */
#define SS_VIN(d, s) ((d).inc = (s).inc, (d).env = (s).env, (d).menv = (s).menv, (d).lp = (s).lp, (d).lp2 = (s).lp2,     (d).bp = (s).bp, (d).bq = (s).bq, (d).gate = (s).gate, (d).trig = (s).trig, (d).ip = (s).ip, (d).ip2 = (s).ip2,     (d).ip3 = (s).ip3, (d).nz = (s).nz, (d).nl = (s).nl, (d).vel = (s).vel, (d).vsl = (s).vsl, (d).vsb = (s).vsb,     (d).dk = (s).dk, (d).tp = (s).tp)
#define SS_VOUT(d, s) ((d).env = (s).env, (d).menv = (s).menv, (d).lp = (s).lp, (d).lp2 = (s).lp2, (d).bp = (s).bp,     (d).bq = (s).bq, (d).gate = (s).gate, (d).trig = (s).trig, (d).ip = (s).ip, (d).ip2 = (s).ip2, (d).ip3 = (s).ip3,     (d).nz = (s).nz, (d).nl = (s).nl, (d).vsl = (s).vsl, (d).vsb = (s).vsb, (d).tp = (s).tp)
#include <c6x.h>                        /* TSCL */
#define SB_AWAY_CYC 9000000u            /* TSCL gap between calls (~50 ms): another patch ran, the arena may have been lent out */
#ifdef SB_VOX
static void sb_mark(uint32_t k);        /* voice probe: cycles since the last mark into part k (defined below) */
#ifdef SB_RT
#define SS_MARK(k)                      /* (the run-time probe wants no marks in the voice) */
#else
#define SS_MARK(k) sb_mark(k)
#endif
#else
#define SS_MARK(k)
#endif
#include "sndbank2_instr.h"            /* records, wavetable terms, sounds (gen.py) */

/* The engine's tables (the members engine2.c reads) and the sounds. */
typedef struct {
    uint32_t inst_pool[SS_NPOOL];
    uint32_t wt_terms[SS_WT_NTERMS];
    uint32_t inst_mask[2 * SS_NREC];
    uint16_t wt_end[SS_WT_NEND];
    uint16_t snd_lvl[SS_NSND];                  /* level * SS_LVL_DIV */
    SS_IDX_T inst_idx[SS_NINSTB];
    uint8_t snd_rec[SS_NSND];                   /* sound -> record */
    uint8_t snd_tab[SS_NSND];                   /* sound -> wavetable (low | high) */
    uint8_t snd_tabm[SS_NSND];                  /* ... its mid band's wavetable (the silent one: none) */
    uint8_t snd_tab2[SS_NSND];                  /* ... the upper register's wavetable (low | high) */
    uint8_t snd_tabm2[SS_NSND];                 /* ... the upper register's mid band */
    int8_t tr_lib[SS_TR_N * SS_TR_LEN];         /* the transient one-shots (engine.py transients.py) */
} SsConst;
static const SsConst sb_c = {
    SS_INST_POOL_INIT, SS_WT_TERMS_INIT, SS_INST_MASK_INIT, SS_WT_END_INIT, SS_SND_LVL_INIT,
    SS_INST_IDX_INIT, SS_SND_REC_INIT, SS_SND_TAB_INIT, SS_SND_TABM_INIT, SS_SND_TAB2_INIT,
    SS_SND_TABM2_INIT, SS_TR_LIB_INIT
};

/* The info block's record (fxinfo.h): the sounds (names in sound order,
 * 3 bytes each: 3 characters, no kind), the played channels, the storage knobs. */
#define SB_NREC (4u + (3u * SS_NSND + 3u) / 4u)
static const uint32_t sb_info[SB_NREC] = {
    FI_ITEM(FI_SOUNDS, SS_NSND, 3u),
    SS_SND_INFO_INIT
    FI_ITEM(FI_CHANNELS, 1u, 4u), (1u << SB_NCH) - 1u,
    FI_ITEM(FI_DATA, 0u, 4u),           /* storage: the nine knobs at the Floppy widths (short form: no room for the entries) */
};

#include "instruments/inst_lib.h"
#include "engine2.c"                  /* ss_wt_build, ss_run */

/* State at the ctx[3] arena's end below the info block (fxinfo.h: the
 * last FI_TOP + FI_AREA bytes; 64-B aligned, the MIDI in state first),
 * magic at both ends; the wavetables right below it (SB_WT_OF). */
typedef struct {
    MbIn in;                            /* MIDI in (midibus.h), 256 B */
    uint32_t magic0;
    uint32_t wait;                      /* calls until the next look */
    uint32_t fw, fwx;                   /* zm_fw_ok() (checked once), its inverse */
    uint32_t note[SB_NV];               /* per voice: the held note (0x80 | note), 0 = none */
    uint32_t vch[SB_NV];                /* per voice: its channel | the sender's slot << 4 */
    uint32_t age[SB_NV];                /* per voice: clk at its last note on / off */
    uint32_t clk;                       /* note ons and offs counted */
    uint32_t snd[SB_NV];                /* per voice: sound number of the last note on */
    uint32_t psnd[SB_NCH], plvl[SB_NCH];    /* per channel: Program Change (SB_NONE = none) / level in 1/640 (CC 7, else SB_LVL) */
    uint32_t wtn;                       /* wavetable rows built (SS_WT_ROWS: ready) */
    uint32_t lt;                        /* TSCL at the last call */
    uint32_t ph;                        /* calls waited with new messages (SB_DLY) */
    uint32_t q[SB_Q];                   /* the message queue: status | d1 << 8 | d2 << 16 | sender slot << 24 */
    uint32_t qh, qt;                    /* its read / write counters */
    SsVoice v[SB_NV];                   /* the voices */
    SsInst inst[SS_NREC];               /* records (unpacked by ss_wt_build) */
    SsBlk blk[SS_NREC];                 /* their block steps */
    float acc[2][SS_BLK], sf[SS_BLK];   /* per voice group (even / odd voices) its SS_BLK samples (two calls' worth), ss_run's scratch */
    uint32_t half, has[2];              /* the call's parity (its group runs now), per group: acc holds sound */
    uint32_t lslot, lwait, lok;         /* shadow: for slot, looks waited, valid */
    uint32_t sh[SB_NK];                 /* shadow: record values */
    uint32_t pend[SB_NK];               /* record values at the last look */
#ifdef CP_FIELD
    CpMeter cp;
#endif
#ifdef CH_REPORT
    ChMeter ch;                         /* chain meter report (chainmeter.h), probe builds only */
#endif
#ifdef SB_PARTS
    uint32_t cpq;                       /* load probe: TSCL at the last part's end */
    uint32_t pc[8];                     /* this call's part cycles (SB_PART) */
    uint32_t ons;                       /* this call's note ons */
    uint32_t sw, s1, s2, sr;            /* window sums: whole, voice 1, voices 2-4, the rest */
    uint32_t pw, p1, p2;                /* window peaks: whole, voice 1, voices 2-4 */
    uint32_t n;                         /* calls in the window */
    uint32_t ww, wg[4], wo;             /* the window's worst call: whole, groups, note ons */
#endif
#ifdef SB_VOX
    uint32_t vlast, vx[7], vs[7], vn, vruns, vcalls, vt0, vt1, vn0, vn1;    /* voice probe: last mark, this call's parts, window sums, voices run, calls */
#endif
#ifdef SB_BENCH
    uint32_t bt;                        /* emulator bench: calls counted (own notes) */
#endif
    uint32_t magic1;
} SbState;
#define SB_WT_BYTES (SS_WT_WORDS * 4u)
#define SB_WT_OF(st) ((uint32_t *)(((uintptr_t)(st) - SB_WT_BYTES) & ~(uintptr_t)7u))

/* Load probe (SB_PARTS): the call in 8 parts (0 entry + state, 1
 * wavetable build, 2 look (publish, lock), 3 MIDI in poll + sender, 4
 * messages, 5 voice 1 (channel 1), 6 voices 2-4 (channel 2), 7 output),
 * every CP_WIN calls into the own record row (each SndBank its own; %
 * of a call, peak << 6 | mean in the 13-bit fields):
 *   1 whole call, 2 voice 1, 3 voices 2-4 (peak / mean);
 *   4..7 the window's worst call (by whole): MIDI (3 + 4), voice 1,
 *        voices 2-4, the rest (0 + 1 + 2 + 7), % each (8 bits);
 *   8 that call's whole % << 8 | its note ons;
 *   9 the window's mean % of the rest. */
#ifdef SB_PARTS
#define SB_PART(k) do { uint32_t tq_ = TSCL; st->pc[k] = tq_ - st->cpq; st->cpq = tq_; } while (0)
#define SB_PCT(c) (((c) >> 4) * 3212u >> 16)    /* cycles -> % of a call (cpuprobe.h) */

static uint32_t sb_pm(uint32_t pk, uint32_t sum)
{
    pk = SB_PCT(pk);
    sum = SB_PCT(sum >> CP_WIN_SH);
    return (pk > 127u ? 127u : pk) << 6 | (sum > 63u ? 63u : sum);
}

#pragma FUNC_CANNOT_INLINE(sb_probe)
#pragma CODE_SECTION(sb_probe, ".text")
static void sb_probe(SbState *st, uint32_t own, uint32_t w)
{
    volatile uint32_t *r;
    uint32_t v1 = st->pc[5], v2 = st->pc[6], m = st->pc[3] + st->pc[4];
    uint32_t o = st->pc[0] + st->pc[1] + st->pc[2] + st->pc[7], i;
    st->sw += w; st->s1 += v1; st->s2 += v2; st->sr += o;
    if (w > st->pw) st->pw = w;
    if (v1 > st->p1) st->p1 = v1;
    if (v2 > st->p2) st->p2 = v2;
    if (w > st->ww) {
        st->ww = w;
        st->wg[0] = m; st->wg[1] = v1; st->wg[2] = v2; st->wg[3] = o;
        st->wo = st->ons;
    }
    if (++st->n >= CP_WIN) {
        r = (volatile uint32_t *)(uintptr_t)(CP_REC + 44u * own + 4u);
        if (own < CP_NSLOT && r[0] == ((7u << 24) | 532u)) {    /* SndBank 2's own record row (cpuprobe.h's CP_SNDBANK is SndBank's id) */
            r[1] = sb_pm(st->pw, st->sw);
            r[2] = sb_pm(st->p1, st->s1);
            r[3] = sb_pm(st->p2, st->s2);
#pragma UNROLL(1)
            for (i = 0u; i < 4u; ++i) {
                m = SB_PCT(st->wg[i]);
                r[4u + i] = m > 255u ? 255u : m;
            }
            m = SB_PCT(st->ww);
            r[8] = (m > 255u ? 255u : m) << 8 | (st->wo > 255u ? 255u : st->wo);
            m = SB_PCT(st->sr >> CP_WIN_SH);
            r[9] = m > 255u ? 255u : m;
        }
        st->sw = st->s1 = st->s2 = st->sr = 0u;
        st->pw = st->p1 = st->p2 = st->ww = 0u;
        st->n = 0u;
    }
#pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) st->pc[i] = 0u;
    st->ons = 0u;
}
#else
#define SB_PART(k)
#endif

/* The state, for the edit handler (the 4-byte .fardata). */
static volatile uint32_t sb_g = 0u;

/* Voice probe (SB_VOX): where a voice's time goes (ss_run's marks: 1 setup +
 * copy in, 2 sample loops, 3 noise + transient, 4 clip loop, 5 copy out),
 * summed over a window of 4096 calls and written as % of a call (mean) into
 * the first Floppy's row, knobs 1..5; 6 voices run per call x 16; 7 the
 * whole call's mean %. */
#ifdef SB_VOX
#pragma FUNC_CANNOT_INLINE(sb_mark)
#pragma CODE_SECTION(sb_mark, ".text")
static void sb_mark(uint32_t k)
{
    volatile SbState *st = (volatile SbState *)(uintptr_t)sb_g;
    uint32_t t = TSCL;
    if (k) st->vx[k] += t - st->vlast;
    st->vlast = TSCL;
}

#pragma FUNC_CANNOT_INLINE(sb_vox)
#pragma CODE_SECTION(sb_vox, ".text")
static void sb_vox(SbState *st, uint32_t w)
{
    uint32_t i, k, x;
    volatile uint32_t *r;
#pragma UNROLL(1)
    for (i = 1u; i < 7u; ++i) { st->vs[i] += st->vx[i]; st->vx[i] = 0u; }
    st->vs[0] += w;
    if (++st->vcalls < 4096u) return;
    for (k = 0u; k < 5u; ++k) {
        x = *(const volatile uint32_t *)(uintptr_t)(0x1181B160u + 44u * k + 4u);
        if (x == ((7u << 24) | 530u)) break;
    }
    if (k < 5u) {
        r = (volatile uint32_t *)(uintptr_t)(0x1181B160u + 44u * k + 4u);
#pragma UNROLL(1)
        for (i = 1u; i < 7u; ++i) {
            x = ((st->vs[i] >> 12) >> 4) * 3212u >> 16;
            r[i] = x > 255u ? 255u : x;
        }
        x = ((st->vs[0] >> 12) >> 4) * 3212u >> 16;
        r[7] = x > 255u ? 255u : x;
#ifdef SB_RT
        r[1] = st->vt0 >> 11;           /* first voice's cycles (13 bits), later voices' >> 13, calls with a voice, later voices run */
        r[2] = st->vt1 >> 13;
        r[3] = st->vn0;
        r[8] = st->vn1;
#endif
    }
#pragma UNROLL(1)
    for (i = 0u; i < 7u; ++i) st->vs[i] = 0u;
    st->vruns = st->vcalls = st->vt0 = st->vt1 = st->vn0 = st->vn1 = 0u;
}
#endif

void Fx_SFX_SndBank2(unsigned int *ctx)
{
    unsigned int *magicSrc = (unsigned int *)(uintptr_t)ctx[12];
    unsigned int *magicDst = (unsigned int *)(uintptr_t)(*(unsigned int *)(uintptr_t)ctx[11]);
    float *params = (float *)(uintptr_t)ctx[1];
    float *fx = (float *)(uintptr_t)ctx[5];
    volatile unsigned int *arena = (volatile unsigned int *)(uintptr_t)ctx[3];
    SbState *st;
    uint32_t own = (uint32_t)ctx[0], fw, i, w, note, r, id, b, run, rg, now;
#ifdef SB_RT
    uint32_t tq_;
#endif
    float inc, s;

#if defined(CP_FIELD) || defined(SB_VOX)
    uint32_t cpt0 = TSCL;
#endif
    *magicDst = *magicSrc;
#ifdef CH_STAMP
    ch_stamp(ctx, TSCL);               /* chain meter: slot start */
#endif

    if (!arena) return;
    {
        uintptr_t base = (uintptr_t)arena[0];
        uintptr_t end = (uintptr_t)arena[1] & ~(uintptr_t)7u;
        if (base == 0u || end <= base + sizeof(SbState) + SB_WT_BYTES + FI_TOP + FI_AREA) return;
        st = (SbState *)((end - FI_TOP - FI_AREA - sizeof(SbState)) & ~(uintptr_t)63u);
    }
    now = TSCL;
    if (st->magic0 != SB_MAGIC || st->magic1 != SB_MAGIC || now - st->lt > SB_AWAY_CYC) {   /* a long gap: another patch ran and the wavetables below the state may be overwritten */
        volatile uint8_t *b = (volatile uint8_t *)st;
#pragma UNROLL(1)
        for (i = 0u; i < sizeof(SbState); ++i) b[i] = 0u;
        st->lslot = own;
        st->in.chmask = (1u << SB_NCH) - 1u;    /* channels 1..8 */
#pragma UNROLL(1)
        for (i = 0u; i < SB_NCH; ++i) { st->psnd[i] = SB_NONE; st->plvl[i] = SB_LVL; }
        st->magic0 = SB_MAGIC;
        st->magic1 = SB_MAGIC;
    }
    st->lt = now;
#ifdef CH_REPORT
    ch_report((ChMeter *)&st->ch, ctx); /* the last whole chain into the chain meter */
#endif
    sb_g = (uint32_t)(uintptr_t)st;
#ifdef SB_PARTS
    st->cpq = cpt0;
#endif
    SB_PART(0);                         /* (probe: entry, state) */

    /* the wavetables and records, a few rows per call until ready */
    if (st->wtn > SS_WT_ROWS) st->wtn = 0u;
    if (st->wtn < SS_WT_ROWS) {
        i = SS_WT_ROWS - st->wtn;
        if (i > SB_WT_STEP) i = SB_WT_STEP;
        ss_wt_build(&sb_c, SB_WT_OF(st), st->wtn, i, (uint32_t *)st->inst, st->blk);
        st->wtn += i;
    }
    SB_PART(1);                         /* (probe: wavetable build) */

    /* the look in two calls SB_LOOK / 2 apart (one call's peak each): the
     * sound list, then the lock; the firmware check once per state (an
     * inverted copy notices an overwritten state) */
    if (st->wait) st->wait--;
    else st->wait = SB_LOOK;
    if (st->wait == SB_LOOK || st->wait == SB_LOOK / 2u) {
        fw = st->fw;
        if (!fw || st->fwx != ~fw) {
            fw = zm_fw_ok();
            st->fw = fw;
            st->fwx = ~fw;
        }
    }
    if (st->wait == SB_LOOK) {          /* look 1: the sound list */
        if (!fw || own >= zm_fws[fw - 1u].slots || ZM_U32(zm_fws[fw - 1u].rec + 44u * own + 4u) == SB_ID) {
            fi_publish(ctx, sb_info, SB_NREC);  /* the sound list (not while the slot is being replaced) */
        }
    } else if (st->wait == SB_LOOK / 2u) {  /* look 2: the lock */
        if (!fw || own >= zm_fws[fw - 1u].slots || own != st->lslot
            || ZM_U32(zm_fws[fw - 1u].rec + 44u * own + 4u) != SB_ID) {
            st->lok = 0u;               /* no rows, moved, or being replaced: wait again */
            st->lwait = 0u;
            st->lslot = own;
        } else {
            volatile uint32_t *rr = (volatile uint32_t *)(uintptr_t)
                (zm_fws[fw - 1u].rec + 44u * own + 4u * SB_COL);
            if (!st->lok) {
                if (++st->lwait >= SB_LWAIT) {
#pragma UNROLL(1)
                    for (i = 0u; i < SB_NK; ++i) {
                        r = rr[i];
                        ((volatile SbState *)st)->sh[i] = r;
                        ((volatile SbState *)st)->pend[i] = r;
                    }
                    st->lok = 1u;
                }
            } else {
#pragma UNROLL(1)
                for (i = 0u; i < SB_NK; ++i) {
                    r = rr[i];
                    if (r != st->sh[i] && r == st->pend[i])
                        ((volatile SbState *)st)->sh[i] = r;  /* the same twice: another effect's write */
                    ((volatile SbState *)st)->pend[i] = r;
                }
            }
        }
    }
    SB_PART(2);                         /* (probe: look: publish, lock) */

    /* MIDI in, polled every call (chmask passes channels 1..8); new
     * messages are read SB_DLY calls after they arrive: the senders start
     * their own notes in the arrival call. A note is a call late (0.18 ms);
     * the ring holds 64 bytes, a sender writes a few per call. */
    {
        MbIn *mi = &st->in;             /* a plain local pointer: keeps midibus inlined */
        uint32_t ms, d1, d2, c, k, a, from, started = 0u;
        mb_in_poll(mi, ctx);
        w = mb_in_gone(mi);
        if (w) {                        /* senders gone: their voices end */
#pragma UNROLL(1)
            for (b = 0u; b < SB_NV; ++b)
                if (w >> (st->vch[b] >> 4) & 1u) {
                    st->note[b] = 0u;
                    st->v[b].gate = 0.0f;
                }
        }
        SB_PART(3);                     /* (probe: MIDI in poll, gone) */
        if (mi->todo && st->ph < SB_DLY) {
            st->ph++;                   /* new messages: wait */
            mi->todo = 0u;
        } else
            st->ph = 0u;
#pragma UNROLL(1)
        while (mb_in_next(mi, &ms, &d1, &d2))   /* the new messages into the queue */
            st->q[st->qt++ & (SB_Q - 1u)] = ms | d1 << 8 | d2 << 16 | mi->from << 24;
#ifdef SB_BENCH
#ifndef SB_BP
#define SB_BP 40u                       /* the bench notes' lowest pitch */
#endif
#ifndef SB_NSH
#define SB_NSH 6u                       /* a bench note every 1 << SB_NSH calls */
#endif
        {                               /* emulator bench (no sender): sounds on channels 1-3, a note every 64 calls,
                                         * each held for 4 notes' time (~4 notes held + release tails) */
            uint32_t t = st->bt++, e0 = t >> SB_NSH, e1 = e0 - 4u;
            if (t == 0u) {
                st->q[st->qt++ & (SB_Q - 1u)] = 0xC0u | SB_B1 << 8;
                st->q[st->qt++ & (SB_Q - 1u)] = 0xC1u | SB_B2 << 8;
                st->q[st->qt++ & (SB_Q - 1u)] = 0xC2u | SB_B3 << 8;
            }
            if (st->wtn >= SS_WT_ROWS && !(t & ((1u << SB_NSH) - 1u))) {
                c = (e1 & 3u) == 3u ? 0u : e1 & 3u;
                if (e0 >= 4u) st->q[st->qt++ & (SB_Q - 1u)] = (0x80u | c) | (SB_BP + ((e1 * 7u) & 15u)) << 8 | 64u << 16;
                c = (e0 & 3u) == 3u ? 0u : e0 & 3u;
                st->q[st->qt++ & (SB_Q - 1u)] = (0x90u | c) | (SB_BP + ((e0 * 7u) & 15u)) << 8 | 100u << 16;
            }
        }
#endif
        /* One note on starts per call (a start costs ~15 % of a call: a chord of
         * four in one call peaked at ~60 %); the rest wait in order. A backlog
         * of 12 or more plays at once (nothing is dropped: no lost note off). */
#pragma UNROLL(1)
        while (st->qh != st->qt) {
            ms = st->q[st->qh & (SB_Q - 1u)];
            d1 = ms >> 8 & 255u;
            d2 = ms >> 16 & 255u;
            from = ms >> 24;
            ms &= 255u;
            if ((ms & 0xF0u) == 0x90u && d2) {
                if (started && st->qt - st->qh < SB_Q - 4u) break;
                started = 1u;
            }
            st->qh++;
            c = ms & 15u;               /* 0..7 (chmask) */
            r = ms & 0xF0u;
            if (r == 0xC0u) {           /* Program Change: the channel's sound */
                if (d1 < SS_NSND) st->psnd[c] = d1;
                continue;
            }
            if (r == 0xB0u) {           /* CC 7: the channel's level */
                if (d1 == 7u) {         /* exponential: SB_CC_G0 x SB_CC_R^cc (0: silent) */
                    float g = SB_CC_G0;
#pragma UNROLL(1)
                    for (i = 0u; i < d2; ++i) g *= SB_CC_R;
                    st->plvl[c] = d2 ? (uint32_t)(int32_t)(g + 0.5f) : 0u;   /* (signed: no RTS helper) */
                }
                continue;
            }
            k = c | from << 4;          /* channel and sender */
            /* the voice holding this note; for a note on else the best
             * free one: no note held, ended longest ago (age), else the
             * oldest held (a free voice scores below any held one) */
            id = SB_NV;
            a = 0u;
            note = 0u;
#pragma UNROLL(1)
            for (b = 0u; b < SB_NV; ++b) {
                if (st->note[b] == (0x80u | d1) && st->vch[b] == k) { id = b; break; }
                i = (st->clk - st->age[b]) | (st->note[b] ? 0u : 0x80000000u);   /* older = higher, free highest */
                if (i > a) { a = i; note = b; }
            }
            st->clk++;
            if (r == 0x90u && d2) {     /* note on: SongBox's ss_trigger maths */
                b = id < SB_NV ? id : note;
                st->note[b] = 0x80u | d1;
                st->vch[b] = k;
                st->age[b] = st->clk;
                st->snd[b] = st->psnd[c] != SB_NONE ? st->psnd[c] : 0u;
                note = d1;
                inc = SS_INC0;
#pragma UNROLL(1)
                while (note >= 12u) { note -= 12u; inc *= 2.0f; }
#pragma UNROLL(1)
                for (; note; --note) inc *= SS_SEMI;
                st->v[b].inc = inc;
                st->v[b].gate = 1.0f;
                st->v[b].trig = 1u;
                st->v[b].vel = (float)d2 * (1.0f / 127.0f);
                st->v[b].dk = 1.0f;             /* key-follow and register of the sound's record (once its records exist) */
                st->v[b].reg = 0u;
                if (st->wtn >= SS_WT_ROWS) {
                    const SsInst *sr = &st->inst[sb_c.snd_rec[st->snd[b]]];
                    float dk = sr->k0;
                    if (sr->kst != 1.0f) {
#pragma UNROLL(1)
                        for (note = d1; note; --note) dk *= sr->kst;
                        st->v[b].dk = dk;
                    }
                    st->v[b].reg = (uint32_t)(sr->ksf != 0.0f && inc >= sr->ksf);
                }
#ifdef SB_PARTS
                st->ons++;
#endif
            } else if ((r == 0x80u || r == 0x90u) && id < SB_NV) {
                st->note[id] = 0u;      /* note off of a held note */
                st->age[id] = st->clk;
                st->v[id].gate = 0.0f;
            }
        }
    }
    SB_PART(4);                         /* (probe: messages) */

    /* the voices (once the wavetables are ready) */
    if (st->wtn >= SS_WT_ROWS) {
        run = 0u;                       /* voices run this call */
#pragma UNROLL(1)
        for (b = 0u; b < SB_NV; ++b) {  /* the even voices run in one call, the odd in the next: SS_BLK = 16 samples each, played over two calls */
#ifdef SB_PARTS
            if (b == 1u) SB_PART(5);    /* (probe: voice 1) */
#endif
            if ((b ^ st->half) & 1u) continue;
#ifdef SB_NOVOX
            continue;                   /* probe: notes are taken, no voice runs (silent) */
#endif
            if ((st->v[b].gate <= 0.0f || st->v[b].lp2 < SB_QUIET) && !st->v[b].trig && st->v[b].env < SB_QUIET)
                continue;               /* silent: not run. Running faded voices on (ZDL-CPU-TIPS 7)
                                         * lowered the note-start peak but cost ~6 % of every call:
                                         * the chain of A1 is over budget on average (chain meter) */
            if (!run++) {               /* (a local pointer: st->half isn't reloaded per sample, the loop pipelines) */
                float *restrict ac = st->acc[st->half];
                for (i = 0u; i < SS_BLK; ++i) ac[i] = 0.0f;
            }
#ifdef SB_VOX
            st->vruns += 16u;
#endif
            r = st->snd[b] < SS_NSND ? st->snd[b] : 0u;     /* its sound */
            id = sb_c.snd_rec[r];
            i = st->vch[b] & 7u;        /* its channel */
            w = st->plvl[i];
            rg = st->v[b].reg & 1u;     /* the upper register's tables (no select) */
#ifdef SB_RT
            tq_ = TSCL;
#endif
            ss_run(&st->v[b], &st->inst[id], &st->blk[id],
                   (float)(sb_c.snd_lvl[r] * w) * (1.0f / (640.0f * SS_LVL_DIV)), 0.0f, st->acc[st->half],
                   SB_WT_OF(st) + (sb_c.snd_tab[r] + ((uint32_t)sb_c.snd_tab2[r] - sb_c.snd_tab[r]) * rg) * SS_WT_ROWS,
                   SB_WT_OF(st) + (sb_c.snd_tabm[r] + ((uint32_t)sb_c.snd_tabm2[r] - sb_c.snd_tabm[r]) * rg) * SS_WT_ROWS,
                   sb_c.tr_lib + (st->inst[id].tr - (st->inst[id].tr != 0u)) * SS_TR_LEN, st->sf);
#ifdef SB_RT
            tq_ = TSCL - tq_;           /* the first voice of a call (cold code?) against the later ones */
            if (run == 1u) { st->vt0 += tq_; st->vn0++; } else { st->vt1 += tq_; st->vn1++; }
#endif
        }
        SB_PART(6);                     /* (probe: voices 2-4) */
        st->has[st->half] = run != 0u;
        if ((st->has[0] | st->has[1]) && params[0] >= 0.5f) {  /* all silent: nothing to add */
            const float *pa = st->acc[st->half], *pb = st->acc[st->half ^ 1u] + 8;
            float ga = (float)st->has[st->half], gb = (float)st->has[st->half ^ 1u];
            for (i = 0u; i < 8u; ++i) {
                s = ga * pa[i] + gb * pb[i];    /* this call's group (first half), the other group's second half */
                {                       /* the clamp at +-1.98 as bit selects (exact, no branches) */
                    uint32_t mh = 0u - (uint32_t)(s > 1.98f), ml = 0u - (uint32_t)(s < -1.98f);
                    s = _itof((_ftoi(s) & ~(mh | ml)) | (_ftoi(1.98f) & mh) | (_ftoi(-1.98f) & ml));
                }
                fx[i] += s;
                fx[8u + i] += s;
            }
        }
        st->half ^= 1u;
        SB_PART(7);                     /* (probe: output) */
    }
#ifdef SB_PARTS
    sb_probe(st, own, TSCL - cpt0);
#endif
#ifdef SB_VOX
    sb_vox(st, TSCL - cpt0);
#endif
#if defined(CP_FIELD) && !defined(SB_PARTS)
    st->cp.slot = own + 1u;             /* the meter into the own record row (two SndBanks) */
    cp_end(&st->cp, TSCL - cpt0);
#endif
}

typedef void (*SbWrite)(float *dst, float v, float k);

/* Edit handler of all 9 knobs (linker Param.edit; entered from the knob's
 * entry stub with A4 = state, B4 = column 2..10). The OS has just written
 * the turned value: put the shadow back into the table and record rows,
 * then the usual state[7] tail call (params unused). Only while the shadow's
 * slot still holds SndBank: an effect deleted before it moves it, and the
 * old slot then holds the next effect (its rows would get our values). */
#pragma FUNC_CANNOT_INLINE(Sb_LockEdit)
#pragma CODE_SECTION(Sb_LockEdit, ".text")
void Sb_LockEdit(uint32_t *state, uint32_t col)
{
    volatile SbState *st = (volatile SbState *)(uintptr_t)sb_g;
    union { uint32_t u; float f; } k;
    if (st && st->magic0 == SB_MAGIC && st->magic1 == SB_MAGIC && st->lok && st->fw &&
        col - SB_COL < SB_NK) {
        const ZmFw *t = &zm_fws[st->fw - 1u];
        uint32_t c = col - SB_COL, v = st->sh[c], o = 44u * st->lslot + 4u * col;
        if (st->lslot < t->slots && ZM_U32(t->rec + 44u * st->lslot + 4u) == SB_ID) {
            *(volatile uint32_t *)(uintptr_t)(t->tab + o) = v;
            *(volatile uint32_t *)(uintptr_t)(t->rec + o) = v;
            st->pend[c] = v;
        }
    }
    k.u = 0x44306666u;
    ((SbWrite)(uintptr_t)state[7])((float *)(uintptr_t)(state[1] + 12u + 4u * col), 0.0f, k.f);
}

/* Knob text of all 9 knobs (the values are stored data): "Data". Byte
 * stores, no table (no .rela.dyn entry). */
#pragma CODE_SECTION(GetString_SbData, ".text")
int GetString_SbData(unsigned int v, char *s)
{
    (void)v;
    s[0] = 'D'; s[1] = 'a'; s[2] = 't'; s[3] = 'a'; s[4] = 0;
    return 4;
}
