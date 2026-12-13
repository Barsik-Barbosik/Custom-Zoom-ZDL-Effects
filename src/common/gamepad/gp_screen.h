/* gp_screen: a live picture on the effect's screen (part of gamepad.h).
 *
 * After themanro's zvis.h (ZoomMultistompZDL_themanro src/custom/common,
 * MIT, Roman Rusinov): the frame is drawn into `frame` (8 row blocks x 128
 * columns, one byte = 8 vertical pixels, bit 0 on top, 1 = dark), then
 * gp_scr_submit() hands it to gp_scr_service(), which encodes it to Zoom RLE,
 * GP_ENC_STEP bytes per call, into a back buffer; when the effect's own card
 * shows, imageInfo word 5 is pointed at it and a redraw is woken, at most
 * every GP_GAP calls (~30 frames/s).
 *
 * Differences from zvis.h: the OS comes from zmenu's firmware table (zm_fws,
 * zm_fw_ok, zm_visible), so the effect checks it once for both; the static
 * cover is the linker's `_<audio>_Pic` symbol (no global to remember it);
 * the knob-text call count is a counter the effect keeps (its only global).
 *
 * G1on family: the picture shows only on the logo page. The OS calls the
 * knob-text callbacks only while it draws one of the effect's knob pages,
 * so text calls seen lately = a knob page: nothing is drawn, and a redraw
 * is woken now and then (that's how the return to the logo page is seen).
 * MS pedals: picture and knobs share the card (untested here).
 *
 * Rules: force-inlined, no globals, no divide. OS addresses only through a
 * table row that zm_fw_ok() matched. */
#ifndef GP_SCREEN_H
#define GP_SCREEN_H

#define GP_W         128
#define GP_H         64
#define GP_RLE_CAP   1544u              /* 1536 worst case + padding */
#define GP_ENC_STEP  32u                /* raw bytes encoded per call: 32 calls a frame */
#define GP_GAP       184u               /* calls between redraws: ~30 frames/s */
#define GP_KP_GAP    736u               /* G1on knob page: a redraw every ~133 ms */
#define GP_KP_HOLD   1600u              /* no text call for ~290 ms: back on the logo page */
#define GP_GONE      5512u              /* ~1 s off screen: the cover goes back */
#define GP_AWAY_CYC  9000000u           /* TSCL gap between calls (~50 ms): a patch switch */

enum { GP_IDLE, GP_ENCODE, GP_SHOW };

typedef struct {
    uint32_t phase, enc_pos, rle_n, rle_cur, rle_len, back, since;
    uint32_t calls, kp, gone, last_t;
    char txt[8];                        /* scratch for text being drawn (no stack arrays) */
    uint8_t frame[1024];
    uint8_t buf[2][GP_RLE_CAP];
} GpScreen;

GP_INLINE(gp_scr_init)
static inline void gp_scr_init(GpScreen *s, uint32_t calls, uint32_t now)
{
    s->phase = GP_IDLE; s->back = 0u; s->since = GP_GAP;
    s->calls = calls; s->kp = 0u; s->gone = 0u; s->last_t = now;
}

/* The static cover back (pic = the linker's _<audio>_Pic). */
GP_INLINE(gp_scr_cover)
static inline void gp_scr_cover(uint32_t *info, uint32_t pic)
{
    if (info[5] != pic) info[5] = pic;
}

/* Wake a redraw (t: a matched zm_fws row). A call through a function
 * pointer: at --opt_for_space=3 cl6x routes it through __c6xabi_call_stub
 * (froze the pedal; the linker refuses it). So one out-of-line copy in .text,
 * built at --opt_for_space=1, where it is a direct branch; the effect may
 * build everything else at 3 (its loops then pipeline as SPLOOP, no DINT). */
#pragma FUNC_CANNOT_INLINE(gp_scr_post)
#pragma CODE_SECTION(gp_scr_post, ".text")
#pragma FUNCTION_OPTIONS(gp_scr_post, "--opt_for_space=1")
static void gp_scr_post(const ZmFw *t)
{
    uint32_t ev = ZM_U32(t->event);
    if (zm_in_ram(ev) && !(ev & 3u)) ((zm_post_fn)t->post)((void *)(uintptr_t)ev, 0x01u);
}

/* Once per call, first. A long gap since the last call: another patch ran,
 * the arena may have been lent out (our buffers overwritten). */
GP_INLINE(gp_scr_away)
static inline void gp_scr_away(GpScreen *s, uint32_t *info, uint32_t pic, uint32_t now)
{
    if (now - s->last_t > GP_AWAY_CYC) { gp_scr_cover(info, pic); s->phase = GP_IDLE; }
    s->last_t = now;
}

/* Does the picture show? Once per call. t = matched row or 0; calls = the
 * effect's knob-text call counter. */
GP_INLINE(gp_scr_shown)
static inline int gp_scr_shown(GpScreen *s, const ZmFw *t, uint32_t fw, uint32_t own,
                               uint32_t *info, uint32_t pic, uint32_t calls)
{
    if (calls != s->calls) { s->calls = calls; s->kp = GP_KP_HOLD; }
    else if (s->kp) s->kp--;
    if (!t || !zm_visible(t, own)) {
        if (s->gone < GP_GONE && ++s->gone == GP_GONE) gp_scr_cover(info, pic);
        return 0;
    }
    s->gone = 0u;
    if (fw != ZM_FW_G1ON || s->kp == 0u) return 1;
    if (s->since >= GP_KP_GAP) { gp_scr_post(t); s->since = 0u; }
    return 0;
}

GP_INLINE(gp_rle_flush)
static inline void gp_rle_flush(GpScreen *s, uint8_t *out)
{
    if (s->rle_n == 1u) out[s->rle_len++] = (uint8_t)s->rle_cur;
    else if (s->rle_n > 1u) {
        out[s->rle_len++] = (uint8_t)s->rle_cur;
        out[s->rle_len++] = (uint8_t)s->rle_cur;
        out[s->rle_len++] = (uint8_t)(s->rle_n - 2u);
    }
    s->rle_n = 0u;
}

/* The frame is done: encode and show it. */
GP_INLINE(gp_scr_submit)
static inline void gp_scr_submit(GpScreen *s)
{
    s->phase = GP_ENCODE; s->enc_pos = 0u; s->rle_n = 0u; s->rle_len = 0u;
}

/* Once per call. shown = gp_scr_shown(). Returns 1 when a frame was
 * published (or dropped): the effect may draw the next one once phase is
 * GP_IDLE. */
GP_INLINE(gp_scr_service)
static inline int gp_scr_service(GpScreen *s, const ZmFw *t, uint32_t *info, int shown)
{
    if (s->since < GP_KP_GAP) s->since++;
    if (s->phase == GP_ENCODE) {
        uint8_t *out = s->buf[s->back];
        uint32_t i, end = s->enc_pos + GP_ENC_STEP;
        _Pragma("UNROLL(1)")
        for (i = s->enc_pos; i < end; ++i) {
            uint32_t b = s->frame[i];
            if (s->rle_n && b == s->rle_cur && s->rle_n < 257u) { s->rle_n++; continue; }
            gp_rle_flush(s, out);
            s->rle_cur = b; s->rle_n = 1u;
        }
        s->enc_pos = end;
        if (end >= 1024u) {
            gp_rle_flush(s, out);
            while (s->rle_len & 3u) out[s->rle_len++] = 0u;
            s->phase = GP_SHOW;
        }
        return 0;
    }
    if (s->phase == GP_SHOW && s->since >= GP_GAP) {
        s->phase = GP_IDLE;
        if (!shown || !t) return 1;     /* screen changed: drop it */
        if (info[3] == 128u && info[4] == 64u) {
            info[5] = (uint32_t)(uintptr_t)s->buf[s->back];
            s->back ^= 1u;
            gp_scr_post(t);
            s->since = 0u;
        }
        return 1;
    }
    return 0;
}

#endif /* GP_SCREEN_H */
