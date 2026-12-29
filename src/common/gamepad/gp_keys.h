/* gp_keys: the pedal's own buttons as game buttons (part of gamepad.h).
 * G1on family: arrows proven on the B1Xon (ZoomTris). MS-70CDR / MS-50G / MS-60B
 * (GPK_MS 1): from the firmware images only, never run on a pedal.
 * Findings and addresses: _private/docs/PEDAL-CONTROLS.md.
 *
 * The OS reads the buttons from one debounced mask word and acts on them. An
 * effect can read that word, and can stop the OS from acting:
 *
 *   mask word              Active low: a held button is a 0 bit.
 *     G1on 0x1181BC40      bit 0 MENU, 1 RHYTHM+LOOPER, 2 HOME, 3 ENTER,
 *                          4 DOWN, 5 UP, 6 LEFT, 7 RIGHT (0x1FF at rest).
 *     MS-70CDR / MS-50G 0xC009DF90, MS-60B 0xC008DE78: bit 2 UP, 3 DOWN,
 *                          4 LEFT, 5 RIGHT (bits 0 / 1 = knob 2 / 3 push).
 *   arrows                 two words each (press, release) in the UI event
 *                          jump table (GPK_OS below): point them at the
 *                          loop's "ignore this event" path.
 *   MENU RHYTHM HOME ENTER G1on only, no table entry: each has one compact
 *                          branch in the UI loop (SDRAM code). Retarget it
 *                          past the handler call, then write back L1D and
 *                          invalidate L1P (GPK_CODE).
 *
 * The mask is filled before the OS gets the event, so a swallowed button can
 * still be read. Not covered: footswitches, knobs, expression pedal, long press.
 *
 * Rules the code follows (all learned on the pedal):
 *   - only a word that holds the known stock value (or our own value) is ever
 *     written; anything else is left alone. The first call checks the table
 *     words: if one holds neither value, this is not the image the addresses
 *     are from and the keys stay off
 *   - one try per change of `want`: never retry in a loop (long waits in the
 *     audio call starve the effect)
 *   - the take-over follows the effect being on screen, because the arrow
 *     buttons also move the selection: stock values are put back as soon as
 *     the effect is not shown
 *   - a game keeps HOME and MENU out of `want` so the player can always leave
 *
 * The game picks the OS: gp_keys_run(&k, fw, ...) with fw = zm_fw_ok()
 * (ZM_FW_MS70 1, ZM_FW_G1ON 2, ZM_FW_MS50 3, ZM_FW_MS60 4; 0 = unknown, keys
 * off). With GPK_MS 0 (default) only the G1on is built in (smaller) and fw is
 * only compared with ZM_FW_G1ON by the game; define GPK_MS 1 before gamepad.h
 * for the MS tables.
 *
 * Use (state in ctx[3], one GpKeys):
 *   gp_keys_init(&k);                        once, at init (clears the state)
 *   gp_keys_run(&k, fw, GPK_ARROWS, shown);  every audio call; the first one checks the
 *                                            table words, every change of the wanted set writes
 *   k.held / gp_keys_take(&k, &pressed, &released)
 *
 * GPK_MSKN 1 (needs GPK_MS and GPK_CODE): the knob pushes of the MS pedals as
 * GPK_HOME (knob 1), GPK_MENU (knob 2) and GPK_RHYTHM (knob 3), taken from the
 * OS like the arrows, and k.foot = the footswitch is down (only read: the OS
 * still acts on it, once the effect stops redrawing). Knob 1 needs a code
 * patch (the event number the UI loop compares with). Emulator only.
 *
 * GPK_CODE: 1 (default) also offers MENU, RHYTHM+LOOPER, HOME and ENTER on the
 * G1on (code patch + cache flush); a game that needs only the arrows defines
 * GPK_CODE 0 before gamepad.h and saves about 400 bytes.
 *
 * Leftover danger: if the effect is deleted or the patch reloaded from flash
 * (USB upload / delete) while keys are taken, nothing restores the words. The
 * next gp_keys_run of any gamepad game (nothing shown = stock) restores them;
 * otherwise the buttons stay dead until a power cycle (RAM only, nothing is
 * saved). */
#ifndef GP_KEYS_H
#define GP_KEYS_H

#define GPK_MENU    0x01u               /* game-side bits (G1on mask order) */
#define GPK_RHYTHM  0x02u
#define GPK_HOME    0x04u
#define GPK_ENTER   0x08u
#define GPK_DOWN    0x10u
#define GPK_UP      0x20u
#define GPK_LEFT    0x40u
#define GPK_RIGHT   0x80u
#define GPK_ARROWS  (GPK_DOWN | GPK_UP | GPK_LEFT | GPK_RIGHT)
#define GPK_DEFAULT (GPK_ARROWS | GPK_ENTER | GPK_RHYTHM)

#ifndef GPK_CODE
#define GPK_CODE    1
#endif
#ifndef GPK_MS
#define GPK_MS      0
#endif
#ifndef GPK_MSKN
#define GPK_MSKN    0
#endif
#if GPK_MSKN && !(GPK_MS && GPK_CODE)
#error "GPK_MSKN needs GPK_MS 1 and GPK_CODE 1"
#endif

#define GPK_L1DWB   0x01845040u
#define GPK_L1PINV  0x01845028u
#define GPK_POLL    2000u

/* One OS: the UI event jump table words of the four arrow buttons (8 words
 * from `tab`, in table order: press, release of each button), their stock
 * values, the "ignore this event" target, the debounced mask word, the mask
 * bit of the first table button, and whether UP and DOWN are swapped against
 * the game order (DOWN, UP, LEFT, RIGHT). */
typedef struct {
    uint32_t tab, swallow, mask;
    uint8_t sh, swap, code, pad;
    uint16_t stock[8];                  /* low 16 bits; the high half is the swallow word's */
} GpkOs;

#if GPK_MS
#define GPK_NOS 4u
static const GpkOs GPK_OS[GPK_NOS] = {
    /* MS-70CDR 2.10: events 68..75 = table entries 3..10 of 0xC00EEFE4 (event 65 = entry 0) */
    { 0xC00EEFF0u, 0xC00AD210u, 0xC009DF90u, 2u, 1u, 0u, 0u,
      { 0xD0E8u, 0xD0C0u, 0xD094u, 0xD06Cu,
        0xD048u, 0xD024u, 0xD048u, 0xD024u } },
    /* G1on family 1.21: events 13..20 = table entries 5..12 of 0xC00DDD30 */
    { 0xC00DDD44u, 0xC008BE00u, 0x1181BC40u, 4u, 0u, 1u, 0u,
      { 0xBD2Au, 0xBD1Au, 0xBD2Au, 0xBD1Au,
        0xBD0Cu, 0xBCF8u, 0xBD0Cu, 0xBCF8u } },
    /* MS-50G 3.10: table 0xC00EF344, entries 3..10 */
    { 0xC00EF350u, 0xC00AD330u, 0xC009DF90u, 2u, 1u, 0u, 0u,
      { 0xD208u, 0xD1E0u, 0xD1B4u, 0xD18Cu,
        0xD168u, 0xD144u, 0xD168u, 0xD144u } },
    /* MS-60B 2.10: table 0xC00DF38C, entries 3..10 */
    { 0xC00DF398u, 0xC009D0D4u, 0xC008DE78u, 2u, 1u, 0u, 0u,
      { 0xCFACu, 0xCF84u, 0xCF58u, 0xCF30u,
        0xCF0Cu, 0xCEE8u, 0xCF0Cu, 0xCEE8u } },
};
#if GPK_MSKN
/* Knob pushes and footswitch of the MS pedals, by zm_fw_ok() - 1 (the G1on row
 * is unused). kst: stock low halves of the 3 table words before the arrows' (event
 * 65 knob 2 release, 66 / 67 knob 3 press / release; 64, knob 2 press, is
 * ignored by the loop itself). cmp: the loop's "MVK 34,B0" (knob 1 press), foot:
 * the 1 ms scan's word (active low, bit 0 footswitch, bit 1 knob 1). */
typedef struct { uint32_t cmp, foot; uint16_t kst[3], pad; } GpkKn;
static const GpkKn GPK_KN[GPK_NOS] = {
    { 0xC00ACE70u, 0xC009DF7Cu, { 0xD158u, 0xD134u, 0xD110u }, 0u },
    { 0u, 0u, { 0u, 0u, 0u }, 0u },
    { 0xC00ACF94u, 0xC009DF7Cu, { 0xD278u, 0xD254u, 0xD230u }, 0u },
    { 0xC009CD34u, 0xC008DE64u, { 0xD020u, 0xCFF8u, 0xCFD4u }, 0u },
};
#define GPK_CMP_STOCK 0x4033u           /* MVK.S2 34,B0 */
#define GPK_CMP_TAKEN 0xE033u           /* MVK.S2 39,B0: an event nobody posts */
#endif
#define GPK_O_TAB(o)     ((o)->tab)
#define GPK_O_SWALLOW(o) ((o)->swallow)
#define GPK_O_MASK(o)    ((o)->mask)
#define GPK_O_SH(o)      ((o)->sh)
#define GPK_O_SWAP(o)    ((o)->swap)
#define GPK_O_CODE(o)    ((o)->code)
#define GPK_O_STOCK(o, i) ((GPK_O_SWALLOW(o) & 0xFFFF0000u) | (o)->stock[i])
#else
/* G1on only: constants, no table (smaller). */
static const uint32_t GPK_G1_STOCK[8] = {
    0xC008BD2Au, 0xC008BD1Au, 0xC008BD2Au, 0xC008BD1Au,
    0xC008BD0Cu, 0xC008BCF8u, 0xC008BD0Cu, 0xC008BCF8u };
#define GPK_O_TAB(o)     0xC00DDD44u
#define GPK_O_SWALLOW(o) 0xC008BE00u
#define GPK_O_MASK(o)    0x1181BC40u
#define GPK_O_SH(o)      4u
#define GPK_O_SWAP(o)    0u
#define GPK_O_CODE(o)    1u
#define GPK_O_STOCK(o, i) GPK_G1_STOCK[i]
#endif

typedef struct {
    uint32_t held, prev;                /* buttons down now / at the last call */
    uint32_t pressed, released;         /* changes since the last gp_keys_take */
    uint32_t tried;                     /* wanted set the last write was for, +1 (0 = never) */
    uint32_t ok;                        /* 1 once the table words were found stock */
#if GPK_MSKN
    uint32_t foot;                      /* MS pedals: the footswitch is down */
#endif
} GpKeys;

#if GPK_CODE
/* G1on only. MENU, RHYTHM+LOOPER, HOME, ENTER: halfword at addr, stock value, patched value. */
typedef struct { uint32_t addr; uint16_t orig, nw; } GpkCp;
static const GpkCp GPK_CP[4] = {
    { 0xC008BC28u, 0xE87Au, 0xE93Au }, { 0xC008BC2Eu, 0xE67Au, 0xE73Au },
    { 0xC008BC36u, 0xE4FAu, 0xE5BAu }, { 0xC008BC42u, 0xDEFAu, 0xE03Au } };
#endif

#define GPK_U32(a) (*(const volatile uint32_t *)(uintptr_t)(a))

/* The game-side bit (GPK_DOWN..GPK_RIGHT >> 4, 0..3) of table button j. */
#define GPK_KEYOF(o, j) (GPK_O_SWAP(o) && (j) < 2u ? (j) ^ 1u : (j))

/* Put every word of the buttons in `take` (1 bit = one button) to the taken or
 * the stock value; leave a word that holds neither. Returns bit 0 = a code
 * halfword changed (cache work needed), bit 1 = a table word held neither
 * value (not the image this was made for). */
#pragma FUNC_CANNOT_INLINE(gp_keys_write)
#pragma CODE_SECTION(gp_keys_write, ".text")
static uint32_t gp_keys_write(const GpkOs *o, uint32_t take)
{
    uint32_t i, chg = 0u;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 8u; i++) {         /* table words, two per button */
        volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)(GPK_O_TAB(o) + 4u * i);
        uint32_t stock = GPK_O_STOCK(o, i);
        uint32_t want = (take >> (4u + GPK_KEYOF(o, i >> 1))) & 1u ? GPK_O_SWALLOW(o) : stock;
        uint32_t cur = *w;
        if (cur != stock && cur != GPK_O_SWALLOW(o)) chg |= 2u;
        else if (cur != want) *w = want;
    }
#if GPK_CODE
    if (GPK_O_CODE(o)) {
        _Pragma("UNROLL(1)")
        for (i = 0u; i < 4u; i++) {     /* code halfwords: MENU, RHYTHM, HOME, ENTER */
            volatile uint16_t *w = (volatile uint16_t *)(uintptr_t)GPK_CP[i].addr;
            uint16_t want = (take >> i) & 1u ? GPK_CP[i].nw : GPK_CP[i].orig;
            uint16_t cur = *w;
            if (cur != want && (cur == GPK_CP[i].orig || cur == GPK_CP[i].nw)) { *w = want; chg |= 1u; }
        }
    }
#endif
#if GPK_MSKN
    if (!GPK_O_CODE(o)) {               /* MS pedals: knob pushes */
        const GpkKn *n = &GPK_KN[o - GPK_OS];
        volatile uint16_t *c = (volatile uint16_t *)(uintptr_t)n->cmp;
        uint16_t cw = (take & GPK_HOME) ? GPK_CMP_TAKEN : GPK_CMP_STOCK, cc = *c;
        _Pragma("UNROLL(1)")
        for (i = 0u; i < 3u; i++) {
            volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)(GPK_O_TAB(o) - 12u + 4u * i);
            uint32_t stock = (GPK_O_SWALLOW(o) & 0xFFFF0000u) | n->kst[i];
            uint32_t want = (take & (i ? GPK_RHYTHM : GPK_MENU)) ? GPK_O_SWALLOW(o) : stock;
            uint32_t cur = *w;
            if (cur != stock && cur != GPK_O_SWALLOW(o)) chg |= 2u;
            else if (cur != want) *w = want;
        }
        if (cc != GPK_CMP_STOCK && cc != GPK_CMP_TAKEN) chg |= 2u;
        else if (cc != cw) { *c = cw; chg |= 1u; }
    }
#endif
    return chg;
}

#if GPK_CODE
#pragma FUNC_CANNOT_INLINE(gp_keys_flush)
#pragma CODE_SECTION(gp_keys_flush, ".text")
static void gp_keys_flush(void)
{
    volatile uint32_t *wb = (volatile uint32_t *)(uintptr_t)GPK_L1DWB;
    volatile uint32_t *inv = (volatile uint32_t *)(uintptr_t)GPK_L1PINV;
    uint32_t n;
    *wb = 1u;
    for (n = 0u; n < GPK_POLL && *wb; n++) { }
    *inv = 1u;
    for (n = 0u; n < GPK_POLL && *inv; n++) { }
}
#endif

/* At init: clear the state (the first gp_keys_run checks the table words). */
GP_INLINE(gp_keys_init)
static inline void gp_keys_init(GpKeys *k)
{
    k->held = k->prev = k->pressed = k->released = k->tried = k->ok = 0u;
#if GPK_MSKN
    k->foot = 0u;
#endif
}

/* Every audio call. `fw` = zm_fw_ok() (ignored with GPK_MS 0), `want` = buttons
 * the game takes (GPK_*), `shown` = the effect is on screen (zm_visible). The
 * words change only when the wanted set changes, once; the first call also puts
 * every word it may touch to stock or taken. Reads the mask when the table
 * words were found. */
#pragma FUNC_CANNOT_INLINE(gp_keys_run)
#pragma CODE_SECTION(gp_keys_run, ".text")
static void gp_keys_run(GpKeys *k, uint32_t fw, uint32_t want, int shown)
{
    const GpkOs *o = 0;
    uint32_t eff = shown ? (want & 0xFFu) : 0u;
    uint32_t now, m;
#if GPK_MS
    if (fw < 1u || fw > GPK_NOS) return;
    o = &GPK_OS[fw - 1u];
#else
    (void)fw;
#endif
    if (k->tried != eff + 1u) {
        uint32_t r = gp_keys_write(o, eff);
        if (!k->tried) k->ok = !(r & 2u);
        k->tried = eff + 1u;
#if GPK_CODE
        if (r & 1u) gp_keys_flush();
#endif
    }
    if (!k->ok) return;
    m = ~GPK_U32(GPK_O_MASK(o));        /* active low: a held button is a 0 bit */
    now = (m >> GPK_O_SH(o)) & 0xFu;    /* table buttons, table order */
    if (GPK_O_SWAP(o)) now = (now & 0xCu) | ((now & 1u) << 1) | ((now >> 1) & 1u);
    now <<= 4;                          /* -> GPK_DOWN.. */
#if GPK_CODE
    if (GPK_O_CODE(o)) now |= m & 0x0Fu;
#endif
#if GPK_MSKN
    if (!GPK_O_CODE(o)) {
        uint32_t f = ~GPK_U32(GPK_KN[o - GPK_OS].foot);
        now |= (m & 3u) | ((f & 2u) << 1);      /* knob 2 MENU, knob 3 RHYTHM, knob 1 HOME */
        k->foot = f & 1u;
    }
#endif
    k->pressed |= now & ~k->prev;
    k->released |= k->prev & ~now;
    k->prev = now;
    k->held = now;
}

/* Take the changes since the last call (like map.pressed / map.released). */
GP_INLINE(gp_keys_take)
static inline void gp_keys_take(GpKeys *k, uint32_t *pressed, uint32_t *released)
{
    *pressed = k->pressed;
    *released = k->released;
    k->pressed = k->released = 0u;
}

#endif /* GP_KEYS_H */
