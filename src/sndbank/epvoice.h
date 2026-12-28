/*
 * The electric piano voice (SndBank's ReP, TiP, Phs, Sut, DxP, Drt). Mirror:
 * ep_proto.py.
 *
 * u = a (sin p + ch sin p2): the reed / tine, its swing a by velocity and key,
 * p2 a few cents up. The pickup bends it: ReP (plate) y = u / (1 - u), TiP
 * (coil) y = a cos p z / (1 + z^2)^2, z = 0.45 + u (the flux's change, the tine
 * off centre). So soft notes are nearly pure, hard ones rich, and a note gets
 * purer as it dies. Phs is TiP into a phaser, Drt ReP into strvoice.h's amp
 * (both once, on the sum), Sut a softer TiP with a deep tremolo. DxP is FM: a
 * body bent by its own frequency and a tine bent at 14 x the note. Levels step once per call and ramp inside; the per-sample
 * work is in short loops (software pipelined, docs/ZDL-CPU-TIPS.md). Needs
 * strvoice.h (sb_rcp, sb_expm).
 */
#ifndef EPVOICE_H
#define EPVOICE_H
#include <stdint.h>

#define EP_REP    0u
#define EP_TIP    1u
#define EP_PHS    2u
#define EP_SUT    3u
#define EP_DXP    4u
#define EP_DRT    5u
#define EP_NTYPE  6u
#define EP_DRTG   0.05708f              /* Drt's gain behind its amp (as loud as ReP) */
#define EP_SWEEP  350610u               /* Phs's phaser: sweep phase per call (0.45 Hz) */
#define EP_PLATE(t) ((t) == EP_REP || (t) == EP_DRT)
#define EP_RAD    683565275.6f          /* phase units per radian: 2^32 / 2 pi */
#define EP_RATE   1.2531156f            /* 6.9078 x 8 samples / 44.1 per ms: a call's part of -60 dB in 1 ms */

typedef struct {
    uint32_t p, p2;                     /* FM: phases (2^32 = a cycle) of the two sines */
    uint32_t d, d2;                     /* ... their steps per sample */
    float a, lv;                        /* the note's swing; the swing now */
    float e1, e2, rel, ln;              /* fast / slow decay, release, 1 - attack */
    float d1, ds;                       /* the decays' factors per call */
    float g, og;                        /* output gain, the gain now */
    float rc[8], rs[8];                 /* cos / sin of 1..8 samples' turn (sines without a sine loop) */
    float c, s;                         /* ... cos / sin now */
    float bc, bs, ec, es;               /* the second sine's lead (at the call's middle), its turn per call; FM: bc, bs = cos / sin of 14 x the phase */
    float tc[8], ts[8];                 /* FM: ... its turn */
    float hs, hc;                       /* the one-pole's use: -1 = low-pass, > 0 = treble lift; now (glides) */
    float sm, gl;                       /* struck while ringing: the swing's glide per call (1 = none); the last call's gain */
    float i1, i2, d3, d4;               /* FM: the bends (phase units), their decays per call */
    float k1, k2;                       /* ... the bends now (glide as the swing) */
    float en;                           /* envelope: 1 at the strike (silent below SB_QUIET) */
} EpVoice;

/* per sound: swing at velocity 100, its limit, second sine; per call: fast,
 * slow decay (at middle C), the fast part, release and attack factors;
 * tremolo step per call and depth; level; one-pole (1 = none; TiP:
 * treble lift, Sut: low-pass); the volume's
 * correction c0 + c1 x (plate: x^3) */
typedef struct { float a, amax, ch, tf, ts, fast, rel, att; uint32_t rot; float td, lvl, q, c0, c1; } EpRow;
static const EpRow ep_row[EP_NTYPE] = {
    { 0.64f, 0.82f, 0.12f, EP_RATE / 350.0f, EP_RATE / 3200.0f, 0.40f, 0.98961170f, 0.75695f, 5064326u, 0.15f, 0.030518f, 1.0000f, 1.330f, 0.265f },  /* ReP */
    { 0.62f, 1.50f, 0.15f, EP_RATE / 500.0f, EP_RATE / 4200.0f, 0.35f, 0.99219862f, 0.59327f, 3895635u, 0.07f, 0.020508f, 0.1924f, 5.700f, 1.270f },  /* TiP */
    { 0.70f, 1.50f, 0.15f, EP_RATE / 500.0f, EP_RATE / 4200.0f, 0.35f, 0.99219862f, 0.593255f, 0u, 0.00f, 0.019354f, 1.0000f, 3.379f, 0.804f },  /* Phs */
    { 0.44f, 1.50f, 0.08f, EP_RATE / 800.0f, EP_RATE / 6000.0f, 0.35f, 0.99479229f, 0.593255f, 3116530u, 0.32f, 0.025018f, 0.3096f, 4.418f, 0.781f },  /* Sut */
    { 1.00f, 1.00f, 0.00f, EP_RATE / 700.0f, EP_RATE / 3200.0f, 0.40f, 0.99375401f, 0.851585f, 0u, 0.00f, 0.029858f, 1.0000f, 0.879f, 0.240f },  /* DxP */
    { 0.70f, 0.82f, 0.12f, EP_RATE / 350.0f, EP_RATE / 3200.0f, 0.40f, 0.98961170f, 0.756941f, 4285228u, 0.10f, 1.400000f, 1.0000f, 1.120f, 0.175f },  /* Drt: lvl into the amp, its tremolo behind it */
};

/* sin(2 pi p), p a phase (as ss_sin) */
ZM_INLINE(ep_sin)
static inline float ep_sin(uint32_t p)
{
    float x = (float)(int)p * (1.0f / 2147483648.0f), y;
    y = 4.0f * x * (1.0f - _fabsf(x));
    return 0.225f * (y * _fabsf(y) - y) + y;
}

/* a + b: (c, s) = cos / sin of the sum */
#define EP_ROT(c, s, ca, sa, cb, sb) ((c) = (ca) * (cb) - (sa) * (sb), (s) = (sa) * (cb) + (ca) * (sb))

/* c[], s[] = cos / sin of a, 2 a .. 8 a (a up to ~2) */
#pragma FUNC_CANNOT_INLINE(ep_turn)
#pragma CODE_SECTION(ep_turn, ".text")
static void ep_turn(float *restrict rc, float *restrict rs, float a)
{
    float k = a * a, c, q;
    c = 1.0f - k * (1.0f / 2.0f - k * (1.0f / 24.0f - k * (1.0f / 720.0f - k * (1.0f / 40320.0f - k * (1.0f / 3628800.0f)))));
    q = a * (1.0f - k * (1.0f / 6.0f - k * (1.0f / 120.0f - k * (1.0f / 5040.0f - k * (1.0f / 362880.0f - k * (1.0f / 39916800.0f))))));
    rc[0] = c;
    rs[0] = q;
    EP_ROT(rc[1], rs[1], c, q, c, q);
    EP_ROT(rc[2], rs[2], rc[1], rs[1], c, q);
    EP_ROT(rc[3], rs[3], rc[1], rs[1], rc[1], rs[1]);
    EP_ROT(rc[4], rs[4], rc[3], rs[3], c, q);
    EP_ROT(rc[5], rs[5], rc[3], rs[3], rc[1], rs[1]);
    EP_ROT(rc[6], rs[6], rc[3], rs[3], rc[2], rs[2]);
    EP_ROT(rc[7], rs[7], rc[3], rs[3], rc[3], rs[3]);
}

/* (c, s) on by the turn (tc, ts), kept on the circle */
ZM_INLINE(ep_step)
static inline void ep_step(float *c, float *s, float tc, float ts)
{
    float y, z, q;
    EP_ROT(y, z, *c, *s, tc, ts);
    q = 1.5f - 0.5f * (y * y + z * z);
    *c = y * q;
    *s = z * q;
}

/* a new note: m = MIDI note, inc = its cycles per sample, x = velocity / 100,
 * g = its volume. On a ringing voice the swing goes on from where it is. */
#pragma FUNC_CANNOT_INLINE(ep_on)
#pragma CODE_SECTION(ep_on, ".text")
static void ep_on(EpVoice *v, uint32_t type, uint32_t m, float inc, float x, float g)
{
    const EpRow *r = &ep_row[type];
    float mf = (float)(int)m, a, k, c, q;
    k = 8.404f * sb_expm(0.0317692f * (127.0f - mf));   /* 2^(0.55 octaves above middle C): high notes die sooner */
    v->d1 = sb_expm(r->tf * k);
    v->ds = sb_expm(r->ts * k);
    a = r->a * 3.3636f * sb_expm(0.0202167f * mf) * x;  /* ... and swing less */
    if (EP_PLATE(type)) a *= 0.72f + 0.28f * x;         /* ~x^1.2 */
    if (type == EP_DXP) {
        v->d3 = sb_expm(EP_RATE / 1500.0f * k);
        v->d4 = sb_expm(EP_RATE / 420.0f * k);
        c = 2.6870f * sb_expm(0.0173287f * mf) * x * (0.6f + 0.4f * x);     /* low notes bend more */
        v->i1 = (c < 3.0f ? c : 3.0f) * EP_RAD;
        v->i2 = inc < 0.02268f ? 0.75f * x * (0.27f + 0.73f * x) * EP_RAD : 0.0f;
        a = 1.0f;
    }
    v->hs = -1.0f;                      /* (Sut) */
    if (type == EP_TIP) {               /* harder than 80: more treble; than 100: a wider swing (~x^2.2) */
        if (x > 1.0f) a *= x * (0.8f + 0.2f * x);
        c = x > 0.8f ? x - 0.8f : 0.0f;
        v->hs = c = 13.58f * c * c;
        g *= 1.0f - 0.0228f * c * c;    /* as loud as without */
    }
    if (a > r->amax) a = r->amax;
    q = sb_rcp(a);
    if (EP_PLATE(type)) {               /* the pickup's fundamental made 1: c = sqrt(1 - a^2) */
        k = 1.0f - a * a;
        c = _rsqrsp(k);
        c *= 1.5f - 0.5f * k * c * c;
        c *= 1.5f - 0.5f * k * c * c;
        c *= k;
        if (x > 1.06f) x = 1.06f;
        g *= 0.5f * c * (1.0f + c) * q * (r->c0 + r->c1 * x * x * x);
    } else
        g *= q * (r->c0 + r->c1 * x);
    v->g = g * r->lvl;
    if (v->en < SB_QUIET) {             /* a silent voice: from the start */
        v->p = v->p2 = 0u;
        v->lv = 0.0f;
        v->c = 1.0f;
        v->s = 0.0f;
        v->bc = 1.0f;
        v->bs = type == EP_DXP ? 0.0f : -0.0381431f * inc;      /* from half a call before the note */
        v->og = v->g;
        v->hc = v->hs;
        v->k1 = v->i1;
        v->k2 = v->i2;
        v->gl = -1.0f;
        v->sm = 1.0f;
    } else
        v->sm = 0.2f;                   /* ringing: nothing may jump, low notes would click */
    v->ln = 1.0f - v->lv * q;
    v->a = a;
    v->e1 = r->fast;
    v->e2 = 1.0f - r->fast;
    v->rel = 1.0f;
    v->en = 1.0f;
    a = 6.28318531f * inc;
    ep_turn(v->rc, v->rs, a);
    if (type == EP_DXP) ep_turn(v->tc, v->ts, v->i2 > 0.0f ? 14.0f * a : 0.0f);
    a *= 8.0f * 0.00173441f;            /* the second sine's lead */
    k = a * a;
    v->ec = 1.0f - 0.5f * k;
    v->es = a * (1.0f - k * (1.0f / 6.0f));
    v->d = (uint32_t)(int)(inc * 4294967296.0f);
    v->d2 = (uint32_t)(int)(inc * (4294967296.0f * 1.00173441f));
}

/* DxP's 8 samples added to to[]: a, g = its envelope, gain before, st, dg =
 * per sample; s: 16 floats of scratch (the phases, as bits, then the sines) */
#pragma FUNC_CANNOT_INLINE(ep_fm)
#pragma CODE_SECTION(ep_fm, ".text")
#pragma FUNCTION_OPTIONS(ep_fm, "--opt_for_space=1")
#pragma FUNC_INTERRUPT_THRESHOLD(ep_fm, 1)
static void ep_fm(EpVoice *v, float a, float st, float g, float dg, float *restrict to, float *restrict s)
{
    const float *restrict rc = v->rc, *restrict rs = v->rs, *restrict tc = v->tc, *restrict ts = v->ts;
    uint32_t i, p = v->p, p2 = v->p2, d = v->d, d2 = v->d2;
    float c1 = v->c, s1 = v->s, c2 = v->bc, s2 = v->bs, k1 = v->k1, k2 = v->k2, dk1, dk2;
    v->i1 *= v->d3;
    v->i2 *= v->d4;
    dk1 = (v->i1 - k1) * v->sm * 0.125f;
    dk2 = (v->i2 - k2) * v->sm * 0.125f;
    v->k1 = k1 + 8.0f * dk1;
    v->k2 = k2 + 8.0f * dk2;
    v->p = p + 8u * d;
    v->p2 = p2 + 8u * d2;
    ep_step(&v->c, &v->s, rc[7], rs[7]);
    ep_step(&v->bc, &v->bs, tc[7], ts[7]);
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {         /* the phases: the body bent by its own sine, the tine by 14 x the note */
        k1 += dk1;
        k2 += dk2;
        p += d;
        p2 += d2;
        s[i] = _itof(p + (uint32_t)(int)(k1 * (s1 * rc[i] + c1 * rs[i])));
        s[8u + i] = _itof(p2 + (uint32_t)(int)(k2 * (s2 * tc[i] + c2 * ts[i])));
    }
    #pragma MUST_ITERATE(16, 16)
    #pragma UNROLL(1)
    for (i = 0u; i < 16u; ++i) s[i] = ep_sin(_ftoi(s[i]));
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        a += st;
        g += dg;
        to[i] += g * (a * (0.72f * s[i] + 0.42f * s[8u + i]));
    }
}

/* a voice's next 8 samples x g added to its sound's sum to[] (ep_bus);
 * held: the gate is open; s: 16 floats of scratch */
#pragma FUNC_CANNOT_INLINE(ep_run)
#pragma CODE_SECTION(ep_run, ".text")
#pragma FUNCTION_OPTIONS(ep_run, "--opt_for_space=1")
#pragma FUNC_INTERRUPT_THRESHOLD(ep_run, 1)
static void ep_run(EpVoice *v, uint32_t type, float g, uint32_t held, float *restrict to, float *restrict s)
{
    const EpRow *r = &ep_row[type];
    uint32_t i;
    float a = v->lv, st, y, z, b, q, dg, h, dh, ca, sa, cb, sb;
    float *restrict w = s + 8;
    v->e1 *= v->d1;
    v->e2 *= v->ds;
    v->ln *= r->att;
    if (!held) v->rel *= r->rel;
    v->en = (v->e1 + v->e2) * (1.0f - v->ln) * v->rel;
    v->lv += v->sm * (v->a * v->en - v->lv);
    st = (v->lv - a) * 0.125f;
    v->og += 0.08f * (v->g - v->og);
    y = g * v->og;
    g = v->gl < 0.0f ? y : v->gl;       /* from the last call's gain to this one's: no steps */
    v->gl = y;
    dg = (y - g) * 0.125f;
    if (type == EP_DXP) {
        ep_fm(v, a, st, g, dg, to, s);
        return;
    }
    /* sin(p) + ch sin(p2) over the call = sa cos(turn) + ca sin(turn), then all on by 8 samples */
    {
        const float *restrict rc = v->rc, *restrict rs = v->rs;
        cb = v->c;
        sb = v->s;
        EP_ROT(y, z, v->bc, v->bs, v->ec, v->es);
        v->bc = y;
        v->bs = z;
        sa = sb + r->ch * (sb * y + cb * z);
        ca = cb + r->ch * (cb * y - sb * z);
        ep_step(&v->c, &v->s, rc[7], rs[7]);
        if (EP_PLATE(type)) {
            #pragma MUST_ITERATE(8, 8)
            #pragma UNROLL(1)
            for (i = 0u; i < 8u; ++i) { /* 1 - the swing u (u stays below 0.92) */
                a += st;
                s[i] = 1.0f - a * (sa * rc[i] + ca * rs[i]);
            }
            #pragma MUST_ITERATE(8, 8)
            #pragma UNROLL(1)
            for (i = 0u; i < 8u; ++i) { /* u / (1 - u) = 1 / (1 - u) - 1 */
                q = _rcpsp(s[i]);
                q *= 2.0f - s[i] * q;
                g += dg;
                to[i] += g * (q - 1.0f);
            }
            return;
        }
        #pragma MUST_ITERATE(8, 8)
        #pragma UNROLL(1)
        for (i = 0u; i < 8u; ++i) {     /* the coil: a cos(p) y / (1 + y^2)^2, y = 0.45 + u */
            a += st;
            y = 0.45f + a * (sa * rc[i] + ca * rs[i]);
            w[i] = a * (cb * rc[i] - sb * rs[i]) * y;
            s[i] = 1.0f + y * y;
        }
    }
    if (r->q >= 1.0f) {
        #pragma MUST_ITERATE(8, 8)
        #pragma UNROLL(1)
        for (i = 0u; i < 8u; ++i) {
            z = s[i];
            q = _rcpsp(z);
            q *= 2.0f - z * q;
            g += dg;
            to[i] += w[i] * (q * q) * g;
        }
        return;
    }
    /* TiP, Sut: the second sum goes through ep_bus's low-pass and off the first */
    b = v->hc;
    v->hc += 0.08f * (v->hs - b);
    h = g * b;
    dh = (v->gl * v->hc - h) * 0.125f;
    g += h;
    dg += dh;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        z = s[i];
        q = _rcpsp(z);
        q *= 2.0f - z * q;
        q = w[i] * (q * q);
        g += dg;
        h += dh;
        to[i] += g * q;
        to[8u + i] += h * q;
    }
}

/* what all notes of a sound share, once on their sum in[]: the low-passed
 * second half off the first, DC blocker, gain (g, + dg per sample: the
 * tremolo) into out[]; also without the gain in w[]. z: 2 state words */
#pragma FUNC_CANNOT_INLINE(ep_bus)
#pragma CODE_SECTION(ep_bus, ".text")
#pragma FUNCTION_OPTIONS(ep_bus, "--opt_for_space=1")
#pragma FUNC_INTERRUPT_THRESHOLD(ep_bus, 1)
static void ep_bus(float *restrict z, const float *restrict in, float q, float g, float dg, float *restrict w, float *restrict out)
{
    uint32_t i;
    float lp = z[0], y = z[1], q1 = 1.0f - q, x, h;
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        y = q1 * y + q * in[8u + i];
        x = in[i] - y;
        h = x - lp;
        lp = 0.9972f * lp + 0.0028f * x;
        g += dg;
        w[i] = h;
        out[i] += g * h;
    }
    z[0] = lp;
    z[1] = y;
}

/* The phaser on Phs's sum, added to out[]: four all-passes swept 280 .. 1900
 * Hz, some feedback, + the dry sound. z: 5 state words; ph: sweep phase. */
#pragma FUNC_CANNOT_INLINE(ep_phaser)
#pragma CODE_SECTION(ep_phaser, ".text")
#pragma FUNCTION_OPTIONS(ep_phaser, "--opt_for_space=1")
#pragma FUNC_INTERRUPT_THRESHOLD(ep_phaser, 1)
static void ep_phaser(float *restrict z, uint32_t ph, const float *restrict in, float *restrict out)
{
    uint32_t i;
    float w, a, u, v, z0 = z[0], z1 = z[1], z2 = z[2], z3 = z[3], l = z[4];
    w = 0.135352f * sb_expm(0.95743f * (1.0f + ep_sin(ph + 0x40000000u)));      /* pi f / 44100 */
    w += w * w * w * (1.0f / 3.0f);     /* its tangent */
    a = (w - 1.0f) * sb_rcp(w + 1.0f);
    #pragma MUST_ITERATE(8, 8)
    #pragma UNROLL(1)
    for (i = 0u; i < 8u; ++i) {
        v = in[i] + 0.35f * l;
        u = a * v + z0; z0 = v - a * u;
        v = a * u + z1; z1 = u - a * v;
        u = a * v + z2; z2 = v - a * u;
        l = a * u + z3; z3 = u - a * l;
        out[i] += in[i] + l;
    }
    z[0] = z0; z[1] = z1; z[2] = z2; z[3] = z3; z[4] = l;
}

#endif
