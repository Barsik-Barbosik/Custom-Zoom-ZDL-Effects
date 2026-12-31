/* Shooter: a shooter and treasure hunt in a 3D block world on the effect's screen, played with the pedal's buttons
 * (SFX 542, G1on family only, gamepad library: src/common/gamepad).
 *
 * Goal: find the treasure chest deep in the labyrinth (no hint: explore); reaching it wins
 * (time and kills are shown, ENTER makes a new world). Enemies
 * hunt you (health in percent on the bottom line, it regenerates slowly; a kill heals one point);
 * when you die, ENTER starts the same world again.
 *
 * World: 128 x 128 blocks, 20 high: low hills, stone with ore below, caves,
 * lakes up to the sea level, sand around them, trees, and one labyrinth
 * (15 x 15 cells, brick walls, sunk into the ground, a ramp down into it) in
 * a corner of the map with the chest at its far end. Made when the effect
 * loads from the Seed knob (Rnd = a new world each time, 1..99 = always the
 * same world; turning Seed makes the new world at once), a step a call. It
 * lives in RAM only: your changes are gone after a patch switch or a power
 * cycle.
 *
 * Play (G1on family; the pedal's buttons are taken while the effect is on and
 * shown): the arrows walk: UP / DOWN forward / back, LEFT / RIGHT strafe.
 * Hold HOME and the arrows turn the camera: UP / DOWN tilt the view smoothly,
 * LEFT / RIGHT turn. One-block steps are climbed by themselves; walking
 * against a higher wall jumps up to 2 blocks; in water you swim slowly and
 * walking against the bank climbs out. ENTER jumps, MENU fires the shotgun
 * (5 pellets, the same delay after each shot, 20 bullets in all, no reload):
 * enemies take a hit per pellet, blocks break after a number
 * of hits that depends on the block (leaves 1 .. stone 6, brick wall 40;
 * bedrock, water and the chest never). RHYTHM places the block chosen with
 * the Item knob against the one looked at (barricades). Turning starts slow
 * (aiming) and speeds up while held.
 *
 * View: 128 x 56 pixels (screen rows 0..55, no top line), one ray per pixel, 1/4 of them a frame: while the
 * view moves each ray fills its 2 x 2 cell (sharp enough, quick); standing
 * still, the other 3 pixels of each cell follow in the next frames (full
 * sharpness). Each ray is a 3D grid walk (DDA); the result is a grey level
 * 0..16 (8 x 8 block texture, face light, black shape edges, corner shading,
 * shadows on top faces from a per-column map, soft fog into the grey behind,
 * a tone curve; a ray that hits nothing shows far ground, hills or the sky) that a
 * 4 x 4 ordered dither turns into pixels. The dither runs on its own, ~50
 * times a second, on the latest grey levels, its thresholds shifted a step
 * every frame (4-frame cycle: temporal dithering, steadier greys); the rays
 * go on in between (a new picture every ~20 frames a second). The looked-at
 * block shows cracks while it is shot; enemies are dark figures with a light
 * rim drawn over the picture (hidden behind nearer walls); the bottom line has
 * the health (percent) and the bullets left, the shotgun sits at the
 * bottom, a light cross with a dark ring marks the middle.
 *
 * Knobs: 1 Item (the block to place), 2 Seed (Rnd, 1..99), 3 Level (sound
 * volume, Off, 1..10). While the effect is on, the guitar is muted (only the
 * game sounds); off = the guitar passes. Leave the screen (footswitch: another
 * patch, or effect off) and the buttons go back to the OS.
 *
 * State at the arena's end (below the last BK_TOP_FREE bytes), cleared when
 * its magic words don't match (the blocks are all written by the world
 * generation, so only the rest is cleared); firmware checked once. */
#include <stdint.h>
#include <c6x.h>                        /* TSCL, _rcpsp */

#define ZM_STREAM      1
#define ZM_DESC        _Fx_SFX_Shooter_Desc
#define ZM_MAGIC       0x424B4C31u      /* "BKL1" (zmenu needs one; no stream used) */
#define ZM_FLOPPY_FXID 530u             /* zmenu needs it; no Floppy used */
#include "zmenu.h"
#define GP_NBIND       1u               /* (gp_map.h needs it; no bindings used) */
#define GPK_MS         0                /* G1on family only */
#include "gamepad.h"

extern unsigned int _Fx_SFX_Shooter_Info[];
extern unsigned int _Fx_SFX_Shooter_Pic[];

#pragma CODE_SECTION(Fx_SFX_Shooter, ".audio")

#ifndef BK_P14
#define BK_P14      0                   /* 1: render with the 14 colours (mixlevels.py GREY14), set by build.py */
#endif
#ifndef BK_PAL
#define BK_PAL      0                   /* 1: palette probe, one bar per picked colour, more dots = darker (build.py --pal14) */
#endif
#if BK_PAL
#define BK_MAGIC    0x53484F30u
#else
#define BK_MAGIC    0x53484F31u
#endif         /* "SHO1" (not ZoomCraft's: both can use the same slot); new value on any state layout change */
#ifndef BK_FXID
#define BK_FXID     542u
#endif
#define BK_ID       ((7u << 24) | BK_FXID)  /* own slot record word +4 */
#define BK_TOP_FREE 512u                /* arena end kept free (midibus port, fxinfo block) */

#define BK_ONE      BK_PAL              /* the bar probe has a single knob (Mode): no seed, no item */
#if BK_PAL
#define BK_K_ITEM   0u
#define BK_K_SEED   0u
#define BK_K_SOUND  0u
#else
#define BK_K_ITEM   0u                  /* knobs, 0-based */
#define BK_K_SEED   1u
#define BK_K_SOUND  2u
#endif
#define BK_ITEMS    11u
#define BK_SEED_MAX 99u
#define BK_SOUND_MAX 10u

/* World: x, z 0..127, y 0..19; cell index (y << 14) | (z << 7) | x, column index (z << 7) | x. */
#define BK_WX       128
#define BK_WY       20
#define BK_NV       327680u
#define BK_COLS     16384u
#define BK_COLM     16383u              /* column mask of a cell index */
#define BK_YS       14                  /* shift of y in a cell index */
#define BK_SEA      8                   /* water up to this y */
#define BK_G_CAVE   2048u              /* gen steps: 0..2047 a sixteenth of a row (8 columns), */
#define BK_CAVES    64u                 /* .. 64 caves, */
#define BK_G_TREE   (BK_G_CAVE + BK_CAVES)
#define BK_TREES    48u                 /* .. 48 tree tries, */
#define BK_G_MAZE   (BK_G_TREE + BK_TREES)
#define BK_MAZE_N   17u                 /* .. the labyrinth: shell, 15 cell rows, the ramp, */
#define BK_G_SHAD   (BK_G_MAZE + BK_MAZE_N)
#define BK_SHAD_N   8192u               /* .. the shadow map, 2 columns a step, */
#define BK_OCC_N    640u                /* .. the chunk counts, 8 chunks a step, */
#define BK_GEN_END  (BK_G_SHAD + BK_SHAD_N + BK_OCC_N + 1u)    /* .. the spawn */
#define BK_OCC_SIZE 5120u               /* chunks of 4 x 4 x 4: 5 x 32 x 32 */
#define BK_MZ_N     15                  /* labyrinth: cells a side, 2 blocks each plus the outer wall = 31 */
#define BK_MZ_SIZE  31
#define BK_MZ_FLOOR 2                   /* its floor block y: you stand at y 3, the walls reach y 5, the ceiling is y 6 */

/* View: 128 x 56 pixels (byte rows 0..6 = y 0..55), 64 x 28 rays a frame. */
#define BK_VW       128
#define BK_VH       56
#define BK_NR       1792u
#define BK_NRAYS(st) ((st)->full == 3u ? 4u * BK_NR : (st)->full == 2u ? 2u * BK_NR : BK_NR)   /* rays a picture */
#define BK_RAYS     8u                  /* rays per audio call */
#define BK_PACK     8u                  /* screen columns dithered per call */
#define BK_GAP      110u                /* calls between posted frames: ~50 a second (the library's GP_GAP is 184) */
#define BK_TITLE    1100u               /* calls between title redraws (a still picture: ~5 a second are enough) */
#define BK_TSHOW    10u                 /* the title text and its box blink: shown for 10 redraws (~2 s) .. */
#define BK_TPERIOD  15u                 /* .. of 15 (~1 s off) */
#define BK_TBOX_L   21u                 /* the title's text box with its margin: columns, byte rows 5 and 6 */
#define BK_TBOX_R   105u
#ifndef BK_MOVEMODE
#define BK_MOVEMODE 3                   /* how a moving view is drawn (see bk_frame); 3 = 2 x 1 fill */
#endif
#define BK_STEPS    48                  /* grid steps a ray may take */
#define BK_MAXD     20.0f               /* blocks a ray sees */
#define BK_FOG0     11.0f               /* fog starts here (smoothstep) .. */
#define BK_FOGK     0.117647f           /* .. and is full 8.5 blocks later, into the grey behind the block */
#define BK_REACH    4.5f                /* blocks you can place against */
#define BK_HU       0.0125f             /* a pixel: 64 x 0.0125 = 0.8 half wide .. */
#define BK_HV       0.015625f           /* .. 28 x 0.015625 = 0.4375 half high (tall pixels) */
#define BK_SUNX     (-0.2330425f)       /* the sun: a step of 0.5 block toward it, */
#define BK_SUNY     0.4237136f
#define BK_SUNZ     (-0.1271141f)
#define BK_SUNN     12                  /* .. up to 12 steps */
#define BK_SH_DARK  3                   /* grey added in a top face's shadow */

#define BK_NDMG     8                   /* blocks with hits taken that are remembered */
#define BK_DMGT     3.0f                /* seconds a block keeps its hits */
#define BK_BULLETS  20u                 /* bullets at the start (a shot is one bullet, 5 pellets) */
#define BK_PUMP     0.7f                /* seconds between shots */
#define BK_PELLETS  5u
#define BK_SPREAD   0.0012f             /* pellet spread: direction offset per random step (0..255 either way) */
#define BK_RANGE    12.0f               /* blocks a pellet flies */

#define BK_NE       24u                 /* enemies */
#define BK_HEALTH   10u
#define BK_REGEN    6.0f                /* seconds without a bite for one health point back */

#define BK_SPEED    3.5f                /* blocks / s */
#define BK_TURN0    0.7f                /* rad / s when a turn starts .. */
#define BK_TURNK    3.0f                /* .. + this x seconds held .. */
#define BK_TURN1    2.5f                /* .. up to this */
#define BK_GRAV     22.0f
#define BK_JUMP     10.2f               /* up-speed of a jump: 2.36 blocks high */
#define BK_PUSH     0.25f               /* seconds of Fwd against a wall before the jump */
#define BK_DT       (8.0f / 44100.0f)   /* seconds a call */

enum { BK_READY, BK_PLAY, BK_DEAD, BK_WON };
/* blocks */
enum { B_AIR, B_GRASS, B_DIRT, B_STONE, B_WOOD, B_LEAF, B_SAND, B_ORE, B_PLANK,
       B_BRICK, B_GLASS, B_GOLD, B_ROCK, B_WATER, B_CHEST, B_N };
/* sounds: chains in bk_seg */
enum { BK_S_STEP = 1, BK_S_HIT = 2, BK_S_BREAK = 3, BK_S_PLACE = 4,
       BK_S_SHOT = 5, BK_S_HURT = 6, BK_S_LAND = 7, BK_S_FAIL = 8 };

/* An enemy (tall, slow, 8 hp). */
typedef struct { float x, y, z, vy, cd; uint8_t hp, dead, hurt, gr; } BkEn;

typedef struct {
    uint32_t magic0;
    uint32_t fwc, fwx;                  /* OS (ZM_FW_*, 0 unknown), inverted copy */
    uint32_t press;                     /* buttons (GPK_*) pressed since the last game tick */
    uint32_t step, topos, tdpos;        /* title screen: drawing step, cover decoder (frame byte, RLE byte) */
    uint32_t mode;
    uint32_t twait, tblink;             /* title screen: calls until it is drawn again, redraws in the blink period */
    uint32_t seed, gen, sk;             /* world seed, generation step, Seed knob as last seen (+1) */
    uint32_t calls;                     /* calls since the last tick (shown, on) */
    uint32_t rs, ri;                    /* render stage (0 tick, 1 rays), ray */
    uint32_t dc, fph, rdy, psince;      /* next column to dither, frames sent (the dither's phase), a ray frame is done, `since` last call */
    uint32_t ph, full;                  /* pixel of each 2 x 2 cell this frame, 1 = fill the cell, 2 = fill 2 x 1, 3 = no fill, every pixel a ray */
    uint32_t item, cmode;               /* block to place, arrows: 0 move, 1 camera (HOME held) */
    float px, py, pz, vy;               /* feet; y up */
    float yc, ys;                       /* yaw: cos, sin */
    float pc, ps;                       /* pitch: cos, sin */
    float turnt, push;                  /* seconds a turn has been held, Fwd pushed against a wall */
    float cam[12];                      /* eye xyz, forward, right, up */
    float lcam[6];                      /* last frame's eye + forward */
    uint32_t ground, wet;               /* on the ground, eye under water */
    float walk;                         /* distance since the last step sound */
    int32_t tgt, tprev;                 /* looked-at cell, the empty cell before it (-1 none) */
    uint32_t tblk;
    float prog;                         /* hits taken by the looked-at block / what it takes (0..1): the cracks */
    uint32_t rng, bullets;              /* random numbers, bullets left */
    float gun, flash;                   /* seconds until the next shot, muzzle flash left */
    int32_t dcell[BK_NDMG];             /* blocks that took hits: cell, hits, seconds left before they heal */
    uint32_t dhit[BK_NDMG];
    float dtm[BK_NDMG];
    uint32_t mzx, mzz, mzf;             /* labyrinth: footprint corner (x, z), flipped (entrance on the north side) */
    float chx, chz;                     /* the chest's middle */
    uint32_t pel, php, kills, sdn;           /* health, enemies killed, sprite steps done in this frame */
    float hurtt, tsec, regen;           /* hurt flash left, seconds played, seconds since the last bite (or last point back) */
    char tb[16];
#ifdef BK_BENCH
    uint32_t bn, bt, bcap, bq, bbit;          /* bench: calls, teleported, frame captured, bytes streamed out */
    uint8_t bo[1024];                   /* bench: the captured frame */
#endif
    BkEn en[BK_NE];
    uint32_t sseg, scalls, sprio;
    float sph, sinc, smul, samp, sdec, sgain;
    uint32_t shj[4], shn, shc;          /* columns to redo after a broken / placed block: cells, count, step of the first */
#if BK_PAL
    uint32_t cm;                        /* dither mode (Mode knob) */
#endif
    uint16_t shade[BK_VW * BK_VH];      /* per pixel: grey 0 light .. 16 dark, and the depth x 8 (255 none) in the high byte */
    GpKeys keys;
    GpScreen scr;
    uint8_t vox[BK_NV];                 /* these three: not cleared (the generation writes all of them) */
    uint16_t sm[BK_COLS];               /* per column: shadow of the top face's 4 x 4 texels (bit tz * 4 + tx) */
    uint8_t sht[BK_COLS];               /* per column: y of the highest solid block (only that top face is shaded) */
    uint8_t occ[BK_OCC_SIZE];                /* per 4 x 4 x 4 chunk (y >> 2, z >> 2, x >> 2): blocks in it; 0 = a ray crosses it in one step */
    uint32_t magic1;
} BkState;

/* A ray's hit: cell index (-1 under the world), the empty cell before it, the
 * cell's x, y, z, the ray's x / z step signs. */
typedef struct { int32_t c, p, ix, iy, iz, sx, sz; uint32_t face; float t, u, v; } BkHit;

/* Knob-text calls (G1on: a knob page is on screen). The only global. */
static volatile uint32_t bk_tcalls = 0;

/* Block looks, 8 x 8 textures (drawn in textures.png; build.py makes
 * shooter_tex.h from it): a pattern is 8 rows of 8 nibbles (column c =
 * bits 4c..4c+3, row 0 at the top), each nibble the block's grey there before
 * lighting. Per block: side pattern, top pattern, side mean, top mean (the grey
 * a texture fades to when a texel is under a pixel). */
typedef struct { uint8_t sp, tp, ms, mt; } BkTex;
#include "shooter_tex.h"
#include "shooter_wait.h"
#include "shooter_spr.h"
#if BK_P14
#include "shooter_p14.h"
#endif
#if BK_PAL
#include "shooter_mix.h"
#endif

/* Hills on the horizon: the ridge's height (direction y x 1000) per turn
 * angle (256 columns), a near and a far range. */
static const uint8_t bk_pan_front[256] = {
    32, 28, 25, 22, 20, 20, 20, 21, 22, 23, 23, 22, 20, 16, 12, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 14, 20, 25, 30, 33, 35, 37, 39,
    41, 43, 47, 52, 57, 64, 70, 76, 80, 83, 85, 84, 81, 78, 73, 69,
    64, 61, 59, 59, 59, 60, 61, 62, 62, 61, 58, 56, 52, 49, 46, 44,
    43, 44, 46, 50, 54, 58, 61, 63, 63, 62, 59, 55, 50, 44, 39, 35,
    32, 30, 28, 27, 26, 25, 23, 19, 15, 9, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 13, 17, 20, 22, 23, 24, 25, 27, 29, 33, 37,
    42, 48, 53, 57, 60, 62, 62, 60, 56, 53, 49, 46, 43, 43, 43, 45,
    48, 52, 55, 58, 60, 60, 60, 59, 58, 57, 57, 58, 60, 64, 68, 73,
    78, 82, 85, 86, 85, 82, 77, 72, 66, 60, 55, 50, 47, 45, 43, 41,
    39, 37, 33, 28, 23, 16, 10, 8, 8, 8, 8, 8, 8, 8, 8, 11,
    16, 19, 21, 21, 21, 20, 19, 18, 18, 19, 22, 24, 28, 31, 34, 36,
    37, 36, 34, 30, 26, 22, 19, 17, 17, 18, 21, 25, 30, 36, 41, 45,
    48, 50, 52, 53, 54, 55, 57, 61, 65, 71, 77, 83, 88, 92, 94, 94,
    92, 88, 84, 78, 73, 67, 63, 60, 58, 57, 56, 55, 53, 51, 47, 43,
    38, 32, 27, 23, 20, 18, 18, 20, 24, 27, 31, 34, 37, 37, 37, 35,
};
static const uint8_t bk_pan_back[256] = {
    196, 203, 207, 208, 205, 198, 188, 178, 169, 162, 156, 152, 148, 144, 139, 132,
    125, 118, 114, 112, 113, 118, 124, 132, 138, 142, 143, 141, 137, 132, 129, 126,
    126, 128, 130, 131, 131, 130, 127, 123, 121, 120, 123, 128, 135, 143, 149, 153,
    153, 150, 143, 135, 126, 118, 111, 105, 100, 94, 86, 76, 64, 52, 41, 32,
    27, 26, 28, 32, 36, 40, 41, 40, 37, 33, 30, 28, 28, 30, 33, 36,
    38, 38, 37, 35, 33, 34, 38, 45, 56, 69, 83, 96, 106, 114, 118, 121,
    123, 125, 128, 131, 135, 138, 138, 136, 130, 123, 115, 108, 103, 101, 103, 108,
    113, 119, 123, 125, 124, 123, 121, 119, 120, 122, 125, 128, 130, 129, 127, 122,
    117, 112, 111, 112, 118, 127, 137, 149, 159, 167, 174, 178, 182, 185, 190, 196,
    202, 208, 211, 211, 208, 201, 192, 182, 172, 165, 161, 159, 160, 160, 160, 157,
    153, 147, 140, 134, 129, 126, 123, 122, 119, 114, 106, 95, 83, 70, 58, 49,
    43, 42, 43, 46, 50, 53, 55, 56, 57, 59, 63, 69, 77, 85, 93, 98,
    100, 99, 94, 88, 81, 76, 73, 73, 75, 78, 81, 82, 82, 80, 78, 75,
    74, 75, 78, 82, 86, 87, 86, 81, 73, 64, 53, 44, 37, 34, 33, 35,
    38, 40, 42, 43, 45, 47, 52, 59, 70, 83, 96, 109, 119, 126, 130, 130,
    130, 130, 131, 134, 140, 146, 153, 159, 163, 165, 167, 168, 170, 174, 180, 188,
};

#if !BK_P14
/* Grey levels 0..16 through a gentle S-curve. */
static const uint8_t bk_tone[17] = { 0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 15, 16 };
#endif

/* A face's directions along its u and v, as x, y, z (u, v), by face 0 x, 1 top, 2 z, 3 bottom. */
static const int8_t bk_fb[4][6] = {
    { 0, 0, 1,  0, -1, 0 },
    { 1, 0, 0,  0, 0, 1 },
    { 1, 0, 0,  0, -1, 0 },
    { 1, 0, 0,  0, 0, 1 },
};

/* Block strength: pellet hits to break it (0 = can't). */
static const uint8_t bk_hp[B_N] = { 0, 2, 2, 6, 4, 1, 2, 8, 4, 40, 1, 12, 0, 0, 0 };
/* The names of the blocks the Item knob picks (Grass .. Gold, the same order as the blocks). */
static const char bk_name[BK_ITEMS][6] = { "GRASS", "DIRT", "STONE", "WOOD", "LEAF", "SAND", "ORE", "PLANK", "BRICK", "GLASS", "GOLD" };

/* Pitch limits (sin, cos): up 48 degrees, down 64 degrees. */
#define BK_PS_UP    0.7431f
#define BK_PC_UP    0.6691f
#define BK_PS_DN    (-0.8988f)
#define BK_PC_DN    0.4384f
#define BK_TILT     1.1f                /* rad / s */

/* Cave walk directions (x, z). */
static const int8_t bk_dir[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };

/* Cracks on a shot block, by progress quarter. */
static const uint16_t bk_crack[4] = { 0x0000u, 0x0420u, 0x1668u, 0x7BDEu };

/* Sound segments: start Hz, pitch x per call, calls, the next segment, priority, level x per call. */
typedef struct { float hz, mul; uint16_t calls; uint8_t next, prio; float dec; } BkSeg;
static const BkSeg bk_seg[9] = {
    { 0.0f,    1.0f,    0u,    0u, 0u, 1.0f },     /* none */
    { 180.0f,  0.995f,  60u,   0u, 0u, 0.95f },    /* 1 step / look: a soft tick */
    { 900.0f,  0.995f,  120u,  0u, 1u, 0.97f },    /* 2 hit */
    { 320.0f,  0.993f,  600u,  0u, 2u, 0.993f },   /* 3 block breaks: a falling blip */
    { 200.0f,  0.997f,  300u,  0u, 2u, 0.985f },   /* 4 placed: a thud */
    { -1.0f,   1.0f,    900u,  0u, 3u, 0.9965f },  /* 5 shotgun: a noise burst */
    { 110.0f,  0.998f,  400u,  0u, 2u, 0.99f },    /* 6 you are bitten: a low growl */
    { 120.0f,  0.996f,  220u,  0u, 1u, 0.98f },    /* 7 landed from a fall */
    { 150.0f,  1.0f,    400u,  0u, 1u, 0.995f },   /* 8 can't: a low buzz */
};

/* ------------------------------------------------------------ drawing helpers (one copy each) */

#pragma FUNC_CANNOT_INLINE(bk_str)
#pragma CODE_SECTION(bk_str, ".text")
static int32_t bk_str(GpScreen *s, int32_t x, int32_t y, const char *t, int32_t k)
{
    return gp_text(s, x, y, t, k);
}

#pragma FUNC_CANNOT_INLINE(bk_fill)
#pragma CODE_SECTION(bk_fill, ".text")
static void bk_fill(GpScreen *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t v)
{
    gp_fill(s, x0, y0, x1, y1, v);
}

/* Sprite pixel i: 0 transparent, 1 light, 2 dark. */
#define BK_SPX(i) ((bk_spr[(i) >> 2] >> (((i) & 3u) * 2u)) & 3u)

/* One screen column x of a sprite: its column uu (0 = next to the centre line), rows 0..hr-1 of h, each row
 * stp pixels high from yt down; runs of one value are one fill. */
#pragma FUNC_CANNOT_INLINE(bk_col)
#pragma CODE_SECTION(bk_col, ".text")
static void bk_col(GpScreen *s, uint32_t off, int32_t hw, int32_t hr, int32_t uu, int32_t x, int32_t yt, float stp)
{
    int32_t r, a = 0;
    uint32_t v, cur = 0u, i;
    _Pragma("UNROLL(1)")
    for (r = 0; r <= hr; r++) {
        i = off + (uint32_t)(r * hw + uu);
        v = r < hr ? BK_SPX(i) : 0u;
        if (v != cur) {
            if (cur) bk_fill(s, x, yt + (int32_t)((float)a * stp), x, yt + (int32_t)((float)r * stp) - 1, cur == 2u);
            cur = v;
            a = r;
        }
    }
}

/* A sprite 1:1 (w wide, ax columns left of its centre line, hw pixels stored a row, mir = symmetric: only the
 * left half stored), its centre line on the line between columns cx - 1 and cx, its top row at yt; only rows 0..hr-1. */
#pragma FUNC_CANNOT_INLINE(bk_blit)
#pragma CODE_SECTION(bk_blit, ".text")
static void bk_blit(GpScreen *s, uint32_t off, int32_t w, int32_t ax, int32_t hw, int32_t mir, int32_t hr, int32_t cx, int32_t yt)
{
    int32_t k;
    _Pragma("UNROLL(1)")
    for (k = 0; k < w; k++) bk_col(s, off, hw, hr, !mir ? k : k < ax ? ax - 1 - k : k - ax, cx - ax + k, yt, 1.0f);
}

#pragma FUNC_CANNOT_INLINE(bk_panel)
#pragma CODE_SECTION(bk_panel, ".text")
static void bk_panel(GpScreen *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    bk_fill(s, x0, y0, x1, y1, 0);
    bk_fill(s, x0 + 1, y0, x1 - 1, y0, 1);
    bk_fill(s, x0 + 1, y1, x1 - 1, y1, 1);
    bk_fill(s, x0, y0 + 1, x0, y1 - 1, 1);
    bk_fill(s, x1, y0 + 1, x1, y1 - 1, 1);
}

/* ------------------------------------------------------------ sound */

GP_INLINE(bk_seg_start)
static inline void bk_seg_start(BkState *st, uint32_t i)
{
    const BkSeg *g = &bk_seg[i];
    st->sseg = i;
    st->scalls = g->calls;
    st->sprio = g->prio;
    st->sinc = g->hz * (1.0f / 44100.0f);
    st->smul = g->mul;
    st->sdec = g->dec;
    st->samp = 1.0f;
}

#pragma FUNC_CANNOT_INLINE(bk_sound)
#pragma CODE_SECTION(bk_sound, ".text")
static void bk_sound(BkState *st, uint32_t i)
{
    if (st->scalls && bk_seg[i].prio < st->sprio) return;
    bk_seg_start(st, i);
}

/* ------------------------------------------------------------ world */

#pragma FUNC_CANNOT_INLINE(bk_hash)
#pragma CODE_SECTION(bk_hash, ".text")
static uint32_t bk_hash(uint32_t x, uint32_t z, uint32_t s)
{
    uint32_t h = x * 374761393u + z * 668265263u + s;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

GP_INLINE(bk_idx)
static inline uint32_t bk_idx(uint32_t x, uint32_t y, uint32_t z)
{
    return (y << BK_YS) | (z << 7) | x;
}

/* Ground height 7..13 (mostly 8..10): value noise on a 16-block grid (0..5)
 * plus a 4-block grid (0..1), bilinear with shifts only. */
#pragma FUNC_CANNOT_INLINE(bk_height)
#pragma CODE_SECTION(bk_height, ".text")
static int32_t bk_height(uint32_t s, uint32_t x, uint32_t z)
{
    uint32_t gx = x >> 4, gz = z >> 4, fx = x & 15u, fz = z & 15u, a, b, c, d, v1, v2;
    a = bk_hash(gx, gz, s) & 15u;
    b = bk_hash(gx + 1u, gz, s) & 15u;
    c = bk_hash(gx, gz + 1u, s) & 15u;
    d = bk_hash(gx + 1u, gz + 1u, s) & 15u;
    v1 = (a * (16u - fx) + b * fx) * (16u - fz) + (c * (16u - fx) + d * fx) * fz;  /* 0..3840 */
    gx = x >> 2; gz = z >> 2; fx = x & 3u; fz = z & 3u;
    s ^= 0x5BD1E995u;
    a = bk_hash(gx, gz, s) & 3u;
    b = bk_hash(gx + 1u, gz, s) & 3u;
    c = bk_hash(gx, gz + 1u, s) & 3u;
    d = bk_hash(gx + 1u, gz + 1u, s) & 3u;
    v2 = (a * (4u - fx) + b * fx) * (4u - fz) + (c * (4u - fx) + d * fx) * fz;     /* 0..48 */
    return 7 + (int32_t)((v1 * 3u) >> 11) + (int32_t)(v2 >> 5);
}

/* Highest non-air y in column x, z (-1: none). */
#pragma FUNC_CANNOT_INLINE(bk_top)
#pragma CODE_SECTION(bk_top, ".text")
static int32_t bk_top(const BkState *st, uint32_t x, uint32_t z)
{
    int32_t y;
    _Pragma("UNROLL(1)")
    for (y = BK_WY - 1; y >= 0; y--)
        if (st->vox[bk_idx(x, (uint32_t)y, z)]) return y;
    return -1;
}

/* Shadow map of column x, z: its highest solid block's y, and which of the top
 * face's 4 x 4 texels the sun can't reach (12 half-block steps toward it). */
#pragma FUNC_CANNOT_INLINE(bk_shcol)
#pragma CODE_SECTION(bk_shcol, ".text")
static void bk_shcol(BkState *st, uint32_t x, uint32_t z)
{
    volatile uint8_t *ht = st->sht;
    volatile uint16_t *sm = st->sm;
    int32_t y = BK_WY - 1, tx, tz, i, ix, iz;
    uint32_t m = 0u, b;
    float py, qx, qy, qz;
    _Pragma("UNROLL(1)")
    while (y >= 0) {
        b = st->vox[bk_idx(x, (uint32_t)y, z)];
        if (b != B_AIR && b != B_WATER) break;
        y--;
    }
    ht[(z << 7) | x] = (uint8_t)y;
    if (y >= 0) {
        py = (float)y + 1.01f;
        _Pragma("UNROLL(1)")
        for (tz = 0; tz < 2; tz++)                  /* 2 x 2 samples, each shading 2 x 2 of the 4 x 4 texels */
            _Pragma("UNROLL(1)")
            for (tx = 0; tx < 2; tx++) {
                qx = (float)x + ((float)tx + 0.5f) * 0.5f;
                qz = (float)z + ((float)tz + 0.5f) * 0.5f;
                qy = py;
                _Pragma("UNROLL(1)")
                for (i = 0; i < BK_SUNN; i++) {
                    qx += BK_SUNX; qy += BK_SUNY; qz += BK_SUNZ;
                    if (qy >= (float)BK_WY) break;              /* out over the top: lit */
                    if (qx < 0.0f || qz < 0.0f) continue;
                    ix = (int32_t)qx; iz = (int32_t)qz;
                    if (ix >= BK_WX || iz >= BK_WX) continue;
                    b = st->vox[bk_idx((uint32_t)ix, (uint32_t)(int32_t)qy, (uint32_t)iz)];
                    if (b != B_AIR && b != B_WATER) { m |= 0x33u << (8 * tz + 2 * tx); break; }
                }
            }
    }
    sm[(z << 7) | x] = (uint16_t)m;
}

/* The chunk counts of the block at cell c change by dlt. */
GP_INLINE(bk_occ)
static inline void bk_occ(BkState *st, uint32_t c, int32_t dlt)
{
    uint32_t i = ((c >> 16) << 10) | (((c >> 9) & 31u) << 5) | ((c & 127u) >> 2);
    st->occ[i] = (uint8_t)((int32_t)st->occ[i] + dlt);
}

/* A block at cell c changed: its column and the 4 x 3 columns whose shadows can
 * reach it get redone, one column a call. */
#pragma FUNC_CANNOT_INLINE(bk_shdirty)
#pragma CODE_SECTION(bk_shdirty, ".text")
static void bk_shdirty(BkState *st, uint32_t c)
{
    if (st->shn < 4u) { st->shj[st->shn] = c & BK_COLM; st->shn++; }
}

#pragma FUNC_CANNOT_INLINE(bk_shstep)
#pragma CODE_SECTION(bk_shstep, ".text")
static void bk_shstep(BkState *st)
{
    uint32_t j, n = st->shc, x, z;
    if (!st->shn) return;
    j = st->shj[0];
    x = (j & 127u) + (n & 3u);
    z = (j >> 7) + (n >> 2);
    if (x < (uint32_t)BK_WX && z < (uint32_t)BK_WX) bk_shcol(st, x, z);
    if (++n < 12u) { st->shc = n; return; }
    st->shc = 0u;
    st->shj[0] = st->shj[1];
    st->shj[1] = st->shj[2];
    st->shj[2] = st->shj[3];
    st->shn--;
}

/* ------------------------------------------------------------ labyrinth */

/* A sidewinder maze of 15 x 15 cells, every wall worked out from hashes (no
 * memory): row 0 is open along its length; in the other rows a run of cells
 * ends at a cell by a hash bit (or at the last cell), and one cell of the run,
 * by a hash, opens to the row above. */
GP_INLINE(bk_mz_end)
static inline uint32_t bk_mz_end(uint32_t s, uint32_t i, uint32_t j)
{
    return i == (uint32_t)(BK_MZ_N - 1) || (j && (bk_hash(i, j, s ^ 0x3C6EF35Fu) & 1u));
}

/* Does cell i, j (j >= 1) open to the row above? */
#pragma FUNC_CANNOT_INLINE(bk_mz_north)
#pragma CODE_SECTION(bk_mz_north, ".text")
static uint32_t bk_mz_north(uint32_t s, uint32_t i, uint32_t j)
{
    uint32_t a = i, b = i;
    _Pragma("UNROLL(1)")
    while (a && !bk_mz_end(s, a - 1u, j)) a--;
    _Pragma("UNROLL(1)")
    while (!bk_mz_end(s, b, j)) b++;
    return i == a + (((bk_hash(a, j + 91u, s ^ 0x1B873593u) & 255u) * (b - a + 1u)) >> 8);
}

/* Labyrinth step t: 0..15 = block rows 2t, 2t + 1 (30 last) of the 31 x 31
 * footprint, 16 = the ramp up to the surface. It sits in a corner quarter of the
 * world, its entrance (middle of the side facing the world's middle) on a ramp,
 * the chest in the open top row (far from the entrance). Floor y BK_MZ_FLOOR,
 * walls 3 high, a ceiling. */
#pragma FUNC_CANNOT_INLINE(bk_maze)
#pragma CODE_SECTION(bk_maze, ".text")
static void bk_maze(BkState *st, uint32_t t)
{
    volatile uint8_t *v = st->vox;
    uint32_t s = st->seed, q = bk_hash(1u, 2u, s), lx, lz, y, open, wx, wz;
    uint32_t x0 = (q & 1u) ? 93u - ((q >> 2) & 15u) : 4u + ((q >> 2) & 15u);
    uint32_t z0 = (q & 2u) ? 93u - ((q >> 6) & 15u) : 4u + ((q >> 6) & 15u);
    uint32_t flip = (q >> 1) & 1u;                      /* south half: local south = world north */
    int32_t k, fy, dir;
    if (t == 0u) {
        st->mzx = x0;
        st->mzz = z0;
        st->mzf = flip;
        st->chx = (float)x0 + 15.5f;
        st->chz = flip ? (float)z0 + 29.5f : (float)z0 + 1.5f;
    }
    if (t < 16u) {
        _Pragma("UNROLL(1)")
        for (lz = 2u * t; lz <= 2u * t + 1u && lz < (uint32_t)BK_MZ_SIZE; lz++)
            _Pragma("UNROLL(1)")
            for (lx = 0u; lx < (uint32_t)BK_MZ_SIZE; lx++) {
                if (lx == 0u || lx == 30u || lz == 0u || lz == 30u) open = lx == 15u && lz == 30u;
                else if ((lx & 1u) && (lz & 1u)) open = 1u;
                else if (lx & 1u) open = bk_mz_north(s, lx >> 1, lz >> 1);
                else if (lz & 1u) open = !bk_mz_end(s, (lx >> 1) - 1u, lz >> 1);
                else open = 0u;
                wx = x0 + lx;
                wz = flip ? z0 + 30u - lz : z0 + lz;
                v[bk_idx(wx, BK_MZ_FLOOR, wz)] = B_STONE;
                _Pragma("UNROLL(1)")
                for (y = BK_MZ_FLOOR + 1u; y <= BK_MZ_FLOOR + 3u; y++)
                    v[bk_idx(wx, y, wz)] = open ? B_AIR : B_BRICK;
                if (lx == 15u && lz == 1u) v[bk_idx(wx, BK_MZ_FLOOR + 1u, wz)] = B_CHEST;
                v[bk_idx(wx, BK_MZ_FLOOR + 4u, wz)] = B_BRICK;
            }
        return;
    }
    wx = x0 + 15u;                      /* the ramp: one block wide, rising a block a step, 3 high */
    wz = flip ? z0 : z0 + 30u;
    dir = flip ? -1 : 1;
    _Pragma("UNROLL(1)")
    for (k = 1; k <= 14; k++) {
        fy = BK_MZ_FLOOR + k;
        lz = (uint32_t)((int32_t)wz + dir * k);
        v[bk_idx(wx, (uint32_t)fy, lz)] = B_STONE;
        _Pragma("UNROLL(1)")
        for (y = 1u; y <= 3u; y++) v[bk_idx(wx, (uint32_t)fy + y, lz)] = B_AIR;
        if (fy >= bk_height(s, wx, lz)) break;
    }
}

/* The player on top of the middle column, fresh; the enemies back in their
 * places (hashes): 0..7 in the labyrinth (6, 7 guard the chest), 8..23 on the
 * grass. */
#pragma FUNC_CANNOT_INLINE(bk_spawn)
#pragma CODE_SECTION(bk_spawn, ".text")
static void bk_spawn(BkState *st)
{
    volatile uint8_t *v = st->vox;
    uint32_t s = st->seed, i, a, x, z, y, h, f, lz;
    BkEn *e;
    st->px = 64.5f;
    st->pz = 64.5f;
    st->py = (float)(bk_top(st, 64u, 64u) + 1);
    st->vy = 0.0f;
    st->yc = 1.0f;
    st->ys = 0.0f;
    st->ps = 0.0f; st->pc = 1.0f;
    st->tgt = -1;
    st->tprev = -1;
    st->prog = 0.0f;
    st->bullets = BK_BULLETS;
    st->gun = 0.0f;
    st->flash = 0.0f;
    st->hurtt = 0.0f;
    st->regen = 0.0f;
    st->php = BK_HEALTH;
    st->tsec = 0.0f;
    st->kills = 0u;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < BK_NE; i++) {
        e = &st->en[i];
        e->hp = 8u;
        e->dead = 1u; e->hurt = 0u; e->gr = 0u;
        e->vy = 0.0f;
        e->cd = 1.0f;
        f = 0u; x = 0u; y = 0u; z = 0u;
        _Pragma("UNROLL(1)")
        for (a = 0u; a < 8u && !f; a++) {
            h = bk_hash(i, a + 40u, s);
            if (i < 8u) {
                x = i >= 6u ? 4u * i - 11u : 2u * (((h & 255u) * 15u) >> 8) + 1u;       /* cells 6 and 8 of the top row, or any */
                lz = i >= 6u ? 1u : 2u * ((((h >> 8) & 255u) * 13u) >> 8) + 1u;
                z = st->mzf ? st->mzz + 30u - lz : st->mzz + lz;
                x += st->mzx;
                y = BK_MZ_FLOOR + 1u;
                f = 1u;
                continue;
            }
            x = 4u + (((h & 127u) * 120u) >> 7);
            z = 4u + ((((h >> 8) & 127u) * 120u) >> 7);
            if (x < 54u || x > 74u || z < 54u || z > 74u) {
                y = (uint32_t)(bk_top(st, x, z) + 1);
                if (v[bk_idx(x, y - 1u, z)] == B_GRASS) f = 1u;
            }
        }
        if (f) {
            e->x = (float)x + 0.5f;
            e->y = (float)y;
            e->z = (float)z + 0.5f;
            e->dead = 0u;
        }
    }
}

/* One generation step: g 0..2047 = 8 columns of a row, then a cave each, a tree
 * try each, the labyrinth in 17 steps, 2 shadow columns each, the chunk counts,
 * the spawn. */
#pragma FUNC_CANNOT_INLINE(bk_gen)
#pragma CODE_SECTION(bk_gen, ".text")
static void bk_gen(BkState *st, uint32_t g)
{
    volatile uint8_t *v = st->vox;
    uint32_t s = st->seed, x, z, y, b, r, n, d;
    int32_t h, dx, dz, dy, rr, cx, cy, cz;
    if (g < BK_G_CAVE) {
        volatile uint8_t *ht = st->sht;                 /* the 8 columns' heights, kept here for now */
        z = g >> 4;
        n = (g & 15u) << 3;
        _Pragma("UNROLL(1)")
        for (x = 0u; x < 8u; x++) ht[x] = (uint8_t)bk_height(s, n + x, z);
        _Pragma("UNROLL(1)")
        for (y = 0u; y < (uint32_t)BK_WY; y++)         /* a layer at a time: its 32 blocks sit together in memory */
            _Pragma("UNROLL(1)")
            for (x = 0u; x < 8u; x++) {
                h = ht[x];
                if (y == 0u) b = B_ROCK;
                else if ((int32_t)y < h - 3) b = ((int32_t)y < h - 4 && (bk_hash(n + x + (y << 7), z, s ^ 0xA511u) & 15u) == 0u) ? B_ORE : B_STONE;
                else if ((int32_t)y <= h) b = h <= BK_SEA ? B_SAND : (int32_t)y == h ? B_GRASS : B_DIRT;
                else if ((int32_t)y <= BK_SEA) b = B_WATER;
                else b = B_AIR;
                v[bk_idx(n + x, y, z)] = (uint8_t)b;
            }
        return;
    }
    if (g < BK_G_TREE) {                /* a cave: a random walk carving 2 x 2 x 2 */
        n = g - BK_G_CAVE;
        cx = 4 + (int32_t)(((bk_hash(n, 11u, s) & 127u) * 120u) >> 7);
        cz = 4 + (int32_t)(((bk_hash(n, 12u, s) & 127u) * 120u) >> 7);
        cy = 2 + (int32_t)(bk_hash(n, 13u, s) & 3u);
        d = bk_hash(n, 14u, s) & 7u;
        _Pragma("UNROLL(1)")
        for (r = 0u; r < 24u; r++) {
            b = bk_hash(n * 64u + r, 17u, s);
            if ((b & 3u) == 0u) d = (d + 1u) & 7u;
            else if ((b & 3u) == 1u) d = (d - 1u) & 7u;
            cx += bk_dir[d][0];
            cz += bk_dir[d][1];
            if (((b >> 4) & 7u) == 0u) cy++;
            else if (((b >> 4) & 7u) == 1u) cy--;
            if (cx < 1) cx = 1; else if (cx > BK_WX - 3) cx = BK_WX - 3;
            if (cz < 1) cz = 1; else if (cz > BK_WX - 3) cz = BK_WX - 3;
            if (cy < 1) cy = 1; else if (cy > 7) cy = 7;
            _Pragma("UNROLL(1)")
            for (dy = 0; dy < 2; dy++)
                _Pragma("UNROLL(1)")
                for (dz = 0; dz < 2; dz++)
                    _Pragma("UNROLL(1)")
                    for (dx = 0; dx < 2; dx++) {
                        y = bk_idx((uint32_t)(cx + dx), (uint32_t)(cy + dy), (uint32_t)(cz + dz));
                        if (v[y] != B_WATER) v[y] = B_AIR;
                    }
        }
        return;
    }
    if (g >= BK_G_SHAD + BK_SHAD_N && g < BK_GEN_END - 1u) {       /* chunk counts: 8 chunks of a row of 32 */
        n = g - BK_G_SHAD - BK_SHAD_N;                  /* (cy * 32 + cz) * 2 + half */
        d = (n & 3u) << 3;
        n >>= 2;
        _Pragma("UNROLL(1)")
        for (x = d; x < d + 8u; x++) {
            b = 0u;
            _Pragma("UNROLL(1)")
            for (y = 0u; y < 4u; y++)
                _Pragma("UNROLL(1)")
                for (z = 0u; z < 4u; z++)
                    _Pragma("UNROLL(1)")
                    for (r = 0u; r < 4u; r++)
                        if (v[bk_idx((x << 2) + r, ((n >> 5) << 2) + y, ((n & 31u) << 2) + z)]) b++;
            st->occ[(n << 5) | x] = (uint8_t)b;
        }
        return;
    }
    if (g >= BK_G_SHAD && g < BK_G_SHAD + BK_SHAD_N) {       /* the shadow map: 4 columns */
        n = (g - BK_G_SHAD) << 1;
        _Pragma("UNROLL(1)")
        for (r = 0u; r < 2u; r++) bk_shcol(st, (n + r) & 127u, (n + r) >> 7);
        return;
    }
    if (g >= BK_G_MAZE && g < BK_G_SHAD) { bk_maze(st, g - BK_G_MAZE); return; }
    if (g < BK_G_MAZE) {                /* a tree, not near the spawn */
        x = 4u + (((bk_hash(g, 77u, s) & 127u) * 120u) >> 7);
        z = 4u + (((bk_hash(g, 91u, s) & 127u) * 120u) >> 7);
        if (x > 56u && x < 72u && z > 56u && z < 72u) return;
        h = bk_top(st, x, z);
        if (h < 0 || h > BK_WY - 7 || v[bk_idx(x, (uint32_t)h, z)] != B_GRASS) return;
        _Pragma("UNROLL(1)")
        for (dy = 3; dy <= 5; dy++) {
            rr = dy == 5 ? 1 : 2;
            _Pragma("UNROLL(1)")
            for (dz = -rr; dz <= rr; dz++)
                _Pragma("UNROLL(1)")
                for (dx = -rr; dx <= rr; dx++) {
                    if (rr == 2 && (dx == 2 || dx == -2) && (dz == 2 || dz == -2)) continue;   /* round corners */
                    b = bk_idx((uint32_t)((int32_t)x + dx), (uint32_t)(h + dy), (uint32_t)((int32_t)z + dz));
                    if (!v[b]) v[b] = B_LEAF;
                }
        }
        _Pragma("UNROLL(1)")
        for (dy = 1; dy <= 4; dy++) v[bk_idx(x, (uint32_t)(h + dy), z)] = B_WOOD;
        return;
    }
    bk_spawn(st);
}

/* The block at x, y, z: outside the sides and below = bedrock, above = air. */
GP_INLINE(bk_at)
static inline uint32_t bk_at(const BkState *st, int32_t x, int32_t y, int32_t z)
{
    if ((uint32_t)x >= (uint32_t)BK_WX || (uint32_t)z >= (uint32_t)BK_WX || y < 0) return B_ROCK;
    if (y >= BK_WY) return B_AIR;
    return st->vox[bk_idx((uint32_t)x, (uint32_t)y, (uint32_t)z)];
}

/* Does a box (hw either side, hh high, feet at x, y, z) hit a block? Water
 * doesn't count. The player's is 0.6 wide, 1.6 high. */
#pragma FUNC_CANNOT_INLINE(bk_ebox)
#pragma CODE_SECTION(bk_ebox, ".text")
static uint32_t bk_ebox(const BkState *st, float x, float y, float z, float hw, float hh)
{
    float x0 = x - hw, z0 = z - hw;
    int32_t ix, iy, iz, ix1, iy1, iz1;
    uint32_t b;
    if (x0 < 0.0f || z0 < 0.0f || y < 0.0f) return 1u;
    ix1 = (int32_t)(x + hw);
    iy1 = (int32_t)(y + hh);
    iz1 = (int32_t)(z + hw);
    _Pragma("UNROLL(1)")
    for (iy = (int32_t)y; iy <= iy1; iy++)
        _Pragma("UNROLL(1)")
        for (iz = (int32_t)z0; iz <= iz1; iz++)
            _Pragma("UNROLL(1)")
            for (ix = (int32_t)x0; ix <= ix1; ix++) {
                b = bk_at(st, ix, iy, iz);
                if (b && b != B_WATER) return 1u;
            }
    return 0u;
}
#define bk_box(st, x, y, z) bk_ebox(st, x, y, z, 0.3f, 1.6f)

/* ------------------------------------------------------------ rays */

/* 1 / |d| (RCPSP + one Newton step), d kept away from 0. */
GP_INLINE(bk_rcp)
static inline float bk_rcp(float d)
{
    float a = d < 0.0f ? -d : d, r;
    if (a < 1e-4f) a = 1e-4f;
    r = _rcpsp(a);
    return r * (2.0f - a * r);
}

/* Walk the grid from the eye along d up to maxd blocks. Returns the block hit
 * (0 = none: sky), its cell, the empty cell before it (-1: none), the face
 * (0 x, 1 top, 2 z, 3 bottom), the distance and the face coordinates u, v
 * (v from the top of a side). Water is passed through unless `wat`.
 * Past maxd (or BK_STEPS) inside the world: B_N (fog) if `wat`, else 0.
 * A 4 x 4 x 4 chunk with nothing in it is crossed in one step. */
#pragma FUNC_CANNOT_INLINE(bk_cast)
#pragma CODE_SECTION(bk_cast, ".text")
#pragma FUNCTION_OPTIONS(bk_cast, "--opt_for_space=0")
static uint32_t bk_cast(const BkState *st, float dx, float dy, float dz, float maxd, uint32_t wat, BkHit *h)
{
    const float *e = st->cam;
    float rx = bk_rcp(dx), ry = bk_rcp(dy), rz = bk_rcp(dz), tx, ty, tz, t = 0.0f, a, b;
    int32_t ix = (int32_t)e[0], iy = (int32_t)e[1], iz = (int32_t)e[2], sx, sy, sz, n, c = -1, jx, jy, jz;
    uint32_t face = 0u, blk = 0u, jumped = 0u;
    sx = dx < 0.0f ? -1 : 1;
    sy = dy < 0.0f ? -1 : 1;
    sz = dz < 0.0f ? -1 : 1;
    tx = (dx < 0.0f ? e[0] - (float)ix : (float)(ix + 1) - e[0]) * rx;
    ty = (dy < 0.0f ? e[1] - (float)iy : (float)(iy + 1) - e[1]) * ry;
    tz = (dz < 0.0f ? e[2] - (float)iz : (float)(iz + 1) - e[2]) * rz;
    _Pragma("UNROLL(1)")
    for (n = 0; n < BK_STEPS; n++) {
        if (!jumped) {
            if (tx < ty && tx < tz) { t = tx; tx += rx; ix += sx; face = 0u; }
            else if (ty < tz) { t = ty; ty += ry; iy += sy; face = 1u; }
            else { t = tz; tz += rz; iz += sz; face = 2u; }
        }
        jumped = 0u;
        if (t > maxd) return wat ? (uint32_t)B_N : 0u;
        if ((uint32_t)ix >= (uint32_t)BK_WX || (uint32_t)iz >= (uint32_t)BK_WX) return 0u;
        if (iy >= BK_WY) { if (sy > 0) return 0u; continue; }
        if (iy < 0) { blk = B_ROCK; c = -1; break; }
        c = (int32_t)bk_idx((uint32_t)ix, (uint32_t)iy, (uint32_t)iz);
        blk = st->vox[c];
        if (blk && (blk != B_WATER || wat)) break;
        if (!st->occ[((uint32_t)iy >> 2 << 10) | ((uint32_t)iz >> 2 << 5) | ((uint32_t)ix >> 2)]) {
            /* an empty chunk: on to where the ray leaves it */
            jx = sx > 0 ? (ix | 3) + 1 : (ix & ~3);
            jy = sy > 0 ? (iy | 3) + 1 : (iy & ~3);
            jz = sz > 0 ? (iz | 3) + 1 : (iz & ~3);
            tx = ((float)jx - e[0]) * rx * (float)sx;
            ty = ((float)jy - e[1]) * ry * (float)sy;
            tz = ((float)jz - e[2]) * rz * (float)sz;
            if (tx < ty && tx < tz) {
                t = tx; face = 0u; ix = sx > 0 ? jx : jx - 1;
                a = e[1] + dy * t; b = e[2] + dz * t;
                iy = a < 0.0f ? -1 : (int32_t)a; iz = b < 0.0f ? -1 : (int32_t)b;
            } else if (ty < tz) {
                t = ty; face = 1u; iy = sy > 0 ? jy : jy - 1;
                a = e[0] + dx * t; b = e[2] + dz * t;
                ix = a < 0.0f ? -1 : (int32_t)a; iz = b < 0.0f ? -1 : (int32_t)b;
            } else {
                t = tz; face = 2u; iz = sz > 0 ? jz : jz - 1;
                a = e[0] + dx * t; b = e[1] + dy * t;
                ix = a < 0.0f ? -1 : (int32_t)a; iy = b < 0.0f ? -1 : (int32_t)b;
            }
            tx = (dx < 0.0f ? e[0] - (float)ix : (float)(ix + 1) - e[0]) * rx;
            ty = (dy < 0.0f ? e[1] - (float)iy : (float)(iy + 1) - e[1]) * ry;
            tz = (dz < 0.0f ? e[2] - (float)iz : (float)(iz + 1) - e[2]) * rz;
            jumped = 1u;
        }
    }
    if (n >= BK_STEPS) return wat ? (uint32_t)B_N : 0u;
    if (face == 1u && sy > 0) face = 3u;
    h->c = c;
    /* the cell the ray came from: one step back across the face */
    jx = ix - (face == 0u ? sx : 0);
    jy = iy - ((face & 1u) ? sy : 0);
    jz = iz - (face == 2u ? sz : 0);
    h->p = ((uint32_t)jx < (uint32_t)BK_WX && (uint32_t)jz < (uint32_t)BK_WX && (uint32_t)jy < (uint32_t)BK_WY) ? (int32_t)bk_idx((uint32_t)jx, (uint32_t)jy, (uint32_t)jz) : -1;
    h->ix = ix; h->iy = iy; h->iz = iz;
    h->sx = sx; h->sz = sz;
    h->t = t;
    /* face coordinates from the hit point */
    if (face == 0u) { a = e[2] + dz * t; b = e[1] + dy * t; }
    else if (face == 2u) { a = e[0] + dx * t; b = e[1] + dy * t; }
    else { a = e[0] + dx * t; b = e[2] + dz * t; }
    a -= (float)(int32_t)a;
    b -= (float)(int32_t)b;
    h->u = a;
    h->v = face & 1u ? b : 1.0f - b;
    h->face = face;
    return blk;
}

/* 1 / sqrt(x) (RSQRSP + two Newton steps). */
GP_INLINE(bk_rsqrt)
static inline float bk_rsqrt(float x)
{
    float r = _rsqrsp(x);
    r = r * (1.5f - 0.5f * x * r * r);
    return r * (1.5f - 0.5f * x * r * r);
}

/* The grey behind a ray that hits nothing (or fades into it): far ground below
 * the horizon, two hill ranges standing on it (turn angle from a small
 * arctan), the sky above, white overhead and a grey band at the horizon. */
#pragma FUNC_CANNOT_INLINE(bk_bg)
#pragma CODE_SECTION(bk_bg, ".text")
#pragma FUNCTION_OPTIONS(bk_bg, "--opt_for_space=0")
static int32_t bk_bg(float dx, float dy, float dz)
{
    float y = dy * bk_rsqrt(dx * dx + dy * dy + dz * dz), ax = dx < 0.0f ? -dx : dx, az = dz < 0.0f ? -dz : dz, r, a, top;
    uint32_t c;
    if (y < 0.0f) {                     /* far ground: darker looking further down */
        a = -y * 2.857143f;
        if (a > 1.0f) a = 1.0f;
        return (int32_t)(6.0f + 3.0f * a + 0.5f);
    }
    if (az > ax) r = ax * bk_rcp(az); else r = az * bk_rcp(ax);
    a = r * (0.7854f + 0.273f * (1.0f - r));
    if (az > ax) a = 1.5708f - a;
    if (dx < 0.0f) a = 3.14159f - a;
    if (dz < 0.0f) a = -a;
    c = (uint32_t)(int32_t)(a * 40.74367f) & 255u;
    top = (float)bk_pan_front[c] * 0.001f;
    if (y < top) return y > top - 0.016f ? 11 : 6;
    top = (float)bk_pan_back[c] * 0.001f;
    if (y < top) return y > top - 0.016f ? 11 : 4;
    a = 1.0f - y * 6.0f;
    if (a < 0.0f) a = 0.0f;
    return (int32_t)(2.0f * a + 0.5f);
}

GP_INLINE(bk_filled)
static inline uint32_t bk_filled(uint32_t b, uint32_t water)
{
    return water ? b == B_WATER : (b != B_AIR && b != B_WATER);
}

/* The face's normal x, y, z. */
GP_INLINE(bk_normal)
static inline void bk_normal(const BkHit *h, int32_t *n)
{
    n[0] = h->face == 0u ? -h->sx : 0;
    n[1] = h->face == 1u ? 1 : h->face == 3u ? -1 : 0;
    n[2] = h->face == 2u ? -h->sz : 0;
}

/* Is the hit on a shape's edge (not between blocks of one flat surface)? The
 * neighbour across the edge doesn't continue the surface, or the block in front
 * of it is solid (an inner corner), or the block type changes. */
#pragma FUNC_CANNOT_INLINE(bk_edge)
#pragma CODE_SECTION(bk_edge, ".text")
#pragma FUNCTION_OPTIONS(bk_edge, "--opt_for_space=0")
static uint32_t bk_edge(const BkState *st, uint32_t blk, const BkHit *h, float w)
{
    const int8_t *f = bk_fb[h->face];
    int32_t n[3], s, i, o, dx, dy, dz;
    uint32_t water = blk == B_WATER, nb;
    _Pragma("UNROLL(1)")
    for (i = 0; i < 2; i++) {
        o = i ? 3 : 0;
        s = (i ? h->v : h->u) < w ? -1 : (i ? h->v : h->u) > 1.0f - w ? 1 : 0;
        if (!s) continue;
        bk_normal(h, n);
        dx = h->ix + s * f[o]; dy = h->iy + s * f[o + 1]; dz = h->iz + s * f[o + 2];
        nb = bk_at(st, dx, dy, dz);
        if (!bk_filled(nb, water) || bk_filled(bk_at(st, dx + n[0], dy + n[1], dz + n[2]), 0u) || (nb != blk && !water)) return 1u;
    }
    return 0u;
}

/* Darker near a corner of the face (0..4): the blocks beside the open cell in front. */
#pragma FUNC_CANNOT_INLINE(bk_ao)
#pragma CODE_SECTION(bk_ao, ".text")
#pragma FUNCTION_OPTIONS(bk_ao, "--opt_for_space=0")
static int32_t bk_ao(const BkState *st, const BkHit *h)
{
    const int8_t *f = bk_fb[h->face];
    int32_t n[3], su = h->u > 0.5f ? 1 : -1, sv = h->v > 0.5f ? 1 : -1, ox, oy, oz;
    float wu = 1.0f - (su > 0 ? 1.0f - h->u : h->u) * 2.857143f, wv = 1.0f - (sv > 0 ? 1.0f - h->v : h->v) * 2.857143f, g, c = 0.0f;
    uint32_t a, b;
    if (wu < 0.0f) wu = 0.0f;
    if (wv < 0.0f) wv = 0.0f;
    if (wu == 0.0f && wv == 0.0f) return 0;                 /* the face's middle: no lookups */
    bk_normal(h, n);
    ox = h->ix + n[0]; oy = h->iy + n[1]; oz = h->iz + n[2];
    a = bk_filled(bk_at(st, ox + su * f[0], oy + su * f[1], oz + su * f[2]), 0u);
    b = bk_filled(bk_at(st, ox + sv * f[3], oy + sv * f[4], oz + sv * f[5]), 0u);
    if (!a && !b && bk_filled(bk_at(st, ox + su * f[0] + sv * f[3], oy + su * f[1] + sv * f[4], oz + su * f[2] + sv * f[5]), 0u)) c = wu * wv;
    g = (a ? wu : 0.0f) + (b ? wv : 0.0f) + c;
    if (g > 1.0f) g = 1.0f;
    return (int32_t)(4.0f * g + 0.5f);
}

/* The grey of a hit block 0..16 (before the tone curve): 8 x 8 texture (its
 * mean grey once a texel is under a pixel), face light, black shape edges,
 * corner shading, shadow on a top face, cracks on a shot block, fog into the grey
 * behind. Water tops: lighter at a grazing look, with ripples. */
#pragma FUNC_CANNOT_INLINE(bk_hitgrey)
#pragma CODE_SECTION(bk_hitgrey, ".text")
#pragma FUNCTION_OPTIONS(bk_hitgrey, "--opt_for_space=0")
static int32_t bk_hitgrey(const BkState *st, uint32_t blk, const BkHit *h, float dx, float dy, float dz)
{
    const BkTex *x = &bk_tx[blk];
    uint32_t face = h->face, top = face & 1u, bit, rv, q, col;
    float t = h->t, u = h->u, v = h->v, g;
    int32_t d;
    bit = (((uint32_t)(int32_t)(v * 4.0f) & 3u) << 2) | ((uint32_t)(int32_t)(u * 4.0f) & 3u);
    if (blk == B_WATER && face == 1u) {
        g = 3.0f - 10.0f * dy * bk_rsqrt(dx * dx + dy * dy + dz * dz);
        rv = (uint32_t)(int32_t)(v * 6.0f);
        q = rv + (uint32_t)(int32_t)((u + (float)h->iz * 0.37f) * 3.0f);
        q -= 3u * ((q * 171u) >> 9);                        /* q mod 3 */
        if (q == 0u && !((uint32_t)(int32_t)(u * 6.0f + (float)rv * 2.5f) & 1u)) g -= 4.0f;
        d = (int32_t)(g + 0.5f);
    } else {
        if (t > 8.8889f) {                                  /* a texel under a pixel: no pattern (no shimmer) */
            d = top ? x->mt : x->ms;
        } else {
            d = (int32_t)(bk_tex[top ? x->tp : x->sp][(uint32_t)(int32_t)(v * 8.0f) & 7u] >> (4u * ((uint32_t)(int32_t)(u * 8.0f) & 7u)) & 15u);
        }
        d += face == 1u ? 0 : face == 0u ? 2 : face == 2u ? 4 : 6;
    }
    if (t < 14.0f && bk_edge(st, blk, h, 0.05f + 0.006f * t)) {
        q = (uint32_t)(int32_t)(t * 0.4f);
        d = d + 7 > 16 - (int32_t)q ? d + 7 : 16 - (int32_t)q;
    }
    if (blk != B_WATER) {
        d += bk_ao(st, h);
        if (face == 1u) {
            col = (uint32_t)h->c & BK_COLM;
            if (st->sht[col] == (uint32_t)h->c >> BK_YS && (st->sm[col] >> bit & 1u)) d += BK_SH_DARK;
        }
    }
    if (h->c == st->tgt && h->c >= 0 && (bk_crack[(int32_t)(st->prog * 4.0f) & 3] >> bit & 1u)) d = d > 8 ? 0 : 16;
    if (t > BK_FOG0) {                                      /* smoothstep fog into the grey behind the block */
        g = (t - BK_FOG0) * BK_FOGK;
        if (g > 1.0f) g = 1.0f;
        g = g * g * (3.0f - 2.0f * g);
        d = (int32_t)((float)d + ((float)bk_bg(dx, dy, dz) - (float)d) * g + 0.5f);
    }
    return d;
}

/* Rays ri .. ri + n - 1 into grey levels: ray (i, j) = pixel (2i, 2j) + the
 * frame's offset `ph`; `full` fills its whole 2 x 2 cell. */
#pragma FUNC_CANNOT_INLINE(bk_rays)
#pragma CODE_SECTION(bk_rays, ".text")
#pragma FUNCTION_OPTIONS(bk_rays, "--opt_for_space=0")
static void bk_rays(BkState *st, uint32_t n)
{
    const float *k = st->cam;
    BkHit h;
    uint32_t ri = st->ri, blk, px, py, o;
    int32_t d, dp;
    float u, v, dx, dy, dz;
    volatile uint16_t *sh = st->shade;
    _Pragma("UNROLL(1)")
    for (; n && ri < BK_NRAYS(st); n--, ri++) {
        if (st->full == 3u) { px = ri & 127u; py = ri >> 7; }           /* full 3: a ray per pixel */
        else {
            px = ((ri & 63u) << 1) | (st->ph & 1u);
            py = st->full == 2u ? ri >> 6 : ((ri >> 6) << 1) | (st->ph >> 1);   /* full 2: a ray per 2 x 1 pixels */
        }
        u = ((float)(int32_t)px - 63.5f) * BK_HU;
        v = (27.5f - (float)(int32_t)py) * BK_HV;
        dx = k[3] + k[6] * u + k[9] * v;
        dy = k[4] + k[7] * u + k[10] * v;
        dz = k[5] + k[8] * u + k[11] * v;
#if BK_PAL
        {                                                   /* flat bars, one per colour */
            uint32_t bi = (px >= BK_PAL0 && px < BK_PAL0 + BK_PALW * BK_PALN) ? ((px - BK_PAL0) * BK_PALR) >> 12 : BK_PALN;   /* BK_PALW px a colour, the margins white */
            d = bi < BK_PALN ? (int32_t)(18u + bi) : 17;                                    /* bk_mfr row 0 = white, 1.. = the colours */
        }
#else
        h.c = -1;
        blk = bk_cast(st, dx, dy, dz, BK_MAXD, !st->wet, &h);
        if (!blk || blk == B_N) { d = bk_bg(dx, dy, dz); dp = 255; }
        else { d = bk_hitgrey(st, blk, &h, dx, dy, dz); dp = h.t > 31.0f ? 255 : (int32_t)(h.t * 8.0f); }
#if BK_P14
        if (st->wet) d += 3;                                /* under water: murky */
#else
        d = bk_tone[d < 0 ? 0 : d > 16 ? 16 : d];
        if (st->wet) d += 3;                                /* under water: murky */
#endif
#endif
#if BK_PAL
        d = d < 0 ? 0 : d > 40 ? 40 : d;
#else
        d = d < 0 ? 0 : d > 16 ? 16 : d;
        d |= dp << 8;                                       /* grey + depth */
#endif
        o = py * BK_VW + px;
        sh[o] = (uint16_t)d;
        if (st->full == 2u) {
            sh[o + 1u] = (uint16_t)d;
        } else if (st->full == 1u) {
            o = (py & ~1u) * BK_VW + (px & ~1u);        /* the cell's top left (the ray may sit on any of its pixels) */
            sh[o] = (uint16_t)d;
            sh[o + 1u] = (uint16_t)d;
            sh[o + BK_VW] = (uint16_t)d;
            sh[o + BK_VW + 1u] = (uint16_t)d;
        }
    }
    st->ri = ri;
}

/* Screen columns x0 .. x0 + BK_PACK - 1, byte rows 0..6, from the grey levels. */
#pragma FUNC_CANNOT_INLINE(bk_dither)
#pragma CODE_SECTION(bk_dither, ".text")
#pragma FUNCTION_OPTIONS(bk_dither, "--opt_for_space=0")
static void bk_dither(BkState *st, uint32_t x0)
{
    volatile uint8_t *f = st->scr.frame;
    uint32_t x, b, i, y, v, g, fp = st->fph & 3u;                   /* a pattern per frame: a 4-frame cycle */
#if BK_PAL
    if (st->cm == 1u) fp = 0u;                                      /* Mode: Off = the cycle, 1 = frame 0 only */
#endif
    _Pragma("UNROLL(1)")
    for (x = x0; x < x0 + BK_PACK; x++)
        _Pragma("UNROLL(1)")
        for (b = 0u; b <= 6u; b++) {
            v = 0u;
            _Pragma("UNROLL(1)")
            for (i = 0u; i < 8u; i++) {
                y = 8u * b + i;
                g = st->shade[y * BK_VW + x] & 255u;
#if BK_PAL
                if ((g < 17u ? bk_dfr[g][fp] : bk_mfr[g - 17u][fp]) >> (((y & 3u) << 2) | (x & 3u)) & 1u) v |= 1u << i;
#else
#if BK_P14
                if (bk_pfr[g][fp] >> (((y & 3u) << 2) | (x & 3u)) & 1u) v |= 1u << i;
#else
                if (bk_dfr[g][fp] >> (((y & 3u) << 2) | (x & 3u)) & 1u) v |= 1u << i;
#endif
#endif
            }
            f[b * GP_W + x] = (uint8_t)v;
        }
}

/* ------------------------------------------------------------ game */

/* The enemies: asleep beyond 24 blocks; within 16 blocks (or once hit) they
 * walk straight at the player, jump what they bump into, and bite (2)
 * when close, once a second. */
#pragma FUNC_CANNOT_INLINE(bk_enemies)
#pragma CODE_SECTION(bk_enemies, ".text")
static void bk_enemies(BkState *st, float dt)
{
    uint32_t i;
    BkEn *e;
    float dx, dz, d2, n, mx, mz, ny, hw, hh;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < BK_NE; i++) {
        e = &st->en[i];
        dx = st->px - e->x;
        dz = st->pz - e->z;
        d2 = dx * dx + dz * dz;
        if (e->dead || d2 > 576.0f) continue;
        hw = 0.3f;
        hh = 1.7f;
        e->cd -= dt;
        if ((d2 < 256.0f || e->hurt) && d2 > 0.6f) {
            n = bk_rsqrt(d2) * 1.6f * dt;
            mx = dx * n;
            mz = dz * n;
            if (!bk_ebox(st, e->x + mx, e->y, e->z, hw, hh)) e->x += mx;
            else if (e->gr) e->vy = 7.5f;
            if (!bk_ebox(st, e->x, e->y, e->z + mz, hw, hh)) e->z += mz;
            else if (e->gr) e->vy = 7.5f;
        }
        e->vy -= BK_GRAV * dt;
        if (e->vy < -12.0f) e->vy = -12.0f;
        ny = e->y + e->vy * dt;
        if (bk_ebox(st, e->x, ny, e->z, hw, hh)) {
            if (e->vy < 0.0f) { e->y = (float)((int32_t)ny + 1); e->gr = 1u; }
            e->vy = 0.0f;
        } else {
            e->y = ny;
            e->gr = 0u;
        }
        dx = e->y - st->py;
        if (e->cd <= 0.0f && d2 < 1.3f && dx < 1.5f && dx > -1.7f && st->php) {      /* bite */
#ifdef BK_BENCH
            st->bbit = i + 1u;
#endif
            e->cd = 1.0f;
            st->php = st->php > 2u ? st->php - 2u : 0u;
            st->hurtt = 0.25f;
            st->regen = 0.0f;
            bk_sound(st, BK_S_HURT);
        }
    }
}

/* Where along the ray c + d t it passes within r of the point x, y, z (1e9:
 * it doesn't); d is about a unit long. An enemy is two spheres. */
#pragma FUNC_CANNOT_INLINE(bk_sph)
#pragma CODE_SECTION(bk_sph, ".text")
static float bk_sph(const float *c, float dx, float dy, float dz, float x, float y, float z, float r)
{
    float px = x - c[0], py = y - c[1], pz = z - c[2], t = px * dx + py * dy + pz * dz;
    return t > 0.0f && px * px + py * py + pz * pz - t * t < r * r ? t : 1e9f;
}

#pragma FUNC_CANNOT_INLINE(bk_ehit)
#pragma CODE_SECTION(bk_ehit, ".text")
static float bk_ehit(const float *c, float dx, float dy, float dz, const BkEn *e)
{
    float a = bk_sph(c, dx, dy, dz, e->x, e->y + 0.5f, e->z, 0.45f), t;
    t = bk_sph(c, dx, dy, dz, e->x, e->y + 1.3f, e->z, 0.45f);
    return t < a ? t : a;
}

/* A pellet hit the block at cell c: count it (the 8 latest blocks are
 * remembered, they heal after a while); at its strength it breaks. */
#pragma FUNC_CANNOT_INLINE(bk_hit)
#pragma CODE_SECTION(bk_hit, ".text")
static void bk_hit(BkState *st, int32_t c, uint32_t blk)
{
    uint32_t i, j = 0u, found = 0u;
    float w = 1e9f;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < BK_NDMG; i++) {            /* its entry, else the one with the least time left */
        if (st->dtm[i] > 0.0f && st->dcell[i] == c) { j = i; found = 1u; break; }
        if (st->dtm[i] < w) { w = st->dtm[i]; j = i; }
    }
    if (!found) { st->dcell[j] = c; st->dhit[j] = 0u; }
    st->dtm[j] = BK_DMGT;
    if (++st->dhit[j] >= bk_hp[blk]) {
        st->dtm[j] = 0.0f;
        bk_occ(st, (uint32_t)c, -1);
        st->vox[c] = B_AIR;
        bk_shdirty(st, (uint32_t)c);
        if (c == st->tgt) st->tgt = -1;
        bk_sound(st, BK_S_BREAK);
    }
}

/* One pellet of a shot (a call's worth of work each), through the view's middle
 * with a random spread (the first one straight), damaging the first enemy or
 * block it meets. */
#pragma FUNC_CANNOT_INLINE(bk_shoot)
#pragma CODE_SECTION(bk_shoot, ".text")
static void bk_shoot(BkState *st, uint32_t i)
{
    const float *k = st->cam;
    BkHit h;
    BkEn *e;
    uint32_t j, blk, w;
    float a, b, dx, dy, dz, wt, t, tb;
    {
        st->rng = st->rng * 1664525u + 1013904223u;
        a = i ? (float)(int32_t)((st->rng >> 24) - 128u) * BK_SPREAD : 0.0f;
        b = i ? (float)(int32_t)(((st->rng >> 16) & 255u) - 128u) * BK_SPREAD : 0.0f;
        dx = k[3] + k[6] * a + k[9] * b;
        dy = k[4] + k[7] * a + k[10] * b;
        dz = k[5] + k[8] * a + k[11] * b;
        h.c = -1;
        blk = bk_cast(st, dx, dy, dz, BK_RANGE, 0u, &h);
        wt = blk ? h.t : BK_RANGE;                      /* the wall, or an enemy in front of it */
        tb = wt;
        w = BK_NE;
        _Pragma("UNROLL(1)")
        for (j = 0u; j < BK_NE; j++) {
            e = &st->en[j];
            if (e->dead) continue;
            t = bk_ehit(k, dx, dy, dz, e);
            if (t < tb) { tb = t; w = j; }
        }
        if (w < BK_NE) {
            e = &st->en[w];
            e->hurt = 1u;
            if (--e->hp == 0u) {
                e->dead = 1u;
                st->kills++;
                if (st->php < BK_HEALTH) st->php++;
                bk_sound(st, BK_S_BREAK);
            } else {
                bk_sound(st, BK_S_HIT);
            }
        } else if (blk && h.c >= 0 && bk_hp[blk]) {
            bk_hit(st, h.c, blk);
        }
    }
}

/* Turn the unit pair (c, s) by the small angle a (renormalised). */
#pragma FUNC_CANNOT_INLINE(bk_rot)
#pragma CODE_SECTION(bk_rot, ".text")
static void bk_rot(float *c, float *s, float a)
{
    float cc = 1.0f - 0.5f * a * a, ss = a - a * a * a * (1.0f / 6.0f), n = *c * cc - *s * ss;
    *s = *s * cc + *c * ss;
    *c = n;
    n = 1.5f - 0.5f * (*c * *c + *s * *s);
    *c *= n;
    *s *= n;
}

/* Camera from the player: eye, forward, right, up. */
#pragma FUNC_CANNOT_INLINE(bk_camera)
#pragma CODE_SECTION(bk_camera, ".text")
static void bk_camera(BkState *st)
{
    float c = st->yc, s = st->ys, sp = st->ps, cp = st->pc;
    float *k = st->cam;
    k[0] = st->px; k[1] = st->py + 1.5f; k[2] = st->pz;
    k[3] = c * cp; k[4] = sp; k[5] = s * cp;
    k[6] = -s; k[7] = 0.0f; k[8] = c;
    k[9] = -c * sp; k[10] = cp; k[11] = -s * sp;
}



/* One game step per frame; movement scaled by the time since the last. */
#pragma FUNC_CANNOT_INLINE(bk_tick)
#pragma CODE_SECTION(bk_tick, ".text")
static void bk_tick(BkState *st)
{
    uint32_t held = st->keys.held, press = st->press, it, swim;
    float dt = (float)(int32_t)st->calls * BK_DT, a, d, nx, nz, ny, ox, oz, f, sd, mx, mz;
    BkHit h;
    st->press = 0u;
    st->calls = 0u;
    if (dt > 0.1f) dt = 0.1f;
    if (st->mode != BK_PLAY) {          /* title, dead, won: a button goes on */
#if BK_PAL
        if (st->mode == BK_READY && st->gen >= BK_GEN_END) st->mode = BK_PLAY;      /* the bar screen needs no ENTER */
#else
        if (st->mode == BK_READY) {     /* any button starts */
            if (press && st->gen >= BK_GEN_END) st->mode = BK_PLAY;
        } else if (press & GPK_ENTER) { /* ENTER only: the fire button must not skip the result */
            if (st->mode == BK_DEAD) { bk_spawn(st); st->mode = BK_PLAY; }
            else st->sk = 0u;           /* won: a new world */
        }
#endif
        return;
    }
    st->cmode = (held & GPK_HOME) ? 1u : 0u;       /* what the arrows do: HOME held = camera */
    if (st->cmode && (held & (GPK_UP | GPK_DOWN)) && !((held & GPK_UP) && (held & GPK_DOWN))) {
        a = BK_TILT * dt;               /* tilt: small-angle rotation, renormalised, clamped */
        if (held & GPK_DOWN) a = -a;
        bk_rot(&st->pc, &st->ps, a);
        if (st->ps > BK_PS_UP) { st->ps = BK_PS_UP; st->pc = BK_PC_UP; }
        if (st->ps < BK_PS_DN) { st->ps = BK_PS_DN; st->pc = BK_PC_DN; }
    }
    if (st->cmode && (held & (GPK_LEFT | GPK_RIGHT))) {  /* turn (HOME held): slow, then faster; small-angle rotation, renormalised */
        st->turnt += dt;
        a = BK_TURN0 + BK_TURNK * st->turnt;
        if (a > BK_TURN1) a = BK_TURN1;
        a *= (held & GPK_LEFT) ? -dt : dt;
        bk_rot(&st->yc, &st->ys, a);
    } else {
        st->turnt = 0.0f;
    }
    swim = bk_at(st, (int32_t)st->px, (int32_t)(st->py + 0.4f), (int32_t)st->pz) == B_WATER;
    f = ((held & GPK_UP) ? 1.0f : 0.0f) - ((held & GPK_DOWN) ? 0.7f : 0.0f);      /* MOVE mode: forward / back */
    sd = ((held & GPK_RIGHT) ? 0.8f : 0.0f) - ((held & GPK_LEFT) ? 0.8f : 0.0f);  /* strafe */
    if (!st->cmode && (f != 0.0f || sd != 0.0f)) {
        d = BK_SPEED * dt;              /* walk: x then z; a one-block step is climbed */
        if (swim) d *= 0.5f;
        mx = st->yc * f - st->ys * sd;  /* forward (yc, ys), right (-ys, yc) */
        mz = st->ys * f + st->yc * sd;
        ox = st->px;
        oz = st->pz;
        nx = st->px + mx * d;
        if (!bk_box(st, nx, st->py, st->pz)) st->px = nx;
        else if (st->ground && !bk_box(st, nx, st->py + 1.0f, st->pz)) { st->px = nx; st->py += 1.0f; }
        nz = st->pz + mz * d;
        if (!bk_box(st, st->px, st->py, nz)) st->pz = nz;
        else if (st->ground && !bk_box(st, st->px, st->py + 1.0f, nz)) { st->pz = nz; st->py += 1.0f; }
        a = (st->px - ox) * (st->px - ox) + (st->pz - oz) * (st->pz - oz);
        if (a < 0.09f * (mx * mx + mz * mz) * d * d) {        /* blocked: swim up, or jump after a moment */
            if (swim) st->vy = 3.5f;
            else if (st->ground && f > 0.0f) {
                st->push += dt;
                if (st->push > BK_PUSH) { st->push = 0.0f; st->vy = BK_JUMP; st->ground = 0u; }
            }
        } else {
            st->push = 0.0f;
        }
        if (st->ground) {
            st->walk += d;
            if (st->walk > 0.9f) { st->walk = 0.0f; bk_sound(st, BK_S_STEP); }
        }
    } else {
        st->push = 0.0f;
    }
    if ((press & GPK_ENTER) && st->ground && !swim) { st->vy = BK_JUMP; st->ground = 0u; }
    st->vy -= (swim ? 5.0f : BK_GRAV) * dt;                 /* gravity (water: slow sinking) */
    if (st->vy < (swim ? -2.5f : -12.0f)) st->vy = swim ? -2.5f : -12.0f;
    ny = st->py + st->vy * dt;
    if (bk_box(st, st->px, ny, st->pz)) {
        if (st->vy < 0.0f) {
            st->py = (float)((int32_t)ny + 1);
            if (st->vy < -8.0f) bk_sound(st, BK_S_LAND);
            st->ground = 1u;
        }
        st->vy = 0.0f;
    } else {
        st->py = ny;
        st->ground = 0u;
    }
    if (st->py > 30.0f) st->py = 30.0f;

    st->tsec += dt;
    if (st->hurtt > 0.0f) st->hurtt -= dt;
    bk_enemies(st, dt);
    st->regen += dt;
    if (st->regen >= BK_REGEN) {                                                  /* slow regeneration */
        st->regen = 0.0f;
        if (st->php && st->php < BK_HEALTH) st->php++;
    }
    if (!st->php) st->mode = BK_DEAD;
    else if (st->px > st->chx - 1.5f && st->px < st->chx + 1.5f && st->pz > st->chz - 1.5f && st->pz < st->chz + 1.5f &&
             st->py < 5.0f) st->mode = BK_WON;      /* at the chest */

    bk_camera(st);                      /* the looked-at block (water passed through) */
    st->wet = bk_at(st, (int32_t)st->cam[0], (int32_t)st->cam[1], (int32_t)st->cam[2]) == B_WATER;
    h.c = -1;
    h.p = -1;
    st->tblk = bk_cast(st, st->cam[3], st->cam[4], st->cam[5], BK_REACH, 0u, &h);
    if (!st->tblk) h.c = -1;
    st->tgt = h.c;
    st->tprev = st->tblk ? h.p : -1;

    st->prog = 0.0f;                    /* cracks of the looked-at block: its hits so far / what it takes */
    _Pragma("UNROLL(1)")
    for (it = 0u; it < BK_NDMG; it++) {
        if (st->dtm[it] <= 0.0f) continue;
        st->dtm[it] -= dt;
        if (st->dcell[it] == st->tgt && st->tgt >= 0)
            st->prog = (float)st->dhit[it] * bk_rcp((float)bk_hp[st->tblk]);
    }
    if (st->gun > 0.0f) st->gun -= dt;                                           /* pump */
    if (st->flash > 0.0f) st->flash -= dt;
    if ((held & GPK_MENU) && st->gun <= 0.0f && st->bullets) {                   /* fire */
        st->bullets--;
        st->gun = BK_PUMP;
        st->flash = 0.12f;
        st->pel = BK_PELLETS;
        bk_sound(st, BK_S_SHOT);
    }
    if (st->pel) {                      /* a pellet a step */
        st->pel--;
        bk_shoot(st, BK_PELLETS - 1u - st->pel);
    }

    if ((press & GPK_RHYTHM) && st->tprev >= 0) {                                /* place (also into water) */
        it = st->vox[st->tprev];
        st->vox[st->tprev] = (uint8_t)(B_GRASS + st->item);     /* the Item knob: Grass .. Gold, in block order */
        if (bk_box(st, st->px, st->py, st->pz)) {
            st->vox[st->tprev] = (uint8_t)it;                          /* inside you */
            bk_sound(st, BK_S_FAIL);
        } else {
            if (!it) bk_occ(st, (uint32_t)st->tprev, 1);
            bk_shdirty(st, (uint32_t)st->tprev);
            bk_sound(st, BK_S_PLACE);
        }
    }
}

/* ------------------------------------------------------------ screens */

#pragma FUNC_CANNOT_INLINE(bk_cpy)
#pragma CODE_SECTION(bk_cpy, ".text")
static int bk_cpy(char *s, const char *t)
{
    int n = 0;
    _Pragma("UNROLL(1)")
    while (t[n]) { s[n] = t[n]; n++; }
    s[n] = 0;
    return n;
}

/* v (0..999) as decimal text; returns its length. */
#pragma FUNC_CANNOT_INLINE(bk_num)
#pragma CODE_SECTION(bk_num, ".text")
static uint32_t bk_num(char *s, uint32_t v)
{
    uint32_t n = 0u, h = 0u, d = 0u;
    _Pragma("UNROLL(1)")
    while (v >= 100u) { v -= 100u; h++; }
    _Pragma("UNROLL(1)")
    while (v >= 10u) { v -= 10u; d++; }
    if (h) s[n++] = (char)('0' + h);
    if (h || d) s[n++] = (char)('0' + d);
    s[n++] = (char)('0' + v);
    s[n] = 0;
    return n;
}

/* The enemies in view (the enemy sprite scaled by distance) straight into the
 * frame, a column at a time; a column is hidden when the wall in its middle
 * (the depth kept with the grey) is nearer than the enemy. One half of a
 * layer of one enemy a call (rim, then figure; left, then right); 1 once all are done. */
#pragma FUNC_CANNOT_INLINE(bk_sprites)
#pragma CODE_SECTION(bk_sprites, ".text")
static uint32_t bk_sprites(BkState *st)
{
    GpScreen *s = &st->scr;
    const float *k = st->cam;
    const BkEn *e;
    float px, py, pz, fd, rc, iw;
    int32_t xc, wd, yb, ht, x, row, uu, hf;
    uint32_t i, dp;
    _Pragma("UNROLL(1)")
    while (st->sdn < 2u * BK_NE) {
        i = st->sdn >> 1;
        hf = (int32_t)(st->sdn & 1u);
        st->sdn++;
        e = &st->en[i];
        if (e->dead) continue;
        px = e->x - k[0]; py = e->y - k[1]; pz = e->z - k[2];
        fd = px * k[3] + py * k[4] + pz * k[5];
        rc = px * k[6] + pz * k[8];
        if (fd < 0.5f || fd > 20.0f || rc > fd + 1.0f || -rc > fd + 1.0f) continue;
        rc = bk_rcp(fd);
        xc = (int32_t)(63.5f + (px * k[6] + pz * k[8]) * rc * 80.0f);
        wd = (int32_t)(0.4f * 80.0f * rc) + 1;
        yb = (int32_t)(27.5f - (px * k[9] + py * k[10] + pz * k[11]) * rc * 64.0f);
        ht = (int32_t)(1.7f * 64.0f * rc);
        ht += ht >> 4;                   /* the sprite's 37 rows hold a 35-row figure */
        dp = (uint32_t)(int32_t)(fd * 8.0f);
        iw = (float)BK_EN_HW * bk_rcp((float)wd);
        row = yb - (ht >> 1);
        row = row < 0 ? 0 : row > BK_VH - 1 ? BK_VH - 1 : row;
        _Pragma("UNROLL(1)")
        for (x = hf ? xc : xc - wd; x < (hf ? xc + wd : xc); x++) {
            if ((uint32_t)x >= (uint32_t)BK_VW || dp > (st->shade[row * BK_VW + x] >> 8)) continue;
            uu = (int32_t)((float)(hf ? x - xc : xc - 1 - x) * iw);
            if (uu < BK_EN_HW) bk_col(s, BK_EN_OFF, BK_EN_HW, BK_EN_H, uu, x, yb - ht + (ht >> 5), (float)ht * (1.0f / 37.0f));
        }
        return 0u;
    }
    return 1u;
}

/* The bottom line (health in percent, bullets left), the shotgun and the cross in the
 * middle (the view takes rows 0..55): a light cross with a dark ring that shows
 * on any grey. */
#pragma FUNC_CANNOT_INLINE(bk_draw_hud)
#pragma CODE_SECTION(bk_draw_hud, ".text")
static void bk_draw_hud(BkState *st)
{
    GpScreen *s = &st->scr;
    volatile uint32_t *w = (volatile uint32_t *)s->frame;
    uint32_t i, n;
    int32_t y;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 32u; i++) w[224u + i] = 0u;        /* byte row 7 light */
#if BK_PAL
    {                                   /* the bar numbers, centred under each bar */
        char nb[3];
        uint32_t k;
        _Pragma("UNROLL(1)")
        for (k = 0u; k < BK_PALN; k++) {
            uint32_t n = k + 1u;
            nb[0] = (char)(n >= 10u ? '1' : '0' + n);
            nb[1] = (char)(n >= 10u ? '0' + (n - 10u) : 0);
            nb[2] = 0;
            bk_str(s, (int32_t)(BK_PAL0 + BK_PALW * k + (BK_PALW - (n >= 10u ? 7u : 3u)) / 2u), 58, nb, 1);
        }
    }
#else
    n = bk_cpy(st->tb, "HEALTH ");                      /* health and bullets as numbers on the bottom line */
    n += bk_num(st->tb + n, st->php * 10u);
    st->tb[n] = '%'; st->tb[n + 1u] = 0;
    bk_str(s, 6, 58, st->tb, 1);
    bk_num(st->tb + bk_cpy(st->tb, "AMMO "), st->bullets);
    bk_str(s, 72, 58, st->tb, 1);
    y = st->flash > 0.0f ? 2 : 0;       /* the shotgun at the bottom, kicking back for a moment, a flash at its muzzle */
    bk_blit(s, BK_GN_OFF, BK_GN_W, BK_GN_A, BK_GN_HW, BK_GN_M, BK_GN_H - y, 64, 56 - BK_GN_H + y);
    if (y) bk_blit(s, BK_FL_OFF, BK_FL_W, BK_FL_A, BK_FL_HW, BK_FL_M, BK_FL_H, 64, 44 - BK_GN_H);
    bk_blit(s, BK_CR_OFF, BK_CR_W, BK_CR_A, BK_CR_HW, BK_CR_M, BK_CR_H, 64, 44 - BK_GN_H + (BK_FL_H >> 1) - (BK_CR_H >> 1));   /* centred on the middle of the flash */
    if (st->hurtt > 0.0f) {                             /* bitten: the top and bottom flash */
        bk_fill(s, 0, 0, 127, 1, 2);
        bk_fill(s, 0, 54, 127, 55, 2);
    }
    if (st->mode >= BK_DEAD) {                          /* dead or won */
        bk_panel(s, 22, 14, 105, 46);
        if (st->mode == BK_DEAD) {
            bk_str(s, 48, 22, "YOU DIED", 1);
        } else {
            bk_str(s, 36, 19, "TREASURE FOUND", 1);
            bk_num(st->tb + bk_cpy(st->tb, "TIME "), (uint32_t)(int32_t)st->tsec);
            bk_str(s, 40, 26, st->tb, 1);
            bk_num(st->tb + bk_cpy(st->tb, "KILLS "), st->kills);
            bk_str(s, 40, 32, st->tb, 1);
        }
        bk_str(s, 42, 39, "PRESS ENTER", 1);
    }
#endif
}

/* Title (READY): the static cover (screen.png) decoded into the frame, 512
 * frame bytes a step (its RLE: a byte, or a pair of equal bytes and the extra
 * repeats); other box text while the world is made. 2 steps; 1 when done. */
#pragma FUNC_CANNOT_INLINE(bk_draw_title)
#pragma CODE_SECTION(bk_draw_title, ".text")
static uint32_t bk_draw_title(BkState *st)
{
    volatile uint8_t *f = st->scr.frame;
    const volatile uint8_t *in = (const volatile uint8_t *)_Fx_SFX_Shooter_Pic;
    uint32_t o = 0u, d = 0u, lim = 512u, b, n;
    if (st->step != 0u) { o = st->topos; d = st->tdpos; lim = 1024u; }   /* a run may cross 512: never aim past 1024 */
    _Pragma("UNROLL(1)")
    while (o < lim) {
        b = in[d++];
        n = 1u;
        if (in[d] == b) { n = (uint32_t)in[d + 1u] + 2u; d += 2u; }
        _Pragma("UNROLL(1)")
        while (n-- && o < 1024u) f[o++] = (uint8_t)b;
    }
    st->topos = o;
    st->tdpos = d;
    if (st->step == 0u) return 0u;
    if (st->gen < BK_GEN_END) {
        _Pragma("UNROLL(1)")
        for (n = 0u; n < BK_WAIT_N; n++) {
            f[BK_WAIT_AT + n] = bk_wait[n];
            f[BK_WAIT_AT + 128u + n] = bk_wait[BK_WAIT_N + n];
        }
    } else if (st->tblink >= BK_TSHOW) {     /* hidden half of the blink: the box is covered with the star pattern (period 16) of the left edge */
        _Pragma("UNROLL(1)")
        for (n = BK_TBOX_L; n <= BK_TBOX_R; n++) {
            f[640u + n] = f[640u + (n & 15u)];
            f[768u + n] = f[768u + (n & 15u)];
        }
    }
    return 1u;
}

/* The finished frame out (the blank knobs' columns light). */
#pragma FUNC_CANNOT_INLINE(bk_submit)
#pragma CODE_SECTION(bk_submit, ".text")
static void bk_submit(BkState *st)
{
    st->scr.frame[1] = 0u;
    st->scr.frame[GP_W - 2] = 0u;
    st->scr.frame[GP_W - 1] = 0u;
    gp_scr_submit(&st->scr);
}

/* Frame start: game step, camera; moved = rays fill whole cells, still =
 * the next pixel of each cell. */
#pragma FUNC_CANNOT_INLINE(bk_frame)
#pragma CODE_SECTION(bk_frame, ".text")
static void bk_frame(BkState *st)
{
    uint32_t i, moved = 0u;
    bk_tick(st);
    bk_camera(st);
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 6u; i++) {
        if (st->cam[i] != st->lcam[i]) moved = 1u;
        st->lcam[i] = st->cam[i];
    }
#if BK_MOVEMODE == 1                    /* turning / tilting: 2 x 2 fill; walking: the next pixel, older ones kept */
    if (turned) { st->ph = 0u; st->full = 1u; }
    else { st->ph = (st->ph + 1u) & 3u; st->full = 0u; }
#elif BK_MOVEMODE == 2                  /* moving: 2 x 2 fill with the offset cycling */
    if (moved) { st->ph = (st->ph + 1u) & 3u; st->full = 1u; }
    else { st->ph = (st->ph + 1u) & 3u; st->full = 0u; }
#elif BK_MOVEMODE == 3                  /* moving: 2 x 1 fill (twice the rays a picture) */
    if (moved) { st->ph = 0u; st->full = 2u; }
    else { st->ph = (st->ph + 1u) & 3u; st->full = 0u; }
#elif BK_MOVEMODE == 4                  /* moving: a ray per pixel (4 times the rays a picture) */
    if (moved) { st->ph = 0u; st->full = 3u; }
    else { st->ph = (st->ph + 1u) & 3u; st->full = 0u; }
#else                                   /* moving: 2 x 2 fill, offset 0 */
    if (moved) { st->ph = 0u; st->full = 1u; }
    else { st->ph = (st->ph + 1u) & 3u; st->full = 0u; }
#endif
    st->ri = 0u;
    st->rs = 1u;
}

/* ------------------------------------------------------------ audio */

#ifdef BK_BENCH
/* Emulator bench (never in a release): no OS, the screen always shown, a scripted player (BK_BHELD = buttons held while
 * playing, BK_BTELE = move the player to BK_BX / BK_BY / BK_BZ facing BK_BYC / BK_BYS once), the frame at call BK_BCAP
 * streamed out afterwards (8 bytes a call into the left channel's first samples, fx[8] = index, fx[9] = 31415), the
 * call's cycles in fx[10]. */
#ifndef BK_BCAP
#define BK_BCAP 12000u
#endif
#ifndef BK_BHELD
#define BK_BHELD 0u
#endif
#pragma FUNC_CANNOT_INLINE(bk_run)
#pragma CODE_SECTION(bk_run, ".text")
static void bk_run(unsigned int *ctx);

void Fx_SFX_Shooter(unsigned int *ctx)
{
    volatile unsigned int *arena = (volatile unsigned int *)(uintptr_t)ctx[3];
    float *fx = (float *)(uintptr_t)ctx[5];
    uintptr_t base = (uintptr_t)arena[0], end = (uintptr_t)arena[1] & ~(uintptr_t)7u;
    BkState *st = (BkState *)((end - BK_TOP_FREE - sizeof(BkState)) & ~(uintptr_t)63u);
    uint32_t t0, i, ok = base && st->magic0 == BK_MAGIC;
    if (!ok) TSCL = 0u;
    t0 = TSCL;
    bk_run(ctx);
    if (!ok) return;
    fx[10] = (float)(TSCL - t0);
    fx[11] = (float)st->php;
    fx[12] = (float)st->kills;
    fx[13] = (float)st->mode;
    fx[14] = (float)st->bullets;
    fx[15] = (float)st->bbit;
    if (st->bcap && st->bq < 128u) {
        for (i = 0u; i < 8u; i++) fx[i] = (float)st->bo[st->bq * 8u + i];
        fx[8] = (float)st->bq;
        fx[9] = 31415.0f;
        st->bq++;
    }
}

static void bk_run(unsigned int *ctx)
#else
void Fx_SFX_Shooter(unsigned int *ctx)
#endif
{
    unsigned int *magicSrc = (unsigned int *)(uintptr_t)ctx[12];
    unsigned int *magicDst = (unsigned int *)(uintptr_t)(*(unsigned int *)(uintptr_t)ctx[11]);
    float *params = (float *)(uintptr_t)ctx[1];
    float *fx = (float *)(uintptr_t)ctx[5];      /* read by the tracker, then the sounds written */
    volatile unsigned int *arena = (volatile unsigned int *)(uintptr_t)ctx[3];
    uint32_t *info = (uint32_t *)_Fx_SFX_Shooter_Info;
    uint32_t pic = (uint32_t)(uintptr_t)_Fx_SFX_Shooter_Pic;
    uint32_t now = TSCL, slot = (uint32_t)ctx[0], fw, own, sound, i, n, k, kp, kr, done;
    const ZmFw *t;
    BkState *st;
    int shown;

    *magicDst = *magicSrc;
    if (!arena) return;
    {
        uintptr_t base = (uintptr_t)arena[0];
        uintptr_t end = (uintptr_t)arena[1] & ~(uintptr_t)7u;
        if (base == 0u || end <= base + BK_TOP_FREE + sizeof(BkState) + 64u) return;
        st = (BkState *)((end - BK_TOP_FREE - sizeof(BkState)) & ~(uintptr_t)63u);
    }
#ifdef BK_BENCH
    now = st->magic0 == BK_MAGIC ? st->bn * 1000u + 7u : 7u;   /* the same game on every run */
#endif
    if (st->magic0 != BK_MAGIC || st->magic1 != BK_MAGIC) {
        /* Clear all but the blocks (written whole by the generation). */
        volatile uint32_t *w = (volatile uint32_t *)st;
        n = (uint32_t)((uintptr_t)st->vox - (uintptr_t)st) >> 2;
        _Pragma("UNROLL(1)")
        for (i = 0u; i < n; i++) w[i] = 0u;
        gp_keys_init(&st->keys);
        gp_scr_init(&st->scr, bk_tcalls, now);
        gp_scr_cover(info, pic);
        st->tgt = -1;
        st->tprev = -1;
        st->ps = 0.0f; st->pc = 1.0f;
        st->magic0 = BK_MAGIC;
        st->magic1 = BK_MAGIC;
        return;
    }
    if (st->fwx != ~st->fwc || st->fwc > ZM_NFW) {
        st->fwc = zm_fw_ok();
        st->fwx = ~st->fwc;
    }
    fw = st->fwc;
    t = fw ? &zm_fws[fw - 1u] : 0;
    own = t && slot < t->slots && ZM_U32(t->rec + 44u * slot + 4u) == BK_ID;
    if (t && !own) { gp_keys_run(&st->keys, fw, 0u, 0); return; }   /* being replaced: the buttons go back to the OS */

    gp_scr_away(&st->scr, info, pic, now);
    shown = gp_scr_shown(&st->scr, t, fw, slot, info, pic, bk_tcalls);
#ifdef BK_BENCH
    shown = 1;
    if (gp_scr_service(&st->scr, t, info, shown)) st->scr.since = 0u;
#else
    gp_scr_service(&st->scr, t, info, shown);
#endif
    if (st->scr.since < st->psince && BK_GAP < GP_GAP) st->scr.since = GP_GAP - BK_GAP;   /* a frame was just posted: the next one sooner */
    st->psince = st->scr.since;
    if (fw == ZM_FW_G1ON) {             /* the pedal's buttons: taken while the game is on and shown */
        int kon = shown && params[0] >= 0.5f;
        gp_keys_run(&st->keys, fw, GPK_ARROWS | GPK_MENU | GPK_RHYTHM | GPK_HOME | GPK_ENTER, kon);
        gp_keys_take(&st->keys, &kp, &kr);
        st->press = kon ? st->press | kp : 0u;      /* the press that brought the game on screen must not start it */
    }
#ifdef BK_BENCH
    {
        uint32_t c = st->bn++;
        st->keys.held = 0u;
        if (st->mode == BK_READY && st->gen >= BK_GEN_END && (c & 63u) == 0u) st->press |= GPK_ENTER;
        if (st->mode == BK_PLAY) {
            st->keys.held = BK_BHELD;
#ifdef BK_BTELE
            if (!st->bt) {
                st->bt = 1u;
                st->px = BK_BX; st->py = BK_BY; st->pz = BK_BZ;
                st->yc = BK_BYC; st->ys = BK_BYS;
            }
#endif
#ifdef BK_BEN
            if (st->bt < 2u) {          /* BK_BEN = the enemy to put BK_BDIST blocks ahead of the player */
                BkEn *e = &st->en[BK_BEN];
                st->bt = 2u;
                e->x = st->px + st->yc * BK_BDIST; e->z = st->pz + st->ys * BK_BDIST; e->y = st->py;
                e->dead = 0u; e->hp = 8u;
            }
#endif
        }
    }
#endif
    if (params[0] < 0.5f) return;       /* off */

#if BK_ONE
    k = 0u;                             /* one knob (Mode): no seed, no item */
#else
    k = zm_knob(params[5u + BK_K_SEED], BK_SEED_MAX);
#endif
    if (st->sk != k + 1u) {             /* Seed turned (or first look): a new world */
        st->sk = k + 1u;
        st->gen = 0u;
        st->mode = BK_READY;
        st->rs = 0u;
        st->shn = 0u;
        st->shc = 0u;
        st->seed = k ? (bk_hash(k, 99u, 0x2545F491u) | 1u) : (now | 1u);
    }
    if (st->gen < BK_GEN_END) { bk_gen(st, st->gen); if (++st->gen == BK_GEN_END) st->twait = st->tblink = 0u; }   /* the world, a step a call */
    else bk_shstep(st);                 /* shadow columns around a broken / placed block */

    sound = zm_knob(params[5u + BK_K_SOUND], BK_SOUND_MAX);
#if BK_PAL
    st->cm = sound;
#endif
#if BK_ONE
    st->item = 0u;
#else
    st->item = zm_knob(params[5u + BK_K_ITEM], BK_ITEMS - 1u);
#endif
    {                                   /* only the game sounds (the guitar muted) */
        float ph = st->sph, inc = st->sinc, v;
        float a = st->scalls ? st->samp * st->sgain : 0.0f;
        uint32_t rn = st->rng;
        _Pragma("UNROLL(1)")
        for (i = 0u; i < 8u; i++) {
            if (inc < 0.0f) {                   /* noise (the shot) */
                rn = rn * 1664525u + 1013904223u;
                v = (float)(int32_t)rn * (a * 9.3132257e-10f);
            } else {
                ph += inc;
                if (ph >= 1.0f) ph -= 1.0f;
                v = ph < 0.5f ? a : -a;
            }
            fx[i] = v;
            fx[8u + i] = v;
        }
        st->rng = rn;
        st->sph = ph;
    }
    if (st->scalls) {
        st->sinc *= st->smul;
        st->samp *= st->sdec;
        if (--st->scalls == 0u) bk_seg_start(st, bk_seg[st->sseg].next);
    }
    st->sgain = (float)(sound * sound) * 0.00175f;

    if (!shown) return;
    st->calls++;
    if (st->mode == BK_READY) {
        st->rs = 0u;                    /* the 3D view waits */
        st->rdy = 0u;
        st->dc = 0u;
        if (st->scr.phase != GP_IDLE) return;
        if (st->step == 0u) {
            bk_tick(st);
            if (st->twait) { st->twait--; return; }
        }
        done = bk_draw_title(st);
        if (done) { bk_submit(st); st->step = 0u; st->twait = BK_TITLE; if (++st->tblink >= BK_TPERIOD) st->tblink = 0u; }
        else st->step++;
        return;
    }
    st->step = 0u;
    st->twait = 0u;
    if (st->scr.phase == GP_IDLE && st->rdy) {  /* the screen, up to ~50 times a second: the latest grey levels */
        if (st->dc < GP_W) {                    /* dithered with this frame's phase (a call each, instead of rays), */
            bk_dither(st, st->dc);
            st->dc += BK_PACK;
            return;
        }
        if (!bk_sprites(st)) return;            /* then the enemies, */
        bk_draw_hud(st);                        /* the lines, and out */
        bk_submit(st);
#ifdef BK_BENCH
        if (st->bn >= BK_BCAP && !st->bcap) {
            volatile uint8_t *f = st->scr.frame;
            for (i = 0u; i < 1024u; i++) st->bo[i] = f[i];
            st->bcap = 1u;
        }
#endif
        st->sdn = 0u;
        st->dc = 0u;
        st->fph++;
        return;
    }
    if (st->rs == 0u) {                 /* game step, camera, the rays start */
        bk_frame(st);
        return;
    }
    bk_rays(st, BK_RAYS);               /* rays: also while the last frame is sent */
    if (st->ri >= BK_NRAYS(st)) { st->ri = 0u; st->rs = 0u; st->rdy = 1u; }
}

/* ------------------------------------------------------------ knob texts */

#pragma CODE_SECTION(GetString_BkItem, ".text")
int GetString_BkItem(unsigned int v, char *s)
{
    bk_tcalls++;
#if BK_PAL
    return bk_cpy(s, "");
#else
    {
        int n = bk_cpy(s, bk_name[v < BK_ITEMS ? v : 0u]), i;      /* the block's name, lower case after the first letter */
        _Pragma("UNROLL(1)")
        for (i = 1; i < n; i++) s[i] += 32;
        return n;
    }
#endif
}

/* Seed: "Rnd", 1..99. */
#pragma CODE_SECTION(GetString_BkSeed, ".text")
int GetString_BkSeed(unsigned int v, char *s)
{
    bk_tcalls++;
#if BK_PAL
    s[0] = 0;
    return 0;
#endif
    if (!v) { s[0] = 'R'; s[1] = 'n'; s[2] = 'd'; s[3] = 0; return 3; }
    return (int)bk_num(s, v > 99u ? 99u : v);
}

#pragma CODE_SECTION(GetString_BkSnd, ".text")
int GetString_BkSnd(unsigned int v, char *s)
{
    bk_tcalls++;
    if (!v) { s[0] = 'O'; s[1] = 'f'; s[2] = 'f'; s[3] = 0; return 3; }
    return (int)bk_num(s, v > 10u ? 10u : v);
}
