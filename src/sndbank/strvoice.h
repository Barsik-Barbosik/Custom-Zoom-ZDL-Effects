/*
 * The string engine (plucked / struck strings, extended Karplus-Strong):
 * SndBank's guitars, clavinets, harpsichord, harp and overdriven guitar. Mirror: string_proto.py /
 * string_vars.py / string_more.py (its piano is not
 * ported: two stiff strings cost ~2.8 wavetable voices).
 *
 * A string = a delay line (SB_SLEN floats in ctx[3]) with a loss low-pass, a
 * fraction-of-a-sample all-pass (tuning). The excitation is made
 * on the fly over the first periods (no burst of work at a note on), and a
 * line is never cleared: its first period reads as zero.
 *
 * Speed: a line is a ring whose size is a multiple of 8 with its first 8
 * samples repeated behind its end, so a block is always written and read in
 * one piece, in place; every per-sample loop is short enough to be software
 * pipelined (docs/ZDL-CPU-TIPS.md): filters are grouped so that one multiply
 * and one add carry over to the next sample, clips have their own loops.
 */
#ifndef STRVOICE_H
#define STRVOICE_H
#include <stdint.h>

#define SB_SGTR   0u
#define SB_SCL2   1u                    /* clavinet, the other pickup */
#define SB_SNYL   2u                    /* nylon guitar */
#define SB_SCLN   3u                    /* clean electric guitar */
#define SB_SHPS   4u                    /* harpsichord */
#define SB_SHRP   5u                    /* harp */
#define SB_SCLV   6u
#define SB_SOVD   7u                    /* overdriven guitar (sb_amp on its sum) */
#define SB_SLEN   2048u                 /* floats per delay line (lowest note ~22 Hz) */
#define SB_VEL    0.8f                  /* excitation gain at vel 1 */

typedef struct {
    float eta, lp, y1;
    uint32_t len, k, size;              /* the delay; the ring: write position, size (both multiples of 8) */
} SbLine;

typedef struct {
    SbLine l;
    float a, rho, rhoff;                /* loss low-pass, loop gain held / damped */
    float amp;                          /* excitation's gain */
    float soft;                         /* excitation low-pass / a struck one's noise */
    float click;                        /* the click's height */
    float lo;                           /* clavinet high-pass; excitation low-pass states: */
    float e1, e2;
    float env;                          /* output peak, decaying */
    uint32_t n;                         /* samples since the note on */
    uint32_t w, d, wc;                  /* excitation length, pick delay (0: struck), click length */
    float step;                         /* half a cycle per: click length (plucked), excitation (struck) */
    uint32_t tap;                       /* pickup delay, 0 = none */
    uint32_t nz1, nz2;                  /* noise (the second runs d samples behind) */
    uint32_t type, m;                   /* the sound, its MIDI note */
    uint32_t keep;                      /* struck again while ringing: the line goes on */
} SbStr;

/* The sounds, per type: seconds to -60 dB at E2 and less per semitone up, the
 * shortest, damped seconds, the string's loss low-pass, then the excitation:
 * a plucked string takes a period of noise (soft: its low-pass) at position
 * pos, with a hard click mixed in; a struck one (width > 0: the clavinets) a
 * pulse width x the period long plus soft x noise. pick: the pickup's
 * position (0 = none); hp / drive: thinned and driven (0 = not). Positions
 * are fractions of the string. */
typedef struct { float t60, dk, tmin, off, a, soft, pos, pick, click, width, hp, drive; } SbRow;
static const SbRow sb_row[8] = {
    { 5.0f, 0.07f,  1.0f, 0.25f, 0.18f, 0.35f, 0.14f, 0.0f,  0.0f, 0.0f,  0.0f,   0.0f },  /* steel-string */
    { 3.0f, 0.04f,  0.8f, 0.06f, 0.04f, 0.25f, 0.0f,  0.11f, 0.0f, 0.08f, 0.03f,  1.6f },  /* clavinet 2 */
    { 3.0f, 0.036f, 1.0f, 0.2f,  0.34f, 0.78f, 0.24f, 0.0f,  0.0f, 0.0f,  0.0f,   0.0f },  /* nylon */
    { 5.0f, 0.06f,  1.0f, 0.2f,  0.13f, 0.35f, 0.14f, 0.19f, 0.0f, 0.0f,  0.0f,   0.0f },  /* clean electric */
    { 3.5f, 0.028f, 1.0f, 0.07f, 0.03f, 0.05f, 0.07f, 0.09f, 0.8f, 0.0f,  0.0f,   0.0f },  /* harpsichord */
    { 4.5f, 0.054f, 1.0f, 1.2f,  0.22f, 0.80f, 0.47f, 0.0f,  0.0f, 0.0f,  0.0f,   0.0f },  /* harp */
    { 2.6f, 0.04f,  0.8f, 0.06f, 0.16f, 0.1f,  0.0f,  0.33f, 0.0f, 0.16f, 0.012f, 1.1f },  /* clavinet */
    { 9.0f, 0.054f, 1.0f, 0.12f, 0.14f, 0.45f, 0.13f, 0.0f,  0.0f, 0.0f,  0.0f,   0.0f },  /* overdrive */
};

/* 1 / x (two Newton steps) */
ZM_INLINE(sb_rcp)
static inline float sb_rcp(float x)
{
    float y = _rcpsp(x);
    y = y * (2.0f - x * y);
    return y * (2.0f - x * y);
}

/* exp(-x), x >= 0 */
ZM_INLINE(sb_expm)
static inline float sb_expm(float x)
{
    float y;
    x *= 1.0f / 64.0f;
    y = 1.0f - x + 0.5f * x * x;
    y *= y; y *= y; y *= y;
    y *= y; y *= y; y *= y;
    return y;
}

ZM_INLINE(sb_noise)
static inline float sb_noise(uint32_t *z)
{
    *z = *z * 1664525u + 1013904223u;
    return (float)(int)*z * (1.0f / 2147483648.0f);
}

/* a new note: m = MIDI note, inc = its cycles per sample, vel = its gain
 * (the pluck's: a drive behind the string gets less of a soft note). The same note on a
 * string that still rings: the new pluck is added to the ringing line (no
 * cut, no click). */
#pragma FUNC_CANNOT_INLINE(sb_str_on)
#pragma CODE_SECTION(sb_str_on, ".text")
static void sb_str_on(SbStr *v, uint32_t type, uint32_t m, float inc, float vel)
{
    float t60, toff, a, mf = (float)(int)m, p, d, q, w2, rest, rho, frac, f, x;

    v->keep = v->type == type && v->m == m && v->env >= SB_QUIET && (v->keep || v->n > v->l.len + v->tap);
    while (inc < 1.0f / (float)(SB_SLEN - 24u)) inc *= 2.0f;     /* too low for the line: an octave up */
    while (inc > 1.0f / 16.0f) inc *= 0.5f;                     /* a line is at least a block long */
    p = sb_rcp(inc);
    {
        const SbRow *row = &sb_row[type];
        t60 = row->t60 - row->dk * (mf - 40.0f);
        if (t60 < row->tmin) t60 = row->tmin;
        toff = row->off;
        a = row->a;
        v->soft = row->soft;
        v->d = (uint32_t)(int)(row->pos * p);
        v->tap = (uint32_t)(int)(row->pick * p);
        v->amp = SB_VEL * vel;
        v->w = (uint32_t)(int)(row->width > 0.0f ? row->width * p : p);
        if (v->w < 3u) v->w = 3u;
        if (row->width > 0.0f) v->d = 0u;       /* struck: no pick position */
        v->wc = (uint32_t)(int)(0.06f * p);
        if (v->wc < 3u) v->wc = 3u;
        v->click = 2.0f * row->click;
        v->step = 0.5f * sb_rcp((float)(int)(v->d ? v->wc : v->w));
    }
    w2 = 6.2831853f * inc;
    w2 *= w2;
    q = sb_rcp(1.0f - a);
    d = a * q;                                  /* the low-pass's delay (low frequencies) */
    rest = p - d;
    if (rest < 2.0f) rest = 2.0f;
    v->l.len = (uint32_t)(int)(rest - 0.1f);
    frac = rest - (float)(int)v->l.len;
    v->l.eta = (1.0f - frac) * sb_rcp(1.0f + frac);
    v->l.size = (v->l.len + 15u) & ~7u;         /* a block read and a block written never meet */
    if (!v->keep) {
        v->l.k = 0u;
        v->l.lp = v->l.y1 = v->lo = 0.0f;
    }
    x = 6.9078f * sb_rcp(inc * 44100.0f);       /* -60 dB after t60: per period */
    rho = sb_expm(x * sb_rcp(t60)) * (1.0f + 0.5f * a * q * q * w2);
    if (rho > 0.99995f) rho = 0.99995f;
    v->rho = rho;
    f = sb_expm(x * sb_rcp(toff));
    v->rhoff = f < rho ? f : rho;
    v->a = a;
    v->e1 = v->e2 = 0.0f;
    v->env = 1.0f;
    v->n = 0u;
    v->nz1 = v->nz2 = 0x12345u + m;
    v->type = type;
    v->m = m;
}

/* n0, n1: the samples of this block inside 0 .. len of something that starts
 * at the block's sample -at */
ZM_INLINE(sb_span)
static inline int sb_span(int at, int len, int *n0)
{
    *n0 = at < 0 ? -at : 0;
    return len - at < 8 ? len - at : 8;
}

/* m samples of g sin(2 pi x), x from x0 on in steps below half a cycle (ss_sin's
 * curve for x < 0.5), added to p */
#pragma FUNC_CANNOT_INLINE(sb_half_sine)
#pragma CODE_SECTION(sb_half_sine, ".text")
static void sb_half_sine(float x0, float step, float g, int m, float *restrict p)
{
    int i;
    float y;
    #pragma MUST_ITERATE(1, 8)
    #pragma UNROLL(1)
    for (i = 0; i < m; ++i) {
        y = x0 * (8.0f - 16.0f * x0);           /* ss_sin's parabola, its fine correction */
        x0 += step;
        p[i] += g * (y * (0.775f + 0.225f * y));
    }
}

/* a pluck (low-passed noise, a click on its first samples) x g, at its
 * sample at, added to the block p; z, e: its noise and low-pass states */
#pragma FUNC_CANNOT_INLINE(sb_pluck)
#pragma CODE_SECTION(sb_pluck, ".text")
static void sb_pluck(const SbStr *v, uint32_t *z, float *e, int at, float g, float *restrict p)
{
    int i, m, n0, n1 = sb_span(at, (int)v->w, &n0);
    float q = v->soft, b = 1.0f - q, y = *e, c = g * v->click, step = v->step;
    uint32_t r = *z;
    m = n1 - n0;
    #pragma UNROLL(1)
    for (i = 0; i < m; ++i) {
        y = b * sb_noise(&r) + q * y;
        p[n0 + i] += g * y;
    }
    *z = r;
    *e = y;
    if (c == 0.0f) return;
    m = sb_span(at, (int)v->wc, &n0) - n0;
    if (m > 0) sb_half_sine((float)(at + n0) * step, step, c, m, p + n0);
}

/* the excitation's next 8 samples (while it lasts) added to the block p */
#pragma FUNC_CANNOT_INLINE(sb_str_exc)
#pragma CODE_SECTION(sb_str_exc, ".text")
static void sb_str_exc(SbStr *v, float *restrict p)
{
    int i, m, at = (int)v->n;
    float g = v->amp, q = v->soft, step = v->step;
    if (v->d) {                                 /* a period of noise, minus itself d later */
        sb_pluck(v, &v->nz1, &v->e1, at, g, p);
        sb_pluck(v, &v->nz2, &v->e2, at - (int)v->d, -g, p);
    } else {                                    /* a narrow hard strike */
        uint32_t r = v->nz1;
        m = (int)v->w - at;
        if (m > 8) m = 8;
        q *= g;
        #pragma UNROLL(1)
        for (i = 0; i < m; ++i) p[i] += q * sb_noise(&r);
        v->nz1 = r;
        sb_half_sine((float)at * step, step, g, m, p);
    }
}

/* The line's 8 samples written del samples before block k; those from
 * before the note on (z > 0: the first z) read as zero, from s. */
ZM_INLINE(sb_line_at)
static inline const float *sb_line_at(const float *buf, const SbLine *l, uint32_t k, uint32_t del, int z, float *s)
{
    uint32_t j = k + l->size - del;
    const float *t;
    int i;
    if (j >= l->size) j -= l->size;
    t = buf + j;
    if (z <= 0) return t;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0; i < 8; ++i) s[i] = i < z ? 0.0f : t[i];
    return s;
}

/* 8 samples round the string: from q (a period ago) to p. The all-pass is
 * eta (lp - y1) + lp's last value, grouped so that only eta y1 waits for
 * the last sample. */
ZM_INLINE(sb_loop)
static inline void sb_loop(SbLine *l, float a, float rho, const float *restrict q, float *restrict p)
{
    uint32_t i;
    float b = 1.0f - a, eta = l->eta, lp = l->lp, y1 = l->y1, x1;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        x1 = lp;
        lp = b * q[i] + a * lp;
        y1 = (eta * lp + x1) - eta * y1;
        p[i] = rho * y1;
    }
    l->lp = lp;
    l->y1 = y1;
}

/* y = p - t (the pickup) */
ZM_INLINE(sb_diff)
static inline void sb_diff(const float *restrict p, const float *restrict t, float *restrict y)
{
    uint32_t i;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) y[i] = p[i] - t[i];
}

/* the clavinets' pickup: thinned (high-pass hp), x dr; returns its low-pass state */
ZM_INLINE(sb_thin)
static inline float sb_thin(const float *restrict p, const float *restrict t, float lo, float hp, float dr,
                            float *restrict y)
{
    uint32_t i;
    float o, c = 1.0f - hp;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        o = p[i] - t[i];
        lo = c * lo + hp * o;
        y[i] = dr * (o - lo);
    }
    return lo;
}

/* soft clip in place: c = x clamped to -1..1, - bias, c - c^3 / 3 */
ZM_INLINE(sb_clip)
static inline void sb_clip(float *restrict y, float bias)
{
    uint32_t i;
    float o;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        o = 0.5f * (_fabsf(y[i] + 1.0f) - _fabsf(y[i] - 1.0f)) - bias;
        y[i] = o * (1.0f - o * o * (1.0f / 3.0f));
    }
}

/* y x g added to out; returns the block's peak */
ZM_INLINE(sb_add)
static inline float sb_add(const float *restrict y, float g, float *restrict out)
{
    uint32_t i;
    float o, m, pk = 0.0f;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        o = y[i] * g;
        out[i] += o;
        m = _fabsf(o);
        pk = m > pk ? m : pk;
    }
    return pk;
}

/* A voice's next 8 samples x g added to out[]. buf: its line; s: 8
 * floats of scratch; held: the gate is open. */
#pragma FUNC_CANNOT_INLINE(sb_str_run)
#pragma CODE_SECTION(sb_str_run, ".text")
#pragma FUNCTION_OPTIONS(sb_str_run, "--opt_for_space=2")
static void sb_str_run(SbStr *v, float *buf, float *out, float g, uint32_t held, float *s)
{
    float pk, m;
    uint32_t i, n = v->n, on = v->keep ? 0x40000000u : n, k = v->l.k, len = v->l.len, tap = v->tap;
    float *p = buf + k;
    const float *y = p;

    if (on + 8u <= len) {                   /* the first period: nothing comes round yet */
        #pragma MUST_ITERATE(8, 8)
        for (i = 0u; i < 8u; ++i) p[i] = 0.0f;
    } else
        sb_loop(&v->l, v->a, held ? v->rho : v->rhoff, sb_line_at(buf, &v->l, k, len, (int)(len - on), s), p);
    if (n < v->w + v->d) sb_str_exc(v, p);
    if (k == 0u) {                          /* the ring's start again behind its end */
        float *e = buf + v->l.size;
        #pragma MUST_ITERATE(8, 8)
        for (i = 0u; i < 8u; ++i) e[i] = p[i];
    }
    k += 8u;
    v->l.k = k >= v->l.size ? 0u : k;
    if (tap) {                              /* the pickup */
        const SbRow *row = &sb_row[v->type];
        const float *t = sb_line_at(buf, &v->l, (uint32_t)(p - buf), tap, (int)(tap - on), s + 8);
        if (row->drive == 0.0f)
            sb_diff(p, t, s);
        else {                              /* clavinets: thinned, a little drive */
            v->lo = sb_thin(p, t, v->lo, row->hp, row->drive, s);
            sb_clip(s, 0.0f);
        }
        y = s;
    }
    pk = sb_add(y, g, out);
    m = v->env * 0.98f;
    v->env = pk > m ? pk : m;
    v->n = n + 8u;
}

/* A body (guitars', harp's): nm resonances (b0, a1, a2, gain) on an
 * instrument's sum, two per loop (nm even): out += dry x in + resonances.
 * z: 2 + 2 nm state words. */
#pragma FUNC_CANNOT_INLINE(sb_body)
#pragma CODE_SECTION(sb_body, ".text")
#pragma FUNCTION_OPTIONS(sb_body, "--opt_for_space=2")
static void sb_body(const float *restrict k, uint32_t nm, float dry, float *restrict z,
                    const float *restrict in, float *restrict out)
{
    uint32_t i, m;
    float x1 = z[0], x2 = z[1], *u = z + 2;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) out[i] += dry * in[i];
    #pragma MUST_ITERATE(1)
    #pragma UNROLL(1)
    for (m = 0u; m < nm; m += 2u, k += 8, u += 4) {
        float b0 = k[0], a1 = k[1], a2 = k[2], g = k[3], y1 = u[0], y2 = u[1], y;
        float c0 = k[4], d1 = k[5], d2 = k[6], h = k[7], w1 = u[2], w2 = u[3], w;
        float p1 = x1, p2 = x2, d;
        #pragma MUST_ITERATE(8, 8)
        #pragma UNROLL(1)
        for (i = 0u; i < 8u; ++i) {
            d = in[i] - p2;
            p2 = p1; p1 = in[i];
            y = (b0 * d - a2 * y2) - a1 * y1;   /* y1 last: the short way round */
            w = (c0 * d - d2 * w2) - d1 * w1;
            y2 = y1; y1 = y;
            w2 = w1; w1 = w;
            out[i] += g * y + h * w;
        }
        u[0] = y1; u[1] = y2;
        u[2] = w1; u[3] = w2;
    }
    z[1] = in[6];
    z[0] = in[7];
}

/* The overdriven guitar's amp on its sum: low cut, an uneven clip, a 3.5 kHz
 * speaker low-pass, DC out; x g added to out[]. low: the low cut (part per
 * sample), keep = 1 - low; z: 6 state words; s: 8 floats of scratch. The
 * dirty electric piano (epvoice.h) plays through one too. */
#pragma FUNC_CANNOT_INLINE(sb_amp)
#pragma CODE_SECTION(sb_amp, ".text")
#pragma FUNCTION_OPTIONS(sb_amp, "--opt_for_space=2")
static void sb_amp(float *restrict z, const float *restrict in, float *restrict out, float g, float keep, float low, float *restrict s)
{
    uint32_t i;
    float lo = z[0], x1 = z[1], x2 = z[2], y1 = z[3], y2 = z[4], dc = z[5], o;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        lo = keep * lo + low * in[i];
        s[i] = in[i] - lo + 0.12f;
    }
    sb_clip(s, 0.12f);
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        o = (0.048107272f * (s[i] + 2.0f * x1 + x2) - 0.580157451f * y2) + 1.387728363f * y1;
        x2 = x1; x1 = s[i];
        y2 = y1; y1 = o;
        dc = 0.988f * dc + 0.012f * o;
        out[i] += g * (o - dc);
    }
    z[0] = lo; z[1] = x1; z[2] = x2; z[3] = y1; z[4] = y2; z[5] = dc;
}

#endif
