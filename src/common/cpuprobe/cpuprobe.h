/* cpuprobe: a load meter for probe builds (never in a release). The host
 * times its audio call with the time-stamp counter and every CP_WIN calls
 * (~1.5 s) writes its peak and mean, in % of the call period, into the
 * record row of the first storage slot (Floppy or SndBank), knob field
 * CP_FIELD (1..9, the host's choice; the default layout below); a host
 * that sets m->slot = its slot + 1 writes into its own row instead (each
 * SndBank: there may be two). A USB patch read shows the record row
 * (patchdec.py); storage users read the table row, so a song or melody
 * there is not touched. Don't save the patch while a probe runs (the
 * saved storage would hold the meters).
 *
 * Host (with CP_FIELD defined before the include):
 *     CpMeter cp;                          in its ctx[3] state (zeroed at setup)
 *     uint32_t t0 = TSCL;                  at the call's start
 *     cp_end(&st->cp, TSCL - t0);          at the main path's end
 * Parts of one host's call (that probe alone on the pedal): one CpMeter
 * per part, cp_endf(&m[k], cycles, k + 1) into fields 1..8.
 *
 * Field value: peak % (7 bits, 127 = 127 % or more) << 6 | mean %
 * (6 bits, 63 = 63 % or more): 13 bits, as knobs 1-3 (and knob 8).
 * Layout: SongBox 1, DrumBox 2, MelodyBox 3 (first storage row), SndBank 8
 * (its own row; field 9: period).
 * Field 9 (8 bits) gets the measured call period >> 8 (127 at 180 MHz: a
 * check of the % maths). % = cycles * 100 / 32,653 (180 MHz, 8 samples
 * at 44.1 kHz): (cycles * 3212) >> 20.
 *
 * The record row: G1on family (B1Xon 1.30, the test pedal) 0x1181B160, 44 B
 * per slot, word 1 = the effect id, words 2..10 = knobs 1..9. Written only
 * when a slot's id is Floppy's (SFX 530) or SndBank's (SFX 531) and every
 * slot before it holds a plausible id (group 1..9 or empty).
 *
 * Rules (ZDL): out of line in .text, no divide, no globals. */
#ifndef CPUPROBE_H
#define CPUPROBE_H
#include <stdint.h>
#include <c6x.h>                        /* TSCL */

#define CP_DO_PRAGMA(x) _Pragma(#x)
#define CP_EXPAND_PRAGMA(x) CP_DO_PRAGMA(x)

#ifndef CP_WIN
#define CP_WIN      8192u               /* calls per report (power of 2) */
#define CP_WIN_SH   13u
#endif
#define CP_REC      0x1181B160u         /* G1on family record rows */
#define CP_NSLOT    5u
#define CP_FLOPPY   ((7u << 24) | 530u)
#define CP_SNDBANK  ((7u << 24) | 531u)

typedef struct {
    uint32_t sum;                       /* cycles in this window */
    uint32_t peak;                      /* the window's longest call */
    uint32_t n;                         /* calls in this window */
    uint32_t last;                      /* TSCL at the previous cp_end (the period) */
    uint32_t period;                    /* the latest call period */
    uint32_t slot;                      /* the host's: own slot + 1 = write into the own row; 0 = the first storage */
} CpMeter;

/* The report: the window's peak / mean into the storage's (or own) record row. */
CP_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(cp_write))
CP_EXPAND_PRAGMA(CODE_SECTION(cp_write, ".text"))
static void cp_write(volatile CpMeter *m, uint32_t f)
{
    volatile uint32_t *r;
    uint32_t s, id, pk, mn;
#pragma UNROLL(1)
    for (s = 0u; s < CP_NSLOT; ++s) {
        id = *(const volatile uint32_t *)(uintptr_t)(CP_REC + 44u * s + 4u);
        if (m->slot ? s + 1u == m->slot : (id == CP_FLOPPY || id == CP_SNDBANK)) break;
        if (id >> 24 > 9u) return;      /* not a record row as expected: write nothing */
    }
    if (s >= CP_NSLOT) return;
    pk = (m->peak >> 4) * 3212u >> 16;  /* cycles * 100 / 32,653 */
    mn = ((m->sum >> CP_WIN_SH) >> 4) * 3212u >> 16;
#ifndef CP_SPLIT
    if (pk > 127u) pk = 127u;
    if (mn > 63u) mn = 63u;
#endif
    r = (volatile uint32_t *)(uintptr_t)(CP_REC + 44u * s + 4u);   /* word 1; knob k = word 1 + k */
#ifdef CP_SPLIT                         /* two fields, no caps: mean % in f - 1, peak % in f */
    r[f - 1u] = mn > 255u ? 255u : mn;
    r[f] = pk > 255u ? 255u : pk;
#else
    r[f] = pk << 6 | mn;
    if (f < 9u) r[9] = m->period >> 8;  /* f = 9: the peak is there */
#endif
}

/* At the end of the timed call (or part): c = its cycles, f = the
 * storage row's knob field (1..8). Out of line (one plain call: inlined into a
 * large audio function it needed a call stub). */
CP_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(cp_endf))
CP_EXPAND_PRAGMA(CODE_SECTION(cp_endf, ".text"))
static void cp_endf(volatile CpMeter *m, uint32_t c, uint32_t f)
{
    uint32_t t = TSCL;
    m->period = t - m->last;
    m->last = t;
    m->sum += c;
    if (c > m->peak) m->peak = c;
    if (++m->n >= CP_WIN) {
        cp_write(m, f);
        m->sum = 0u;
        m->peak = 0u;
        m->n = 0u;
    }
}

#define cp_end(m, c) cp_endf((m), (c), CP_FIELD)  /* the whole call, into the host's field */

#endif
