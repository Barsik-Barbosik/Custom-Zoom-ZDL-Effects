/*
 * a2net.h -- NAM's A2 Lite network (WaveNet, 23 layers, 3 channels) for the
 * C674x, 8..18 samples per block, any sample rate.
 *
 * A layer: 6 or 15 taps of its input's history (3 x 3 weights each) + bias +
 * the network's input, leaky ReLU, added to the head's input; then 3 x 3 and
 * added to the layer's input = the next layer's input. The head: 16 taps.
 *
 * How it saves time:
 * - Starting a loop costs as much as several samples. So a block is the samples
 *   of two audio calls, and each call runs half of the layers (a2_run's part).
 * - Three taps per pass, the samples inside: 27 multiplications a sample in 14
 *   cycles, the weights in registers, short enough for the loop buffer.
 * - A layer writes its output straight into the next layer's ring. The slots
 *   after a ring's end repeat its start, so no loop has to wrap.
 *
 * Weights (net->w), as NAM has them but a tap's 9 together: 3 of the input, per
 * layer the taps (oldest first, [out][in]), bias 3, input 3, 3 x 3, bias 3;
 * then the head: 3 x 16 taps, bias, level. Delays (net->d): one per tap, in
 * samples, not longer than (taps - 1) * dilation. Start: hist and pos zero.
 */
#ifndef A2NET_H
#define A2NET_H
#include <stdint.h>

#define A2_LAYERS   23u
#define A2_SPLIT    13u                 /* layers in the first part */
#define A2_COUNT    18u                 /* most samples per block, even */
#define A2_SHORT    48u                 /* shortest ring: longer than needed, wraps less often */
#define A2_WEIGHTS  1871u
#define A2_DELAYS   172u
#define A2_HIST     22128u              /* floats: 3 * (a2_ring() + A2_COUNT) over all 24 */

static const uint8_t a2_taps[A2_LAYERS + 1u] = { 6,6,6,6,6,6,6, 6,6,6,6,6,6,6, 15,15, 6,6,6,6,6,6,6, 16 };
static const uint8_t a2_dil[A2_LAYERS + 1u] = { 1,3,7,17,41,101,239, 1,3,7,17,41,101,239, 1,13, 1,3,7,17,41,101,239, 1 };

typedef struct {                        /* double-word aligned */
    const float    *w;
    const uint16_t *d;
    const float    *wMid;               /* where the second part starts */
    const uint16_t *dMid;
    float          *hMid;
    uint32_t pad;
    uint32_t pos[A2_LAYERS + 1u];
    float    x[A2_COUNT], y[A2_COUNT];  /* in, out */
    float    z[3u * A2_COUNT];          /* a layer's sums */
    float    last[3u * A2_COUNT];       /* the last layer's output, not used */
    float    hist[A2_HIST];
} A2Net;

/* Slots of a layer's ring: the longest delay + a block, even. */
#pragma FUNC_ALWAYS_INLINE(a2_ring)
static inline uint32_t a2_ring(uint32_t l)
{
    uint32_t n = ((a2_taps[l] - 1u) * a2_dil[l] + A2_COUNT + 1u) & ~1u;
    return n < A2_SHORT ? A2_SHORT : n;
}

/* After a write of count slots at base: bring the ring's start and its repetition in line. */
#pragma FUNC_ALWAYS_INLINE(a2_wrap)
static inline void a2_wrap(float *h, uint32_t n, uint32_t base, uint32_t count)
{
    const double * restrict from = (const double *)h;
    double * restrict to = (double *)(h + 3u * n);
    int i;

    if (base >= A2_COUNT) {
        if (base + count <= n) return;
        from = (const double *)(h + 3u * n);
        to = (double *)h;
    }
#pragma MUST_ITERATE(27, 27)
    for (i = 0; i < 27; i++) to[i] = from[i];
}

#pragma FUNC_ALWAYS_INLINE(a2_tap)
static inline const float *a2_tap(const float *h, uint32_t n, uint32_t base, uint32_t delay)
{
    int32_t x = (int32_t)(base - delay);
    return h + 3 * (x + ((int32_t)n & (x >> 31)));
}

/* Three taps for all samples: z = (first) or += 3 x 3 weights * a, b, c. */
#define A2_OUT(o, k0, k1, k2, k3, k4, k5, k6, k7, k8, z0) \
    z[3 * i + o] = (((w##k0 * a0 + w##k1 * a1) + (w##k2 * a2 + w##k3 * b0)) + \
                    ((w##k4 * b1 + w##k5 * b2) + (w##k6 * c0 + w##k7 * c1))) + (w##k8 * c2 + z0);
#define A2_PASS(name, Z) \
A2_INLINE(name) \
static inline void name(const float * restrict w, const float * restrict a, const float * restrict b, \
                        const float * restrict c, float * restrict z, int count) \
{ \
    float w00 = w[0], w01 = w[1], w02 = w[2], w03 = w[3], w04 = w[4], w05 = w[5], w06 = w[6], w07 = w[7], w08 = w[8]; \
    float w10 = w[9], w11 = w[10], w12 = w[11], w13 = w[12], w14 = w[13], w15 = w[14], w16 = w[15], w17 = w[16], w18 = w[17]; \
    float w20 = w[18], w21 = w[19], w22 = w[20], w23 = w[21], w24 = w[22], w25 = w[23], w26 = w[24], w27 = w[25], w28 = w[26]; \
    int i; \
    _Pragma("MUST_ITERATE(8, 18)") \
    for (i = 0; i < count; i++) { \
        float a0 = a[3 * i], a1 = a[3 * i + 1], a2 = a[3 * i + 2]; \
        float b0 = b[3 * i], b1 = b[3 * i + 1], b2 = b[3 * i + 2]; \
        float c0 = c[3 * i], c1 = c[3 * i + 1], c2 = c[3 * i + 2]; \
        A2_OUT(0, 00, 01, 02, 10, 11, 12, 20, 21, 22, Z(0)) \
        A2_OUT(1, 03, 04, 05, 13, 14, 15, 23, 24, 25, Z(1)) \
        A2_OUT(2, 06, 07, 08, 16, 17, 18, 26, 27, 28, Z(2)) \
    } \
}
#define A2_INLINE(name) A2_PRAGMA(FUNC_ALWAYS_INLINE(name))
#define A2_PRAGMA(x) _Pragma(#x)
#define A2_NEW(o) 0.0f
#define A2_ADD(o) z[3 * i + o]
A2_PASS(a2_first, A2_NEW)
A2_PASS(a2_more, A2_ADD)

/* The rest of a layer: v = its input, next = the next layer's, sum = the head's. */
#pragma FUNC_ALWAYS_INLINE(a2_out)
static inline void a2_out(const float * restrict w, const float * restrict x, const float * restrict z,
                          const float * restrict v, float * restrict next, float * restrict sum, int count)
{
    float b0 = w[0], b1 = w[1], b2 = w[2], m0 = w[3], m1 = w[4], m2 = w[5];
    float l0 = w[6], l1 = w[7], l2 = w[8], l3 = w[9], l4 = w[10], l5 = w[11], l6 = w[12], l7 = w[13], l8 = w[14];
    float c0 = w[15], c1 = w[16], c2 = w[17];
    int i;
#pragma MUST_ITERATE(8, 18)
    for (i = 0; i < count; i++) {
        float in = x[i];
        float z0 = z[3 * i] + (b0 + m0 * in), z1 = z[3 * i + 1] + (b1 + m1 * in), z2 = z[3 * i + 2] + (b2 + m2 * in);
        if (z0 < 0.0f) z0 *= 0.01f;
        if (z1 < 0.0f) z1 *= 0.01f;
        if (z2 < 0.0f) z2 *= 0.01f;
        sum[3 * i] += z0;
        sum[3 * i + 1] += z1;
        sum[3 * i + 2] += z2;
        next[3 * i]     = (v[3 * i] + c0)     + ((l0 * z0 + l1 * z1) + l2 * z2);
        next[3 * i + 1] = (v[3 * i + 1] + c1) + ((l3 * z0 + l4 * z1) + l5 * z2);
        next[3 * i + 2] = (v[3 * i + 2] + c2) + ((l6 * z0 + l7 * z1) + l8 * z2);
    }
}

/* Four taps of the head: y += 4 x 3 weights * a..d. */
#pragma FUNC_ALWAYS_INLINE(a2_head)
static inline void a2_head(const float * restrict w, const float * restrict a, const float * restrict b,
                           const float * restrict c, const float * restrict d, float * restrict y, int count)
{
    float a0 = w[0], b0 = w[1], c0 = w[2], d0 = w[3], a1 = w[16], b1 = w[17], c1 = w[18], d1 = w[19];
    float a2 = w[32], b2 = w[33], c2 = w[34], d2 = w[35];
    int i;
#pragma MUST_ITERATE(8, 18)
    for (i = 0; i < count; i++)
        y[i] += ((a0 * a[3 * i] + a1 * a[3 * i + 1]) + (a2 * a[3 * i + 2] + b0 * b[3 * i])) +
                ((b1 * b[3 * i + 1] + b2 * b[3 * i + 2]) + (c0 * c[3 * i] + c1 * c[3 * i + 1])) +
                ((c2 * c[3 * i + 2] + d0 * d[3 * i]) + (d1 * d[3 * i + 1] + d2 * d[3 * i + 2]));
}

/* net->x[count] -> net->y[count]: part 0, then part 1 in the next call; x and count stay until then. */
#pragma FUNC_ALWAYS_INLINE(a2_run)
static inline void a2_run(A2Net *net, uint32_t part, int count)
{
    const float *w = part ? net->wMid : net->w, *x = net->x;
    const uint16_t *d = part ? net->dMid : net->d;
    float *z = net->z, *h = part ? net->hMid : net->hist;
    float *head = net->hist + (A2_HIST - 3u * (A2_SHORT + A2_COUNT)), *sum, *y = net->y;
    uint32_t l = part ? A2_SPLIT : 0u, end = part ? A2_LAYERS : A2_SPLIT, t;
    uint32_t n = a2_ring(l), base = net->pos[l], hb = net->pos[A2_LAYERS];
    int i;

    sum = head + 3u * hb;
    if (!part) {
        float * restrict v = h + 3u * base, * restrict s = sum;
        float w0 = w[0], w1 = w[1], w2 = w[2];
#pragma MUST_ITERATE(8, 18)
        for (i = 0; i < count; i++) {
            float in = x[i];
            v[3 * i] = w0 * in; v[3 * i + 1] = w1 * in; v[3 * i + 2] = w2 * in;
            s[3 * i] = s[3 * i + 1] = s[3 * i + 2] = 0.0f;
        }
        w += 3;
    }
    for (; l < end; l++) {
        uint32_t taps = a2_taps[l], nn = 0u, nb = 0u;
        float *hn = h + 3u * (n + A2_COUNT), *next = net->last;

        a2_wrap(h, n, base, (uint32_t)count);
        a2_first(w, a2_tap(h, n, base, d[0]), a2_tap(h, n, base, d[1]), a2_tap(h, n, base, d[2]), z, count);
        for (t = 3u; t < taps; t += 3u)
            a2_more(w + 9u * t, a2_tap(h, n, base, d[t]), a2_tap(h, n, base, d[t + 1u]), a2_tap(h, n, base, d[t + 2u]), z, count);
        w += 9u * taps;
        d += taps;
        if (l + 1u < A2_LAYERS) { nn = a2_ring(l + 1u); nb = net->pos[l + 1u]; next = hn + 3u * nb; }
        a2_out(w, x, z, h + 3u * base, next, sum, count);
        w += 18;
        base += (uint32_t)count;
        net->pos[l] = base >= n ? base - n : base;
        h = hn; n = nn; base = nb;
    }
    if (!part) { net->wMid = w; net->dMid = d; net->hMid = h; return; }

    a2_wrap(head, A2_SHORT, hb, (uint32_t)count);
#pragma MUST_ITERATE(8, 18)
    for (i = 0; i < count; i++) y[i] = w[48];
    for (t = 0u; t < 16u; t += 4u)
        a2_head(w + t, a2_tap(head, A2_SHORT, hb, d[t]), a2_tap(head, A2_SHORT, hb, d[t + 1u]),
                a2_tap(head, A2_SHORT, hb, d[t + 2u]), a2_tap(head, A2_SHORT, hb, d[t + 3u]), y, count);
    {
        float * restrict r = y;
        float level = w[49];
#pragma MUST_ITERATE(8, 18)
        for (i = 0; i < count; i++) r[i] *= level;
    }
    hb += (uint32_t)count;
    net->pos[A2_LAYERS] = hb >= A2_SHORT ? hb - A2_SHORT : hb;
}

#endif /* A2NET_H */
