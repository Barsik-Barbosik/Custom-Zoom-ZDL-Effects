/* gp_draw: drawing on a GpScreen frame (part of gamepad.h).
 *
 * Frame: 8 row blocks x 128 columns, one byte = 8 vertical pixels, bit 0 on
 * top, 1 = dark. Fills work a byte column at a time (8 pixels per store).
 * Text: a 3x5 font (digits, A-Z, # - : !), 1 or 2x scaled. Stores go
 * through volatile pointers (no uninterruptible pipelined store blocks).
 * Every helper is force-inlined: an effect that draws text in several places
 * should wrap gp_text / gp_num in one out-of-line .text function of its own
 * (FUNC_CANNOT_INLINE + CODE_SECTION(.text)), or each place gets a copy. */
#ifndef GP_DRAW_H
#define GP_DRAW_H

/* 3x5 glyphs, row-major from the top, bit 2 of a row = left column. */
#define GP_G(a, b, c, d, e) (uint16_t)((a) << 12 | (b) << 9 | (c) << 6 | (d) << 3 | (e))
static const uint16_t gp_font[41] = {
    GP_G(7,5,5,5,7), GP_G(2,6,2,2,7), GP_G(7,1,7,4,7), GP_G(7,1,3,1,7), GP_G(5,5,7,1,1),   /* 0-4 */
    GP_G(7,4,7,1,7), GP_G(7,4,7,5,7), GP_G(7,1,1,2,2), GP_G(7,5,7,5,7), GP_G(7,5,7,1,7),   /* 5-9 */
    GP_G(2,5,7,5,5), GP_G(6,5,6,5,6), GP_G(3,4,4,4,3), GP_G(6,5,5,5,6), GP_G(7,4,6,4,7),   /* A-E */
    GP_G(7,4,6,4,4), GP_G(3,4,5,5,3), GP_G(5,5,7,5,5), GP_G(7,2,2,2,7), GP_G(1,1,1,5,2),   /* F-J */
    GP_G(5,5,6,5,5), GP_G(4,4,4,4,7), GP_G(5,7,7,5,5), GP_G(6,5,5,5,5), GP_G(2,5,5,5,2),   /* K-O */
    GP_G(6,5,6,4,4), GP_G(2,5,5,6,3), GP_G(6,5,6,5,5), GP_G(3,4,2,1,6), GP_G(7,2,2,2,2),   /* P-T */
    GP_G(5,5,5,5,7), GP_G(5,5,5,5,2), GP_G(5,5,7,7,5), GP_G(5,5,2,5,5), GP_G(5,5,2,2,2),   /* U-Y */
    GP_G(7,1,2,4,7), GP_G(5,7,5,7,5), GP_G(0,0,7,0,0), GP_G(0,2,0,2,0), GP_G(2,2,2,0,2),   /* Z # - : ! */
    0u                                                                                     /* space */
};

/* All pixels light. */
GP_INLINE(gp_clear)
static inline void gp_clear(GpScreen *s)
{
    volatile uint32_t *w = (volatile uint32_t *)s->frame;
    uint32_t i;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 256u; i++) w[i] = 0u;
}

GP_INLINE(gp_px)
static inline void gp_px(GpScreen *s, int32_t x, int32_t y, int32_t v)
{
    volatile uint8_t *p;
    if ((uint32_t)x >= (uint32_t)GP_W || (uint32_t)y >= (uint32_t)GP_H) return;
    p = &s->frame[(uint32_t)(y >> 3) * GP_W + (uint32_t)x];
    if (v) *p |= (uint8_t)(1u << (y & 7)); else *p &= (uint8_t)~(1u << (y & 7));
}

/* Box x0..x1, y0..y1 (inclusive, clipped): v = 1 dark, 0 light, 2 invert. */
GP_INLINE(gp_fill)
static inline void gp_fill(GpScreen *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t v)
{
    int32_t yb, x, a, b;
    uint32_t m;
    volatile uint8_t *p;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > GP_W - 1) x1 = GP_W - 1;
    if (y1 > GP_H - 1) y1 = GP_H - 1;
    if (x0 > x1 || y0 > y1) return;
    _Pragma("UNROLL(1)")
    for (yb = y0 >> 3; yb <= y1 >> 3; yb++) {
        a = (yb << 3) > y0 ? 0 : (y0 & 7);
        b = (yb << 3) + 7 < y1 ? 7 : (y1 & 7);
        m = (0xFFu << a) & (0xFFu >> (7 - b));
        p = &s->frame[(uint32_t)yb * GP_W];
        if (v == 1) {                   /* the mode is tested once per band, not per byte */
            _Pragma("UNROLL(1)")
            for (x = x0; x <= x1; x++) p[x] |= (uint8_t)m;
        } else if (v == 0) {
            _Pragma("UNROLL(1)")
            for (x = x0; x <= x1; x++) p[x] &= (uint8_t)~m;
        } else {
            _Pragma("UNROLL(1)")
            for (x = x0; x <= x1; x++) p[x] ^= (uint8_t)m;
        }
    }
}

/* Outline. */
GP_INLINE(gp_box)
static inline void gp_box(GpScreen *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    gp_fill(s, x0, y0, x1, y0, 1);
    gp_fill(s, x0, y1, x1, y1, 1);
    gp_fill(s, x0, y0, x0, y1, 1);
    gp_fill(s, x1, y0, x1, y1, 1);
}

/* One character at x, y (top left), scale 1 or 2; returns the next x. */
GP_INLINE(gp_char)
static inline int32_t gp_char(GpScreen *s, int32_t x, int32_t y, char c, int32_t k)
{
    uint32_t g, i;
    int32_t r, q;
    i = (c >= '0' && c <= '9') ? (uint32_t)(c - '0')
      : (c >= 'A' && c <= 'Z') ? (uint32_t)(c - 'A') + 10u
      : (c >= 'a' && c <= 'z') ? (uint32_t)(c - 'a') + 10u
      : c == '#' ? 36u : c == '-' ? 37u : c == ':' ? 38u : c == '!' ? 39u : 40u;
    g = gp_font[i];
    _Pragma("UNROLL(1)")
    for (r = 0; r < 5; r++)
        _Pragma("UNROLL(1)")
        for (q = 0; q < 3; q++)
            if (g >> (14 - 3 * r - q) & 1u) {
                int32_t px = x + q * k, py = y + r * k;
                gp_px(s, px, py, 1);
                if (k > 1) { gp_px(s, px + 1, py, 1); gp_px(s, px, py + 1, 1); gp_px(s, px + 1, py + 1, 1); }
            }
    return x + 4 * k;
}

/* A NUL-ended string; returns the next x. */
GP_INLINE(gp_text)
static inline int32_t gp_text(GpScreen *s, int32_t x, int32_t y, const char *t, int32_t k)
{
    _Pragma("UNROLL(1)")
    while (*t) x = gp_char(s, x, y, *t++, k);
    return x;
}

/* v in decimal, at least `w` digits (w <= 5); returns the next x. */
GP_INLINE(gp_num)
static inline int32_t gp_num(GpScreen *s, int32_t x, int32_t y, uint32_t v, uint32_t w, int32_t k)
{
    static const uint32_t pw[5] = { 10000u, 1000u, 100u, 10u, 1u };
    uint32_t i, d, lead = 1u;
    if (v > 99999u) v = 99999u;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 5u; i++) {
        d = 0u;
        while (v >= pw[i]) { v -= pw[i]; d++; }
        if (d || i == 4u || 5u - i <= w) lead = 0u;
        if (!lead) x = gp_char(s, x, y, (char)('0' + d), k);
    }
    return x;
}

#endif /* GP_DRAW_H */
