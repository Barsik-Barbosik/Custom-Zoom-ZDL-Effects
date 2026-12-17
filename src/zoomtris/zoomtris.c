/* ZoomTris: a falling-block game on the effect's screen, played with the
 * guitar (SFX 540, gamepad library: src/common/gamepad).
 *
 * Play: four-cell pieces fall into a well 10 cells wide and 16 high (cells
 * 5 px wide, 4 high, as the screen's pixels are taller than wide; 1 px of
 * each is the gap to the next).
 * A full row clears; every 10 rows the level rises and pieces fall
 * faster. The game ends when a new piece has no room.
 *
 * Controls: a learned note = a button. LEFT / RIGHT move the piece one cell
 * (a held note repeats the move), TURN rotates it clockwise (once per note:
 * it turns again only after a new pick or ZT_REARM frames of silence, so a
 * held note that the tracker briefly loses doesn't turn twice), DOWN held =
 * the piece falls a row every ZT_SOFT frames (a new piece waits for DOWN to be let
 * go first). TURN starts a game and restarts after GAME OVER.
 * The pedal's buttons play too (gp_keys.h, G1on family): the arrow buttons LEFT,
 * RIGHT, DOWN and UP (= TURN). While the game is on screen the OS ignores
 * them; the other buttons stay with the OS. Works on the G1on family (B1Xon);
 * the MS-70CDR / MS-50G / MS-60B tables are untested on a pedal.
 *
 * Sounds: short square-wave blips for move, turn, landing, cleared rows
 * (a longer run for 4 rows or a new level) and GAME OVER, on both channels,
 * written after the tracker has read the input (it never hears them).
 *
 * Knobs: 1-4 Left, Down, Right, Turn: each button's note (E1..G6, "--" =
 * none). Turning one of them also learns it: for ZT_LWIN calls (~4 s) the
 * game listens, and a note held ~0.3 s goes into that knob. 5 Level: the
 * sounds' and the tune's volume (Off, 1..10). 6 Input: Mute = the guitar is
 * muted (only the game sounds), Play = the sounds are added to the guitar. Sens is fixed
 * (ZT_SENS), games start at level 1.
 *
 * Screen: the title (READY: the cover picture, the start note), then the game:
 * a dark well with hollow light cells (the falling piece solid), grey
 * walls, framed SCORE / LINES / LEVEL / NEXT boxes on a light sky. The game
 * runs only while its picture shows (G1on family: the logo page), so it
 * pauses on the knob pages. Effect off = the guitar passes.
 *
 * State at the arena's end (below the last ZT_TOP_FREE bytes), cleared when
 * its magic words don't match; firmware checked once (inverted copy). */
#include <stdint.h>
#include <c6x.h>                        /* TSCL */

#define ZM_STREAM      1
#define ZM_DESC        _Fx_SFX_ZoomTris_Desc
#define ZM_MAGIC       0x5A544C31u      /* "ZTL1" (zmenu needs one; no stream used) */
#define ZM_FLOPPY_FXID 530u             /* zmenu needs it; no Floppy used */
#include "zmenu.h"
#define GPK_CODE 0                      /* the arrow buttons only: no code patch, no cache flush */
#define GPK_MS 1                        /* the arrow tables of the MS-70CDR / MS-50G / MS-60B too (never tried on an MS pedal) */
#include "gamepad.h"
#ifdef ZT_CPUPROBE                      /* load meter (build.py --cpuprobe, never in a release) */
#define CP_FIELD 1                      /* the first Floppy's knob field 1 (13 bits: peak and mean; fields 4-7 are 8 bits) */
#include "cpuprobe.h"
#endif

extern unsigned int _Fx_SFX_ZoomTris_Info[];
extern unsigned int _Fx_SFX_ZoomTris_Pic[];

#pragma CODE_SECTION(Fx_SFX_ZoomTris, ".audio")

#define ZT_MAGIC    0x5A54413Eu         /* "ZTA:"; new value on any state layout change */
#define ZT_FXID     540u
#define ZT_ID       ((7u << 24) | ZT_FXID)  /* own slot record word +4 */
#define ZT_TOP_FREE 512u                /* arena end kept free (midibus port, fxinfo block) */

#define ZT_K_CTRL   0u                  /* knobs, 0-based: "Ctrl": Notes = the guitar plays, Pedal = the pedal's arrow buttons */
#define ZT_K_BIND   1u                  /* 1..4 Left, Right, Down, Turn notes */
#define ZT_K_SOUND  5u                  /* "Level": the sounds' and the tune's volume */
#define ZT_K_MUTE   6u                  /* "Input": Play = the guitar is heard, Mute = only the game sounds */
#define ZT_SOUND_MAX 10u
#define ZT_MUS_N    36u                 /* notes in the tune */
#define ZT_MUS_8TH  1100u               /* calls an eighth note lasts (~0.2 s: quarter = 150) */
#define ZT_BASS_N   61u                 /* bass steps: 60 eighths, then one held 4 eighths with the tune's last note */
#define ZT_MUS_GAP  150u                /* calls of silence at a note's end (separates repeated notes) */
#define ZT_SENS     5u                  /* gate -30 - 5 x 5 = -55 dB */
#define ZT_LWIN     22050u              /* calls a turned note knob listens (~4 s) */

/* Well: 10 x 16 cells. Board row r: bits ZT_SH..ZT_SH + 9 = columns
 * 0..9; the bits below and above are wall, rows ZT_ROWS.. are floor, so one
 * AND tests a piece row against walls, floor and stack. */
#define ZT_COLS     10
#define ZT_ROWS     16
#define ZT_SH       4                   /* column 0's bit */
#define ZT_WALL     0xFFFFC00Fu
#define ZT_FULL     0x00003FF0u
#define ZT_CW       5                   /* cell width, height (px), the last column / row a gap */
#define ZT_CH       4
#define ZT_WX       39                  /* well's first pixel column; walls at 38 and 89 */
#define ZT_RX       96                  /* right panel: the NEXT / GAME OVER boxes' left edge */
#define ZT_SPAWN_X  3
#define ZT_DAS      9u                  /* frames a held move waits before it repeats */
#define ZT_REP      6u                  /* .. then frames per move */
#define ZT_REARM    4u                  /* frames a turn button must be let go to turn again (no new pick) */
#define ZT_CLEAR_T  10u                 /* frames cleared rows take to wipe away (from the centre) */
#define ZT_OVER_T   16u                 /* frames GAME OVER takes to fill the well (a row a frame) */
#define ZT_OVER_E   24u                 /* .. then 8 more for a dark box to grow over the whole screen */
#define ZT_TSHOW    60u                 /* frames the title text shows (2 s), */
#define ZT_TPERIOD  90u                 /* .. in a period of 90 (hidden 1 s) */
#define ZT_BLINK_T  4u                  /* frames a landed piece blinks (hidden at 3 and 2) */
#define ZT_QUIET    11040u              /* calls after a learned note in which notes don't reach the game (~2 s) */

enum { ZT_READY, ZT_PLAY, ZT_CLEAR, ZT_OVER };

/* Emulator bench (build.py --bench; never in a release): the screen counts as shown,
 * scripted button presses play a game; ZT_PART picks the parts that run
 * (1 tracker, 2 game step, 4 drawing + encoding, 8 sound, 16 / 32 past the prelude / the knob loop), ZT_BSTART the start level - 1,
 * ZT_BPRESS 0 = no presses. */
#ifdef ZT_BENCH
#ifndef ZT_PART
#define ZT_PART 63u
#endif
#ifndef ZT_BPRESS
#define ZT_BPRESS 1u
#endif
#ifndef ZT_BSTART
#define ZT_BSTART 0u
#endif
#ifndef ZT_BFILL
#define ZT_BFILL 1u
#endif
#ifndef ZT_BSHOWN
#define ZT_BSHOWN 1
#endif
#define ZT_ON(b) ((ZT_PART) & (b))
#else
#define ZT_ON(b) 1u
#define ZT_BSTART 0u
#endif

/* Sounds: chains of segments in zt_seg (index 0 = none). */
enum { ZT_S_MOVE = 1, ZT_S_TURN = 2, ZT_S_LAND = 3, ZT_S_ROWS = 4, ZT_S_BIG = 7, ZT_S_OVER = 11 };

typedef struct {
    uint32_t magic0;
    uint32_t fwc, fwx;                  /* OS (ZM_FW_*, 0 unknown), inverted copy */
    uint32_t lk[GP_NBIND];              /* note knobs as last seen (+1; 0 = not seen yet) */
    uint32_t lwin;                      /* calls the learning note knob still listens */
    uint32_t qt;                        /* calls left after a learned note without game input */
    float gate;                         /* gate power */
    const struct ZtConst *k;            /* = &zt_c, set every call */
    uint32_t press;                     /* buttons pressed since the last game tick */
    uint32_t kpress, kheld;             /* pedal buttons: pressed since the last tick, held now (GP_* bits) */
    uint32_t pedal;                     /* Ctrl knob: 1 = the pedal's buttons play */
    uint32_t todo, fc;                  /* drawing units still to draw (bit = ZU_*), calls since the last game step */
    uint32_t chk, fin, resub;           /* look for changes after a game step, publish when the units are done, publish again (was off screen) */
    uint32_t dscr, da, db, dd;          /* the frame holds: 0 nothing, 1 title, 2 game; the signature it was drawn from */
    uint32_t dv[4];                     /* score, lines, level, next as drawn */
    uint32_t dr[ZT_ROWS];               /* the board as drawn */
    uint32_t dpos, opos;                /* title: cover bytes read, frame bytes written */
    uint32_t mode, wait;
    uint32_t rnd;                       /* xorshift state */
    uint32_t cur, rot;                  /* piece kind 0..6, rotation 0..3 */
    int32_t x, y;                       /* the piece's 4x4 box: column, row */
    uint32_t fall;                      /* frames since the last row down */
    uint32_t rep;                       /* frames until a held move repeats */
    uint32_t dwait;                     /* DOWN ignored until let go (new piece) */
    uint32_t att;                       /* a pick (attack) since the last game step */
    uint32_t tarm;                      /* turn buttons (GP_A, GP_B) that may turn */
    uint32_t toff[2];                   /* frames A, B have been let go */
    uint32_t sseg, scalls, sprio;       /* sound: segment, calls left in it, priority */
    float sph, sinc, smul, samp, sdec;  /* phase 0..1, step a sample, step x a call, level, level x a call */
    float sgain;                        /* from the Level knob */
    float mph, minc, mrdt, menv, mgain; /* tune: phase 0..1, step a sample (0 = rest), 1 / step, note level, level from the Level knob */
    float bph, binc;                    /* bass: phase, step a sample (0 = end) */
    float kph, kenv, senv, henv;        /* drums: kick phase, kick / snare / hat levels */
    float snp, sns, hnp, hns;           /* drums: snare / hat noise clock phase and held 1-bit sample */
    uint32_t dnz;                       /* drums: noise state */
    uint32_t mpos, mcalls;              /* next note, calls the current one has left */
    uint32_t bpos, bcalls;              /* bass: next eighth (0..63), calls the current one has left */
    uint32_t clr;                       /* rows being cleared (bit r) */
    uint32_t score, lines, level, next; /* (in this order: zt_need) */
    uint32_t ltol;                      /* rows to the next level */
    uint32_t bsh, bt;                   /* landed piece (shape bits), frames it still blinks */
    int32_t bx, by;
    uint32_t rows[ZT_ROWS + 4];         /* board; ZT_ROWS.. = floor */
    GpLearn learn;
    GpKeys keys;
    GpMap map;
    GpPitch pitch;
    GpScreen scr;
#ifdef ZT_CPUPROBE
    CpMeter cp;
#endif
#ifdef ZT_BENCH
    uint32_t bn, bu, bk, bmis, bchk;    /* calls, drawn unit, game steps, oracle: mismatches, checks */
    uint8_t bo[1024];                   /* oracle: the frame before a full redraw */
#endif
    uint32_t magic1;
} ZtState;

/* Knob-text calls (G1on: a knob page is on screen). The only global. */
static volatile uint32_t zt_tcalls = 0;

/* The 7 pieces, 4 rotations each (index + 1 = clockwise): 4x4 boxes, row r
 * in bits 4r..4r + 3, bit c = column c. */
#define ZT_SHAPE_INIT { \
    { 0x00F0, 0x4444, 0x0F00, 0x2222 }, \
    { 0x0066, 0x0066, 0x0066, 0x0066 }, \
    { 0x0072, 0x0262, 0x0270, 0x0232 }, \
    { 0x0036, 0x0462, 0x0360, 0x0231 }, \
    { 0x0063, 0x0264, 0x0630, 0x0132 }, \
    { 0x0071, 0x0226, 0x0470, 0x0322 }, \
    { 0x0074, 0x0622, 0x0170, 0x0223 }, \
}

/* The next piece's box in its first rotation: c0 | c1 << 2 | r0 << 4 | r1 << 6. */
#define ZT_BBOX_INIT { 0x5C, 0x49, 0x48, 0x48, 0x48, 0x48, 0x48 }

/* Frames per row while DOWN is held (at most; faster levels keep their own speed). */
#define ZT_SOFT 3u

/* Frames per row down, level 1..15 (and above). */
#define ZT_SPEED_INIT { 36, 30, 25, 21, 17, 14, 11, 9, 7, 6, 5, 4, 3, 3, 2 }

/* Points per clear of 1..4 rows, times the level. */
#define ZT_PTS_INIT { 10, 30, 60, 100 }

#define ZT_KICK_INIT { 0, -1, 1, -2, 2 }

/* Sound segments: start Hz, pitch x per call (8 samples), calls, level x per
 * call, the next segment (0 = end), priority (a sound starts only if its
 * priority >= the playing one's). */
typedef struct { float hz, mul; uint16_t calls; uint8_t next, prio; float dec; } ZtSeg;
#define ZT_SEG_INIT { \
    { 0.0f,    1.0f,     0u,    0u, 0u, 1.0f },        /* none */ \
    { 1400.0f, 1.0f,     80u,   0u, 0u, 0.97f },       /* 1 move: a click */ \
    { 700.0f,  1.004f,   200u,  0u, 0u, 0.99f },       /* 2 turn: a short rise */ \
    { 220.0f,  0.996f,   300u,  0u, 1u, 0.985f },      /* 3 landed: a thud */ \
    { 660.0f,  1.0f,     400u,  5u, 2u, 0.996f },      /* 4 rows: 3 rising notes */ \
    { 880.0f,  1.0f,     400u,  6u, 2u, 0.996f }, \
    { 1320.0f, 1.0f,     900u,  0u, 2u, 0.997f }, \
    { 523.0f,  1.0f,     350u,  8u, 3u, 0.997f },      /* 7 four rows / new level: 4 notes */ \
    { 659.0f,  1.0f,     350u,  9u, 3u, 0.997f }, \
    { 784.0f,  1.0f,     350u, 10u, 3u, 0.997f }, \
    { 1046.0f, 1.0f,     1200u, 0u, 3u, 0.998f }, \
    { 520.0f,  0.9996f,  4400u, 0u, 3u, 0.9994f },     /* 11 game over: a long fall */ \
}

/* Tune (Korobeiniki, the traditional folk song; part A): a note = pitch << 4 |
 * eighths; pitch 1..8 = A4 B4 C5 D5 E5 F5 G5 A5 (zt_mhz). */
#define ZT_MHZ_INIT { 0.0f, 440.0f / 44100.0f, 493.88f / 44100.0f, 523.25f / 44100.0f, 587.33f / 44100.0f, \
                                 659.25f / 44100.0f, 698.46f / 44100.0f, 783.99f / 44100.0f, 880.0f / 44100.0f }
/* 1 / step, for the band-limited pulse wave. */
#define ZT_MRD_INIT { 0.0f, 44100.0f / 440.0f, 44100.0f / 493.88f, 44100.0f / 523.25f, 44100.0f / 587.33f, \
                                 44100.0f / 659.25f, 44100.0f / 698.46f, 44100.0f / 783.99f, 44100.0f / 880.0f }
/* Bass root of each bar: E2 A2 G#2 A2 D3 C3 G#2 A2 (steps a sample); the triangle alternates it with the octave above. */
#define ZT_BHZ_INIT { 82.41f / 44100.0f, 110.0f / 44100.0f, 103.83f / 44100.0f, 110.0f / 44100.0f, \
                                 146.83f / 44100.0f, 130.81f / 44100.0f, 103.83f / 44100.0f, 110.0f / 44100.0f }
/* Bass fill in the middle (last half of bar 4, eighths 28..31): A2 A2 (held), then B2 C3 up into the D3 of bar 5, x the bar's root. */
#define ZT_BFILL_INIT { 1.0f, 1.0f, 1.1225f, 1.1892f }
#define ZT_MUS_INIT { \
    0x52, 0x21, 0x31, 0x42, 0x31, 0x21,  0x12, 0x11, 0x31, 0x52, 0x41, 0x31, \
    0x23, 0x31, 0x42, 0x52,  0x32, 0x12, 0x14, \
    0x43, 0x61, 0x82, 0x71, 0x61,  0x53, 0x31, 0x52, 0x41, 0x31, \
    0x23, 0x31, 0x42, 0x52,  0x32, 0x12, 0x14, 0 \
}

/* 4x7 digits: row r in bits 27 - 4r .. 24 - 4r, bit 3 of a row = left. */
static const uint32_t zt_dig[10] = { 0x6DDDDD6u, 0x6E6666Fu, 0x6FB36CFu, 0x6B363B6u, 0xBBBF333u, 0xF8E33B6u, 0x6DCEDD6u, 0xF133666u, 0x6DD6DD6u, 0x6BB73B6u };
/* Wide font 4x5: A-Z, 0-9 (26..35), # (36), - (37); row r in bits 19 - 4r .. 16 - 4r, bit 3 of a row = left. */
static const uint32_t zt_f45[38] = { 0x6DFDDu, 0xEDEDEu, 0x6DCD6u, 0xEDDDEu, 0xFCECFu, 0xFCECCu, 0x7CDD7u, 0xDDFDDu, 0xF666Fu, 0x333B6u, 0xDDEDDu, 0xCCCCFu, 0x9FFDDu, 0x9DFFDu, 0x6DDD6u, 0xEDECCu, 0x6DDF7u, 0xEDEDDu, 0xFCF3Fu, 0xF6666u, 0xDDDD6u, 0xDDD66u, 0xDFFF9u, 0xDD6DDu, 0xDD666u, 0xF36CFu, 0xFBBBFu, 0x6E66Fu, 0xF3FCFu, 0xF373Fu, 0xBBF33u, 0xFCF3Fu, 0xFCFDFu, 0xF3366u, 0xFBFBFu, 0xFBF3Fu, 0x9F9F9u, 0x00F00u };
#define ZT_STARS    29u                 /* dots of the sky */
/* Sky: single dark dots (x, y) on the light background, in the bands above and below the boxes. */
static const uint8_t zt_stars[29][2] = { { 8, 1 }, { 24, 2 }, { 125, 2 }, { 106, 3 }, { 114, 3 }, { 4, 4 }, { 18, 4 }, { 15, 5 }, { 98, 5 }, { 28, 7 }, { 121, 7 }, { 102, 8 }, { 109, 8 }, { 21, 9 }, { 10, 10 }, { 14, 53 }, { 105, 53 }, { 28, 55 }, { 20, 56 }, { 111, 56 }, { 9, 57 }, { 119, 57 }, { 96, 58 }, { 4, 59 }, { 101, 59 }, { 16, 60 }, { 25, 60 }, { 123, 60 }, { 109, 62 } };
static const uint32_t zt_pw[5] ={ 10000u, 1000u, 100u, 10u, 1u };

/* Bindings (= note knobs 2-5): LEFT, RIGHT, DOWN, TURN (GP_A). */
#define ZT_B_TURN 3u
#define ZT_BTN_INIT { GP_LEFT, GP_RIGHT, GP_DOWN, GP_A }


/* The tables above in one struct, reached through st->k (set every call): a load
 * from the state instead of an address (and its relocations) at each use. */
struct ZtConst {
    uint16_t shape[7][4];
    uint8_t bbox[7];
    uint8_t speed[15];
    uint8_t pts[4];
    int8_t kick[5];
    ZtSeg seg[12];
    float mhz[9];
    float mrd[9];
    float bhz[8];
    float bfill[4];
    uint8_t mus[ZT_MUS_N + 1];
    uint8_t btn[GP_NBIND];
};
static const struct ZtConst zt_c = { ZT_SHAPE_INIT, ZT_BBOX_INIT, ZT_SPEED_INIT, ZT_PTS_INIT, ZT_KICK_INIT, ZT_SEG_INIT, ZT_MHZ_INIT, ZT_MRD_INIT, ZT_BHZ_INIT, ZT_BFILL_INIT, ZT_MUS_INIT, ZT_BTN_INIT };
#define zt_shape (st->k->shape)
#define zt_bbox (st->k->bbox)
#define zt_speed (st->k->speed)
#define zt_pts (st->k->pts)
#define zt_kick (st->k->kick)
#define zt_seg (st->k->seg)
#define zt_mhz (st->k->mhz)
#define zt_mrd (st->k->mrd)
#define zt_bhz (st->k->bhz)
#define zt_bfill (st->k->bfill)
#define zt_mus (st->k->mus)
#define zt_btn (st->k->btn)

/* ------------------------------------------------------------ text (one copy each) */

/* gp_note_name, one copy (the title text and the note knobs). */
#pragma FUNC_CANNOT_INLINE(zt_note_name)
#pragma CODE_SECTION(zt_note_name, ".text")
static int zt_note_name(uint32_t note, char *s)
{
    return gp_note_name(note, s);
}


/* Box x0..x1, y0..y1: v = 1 dark, 0 light, 2 invert. */
#pragma FUNC_CANNOT_INLINE(zt_fill)
#pragma CODE_SECTION(zt_fill, ".text")
static void zt_fill(GpScreen *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t v)
{
    gp_fill(s, x0, y0, x1, y1, v);
}

/* A framed box: light inside, the frame 1 px above and below and 2 px at the
 * sides (the corner pixels left out), a light outline around it (2 px at the
 * sides, 1 px above and below). */
#pragma FUNC_CANNOT_INLINE(zt_panelq)
#pragma CODE_SECTION(zt_panelq, ".text")
static void zt_panelq(GpScreen *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    zt_fill(s, x0 - 2, y0 - 1, x1 + 2, y1 + 1, 0);
    zt_fill(s, x0, y0, x1, y1, 1);
    zt_fill(s, x0 - 1, y0 + 1, x1 + 1, y1 - 1, 1);
    zt_fill(s, x0 + 1, y0 + 1, x1 - 1, y1 - 1, 0);
}

/* A glyph of 4 columns and `rows` rows (row r in bits 4 * rows - 1 - 4r .. - 3, bit 3 of a row = left). */
#pragma FUNC_CANNOT_INLINE(zt_glyph)
#pragma CODE_SECTION(zt_glyph, ".text")
static void zt_glyph(GpScreen *s, int32_t x, int32_t y, uint32_t g, int32_t rows, int32_t ink)
{
    int32_t r, q;
    _Pragma("UNROLL(1)")
    for (r = 0; r < rows; r++)
        _Pragma("UNROLL(1)")
        for (q = 0; q < 4; q++)
            if (g >> (4 * rows - 1 - 4 * r - q) & 1u) gp_px(s, x + q, y + r, ink);
}

/* v in 4x7 digits (5 px apart, no leading zeros, at most 99999), centred
 * on column cx. */
#pragma FUNC_CANNOT_INLINE(zt_big)
#pragma CODE_SECTION(zt_big, ".text")
static void zt_big(GpScreen *s, int32_t cx, int32_t y, uint32_t v, int32_t ink)
{
    uint32_t i, d, lead = 1u, n = 5u;
    int32_t x;
    if (v > 99999u) v = 99999u;
    _Pragma("UNROLL(1)")
    while (n > 1u && v < zt_pw[5u - n]) n--;               /* digits */
    x = cx - (int32_t)((5u * n - 1u) >> 1);
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 5u; i++) {
        d = 0u;
        _Pragma("UNROLL(1)")
        while (v >= zt_pw[i]) { v -= zt_pw[i]; d++; }
        if (d || i == 4u) lead = 0u;
        if (lead) continue;
        zt_glyph(s, x, y, zt_dig[d], 7, ink);
        x += 5;
    }
}

/* The sky: a light frame with the dots of zt_stars. */
#pragma FUNC_CANNOT_INLINE(zt_sky)
#pragma CODE_SECTION(zt_sky, ".text")
static void zt_sky(GpScreen *s)
{
    uint32_t i;
    gp_clear(s);
    _Pragma("UNROLL(1)")
    for (i = 0u; i < ZT_STARS; i++) gp_px(s, zt_stars[i][0], zt_stars[i][1], 1);
}

/* Text in the 4x5 panel font (zt_f45) at 2x (letters A-Z, 10 px apart), each pixel's 2x2
 * block grown by g on every side, filled with v: grown 2 light, then grown
 * 1 dark, then 0 light = light letters, a dark outline, a light halo. */
#pragma FUNC_CANNOT_INLINE(zt_bigtext)
#pragma CODE_SECTION(zt_bigtext, ".text")
static void zt_bigtext(GpScreen *s, int32_t x, int32_t y, const char *t, int32_t g, int32_t v)
{
    uint32_t gl;
    int32_t r, q, px, py;
    _Pragma("UNROLL(1)")
    for (; *t; t++, x += 10) {
        gl = zt_f45[(uint32_t)(*t - 'A')];
        _Pragma("UNROLL(1)")
        for (r = 0; r < 5; r++)
            _Pragma("UNROLL(1)")
            for (q = 0; q < 4; q++)
                if (gl >> (19 - 4 * r - q) & 1u) {
                    px = x + 2 * q;
                    py = y + 2 * r;
                    zt_fill(s, px - g, py - g, px + 1 + g, py + 1 + g, v);
                }
    }
}

/* One character in the wide font (zt_f45, 4 x 5), 5 px apart; a space or an
 * unknown character leaves a gap. Returns the next x. */
#pragma FUNC_CANNOT_INLINE(zt_wc)
#pragma CODE_SECTION(zt_wc, ".text")
static int32_t zt_wc(GpScreen *s, int32_t x, int32_t y, char c)
{
    uint32_t i;
    i = (c >= 'A' && c <= 'Z') ? (uint32_t)(c - 'A')
      : (c >= '0' && c <= '9') ? (uint32_t)(c - '0') + 26u
      : c == '#' ? 36u : c == '-' ? 37u : 38u;
    if (i < 38u) zt_glyph(s, x, y, zt_f45[i], 5, 1);
    return x + 5;
}

#pragma FUNC_CANNOT_INLINE(zt_wstr)
#pragma CODE_SECTION(zt_wstr, ".text")
static int32_t zt_wstr(GpScreen *s, int32_t x, int32_t y, const char *t)
{
    _Pragma("UNROLL(1)")
    for (; *t; t++) x = zt_wc(s, x, y, *t);
    return x;
}

/* Wide text centred on column cx. */
#pragma FUNC_CANNOT_INLINE(zt_strc)
#pragma CODE_SECTION(zt_strc, ".text")
static void zt_strc(GpScreen *s, int32_t cx, int32_t y, const char *t)
{
    uint32_t n = 0u;
    _Pragma("UNROLL(1)")
    while (t[n]) n++;
    zt_wstr(s, cx - (int32_t)((5u * n - 1u) >> 1), y, t);
}

/* "PLAY <note>" + tail, in the wide font, centred on column 64 at row y; part 1 =
 * the framed light panel behind it (the text stays readable over the cover),
 * part 2 = the text. */
#pragma FUNC_CANNOT_INLINE(zt_play)
#pragma CODE_SECTION(zt_play, ".text")
static void zt_play(ZtState *st, int32_t y, const char *tail, uint32_t part)
{
    GpScreen *s = &st->scr;
    uint32_t pl = st->pedal ? 6u : 5u, n, m = 0u;   /* "PRESS UP" / "PLAY <note>" */
    int32_t x;
    if (st->pedal) { s->txt[0] = 'U'; s->txt[1] = 'P'; s->txt[2] = 0; n = 2u; }
    else n = (uint32_t)zt_note_name(st->map.b[ZT_B_TURN].note, s->txt);
    _Pragma("UNROLL(1)")
    while (tail[m]) m++;
    x = 64 - (int32_t)((5u * (pl + n + m) - 1u) >> 1);
    if (part == 1u) {
        int32_t xe = x + (int32_t)(5u * (pl + n + m)) + 1;
        zt_panelq(s, x - 3, y - 3, xe, y + 7);
        _Pragma("UNROLL(1)")
        for (n = 0u; n < 4u; n++)               /* a dark dot in each corner of the light background: rounded */
            gp_px(s, (n & 1u) ? xe + 2 : x - 5, (n & 2u) ? y + 8 : y - 4, 1);
        return;
    }
    x = zt_wstr(s, x, y, st->pedal ? "PRESS " : "PLAY ");
    x = zt_wstr(s, x, y, s->txt);
    zt_wstr(s, x, y, tail);
}

/* ------------------------------------------------------------ game */

/* Start sound segment i (0 = stop). */
GP_INLINE(zt_seg_start)
static inline void zt_seg_start(ZtState *st, uint32_t i)
{
    const ZtSeg *g = &zt_seg[i];
    st->sseg = i;
    st->scalls = g->calls;
    st->sprio = g->prio;
    st->sinc = g->hz * (1.0f / 44100.0f);
    st->smul = g->mul;
    st->sdec = g->dec;
    st->samp = 1.0f;
}

/* Play sound i unless a more important one is playing. */
#pragma FUNC_CANNOT_INLINE(zt_sound)
#pragma CODE_SECTION(zt_sound, ".text")
static void zt_sound(ZtState *st, uint32_t i)
{
    if (st->scalls && zt_seg[i].prio < st->sprio) return;
    zt_seg_start(st, i);
}

/* Band-limit correction of a pulse edge (PolyBLEP): t = phase since the edge, dt = step, rdt = 1 / step. */
GP_INLINE(zt_blep)
static inline float zt_blep(float t, float dt, float rdt)
{
    float x = t * rdt, y = (t - 1.0f) * rdt;    /* both edges' terms, picked by 0 / 1 (no branch: the loop pipelines) */
    return (float)(t < dt) * (x + x - x * x - 1.0f) + (float)(t > 1.0f - dt) * (y * y + y + y + 1.0f);
}

/* A piece kind 0..6. */
GP_INLINE(zt_rand)
static inline uint32_t zt_rand(ZtState *st)
{
    uint32_t r = st->rnd;
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    st->rnd = r;
    return ((r >> 16) * 7u) >> 16;
}

/* Does shape `sh` fit with its box at column x, row y? */
#pragma FUNC_CANNOT_INLINE(zt_fits)
#pragma CODE_SECTION(zt_fits, ".text")
static uint32_t zt_fits(const ZtState *st, uint32_t sh, int32_t x, int32_t y)
{
    uint32_t r, nib;
    if (y < 0 || y > ZT_ROWS) return 0u;
    _Pragma("UNROLL(1)")
    for (r = 0u; r < 4u; r++) {
        nib = sh >> (4u * r) & 0xFu;
        if (!nib) continue;
        if (x + ZT_SH < 0) return 0u;
        if (st->rows[(uint32_t)y + r] & (nib << (uint32_t)(x + ZT_SH))) return 0u;
    }
    return 1u;
}

/* The next piece into the well; no room = GAME OVER. */
#pragma FUNC_CANNOT_INLINE(zt_spawn)
#pragma CODE_SECTION(zt_spawn, ".text")
static void zt_spawn(ZtState *st)
{
    uint32_t n;
    st->cur = st->next;
    n = zt_rand(st);
    if (n == st->cur) n = zt_rand(st);  /* fewer repeats */
    st->next = n;
    st->rot = 0u;
    st->x = ZT_SPAWN_X;
    st->y = 0;
    st->fall = 0u;
    st->dwait = 1u;
    if (zt_fits(st, zt_shape[st->cur][0], st->x, st->y)) st->mode = ZT_PLAY;
    else {
        st->mode = ZT_OVER;
        st->wait = 0u;                  /* the well fills from the bottom */
        zt_sound(st, ZT_S_OVER);
    }
}

/* Empty well, the start level from the knob, the READY screen. */
#pragma FUNC_CANNOT_INLINE(zt_new_game)
#pragma CODE_SECTION(zt_new_game, ".text")
static void zt_new_game(ZtState *st, uint32_t level)
{
    volatile uint32_t *w = st->rows;
    uint32_t r;
    _Pragma("UNROLL(1)")
    for (r = 0u; r < ZT_ROWS + 4u; r++) w[r] = r < ZT_ROWS ? ZT_WALL : 0xFFFFFFFFu;
    st->score = 0u;
    st->lines = 0u;
    st->level = level + 1u;
    st->ltol = 10u;
    st->clr = 0u;
    st->mode = ZT_READY;
}

/* Rotate by d (1 clockwise, 3 counter-clockwise); slides up to 2 cells
 * sideways when the turn hits a wall or the stack. */
#pragma FUNC_CANNOT_INLINE(zt_rotate)
#pragma CODE_SECTION(zt_rotate, ".text")
static void zt_rotate(ZtState *st, uint32_t d)
{
    uint32_t nr = (st->rot + d) & 3u, sh = zt_shape[st->cur][nr], i;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 5u; i++)
        if (zt_fits(st, sh, st->x + zt_kick[i], st->y)) {
            st->x += zt_kick[i];
            st->rot = nr;
            zt_sound(st, ZT_S_TURN);
            return;
        }
}

/* The piece into the board; full rows start the clear. */
#pragma FUNC_CANNOT_INLINE(zt_lock)
#pragma CODE_SECTION(zt_lock, ".text")
static void zt_lock(ZtState *st)
{
    uint32_t sh = zt_shape[st->cur][st->rot], r, nib, n = 0u, clr = 0u, row, snd;
    _Pragma("UNROLL(1)")
    for (r = 0u; r < 4u; r++) {
        nib = sh >> (4u * r) & 0xFu;
        if (nib) st->rows[(uint32_t)st->y + r] |= nib << (uint32_t)(st->x + ZT_SH);
    }
    _Pragma("UNROLL(1)")
    for (r = 0u; r < ZT_ROWS; r++)
        if ((st->rows[r] & ZT_FULL) == ZT_FULL) { clr |= 1u << r; n++; }
    if (!n) {
        st->bsh = sh;                   /* the landed piece blinks once */
        st->bx = st->x;
        st->by = st->y;
        st->bt = ZT_BLINK_T;
        zt_sound(st, ZT_S_LAND);
        zt_spawn(st);
        return;
    }
    if (n > 4u) n = 4u;
    st->score += (uint32_t)zt_pts[n - 1u] * st->level;
    st->lines += n;
    snd = n == 4u ? ZT_S_BIG : ZT_S_ROWS;
    _Pragma("UNROLL(1)")
    for (row = 0u; row < n; row++)
        if (--st->ltol == 0u) { st->ltol = 10u; st->level++; snd = ZT_S_BIG; }
    zt_sound(st, snd);
    st->clr = clr;
    st->wait = ZT_CLEAR_T;
    st->mode = ZT_CLEAR;
}

/* Cleared rows out, the rows above move down. */
#pragma FUNC_CANNOT_INLINE(zt_collapse)
#pragma CODE_SECTION(zt_collapse, ".text")
static void zt_collapse(ZtState *st)
{
    volatile uint32_t *w = st->rows;
    int32_t src, dst = ZT_ROWS - 1;
    _Pragma("UNROLL(1)")
    for (src = ZT_ROWS - 1; src >= 0; src--)
        if (!(st->clr >> src & 1u)) w[dst--] = w[src];
    _Pragma("UNROLL(1)")
    for (; dst >= 0; dst--) w[dst] = ZT_WALL;
    st->clr = 0u;
}

/* One sideways step if it fits. */
#pragma FUNC_CANNOT_INLINE(zt_move)
#pragma CODE_SECTION(zt_move, ".text")
static void zt_move(ZtState *st, int32_t d)
{
    if (zt_fits(st, zt_shape[st->cur][st->rot], st->x + d, st->y)) { st->x += d; zt_sound(st, ZT_S_MOVE); }
}

/* The pedal's buttons as game buttons: LEFT, RIGHT, DOWN; UP = TURN (GP_A). */
GP_INLINE(zt_keymap)
static inline uint32_t zt_keymap(uint32_t m)
{
    return ((m >> 6) & 1u) * GP_LEFT | ((m >> 7) & 1u) * GP_RIGHT | ((m >> 4) & 1u) * GP_DOWN | ((m >> 5) & 1u) * GP_A;
}

/* One game step per frame (~30 a second). */
#pragma FUNC_CANNOT_INLINE(zt_tick)
#pragma CODE_SECTION(zt_tick, ".text")
static void zt_tick(ZtState *st, uint32_t start, uint32_t now)
{
    uint32_t held = st->map.held | st->kheld, press = st->press, kp = st->kpress, lv, down, b, bit;
    st->press = 0u;
    st->kpress = 0u;
#ifdef ZT_BENCH
    if (ZT_BFILL && st->mode == ZT_PLAY) {      /* 1: a full row now and then (the next landing clears it); 2: rows with a gap pile up (game over) */
        st->bk++;
        if (ZT_BFILL == 1u) { if (!(st->bk & 15u)) st->rows[ZT_ROWS - 1] = ZT_WALL | ZT_FULL; }
        else if (!(st->bk & 7u)) { b = st->bk >> 3 & 15u; st->rows[ZT_ROWS - 1u - b] = ZT_WALL | (ZT_FULL & ~(1u << (4u + (b & 7u)))); }
    }
#endif
    if (st->bt) st->bt--;
    if (st->mode == ZT_READY && ++st->wait >= ZT_TPERIOD) st->wait = 0u;   /* the title text blinks */
    if (st->mode == ZT_OVER && st->wait < ZT_OVER_E) st->wait++;
    if (st->att) { st->att = 0u; st->tarm = GP_A | GP_B; }     /* a new pick re-arms the turns */
    _Pragma("UNROLL(1)")
    for (b = 0u; b < 2u; b++) {         /* .. and so does a short silence */
        bit = GP_A << b;
        if (held & bit) st->toff[b] = 0u;
        else if (++st->toff[b] >= ZT_REARM) { st->toff[b] = ZT_REARM; st->tarm |= bit; }
    }
    if (st->mode == ZT_READY || st->mode == ZT_OVER) {
        if ((press | kp) & GP_A) {
            if (st->mode == ZT_OVER) zt_new_game(st, start);
            st->rnd ^= now | 1u;        /* the moment A was played: a new sequence */
            if (!st->rnd) st->rnd = 0x9E3779B9u;
            st->next = zt_rand(st);
            zt_spawn(st);
        }
        return;
    }
    if (st->mode == ZT_CLEAR) {
        if (st->wait) st->wait--;
        else { zt_collapse(st); zt_spawn(st); }
        return;
    }
    press &= ~(GP_A | GP_B) | st->tarm; /* a turn once per note */
    st->tarm &= ~press;
    press |= kp;                        /* a button turns every time */
    if (press & GP_A) zt_rotate(st, 1u);
    if (press & (GP_LEFT | GP_RIGHT)) {
        zt_move(st, (press & GP_LEFT) ? -1 : 1);
        st->rep = ZT_DAS;
    } else if (held & (GP_LEFT | GP_RIGHT)) {
        if (st->rep) st->rep--;
        else {
            zt_move(st, (held & GP_LEFT) ? -1 : 1);
            st->rep = ZT_REP;
        }
    }
    if (!(held & GP_DOWN)) st->dwait = 0u;
    down = (held & GP_DOWN) && !st->dwait;
    lv = st->level > 15u ? 15u : st->level;
    lv = zt_speed[lv - 1u];
    if (down && lv > ZT_SOFT) lv = ZT_SOFT;     /* DOWN: a row every few frames, not every frame */
    if (++st->fall >= lv) {
        st->fall = 0u;
        if (zt_fits(st, zt_shape[st->cur][st->rot], st->x, st->y + 1)) {
            st->y++;
            if (down) st->score++;      /* 1 point a row pushed down */
        } else {
            zt_lock(st);
        }
    }
}

/* ------------------------------------------------------------ screens */

/* Rows a 4x4 shape covers in board column c (shape box at column x, row y). */
GP_INLINE(zt_colmask)
static inline uint32_t zt_colmask(uint32_t sh, int32_t d, int32_t y)
{
    uint32_t r, m = 0u;
    if (d < 0 || d > 3) return 0u;
    _Pragma("UNROLL(1)")
    for (r = 0u; r < 4u; r++)
        if (sh >> (4u * r + (uint32_t)d) & 1u) m |= 1u << ((uint32_t)y + r);
    return m;
}

/* Board columns c0..c1 straight into the frame bytes. The well is dark;
 * each cell column is 5 pixel columns (outer, middle, middle, outer, gap),
 * each cell 4 rows (3 + a gap row); a column's 64 pixels are built as two
 * words of light pixels first (8 cells a word), then written inverted.
 * Stack cells: a light frame (hollow), the falling piece: solid light.
 * Cleared rows wipe away from the centre, GAME OVER fills the well with
 * stack-style cells from the bottom, a landed piece blinks once. */
#pragma FUNC_CANNOT_INLINE(zt_draw_cols)
#pragma CODE_SECTION(zt_draw_cols, ".text")
static void zt_draw_cols(ZtState *st, int32_t c0, int32_t c1)
{
    volatile uint8_t *f = st->scr.frame;
    uint32_t sh = zt_shape[st->cur][st->rot], hide, full, cover = 0u, sm, r, y0, vo, vm;
    uint32_t olo, ohi, mlo, mhi, b, px, dist;
    int32_t c;
    if (st->mode == ZT_OVER && st->wait)
        cover = (0xFFFFu << (ZT_ROWS - (st->wait > ZT_OVER_T ? ZT_OVER_T : st->wait))) & 0xFFFFu;
    _Pragma("UNROLL(1)")
    for (c = c0; c <= c1; c++) {
        full = 0u;
        hide = 0u;
        if (st->mode == ZT_PLAY) {
            full |= zt_colmask(sh, c - st->x, st->y);
            if (st->bt & 2u) hide = zt_colmask(st->bsh, c - st->bx, st->by);
        }
        dist = c < 5 ? (uint32_t)(4 - c) : (uint32_t)(c - 5);
        if (st->mode == ZT_CLEAR && 2u * dist < ZT_CLEAR_T - st->wait) hide |= st->clr;
        olo = ohi = mlo = mhi = 0u;
        _Pragma("UNROLL(1)")
        for (r = 0u, y0 = 0u; r < ZT_ROWS; r++, y0 += ZT_CH) {
            sm = ((st->rows[r] >> (uint32_t)(c + ZT_SH) & 1u) && !(hide >> r & 1u)) || (cover >> r & 1u);
            if (full >> r & 1u) { vo = 7u; vm = 7u; }
            else if (sm) { vo = 7u; vm = 5u; }
            else continue;
            if (y0 < 32u) { olo |= vo << y0; mlo |= vm << y0; }
            else { ohi |= vo << (y0 - 32u); mhi |= vm << (y0 - 32u); }
        }
        px = (uint32_t)(ZT_WX + ZT_CW * c);
        _Pragma("UNROLL(1)")
        for (b = 0u; b < 8u; b++) {
            uint32_t o = ~(b < 4u ? olo >> (8u * b) : ohi >> (8u * (b - 4u))) & 0xFFu;
            uint32_t m = ~(b < 4u ? mlo >> (8u * b) : mhi >> (8u * (b - 4u))) & 0xFFu;
            f[b * GP_W + px] = (uint8_t)o;
            f[b * GP_W + px + 1u] = (uint8_t)m;
            f[b * GP_W + px + 2u] = (uint8_t)m;
            f[b * GP_W + px + 3u] = (uint8_t)o;
            f[b * GP_W + px + 4u] = 0xFFu;
        }
    }
}

/* Drawing units: one per call, in this order (bit = unit). The frame keeps its
 * pixels between frames, so after a change only the units that show it are
 * drawn again (zt_need), and a frame that changed nothing is not drawn,
 * encoded or published at all. */
enum { ZU_BG, ZU_PSCORE, ZU_PLINES, ZU_PLEVEL, ZU_PNEXT, ZU_SCORE, ZU_LINES, ZU_LEVEL, ZU_NEXT, ZU_COLS0, ZU_COLS1,
       ZU_OBOX, ZU_OGAME, ZU_OOVER, ZU_OPLAY, ZU_T0, ZU_T1, ZU_T2, ZU_T3, ZU_N };
#define ZU_GAME ((1u << ZU_OBOX) - 1u)  /* the whole game screen: background .. the last columns */
#define ZU_TITLE (15u << ZU_T0)

/* Title (READY): the cover picture (screen.png) decoded into the frame, in
 * 2 units of 512 frame bytes (its RLE: a byte, or a pair of equal bytes and
 * the extra repeats), then "PLAY <note>" / "TO START" in its box, 2 units (blinking, 2 s on, 1 s off). */
#pragma FUNC_CANNOT_INLINE(zt_draw_title)
#pragma CODE_SECTION(zt_draw_title, ".text")
static void zt_draw_title(ZtState *st, uint32_t part)
{
    GpScreen *s = &st->scr;
    volatile uint8_t *f = s->frame;
    const volatile uint8_t *in = (const volatile uint8_t *)_Fx_SFX_ZoomTris_Pic;
    uint32_t o, d, b, n, lim;
    if (part <= 1u) {
        if (part == 0u) { st->opos = 0u; st->dpos = 0u; }
        o = st->opos;
        d = st->dpos;
        lim = part == 0u ? 512u : 1024u;        /* a run may cross 512: part 1 must not aim past 1024 */
        _Pragma("UNROLL(1)")
        while (o < lim) {
            b = in[d++];
            n = 1u;
            if (in[d] == b) { n = (uint32_t)in[d + 1u] + 2u; d += 2u; }
            _Pragma("UNROLL(1)")
            while (n-- && o < 1024u) f[o++] = (uint8_t)b;
        }
        st->opos = o;
        st->dpos = d;
        return;
    }
    if (st->wait >= ZT_TSHOW) return;                      /* hidden half of the blink */
    zt_play(st, 32, " TO START", part - 1u);
}

/* Unit u of the game screen: the background and walls, the framed boxes
 * (SCORE / LINES on the left, LEVEL / NEXT on the right, all 22 px high, y 9..54: clear of
 * the firmware's markers, edited: top, arrow: bottom right), their numbers and the next
 * piece, the well in two halves; GAME OVER: a dark box growing from the
 * well's middle (the well is full of solid cells by then), light letters
 * on it, the start note below. */
#pragma FUNC_CANNOT_INLINE(zt_draw_unit)
#pragma CODE_SECTION(zt_draw_unit, ".text")
static void zt_draw_unit(ZtState *st, uint32_t u)
{
    GpScreen *s = &st->scr;
    volatile uint8_t *f = s->frame;
    uint32_t sh, r, c, b, v, x, c0, c1, r0, r1;
    if (u >= ZU_T0) { zt_draw_title(st, u - ZU_T0); return; }
    if (u == ZU_BG) {
        zt_sky(s);
        _Pragma("UNROLL(1)")
        for (x = ZT_WX - 6; x <= ZT_WX + ZT_COLS * ZT_CW + 5; x++) {
            if (x == ZT_WX) x = ZT_WX + ZT_COLS * ZT_CW;      /* skip the well */
            v = (x == ZT_WX - 6 || x == ZT_WX + ZT_COLS * ZT_CW + 5) ? 0x00u      /* light line to the dots */
              : (x == ZT_WX - 5 || x == ZT_WX - 1 || x == ZT_WX + ZT_COLS * ZT_CW ||
                 x == ZT_WX + ZT_COLS * ZT_CW + 4) ? 0xFFu                      /* dark edges */
              : (x & 1u) ? 0xAAu : 0x55u;                                       /* checker */
            _Pragma("UNROLL(1)")
            for (b = 0u; b < 8u; b++) f[b * GP_W + x] = (uint8_t)v;
        }
        return;
    }
    if (u <= ZU_NEXT) {                 /* the four boxes (30 x 19): SCORE, LINES left, LEVEL, NEXT right; then their numbers / the piece */
        b = (u - ZU_PSCORE) & 3u;       /* box 0..3 */
        x = b < 2u ? 2u : ZT_RX;
        r = ((b ^ b >> 1) & 1u) ? 33u : 12u;    /* top y 12: clear of the EDITED marker */
        if (u < ZU_SCORE) {
            zt_panelq(s, (int32_t)x, (int32_t)r, (int32_t)x + 29, (int32_t)r + 18);
            zt_strc(s, (int32_t)x + 15, (int32_t)r + 2, &"SCORE\0LINES\0LEVEL\0NEXT"[6u * b]);
            return;
        }
        zt_fill(s, (int32_t)x + 3, (int32_t)r + 8, (int32_t)x + 26, (int32_t)r + 16, 1);   /* dark number patch, 24 x 9 */
        if (u < ZU_NEXT) {
            zt_big(s, (int32_t)x + 15, (int32_t)r + 9, (&st->score)[b], 0);
            return;
        }
        sh = zt_shape[st->next][0];
        v = zt_bbox[st->next];          /* the piece's columns c0..c1, rows r0..r1 */
        c0 = v & 3u;
        c1 = v >> 2 & 3u;
        r0 = v >> 4 & 3u;
        r1 = v >> 6;
        x = ZT_RX + 3 + ((24u - (ZT_CW * (c1 - c0 + 1u) - 1u)) >> 1);
        v = 20u + ((9u - (ZT_CH * (r1 - r0 + 1u) - 1u)) >> 1);
        _Pragma("UNROLL(1)")
        for (r = r0; r <= r1; r++)
            _Pragma("UNROLL(1)")
            for (c = c0; c <= c1; c++)
                if (sh >> (4u * r + c) & 1u)
                    zt_fill(s, (int32_t)(x + ZT_CW * (c - c0)), (int32_t)(v + ZT_CH * (r - r0)),
                            (int32_t)(x + ZT_CW * (c - c0) + 3u), (int32_t)(v + ZT_CH * (r - r0) + 2u), 0);
        return;
    }
    if (u == ZU_COLS0) { zt_draw_cols(st, 0, 4); return; }
    if (u == ZU_COLS1) { zt_draw_cols(st, 5, ZT_COLS - 1); return; }
    if (u == ZU_OBOX) {                 /* at the end 39..88, the walls stay */
        b = st->wait - ZT_OVER_T;
        zt_fill(s, 64 - 3 * (int32_t)b - 1, 32 - 4 * (int32_t)b, 63 + 3 * (int32_t)b + 1, 31 + 4 * (int32_t)b, 1);
        return;
    }
    if (u <= ZU_OOVER) {
        b = u - ZU_OGAME;
        zt_bigtext(s, 45, b ? 29 : 15, b ? "OVER" : "GAME", 0, 0);
        return;
    }
    zt_fill(s, 42, 41, 86, 51, 0);      /* the start note below (the group y 13..50: the screen's middle) */
    zt_play(st, 44, "", 2u);
}

/* What has to be drawn again (bit mask of units) since the frame was last
 * drawn; the frame's record (d* fields) is brought up to date. */
#pragma FUNC_CANNOT_INLINE(zt_need)
#pragma CODE_SECTION(zt_need, ".text")
static uint32_t zt_need(ZtState *st)
{
    volatile uint32_t *w = st->dr;
    uint32_t m = 0u, a, b, d, i, r, play = st->mode == ZT_PLAY;
    if (st->mode == ZT_READY) {                        /* title: again when the blink or the start note changes */
        a = (uint32_t)(st->wait >= ZT_TSHOW) | (uint32_t)st->map.b[ZT_B_TURN].note << 1 | st->pedal << 9;
        if (st->dscr != 1u || st->da != a) m = ZU_TITLE;
        st->dscr = 1u;
        st->da = a;
        return m;
    }
    if (st->dscr != 2u) m = ZU_GAME;    /* from the title (or nothing): everything */
    st->dscr = 2u;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 4u; i++) {         /* score, lines, level, next: units ZU_SCORE.. */
        if (m || st->dv[i] != (&st->score)[i]) m |= 1u << (ZU_SCORE + i);
        st->dv[i] = (&st->score)[i];
    }
    /* the well: the piece, the blinking landed piece, the clearing rows, the end animation */
    a = st->mode | (play ? (st->cur | st->rot << 3 | (uint32_t)(st->x + 8) << 5 | (uint32_t)st->y << 10) << 3 : 0u);
    b = (play && (st->bt & 2u)) ? (st->bsh | (uint32_t)(st->bx + 8) << 16 | (uint32_t)st->by << 21) : 0u;
    d = st->mode == ZT_CLEAR ? (st->clr | st->wait << 16) : st->mode == ZT_OVER ? st->wait : 0u;
    r = (st->da != a) | (st->db != b) | (st->dd != d);
    _Pragma("UNROLL(1)")
    for (i = 0u; i < ZT_ROWS; i++) { r |= w[i] != st->rows[i]; w[i] = st->rows[i]; }
    st->da = a;
    st->db = b;
    st->dd = d;
    if (r) {
        m |= (1u << ZU_COLS0) | (1u << ZU_COLS1);
        if (st->mode == ZT_OVER) {
            if (st->wait >= ZT_OVER_T) m |= 1u << ZU_OBOX;
            if (st->wait >= ZT_OVER_E) m |= 7u << ZU_OGAME;
        }
    }
    return m;
}

/* ------------------------------------------------------------ settings */

/* Own knob k shows / holds v: the patch rows (saved with the patch; unknown
 * OS: none) and params[] (read right away). */
GP_INLINE(zt_knob_set)
static inline void zt_knob_set(const ZmFw *t, uint32_t slot, float *params, uint32_t k, uint32_t v)
{
    if (t) zm_set_col(t, slot, 2u + k, v);
    params[5u + k] = (float)v * 0.01f;
}

/* ------------------------------------------------------------ audio */

#if defined(ZT_CPUPROBE) && !defined(ZT_BENCH)
#pragma FUNC_CANNOT_INLINE(zt_run)
#pragma CODE_SECTION(zt_run, ".text")
static void zt_run(unsigned int *ctx);

/* The call's cycles into the meter (cpuprobe.h). */
void Fx_SFX_ZoomTris(unsigned int *ctx)
{
    volatile unsigned int *arena = (volatile unsigned int *)(uintptr_t)ctx[3];
    uintptr_t base = (uintptr_t)arena[0], end = (uintptr_t)arena[1] & ~(uintptr_t)7u;
    ZtState *st = (ZtState *)((end - ZT_TOP_FREE - sizeof(ZtState)) & ~(uintptr_t)63u);
    uint32_t t0 = TSCL;
    zt_run(ctx);
    if (base && st->magic0 == ZT_MAGIC && st->magic1 == ZT_MAGIC) cp_end(&st->cp, TSCL - t0);
}

static void zt_run(unsigned int *ctx)
#elif defined(ZT_BENCH)
#pragma FUNC_CANNOT_INLINE(zt_run)
#pragma CODE_SECTION(zt_run, ".text")
static void zt_run(unsigned int *ctx);
static void zt_oracle(ZtState *st);

/* The call's cycles, the drawing unit it drew (+ 1) and the mode into the first samples of the left channel (read from the bench's output). */
void Fx_SFX_ZoomTris(unsigned int *ctx)
{
    volatile unsigned int *arena = (volatile unsigned int *)(uintptr_t)ctx[3];
    float *fx = (float *)(uintptr_t)ctx[5];
    uintptr_t base = (uintptr_t)arena[0], end = (uintptr_t)arena[1] & ~(uintptr_t)7u;
    ZtState *st = (ZtState *)((end - ZT_TOP_FREE - sizeof(ZtState)) & ~(uintptr_t)63u);
    uint32_t t0, mode = st->mode, ok = st->magic0 == ZT_MAGIC && base;
    if (!ok) TSCL = 0u;                 /* the emulator's counter starts at the first write */
    if (ok) st->bu = 0u;
    t0 = TSCL;
    zt_run(ctx);
    fx[0] = (float)(TSCL - t0);
    fx[1] = ok ? (float)st->bu : -1.0f;
    fx[2] = (float)mode;
    if (ok && st->dscr && st->scr.phase == GP_IDLE && !st->todo && !st->fin && !st->chk && (st->bn & 7u) == 0u)
        zt_oracle(st);
    fx[3] = (float)st->bmis;
    fx[4] = (float)st->bchk;
}

/* The frame as it is must equal a redraw of everything from the game state. */
#pragma FUNC_CANNOT_INLINE(zt_oracle)
#pragma CODE_SECTION(zt_oracle, ".text")
static void zt_oracle(ZtState *st)
{
    volatile uint8_t *f = st->scr.frame;
    uint32_t i, m, bad = 0u;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 1024u; i++) st->bo[i] = f[i];
    if (st->mode == ZT_READY) m = ZU_TITLE;
    else {
        m = ZU_GAME;
        if (st->mode == ZT_OVER) {
            if (st->wait >= ZT_OVER_T) m |= 1u << ZU_OBOX;
            if (st->wait >= ZT_OVER_E) m |= 7u << ZU_OGAME;
        }
    }
    _Pragma("UNROLL(1)")
    for (i = 0u; i < ZU_N; i++)
        if (m >> i & 1u) zt_draw_unit(st, i);
    f[1] = 0u;
    f[GP_W - 2] = 0u;
    f[GP_W - 1] = 0u;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 1024u; i++) {
        if (f[i] != st->bo[i]) bad++;
        f[i] = st->bo[i];
    }
    st->bchk++;
    if (bad) st->bmis++;
}

static void zt_run(unsigned int *ctx)
#else
void Fx_SFX_ZoomTris(unsigned int *ctx)
#endif
{
    unsigned int *magicSrc = (unsigned int *)(uintptr_t)ctx[12];
    unsigned int *magicDst = (unsigned int *)(uintptr_t)(*(unsigned int *)(uintptr_t)ctx[11]);
    float *params = (float *)(uintptr_t)ctx[1];
    float *fx = (float *)(uintptr_t)ctx[5];      /* read by the tracker, then the sounds written */
    volatile unsigned int *arena = (volatile unsigned int *)(uintptr_t)ctx[3];
    volatile uint32_t vinfo = (uint32_t)(uintptr_t)_Fx_SFX_ZoomTris_Info, vpic = (uint32_t)(uintptr_t)_Fx_SFX_ZoomTris_Pic;
    uint32_t *info = (uint32_t *)(uintptr_t)vinfo;     /* through a volatile: one address each, not one per use */
    uint32_t pic = vpic;
    uint32_t now = TSCL, slot = (uint32_t)ctx[0], fw, own, sound, mute, ctrl, b, i, n, k, ti, u;
    const ZmFw *t;
    ZtState *st;
    int shown;

    *magicDst = *magicSrc;
    if (!arena) return;
    {
        uintptr_t base = (uintptr_t)arena[0];
        uintptr_t end = (uintptr_t)arena[1] & ~(uintptr_t)7u;
        if (base == 0u || end <= base + ZT_TOP_FREE + sizeof(ZtState) + 64u) return;
        st = (ZtState *)((end - ZT_TOP_FREE - sizeof(ZtState)) & ~(uintptr_t)63u);
    }
#ifdef ZT_BENCH
    now = st->magic0 == ZT_MAGIC ? st->bn * 1000u + 7u : 7u;   /* the same game on every build */
#endif
    if (st->magic0 != ZT_MAGIC || st->magic1 != ZT_MAGIC) {
        /* Clear all of it: after a slot move or a patch switch the arena
         * holds another effect's data. Volatile word stores. */
        volatile uint32_t *w = (volatile uint32_t *)st;
        _Pragma("UNROLL(1)")
        for (i = 0u; i < sizeof(ZtState) / 4u; i++) w[i] = 0u;
        gp_pitch_init(&st->pitch);
        gp_scr_init(&st->scr, zt_tcalls, now);
        gp_scr_cover(info, pic);
        zt_new_game(st, ZT_BSTART);
        st->rnd = now | 1u;
        st->gate = 3.1622777e-6f;       /* ZT_SENS: -55 dB as a power (no gp_exp2 code) */
        st->magic0 = ZT_MAGIC;
        st->magic1 = ZT_MAGIC;
        return;
    }
    if (st->fwx != ~st->fwc || st->fwc > ZM_NFW) {     /* the OS check once (fresh or overwritten state) */
        st->fwc = zm_fw_ok();
        st->fwx = ~st->fwc;
    }
    st->k = &zt_c;
    fw = st->fwc;
    t = fw ? &zm_fws[fw - 1u] : 0;
    own = t && slot < t->slots && ZM_U32(t->rec + 44u * slot + 4u) == ZT_ID;
    if (t && !own) { gp_keys_run(&st->keys, fw, 0u, 0); return; }        /* being replaced: the rows aren't ours, hands off; the buttons go back to the OS */

    if (now - st->scr.last_t > GP_AWAY_CYC) st->dscr = 0u;   /* another patch ran: draw everything again */
    gp_scr_away(&st->scr, info, pic, now);
    shown = gp_scr_shown(&st->scr, t, fw, slot, info, pic, zt_tcalls);
#ifdef ZT_BENCH
    shown = ZT_BSHOWN;                  /* no OS here: a published frame restarts the frame throttle */
    if (gp_scr_service(&st->scr, t, info, shown)) st->scr.since = 0u;
#else
    gp_scr_service(&st->scr, t, info, shown);
#endif
    ctrl = zm_knob(params[5u + ZT_K_CTRL], 1u);   /* 0 Notes, 1 Pedal */
    st->pedal = ctrl;
    if (fw == ZM_FW_G1ON || (GPK_MS && fw)) {   /* the pedal's buttons: taken while the game is on and shown */
        uint32_t kp, kr, kon = shown && params[0] >= 0.5f && ctrl;
        gp_keys_run(&st->keys, fw, GPK_ARROWS, kon);
        gp_keys_take(&st->keys, &kp, &kr);
        st->kpress |= kon ? zt_keymap(kp) : 0u;
        st->kheld = kon ? zt_keymap(st->keys.held) : 0u;
#ifdef ZT_KEYDBG
        st->score = GPK_U32(GPK_MASK) & 0x3FFu;         /* debug: SCORE = button mask (debounced), LINES = raw sample */
        st->lines = GPK_U32(0x1181BC3Cu) & 0x3FFu;
#endif
    }
    if (params[0] < 0.5f) return;       /* off */
    if (!ZT_ON(16u)) return;

    sound = mute = 0u;
    _Pragma("UNROLL(1)")
    for (i = ZT_K_BIND; i < 7u; i++) { /* knobs 2-5 the notes, 6 Level, 7 Input (1 Ctrl is read above) */
        k = zm_knob(params[5u + i], i < ZT_K_BIND + GP_NBIND ? GP_NOTE_N : i == ZT_K_SOUND ? ZT_SOUND_MAX : 1u);
        if (i == ZT_K_SOUND) { sound = k; continue; }
        if (i == ZT_K_MUTE) { mute = k; continue; }
        b = i - ZT_K_BIND;
        gp_bind_knob(&st->map, b, k, zt_btn[b]);
        if (st->lk[b] != k + 1u) {      /* turned (not the first look): listen for its note */
            if (st->lk[b] && !ctrl) { gp_learn_start(&st->learn, b); st->lwin = ZT_LWIN; }
            st->lk[b] = k + 1u;
        }
    }
    if (st->lwin && --st->lwin == 0u) gp_learn_start(&st->learn, GP_NBIND);   /* stop */
    if (!ZT_ON(32u)) return;

    if (ZT_ON(1u)) {
        if (!ctrl && (shown || st->lwin)) gp_pitch_run(&st->pitch, fx, st->gate);
        else { st->pitch.valid = 0; st->pitch.hold = 0; }      /* paused and nothing learned, or the pedal plays: no note held */
    }
    gp_map_update(&st->map, &st->pitch);
    st->press |= st->map.pressed;       /* kept until the next game step */
    if (st->pitch.onset == GP_ONSET) st->att = 1u;         /* a pick just now */
#ifdef ZT_BENCH
    {
        uint32_t c = st->bn++, ph = c >> 10 & 7u;       /* A, LEFT, A, RIGHT, A, LEFT, RIGHT, DOWN held */
        st->map.held = (ph == 7u && ZT_BPRESS) ? GP_DOWN : 0u;
        if (ZT_BPRESS && (c & 1023u) == 0u) st->press |= (0x02142414u >> (4u * ph)) & 15u;
    }
#endif

    {                                   /* the sound, after the tracker read the input: */
        float ph = st->sph, inc = st->sinc, v;   /* alone (Input Mute) or added to the guitar */
        float a = st->scalls ? st->samp * st->sgain : 0.0f, g = mute ? 0.0f : 1.0f;
        float mp = st->mph, mi, rdt = st->mrdt, ma, mv, bp = st->bph, bi, ba, t2, tr, tm;
        float kp, ke, se, he, p1, p2, n1, n2, dg, w, ky, dr;
        uint32_t dz, sil;
        if (st->mode == ZT_PLAY || st->mode == ZT_CLEAR) {      /* the tune plays once while a game runs */
            if (st->mcalls == 0u) {
                if (st->mpos < ZT_MUS_N) {
                    uint32_t nt = zt_mus[st->mpos++];
                    st->mcalls = (nt & 15u) * ZT_MUS_8TH;
                    st->minc = zt_mhz[nt >> 4];
                    st->mrdt = zt_mrd[nt >> 4];
                    st->menv = 1.0f;
                } else {
                    st->minc = 0.0f;
                }
            }
            if (st->mcalls) st->mcalls--;
            if (st->bcalls == 0u) {
                if (st->bpos < ZT_BASS_N) {
                    if (!(st->bpos & 3u)) st->kenv = 1.0f;         /* one drum at a time: kick, hat, snare, hat, ... */
                    else if ((st->bpos & 1u) && (st->bpos >> 2) != 7u) st->henv = 1.0f;   /* the fill (eighths 29..31): three snares, no hats, plus a fourth halfway through 31 (below) */
                    else st->senv = 1.0f;
                    st->binc = zt_bhz[st->bpos >> 3] * ((st->bpos >> 2) == 7u ? zt_bfill[st->bpos & 3u] : (st->bpos & 1u) ? 2.0f : 1.0f);
                    st->bpos++;
                    st->bcalls = (st->bpos == ZT_BASS_N ? 4u : 1u) * ZT_MUS_8TH;
                } else {
                    st->binc = 0.0f;
                }
            }
            if (st->bcalls) st->bcalls--;
            if (st->bpos == 32u && st->bcalls == (ZT_MUS_8TH >> 1)) st->senv = 1.0f;   /* the fill ends on a double: a second snare halfway through eighth 31 */
        } else {
            st->mpos = 0u;
            st->mcalls = 0u;
            st->minc = 0.0f;
            st->bpos = 0u;
            st->bcalls = 0u;
            st->binc = 0.0f;
        }
        kp = st->kph;                                           /* after the step above set the drum levels */
        ke = st->kenv;
        se = st->senv;
        he = st->henv;
        p1 = st->snp;
        n1 = st->sns;
        p2 = st->hnp;
        n2 = st->hns;
        dg = st->mgain;
        dz = st->dnz;
        mi = st->minc;
        bi = st->binc;
        rdt = st->mrdt;
        st->menv *= 0.9998f;                                    /* a note fades like an envelope */
        ma = (mi > 0.0f && st->mcalls >= ZT_MUS_GAP) ? st->mgain * st->menv : 0.0f;
        ba = bi > 0.0f ? st->mgain * 0.8f : 0.0f;
        sil = !(st->scalls | (uint32_t)(mi > 0.0f) | (uint32_t)(bi > 0.0f) | (uint32_t)(ke > 0.0f) | (uint32_t)(se > 0.0f) | (uint32_t)(he > 0.0f));   /* nothing sounds: the guitar passes untouched (Mute: zeros) */
        if (sil && mute && ZT_ON(8u)) {
            _Pragma("UNROLL(1)")
            for (i = 0u; i < 16u; i++) fx[i] = 0.0f;
        }
        _Pragma("UNROLL(1)")
        for (i = 0u; i < (ZT_ON(8u) && !sil ? 8u : 0u); i++) {
            ph += inc;
            ph -= (float)(ph >= 1.0f);
            mp += mi;
            mp -= (float)(mp >= 1.0f);
            t2 = mp + 0.75f;                                    /* a 25 % pulse wave: edges at 0 and 0.25 */
            t2 -= (float)(t2 >= 1.0f);
            mv = (2.0f * (float)(mp < 0.25f) - 1.0f + zt_blep(mp, mi, rdt) - zt_blep(t2, mi, rdt) + 0.5f) * 0.5f * ma;
            bp += bi;
            bp -= (float)(bp >= 1.0f);
            tm = (float)(bp < 0.5f);                            /* triangle bass */
            tr = tm * (4.0f * bp - 1.0f) + (1.0f - tm) * (3.0f - 4.0f * bp);
            kp += (40.0f + 140.0f * ke * ke) * 2.26757e-5f;     /* NES style: triangle kick with a fast pitch drop, 1-bit noise snare / hat on slow clocks, linear decays */
            kp -= (float)(kp >= 1.0f);
            ky = kp < 0.5f ? 4.0f * kp - 1.0f : 3.0f - 4.0f * kp;
            dz = dz * 1664525u + 1013904223u;
            p1 += 0.15f;
            w = (float)(p1 >= 1.0f);
            p1 -= w;
            n1 = w > 0.0f ? ((dz >> 31) ? 1.0f : -1.0f) : n1;
            p2 += 0.6f;
            w = (float)(p2 >= 1.0f);
            p2 -= w;
            n2 = w > 0.0f ? ((dz >> 23 & 1u) ? 1.0f : -1.0f) : n2;
            dr = (ke * ky + 0.45f * se * n1 + 0.18f * he * n2) * dg;
            ke = ke > 0.0002f ? ke - 0.0002f : 0.0f;
            se = se > 0.00012f ? se - 0.00012f : 0.0f;
            he = he > 0.0007f ? he - 0.0007f : 0.0f;
            v = a * (2.0f * (float)(ph < 0.5f) - 1.0f) + mv + tr * ba + dr;
            fx[i] = v + g * fx[i];
            fx[8u + i] = v + g * fx[8u + i];
        }
        if (ZT_ON(8u) && !sil) {                                /* clip at +-1.98: one check, the clips only when needed */
            uint32_t big = 0u;
            _Pragma("UNROLL(1)")
            for (i = 0u; i < 16u; i++) big |= (uint32_t)(fx[i] > 1.98f) | (uint32_t)(fx[i] < -1.98f);
            if (big) {
                _Pragma("UNROLL(1)")
                for (i = 0u; i < 16u; i++) fx[i] = fx[i] > 1.98f ? 1.98f : fx[i] < -1.98f ? -1.98f : fx[i];
            }
        }
        st->sph = ph;
        st->mph = mp;
        st->bph = bp;
        st->kph = kp;
        st->kenv = ke;
        st->senv = se;
        st->henv = he;
        st->snp = p1;
        st->sns = n1;
        st->hnp = p2;
        st->hns = n2;
        st->dnz = dz;
    }
    if (st->scalls) {
        st->sinc *= st->smul;
        st->samp *= st->sdec;
        if (--st->scalls == 0u) zt_seg_start(st, zt_seg[st->sseg].next);
    }
    st->mgain = (float)(sound * sound) * 0.0012f;
    st->sgain = (float)(sound * sound) * 0.00175f;         /* 10 = 0.175 (-15 dBFS) */

    ti = st->learn.target;
    n = gp_learn_run(&st->learn, &st->pitch);
    if (n) {                            /* into the button's knob; listening ends */
        k = gp_note_knob(n);
        zt_knob_set(t, slot, params, ZT_K_BIND + ti - 1u, k);
        st->lk[ti - 1u] = k + 1u;       /* our own write: not a turn */
        st->lwin = 0u;
        st->qt = ZT_QUIET;
    }

    if (st->qt) st->qt--;
    if (st->lwin || st->qt) st->press = 0u;   /* notes played while learning don't reach the game */
    if (!shown) { st->resub = 1u; return; }                /* the picture goes back to the cover: publish again later */
    if (++st->fc >= GP_GAP) {           /* a game step every ~33 ms (the screen's frame rate) */
        st->fc = 0u;
        if (ZT_ON(2u)) zt_tick(st, ZT_BSTART, now);
        st->chk = 1u;
    }
    if (st->scr.phase != GP_IDLE || !ZT_ON(4u)) return;
    if (st->chk) {                      /* after a step: what changed on the screen */
        st->chk = 0u;
        st->todo = zt_need(st);
        if (st->todo || st->resub) st->fin = 1u;
        st->resub = 0u;
    }
    if (st->todo) {                     /* one drawing unit a call, lowest bit first */
        u = 31u - _lmbd(1u, st->todo & (0u - st->todo));
        st->todo &= st->todo - 1u;
        zt_draw_unit(st, u);
#ifdef ZT_BENCH
        st->bu = u + 1u;
#endif
    }
    if (st->fin && !st->todo) {
        st->fin = 0u;
        st->scr.frame[1] = 0u;          /* the blank knobs' columns stay light */
        st->scr.frame[GP_W - 2] = 0u;
        st->scr.frame[GP_W - 1] = 0u;
        gp_scr_submit(&st->scr);
    }
}

/* ------------------------------------------------------------ knob texts */

#pragma CODE_SECTION(GetString_ZtCtrl, ".text")
int GetString_ZtCtrl(unsigned int v, char *s)
{
    zt_tcalls++;
    if (v) { s[0] = 'P'; s[1] = 'e'; s[2] = 'd'; s[3] = 'a'; s[4] = 'l'; s[5] = 0; return 5; }
    s[0] = 'N'; s[1] = 'o'; s[2] = 't'; s[3] = 'e'; s[4] = 's'; s[5] = 0;
    return 5;
}

/* A button's note: "E2", "A#3", "--". */
#pragma CODE_SECTION(GetString_ZtNote, ".text")
int GetString_ZtNote(unsigned int v, char *s)
{
    zt_tcalls++;
    return zt_note_name(v >= 1u && v <= GP_NOTE_N ? v + GP_NOTE_LO - 1u : 0u, s);
}

#pragma CODE_SECTION(GetString_ZtMute, ".text")
int GetString_ZtMute(unsigned int v, char *s)
{
    zt_tcalls++;
    if (v) { s[0] = 'M'; s[1] = 'u'; s[2] = 't'; s[3] = 'e'; s[4] = 0; return 4; }
    s[0] = 'P'; s[1] = 'l'; s[2] = 'a'; s[3] = 'y'; s[4] = 0;
    return 4;
}

#pragma CODE_SECTION(GetString_ZtSnd, ".text")
int GetString_ZtSnd(unsigned int v, char *s)
{
    zt_tcalls++;
    if (!v) { s[0] = 'O'; s[1] = 'f'; s[2] = 'f'; s[3] = 0; return 3; }
    if (v >= 10u) { s[0] = '1'; s[1] = '0'; s[2] = 0; return 2; }
    s[0] = (char)('0' + v); s[1] = 0;
    return 1;
}
