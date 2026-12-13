/* gp_pitch: monophonic pitch tracker for guitar control (part of gamepad.h).
 *
 * Ported from the tracker of Choral (zoom-ms-zdl-effects-pack
 * src/custom/formant/formant.c, ch_process; MIT, Luca Matturro), trimmed to
 * what a controller needs: the note being played and whether one is played.
 *
 * The input, (L + R) / 2, goes through a DC blocker and a 2-pole 1 kHz
 * low-pass; the 8 samples of a call are averaged into one, so the analysis
 * runs at 5512.5 Hz. A YIN-style search over lags 5..138 (40 Hz .. 1.1 kHz)
 * on running means of the squared difference takes the first dip under
 * GP_THR x the mean up to it (no divide). The dip's bottom is refined by a
 * sine's difference model (atan), then log2 gives the pitch.
 *
 * A note counts once GP_STABLE readings in a row agree within ~0.4 semitone
 * and the level (~9 ms power) is over the gate. It is held while the level
 * stays over the gate, up to GP_HOLD calls without a reading. A new attack
 * (a fast power follower over 4x the slow one) drops the note until the
 * new one is read, so picking the same note again is a new press.
 *
 * Cost: two branch-free loops of 138 steps per call plus the 8-sample
 * filter. State: ~3.2 KB, keep it in ctx[3]. */
#ifndef GP_PITCH_H
#define GP_PITCH_H

#define GP_RING     256                 /* history at fs / 8 (power of 2) */
#define GP_RMASK    255
#define GP_MAXLAG   138                 /* 5512.5 / 40 Hz */
#define GP_MINLAG   5                   /* 1.1 kHz */
#define GP_THR      0.15f               /* YIN threshold */
#define GP_LOG2_FD  12.428491f          /* log2(5512.5) */
#define GP_MIDI_K   36.376336f          /* MIDI = 12 log2(Hz) - this (69 = 440 Hz) */
#define GP_STABLE   32                  /* readings in a row that agree (~6 ms) */
#define GP_HOLD     220                 /* calls a note is held without a reading (~40 ms) */
#define GP_ONSET    220                 /* calls an attack counts as new (~40 ms) */

typedef struct {
    float hpx, hpy, l1, l2;             /* DC blocker, low-pass */
    float e2, ef;                       /* power followers, ~9 ms and ~0.5 ms */
    float cand;                         /* last reading, log2 Hz */
    float midi;                         /* the note held, MIDI number with fraction */
    int32_t wp, stable, onset, hold;
    int32_t valid;                      /* 1 while a note is held */
    float ring[2 * GP_RING];            /* doubled: t calls ago = ring[wp + t], no wrap */
    float dm[GP_MAXLAG + 2];            /* running means of the squared difference */
    float cc[GP_MAXLAG + 2];            /* their coefficients, 1 / (2 lag) */
} GpPitch;

/* 1/x for x > 0: exponent trick, two Newton steps (no divide). One copy in
 * .text (it has 4 call sites; the call is cheap beside the work around it). */
#pragma FUNC_CANNOT_INLINE(gp_recip)
#pragma CODE_SECTION(gp_recip, ".text")
static float gp_recip(float x)
{
    union { float f; uint32_t u; } c;
    float y;
    c.f = x;
    c.u = 0x7EF311C3u - c.u;
    y = c.f;
    y = y * (2.0f - x * y);
    y = y * (2.0f - x * y);
    return y;
}

/* log2(x) for x > 0 (error < 0.0003 octave). */
GP_INLINE(gp_log2)
static inline float gp_log2(float x)
{
    union { float f; uint32_t u; } c;
    float m, e;
    c.f = x;
    e = (float)((int32_t)((c.u >> 23) & 255u) - 127);
    c.u = (c.u & 0x007FFFFFu) | 0x3F800000u;
    m = c.f;
    return e - 2.4968461f + m * (4.0285479f + m * (-2.0812142f + m * (0.62887362f + m * -0.07915816f)));
}

/* 2^x for -100 < x < 100. */
GP_INLINE(gp_exp2)
static inline float gp_exp2(float x)
{
    union { float f; uint32_t u; } c;
    int32_t n;
    float f;
    n = (int32_t)(x + 128.0f) - 128;
    f = x - (float)n;
    c.u = (uint32_t)(n + 127) << 23;
    return c.f * (0.99999977f + f * (0.69315676f + f * (0.24013177f + f * (0.05587644f
                 + f * (0.00894063f + f * 0.00189439f)))));
}

/* Bottom of a dip y1 between y0 and y2, by a parabola. */
GP_INLINE(gp_dip)
static inline float gp_dip(float y0, float y1, float y2)
{
    float den = y0 - y1 - y1 + y2;
    float m = (den > 1e-20f) ? y1 - 0.125f * (y0 - y2) * (y0 - y2) * gp_recip(den) : y1;
    return (m < y1) ? m : y1;
}

/* After the state was cleared (all zero). */
GP_INLINE(gp_pitch_init)
static inline void gp_pitch_init(GpPitch *p)
{
    int32_t i;
    _Pragma("UNROLL(1)")
    for (i = 0; i < GP_MAXLAG + 2; i++) {
        float w = 2.0f * (float)i;
        if (w < 32.0f) w = 32.0f;
        p->cc[i] = gp_recip(w);
    }
}

/* Level (dB below full scale) -> the gate's power. */
GP_INLINE(gp_gate_db)
static inline float gp_gate_db(float db)
{
    return gp_exp2(db * 0.33219281f);   /* 10^(db / 10) */
}

/* Once per call. buf = the 16 samples (L 0..7, R 8..15); gate = power. */
GP_INLINE(gp_pitch_run)
static inline void gp_pitch_run(GpPitch *p, const float *buf, float gate)
{
    float v = 0.0f, h, y, cum, tgt;
    int32_t i, n, best, half;
    {
        float hx = p->hpx, hy = p->hpy, l1 = p->l1, l2 = p->l2, e2 = p->e2, ef = p->ef;
        _Pragma("UNROLL(1)")
        _Pragma("MUST_ITERATE(8, 8)")
        for (i = 0; i < 8; i++) {
            float in = 0.5f * (buf[i] + buf[i + 8]);
            h = in - hx + 0.995f * hy;  /* DC blocker */
            hx = in; hy = h;
            y = 0.004603998f * h + l1;  /* 2-pole low-pass at 1 kHz (TDF-II) */
            l1 = 0.009207997f * h + 1.7990964f * y + l2;
            l2 = 0.004603998f * h - 0.8175124f * y;
            v += y;
            e2 += 0.0025f * (in * in - e2);
            ef += 0.05f * (in * in - ef);
        }
        p->hpx = hx; p->hpy = hy; p->l1 = l1; p->l2 = l2; p->e2 = e2; p->ef = ef;
    }
    if (p->ef > 4.0f * p->e2 && p->ef > 1e-6f) {   /* an attack: a new note */
        p->onset = GP_ONSET;
        p->hold = 0;
        p->stable = 0;
    } else if (p->onset > 0) p->onset--;
    v *= 0.125f;
    p->wp = (p->wp - 1) & GP_RMASK;     /* newest first */
    p->ring[p->wp] = v;
    p->ring[p->wp + GP_RING] = v;
    {
        float *restrict dm = p->dm;
        const float *restrict cc = p->cc;
        const float *restrict x = p->ring + p->wp;
        float ck = (p->onset > 0) ? 2.0f : 1.0f;     /* a new note: forget faster */
        _Pragma("UNROLL(1)")
        _Pragma("MUST_ITERATE(138, 138)")
        for (n = 1; n <= GP_MAXLAG; n++) {
            float e = v - x[n], c = cc[n] * ck;
            dm[n] += c * (e * e - dm[n]);
        }
    }
    {
        const float *restrict dm = p->dm;
        float p1 = 1e30f, p2 = 1e30f, fn = 0.0f;
        cum = 0.0f; best = 0;
        half = p->valid && p->onset <= 0 && (p->wp & 1);   /* a held note: the search runs every 2nd call (an attack: every call) */
        if (p->e2 > gate && !half) {             /* the result counts only over the gate */
            for (n = 1; n <= GP_MAXLAG; n++) {      /* the dip is refined only at a local minimum; the first match ends the search */
                float d = dm[n];
                if (n > GP_MINLAG && p1 <= p2 && p1 <= d && gp_dip(p2, p1, d) * fn < GP_THR * cum) { best = n - 1; break; }
                cum += d;
                p2 = p1; p1 = d; fn += 1.0f;
            }
        }
    }
    if (best > 0 && p->e2 > gate) {
        float y0, y1, y2, den, off, x, z;
        y0 = p->dm[best - 1]; y1 = p->dm[best]; y2 = p->dm[best + 1];
        den = y0 - y1 - y1 + y2;
        /* fine position: off = atan(r tan(pi/T)) T / (2 pi), r = (y0 - y2) / den */
        off = (den > 1e-20f) ? (y0 - y2) * gp_recip(den) : 0.0f;
        if (off > 1.0f) off = 1.0f;
        if (off < -1.0f) off = -1.0f;
        x = 3.1415927f * gp_recip((float)best);
        z = x * x;
        z = off * x * (1.0f + z * (0.33333334f + z * (0.13333334f + z * 0.053968254f)));
        x = z * z;
        off = z * (0.9998222f + x * (-0.32898255f + x * (0.17032765f + x * -0.05977583f)))
            * (float)best * 0.15915494f;
        if (off > 0.5f) off = 0.5f;
        if (off < -0.5f) off = -0.5f;
        tgt = GP_LOG2_FD - gp_log2((float)best + off);
        h = tgt - p->cand;
        if (h < 0.0333f && h > -0.0333f) { if (p->stable < GP_STABLE) p->stable++; }
        else p->stable = 0;
        p->cand = tgt;
        if (p->stable >= GP_STABLE) {
            p->midi = 12.0f * tgt - GP_MIDI_K;
            p->hold = GP_HOLD;
        }
    } else if (!half) {
        p->stable = 0;
    }
    if (p->e2 <= gate) p->hold = 0;     /* under the gate: released at once */
    else if (p->hold > 0) p->hold--;
    p->valid = p->hold > 0;
}

/* The held note rounded (0 = none). */
GP_INLINE(gp_pitch_note)
static inline uint32_t gp_pitch_note(const GpPitch *p)
{
    if (!p->valid || !(p->midi > 0.5f && p->midi < 127.0f)) return 0u;
    return (uint32_t)(int32_t)(p->midi + 0.5f);
}

#endif /* GP_PITCH_H */
