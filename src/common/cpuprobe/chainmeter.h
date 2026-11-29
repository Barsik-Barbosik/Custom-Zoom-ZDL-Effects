/* chainmeter: the whole chain's time per audio call, for probe builds only
 * (never in a release). Every metered effect stamps TSCL at its call's start
 * into a shared array: the reserved words of slot 0's MIDI bus port
 * (midibus.h MbPort.pad, slot 0 = a sender such as SongBox; no port there:
 * nothing is stamped). The last metered effect (CH_LAST, e.g. DrumBox in
 * the last slot) stamps its call's end and copies the stamps (ch_fin);
 * the reporting effect (CH_REPORT, e.g. MelodyBox) reads that copy at its
 * next call and keeps, per window of CH_WIN chains, the chain's time from
 * slot 0's stamp to the last effect's end:
 * peak, mean, calls over 80 / 90 / 100 % of a call, and the worst call's
 * split by slot (slot k = its stamp to the next slot's stamp: the effect
 * plus the OS between them). A slot without a stamp this call counts 0 and
 * its time goes to the slot before it.
 *
 * Report (every CH_WIN chains, two kinds in turn) into the record row of
 * the first storage slot (Floppy SFX 530 or SndBank SFX 531; a normal or
 * chain build there, not its own probe), knobs 1-9 (G1on family rows):
 *   1 chain peak %, 2 chain mean % (13 bits each; % of 32,653 cycles =
 *     a call at 180 MHz)
 *   means report (8 bit 26 set):
 *     3 chains >= 100 %, 4..7 slots 0..3 mean % (8 bits), 8 slot 4 mean %
 *     | chains >= 90 % << 8, 9 mean period >> 8 (127 at 180 MHz)
 *   worst report: the window's worst chain:
 *     3 the longest period >> 8, 4..7 slots 0..3 % (8 bits), 8 slot 4 % |
 *     its whole % << 8 | chains >= 80 % << 16 (1023 = more), 9 the
 *     shortest period >> 8
 * A slot's time = its stamp to the next stamp (the effect + the OS
 * between them).
 * Don't save the patch while it runs (the storage row holds the meters).
 *
 * Host: every metered effect calls ch_stamp(ctx, TSCL) at its start; the
 * last one ch_fin(ctx) at every exit of its call; the reporting one
 * ch_report(&m, ctx) at its start (before its stamp), ChMeter m in its own
 * state. Stamps: port pad[0..4] slot starts, pad[5] the end, pad[6..10]
 * the copy.
 * Rules (ZDL): out of line in .text, no divide, no globals. */
#ifndef CHAINMETER_H
#define CHAINMETER_H
#include <stdint.h>
#include <c6x.h>                        /* TSCL */

#define CH_DO_PRAGMA(x) _Pragma(#x)
#define CH_EXPAND_PRAGMA(x) CH_DO_PRAGMA(x)

#define CH_WIN      8192u               /* calls per report */
#define CH_WIN_SH   13u
#define CH_NSLOT    5u                  /* G1on family */
#define CH_REC      0x1181B160u         /* G1on family record rows, 44 B per slot */
#define CH_FLOPPY   ((7u << 24) | 530u)
#define CH_SNDBANK  ((7u << 24) | 531u)
#define CH_PMAGIC   0x4944494Du         /* midibus.h MB_PMAGIC */
#define CH_PORT     128u                /* midibus.h MB_PORT */
#define CH_PAD      84u                 /* MbPort.pad: magic, info, hb, count, seal, ring[64] */
#define CH_PCT(c)   (((c) >> 4) * 3212u >> 16)  /* cycles -> % of a call (180 MHz) */

typedef struct {
    uint32_t sum, peak, n, n80, n90, n100;
    uint32_t ws[CH_NSLOT], ww;          /* the window's worst chain: per slot, whole */
    uint32_t ss[CH_NSLOT];              /* per slot: sum over the window */
    uint32_t cs[CH_NSLOT];              /* this chain per slot */
    uint32_t last;                      /* slot 0's stamp at the previous chain (the period) */
    uint32_t psum, pmin, pmax;          /* periods summed, shortest, longest */
    uint32_t kind;                      /* report kind: 0 means, 1 worst */
} ChMeter;

/* Slot 0's port stamp array for the effect in slot own, or 0. */
CH_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(ch_arr))
CH_EXPAND_PRAGMA(CODE_SECTION(ch_arr, ".text"))
static volatile uint32_t *ch_arr(const unsigned int *ctx)
{
    uint32_t own = (uint32_t)ctx[0], d = (uint32_t)ctx[3] - 12u * own, b, e;
    if (own >= CH_NSLOT || d < 0xC0000000u || d >= 0xC7FFFFF0u || (d & 3u)) return 0;
    b = *(const volatile uint32_t *)(uintptr_t)d;
    e = *(const volatile uint32_t *)(uintptr_t)(d + 4u) & ~7u;
    if (b < 0xC0000000u || e > 0xC8000000u || e <= b + 0x1000u) return 0;
    if (*(const volatile uint32_t *)(uintptr_t)(e - CH_PORT) != CH_PMAGIC) return 0;
    return (volatile uint32_t *)(uintptr_t)(e - CH_PORT + CH_PAD);
}

/* At the call's start: t = TSCL. */
CH_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(ch_stamp))
CH_EXPAND_PRAGMA(CODE_SECTION(ch_stamp, ".text"))
static void ch_stamp(const unsigned int *ctx, uint32_t t)
{
    volatile uint32_t *a = ch_arr(ctx);
    if (a) a[ctx[0]] = t;
}

/* At every exit of the last effect's call (CH_LAST, e.g. DrumBox): the
 * chain's end and a copy of this call's stamps (a[5], a[6..10]), so the
 * reporting effect reads one whole chain at its next call. Small: the
 * last slot is often near the load limit. */
CH_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(ch_fin))
CH_EXPAND_PRAGMA(CODE_SECTION(ch_fin, ".text"))
static void ch_fin(const unsigned int *ctx)
{
    volatile uint32_t *a = ch_arr(ctx);
    uint32_t k;
    if (!a) return;
#pragma UNROLL(1)
    for (k = 0u; k < CH_NSLOT; ++k) a[6u + k] = a[k];
    a[5] = TSCL;
}

/* At the start of the reporting effect's call (CH_REPORT, e.g. MelodyBox,
 * which has room): the last whole chain (ch_fin's copy) into the meter and
 * every CH_WIN chains the report. */
CH_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(ch_report))
CH_EXPAND_PRAGMA(CODE_SECTION(ch_report, ".text"))
static void ch_report(ChMeter *m, const unsigned int *ctx)
{
    volatile uint32_t *a = ch_arr(ctx), *r;
    uint32_t t, s0, w, k, j, p, q, x;
    if (!a) return;
    s0 = a[6];
    t = a[5];
    if (s0 == m->last) return;          /* no new chain since the last report call */
    x = s0 - m->last;                   /* the period */
    m->last = s0;
    w = t - s0;
    if (w > x + (x >> 1) || x > 4u * 32768u) return;  /* stale, unfinished or after a gap */
    m->psum += x;
    if (x > m->pmax) m->pmax = x;
    if (x < m->pmin || !m->pmin) m->pmin = x;
    m->sum += w;
    if (w > m->peak) m->peak = w;
    x = CH_PCT(w);
    m->n80 += x >= 80u;
    m->n90 += x >= 90u;
    m->n100 += x >= 100u;
    p = s0;                             /* by slot: the stamp of slot j, the last one seen */
    j = 0u;
#pragma UNROLL(1)
    for (k = 0u; k < CH_NSLOT; ++k) m->cs[k] = 0u;
#pragma UNROLL(1)
    for (k = 1u; k < CH_NSLOT; ++k) {
        q = a[6u + k];
        if (q - s0 > w) continue;       /* no stamp in this chain: its time stays with the slot before */
        m->cs[j] = q - p;
        p = q;
        j = k;
    }
    m->cs[j] = t - p;                   /* the last stamped slot to the chain's end */
#pragma UNROLL(1)
    for (k = 0u; k < CH_NSLOT; ++k) m->ss[k] += m->cs[k];
    if (w > m->ww) {                    /* the worst chain */
        m->ww = w;
#pragma UNROLL(1)
        for (k = 0u; k < CH_NSLOT; ++k) m->ws[k] = m->cs[k];
    }
    if (++m->n < CH_WIN) return;
#pragma UNROLL(1)
    for (k = 0u; k < CH_NSLOT; ++k) {
        x = *(const volatile uint32_t *)(uintptr_t)(CH_REC + 44u * k + 4u);
        if (x == CH_FLOPPY || x == CH_SNDBANK) break;
        if (x >> 24 > 9u) k = CH_NSLOT; /* not a record row as expected */
    }
    if (k < CH_NSLOT) {
        r = (volatile uint32_t *)(uintptr_t)(CH_REC + 44u * k + 4u);   /* word 1; knob j = word 1 + j */
        r[1] = CH_PCT(m->peak);
        r[2] = CH_PCT(m->sum >> CH_WIN_SH);
        r[3] = m->kind ? m->pmax >> 8 : (m->n100 > 8191u ? 8191u : m->n100);
#pragma UNROLL(1)
        for (k = 0u; k < 4u; ++k) {
            p = CH_PCT(m->kind ? m->ws[k] : m->ss[k] >> CH_WIN_SH);
            r[4u + k] = p > 255u ? 255u : p;
        }
        p = CH_PCT(m->kind ? m->ws[4] : m->ss[4] >> CH_WIN_SH);
        if (p > 255u) p = 255u;
        if (m->kind) {
            q = CH_PCT(m->ww);
            r[8] = p | (q > 255u ? 255u : q) << 8 | (m->n80 > 1023u ? 1023u : m->n80) << 16;
            p = m->pmin >> 8;
            r[9] = p > 255u ? 255u : p;
        } else {
            r[8] = p | (m->n90 > 8191u ? 8191u : m->n90) << 8 | 1u << 26;
            p = (m->psum >> CH_WIN_SH) >> 8;
            r[9] = p > 255u ? 255u : p;
        }
    }
    m->kind ^= 1u;
    m->sum = m->peak = m->n = m->n80 = m->n90 = m->n100 = m->ww = m->psum = m->pmin = m->pmax = 0u;
#pragma UNROLL(1)
    for (k = 0u; k < CH_NSLOT; ++k) m->ss[k] = 0u;
}

#endif
