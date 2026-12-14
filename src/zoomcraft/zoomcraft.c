/* ZoomCraft (effect name ZoomCrft): a 3D block world on the effect's screen, played with the pedal's buttons
 * (SFX 529, gamepad library: src/common/gamepad).
 *
 * World: 64 x 64 blocks, 24 high: hills, stone with ore below, caves, lakes
 * up to the sea level, sand around them, trees. Made when the effect loads
 * from the Seed knob (Rnd = a new world each time, 1..99 = always the same
 * world; turning Seed makes the new world at once). It lives in RAM only:
 * your changes are gone after a patch switch or a power cycle.
 *
 * Play (G1on family; the pedal's buttons are taken while the effect is on and
 * shown): ENTER toggles what the arrows do. MOVE (the start): UP / DOWN walk
 * forward / back, LEFT / RIGHT strafe. CAM: UP / DOWN tilt the view smoothly,
 * LEFT / RIGHT turn. One-block steps are climbed by themselves; walking
 * against a higher wall jumps up to 2 blocks; in water you swim slowly and
 * walking against the bank climbs out. HOME jumps, MENU digs the block in
 * the middle of the view (hold; harder blocks take longer), RHYTHM places the
 * block chosen with the Item knob against the one looked at. Crafting is
 * automatic: placing an item you have none of makes it from its parts if you
 * have them (Wood -> 4 Plank, 2 Stone -> Brick, 2 Sand + Plank -> Glass,
 * 4 Ore -> Gold), else the top line says what is missing. Turning starts slow
 * (aiming) and speeds up while held.
 *
 * View: 128 x 48 pixels, one ray per pixel, 1/4 of them a frame: while the
 * view moves each ray fills its 2 x 2 cell (sharp enough, quick); standing
 * still, the other 3 pixels of each cell follow in the next frames (full
 * sharpness). Each ray is a 3D grid walk (DDA); the result is a grey level
 * 0..16 (block texture, face light, block edges, distance fog) that a
 * 4 x 4 ordered dither turns into pixels. The dither runs on its own, ~50
 * times a second, on the latest grey levels, its thresholds shifted a step
 * every frame (4-frame cycle: temporal dithering, steadier greys); the rays
 * go on in between (a new picture every ~20 frames a second). The sky is plain white (no
 * dither), the looked-at block gets an outline and
 * cracks while it is dug. The block in your hand shows bottom left.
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
#define ZM_DESC        _Fx_SFX_ZoomCrft_Desc
#define ZM_MAGIC       0x424B4C31u      /* "BKL1" (zmenu needs one; no stream used) */
#define ZM_FLOPPY_FXID 530u             /* zmenu needs it; no Floppy used */
#include "zmenu.h"
#define GP_NBIND       1u               /* (gp_map.h needs it; no bindings used) */
#define GPK_MS         0                /* G1on family only */
#include "gamepad.h"

extern unsigned int _Fx_SFX_ZoomCrft_Info[];
extern unsigned int _Fx_SFX_ZoomCrft_Pic[];

#pragma CODE_SECTION(Fx_SFX_ZoomCrft, ".audio")

#define BK_MAGIC    0x424B4136u         /* "BKA6"; new value on any state layout change */
#define BK_FXID     529u
#define BK_ID       ((7u << 24) | BK_FXID)  /* own slot record word +4 */
#define BK_TOP_FREE 512u                /* arena end kept free (midibus port, fxinfo block) */

#define BK_K_ITEM   0u                  /* knobs, 0-based */
#define BK_K_SEED   1u
#define BK_K_SOUND  2u
#define BK_ITEMS    8u
#define BK_SEED_MAX 99u
#define BK_SOUND_MAX 10u

/* World: x, z 0..63, y 0..23; cell index (y << 12) | (z << 6) | x. */
#define BK_WX       64
#define BK_WY       24
#define BK_NV       98304u
#define BK_SEA      7                   /* water up to this y */
#define BK_G_CAVE   128u                /* gen steps: 0..127 half rows, */
#define BK_CAVES    12u                 /* .. 12 caves, */
#define BK_G_TREE   (BK_G_CAVE + BK_CAVES)
#define BK_TREES    24u                 /* .. 24 tree tries, */
#define BK_GEN_END  (BK_G_TREE + BK_TREES + 1u)     /* .. the spawn */

/* View: 128 x 48 pixels (byte rows 1..6 = y 8..55), 64 x 24 rays a frame. */
#define BK_VW       128
#define BK_NR       1536u
#define BK_RAYS     8u                  /* rays per audio call */
#define BK_PACK     8u                  /* screen columns dithered per call */
#define BK_GAP      110u                /* calls between posted frames: ~50 a second (the library's GP_GAP is 184) */
#define BK_STEPS    48                  /* grid steps a ray may take */
#define BK_MAXD     20.0f               /* blocks a ray sees */
#define BK_FOG0     12.0f               /* fog starts here .. */
#define BK_FOGK     0.4f                /* .. and is full 1 / BK_FOGK later */
#define BK_FOGG     0                   /* the fog's grey: white, like the sky (land past the view: the same) */
#define BK_REACH    4.5f                /* blocks you can dig / place */
#define BK_HU       0.0125f             /* a pixel: 64 x 0.0125 = 0.8 half wide .. */
#define BK_HV       0.015625f           /* .. 24 x 0.015625 = 0.375 half high (tall pixels) */

#define BK_SPEED    3.5f                /* blocks / s */
#define BK_TURN0    0.7f                /* rad / s when a turn starts .. */
#define BK_TURNK    3.0f                /* .. + this x seconds held .. */
#define BK_TURN1    2.5f                /* .. up to this */
#define BK_GRAV     22.0f
#define BK_JUMP     10.2f               /* up-speed of a jump: 2.36 blocks high */
#define BK_PUSH     0.25f               /* seconds of Fwd against a wall before the jump */
#define BK_DT       (8.0f / 44100.0f)   /* seconds a call */

enum { BK_READY, BK_PLAY };
/* blocks */
enum { B_AIR, B_GRASS, B_DIRT, B_STONE, B_WOOD, B_LEAF, B_SAND, B_ORE, B_PLANK,
       B_BRICK, B_GLASS, B_GOLD, B_ROCK, B_WATER, B_N };
/* sounds: chains in bk_seg */
enum { BK_S_STEP = 1, BK_S_HIT = 2, BK_S_BREAK = 3, BK_S_PLACE = 4, BK_S_CRAFT = 5,
       BK_S_LAND = 7, BK_S_FAIL = 8 };
/* top-line messages */
enum { BK_M_NONE, BK_M_CRAFT, BK_M_NEED, BK_M_NO };

typedef struct {
    uint32_t magic0;
    uint32_t fwc, fwx;                  /* OS (ZM_FW_*, 0 unknown), inverted copy */
    uint32_t press;                     /* buttons (GPK_*) pressed since the last game tick */
    uint32_t step;                      /* drawing step (title screen) */
    uint32_t mode;
    uint32_t seed, gen, sk;             /* world seed, generation step, Seed knob as last seen (+1) */
    uint32_t calls;                     /* calls since the last tick (shown, on) */
    uint32_t rs, ri;                    /* render stage (0 tick, 1 rays), ray */
    uint32_t dc, fph, rdy, psince;      /* next column to dither, frames sent (the dither's phase), a ray frame is done, `since` last call */
    uint32_t ph, full;                  /* pixel of each 2 x 2 cell this frame, 1 = fill the cell */
    uint32_t item, cmode;               /* block to place, arrows: 0 move, 1 camera */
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
    float prog, hitt;                   /* dig progress 0..1, time to the next hit sound */
    uint32_t msg, marg, msg_c;          /* top-line message, its item, calls left */
    uint32_t sseg, scalls, sprio;
    float sph, sinc, smul, samp, sdec, sgain;
    uint16_t inv[B_N];
    uint8_t shade[BK_VW * 48];          /* grey per pixel, 0 light .. 16 dark */
    GpKeys keys;
    GpScreen scr;
    uint8_t vox[BK_NV];                 /* last: not cleared (the generation writes all of it) */
    uint32_t magic1;
} BkState;

/* A ray's hit. */
typedef struct { int32_t c, p; uint32_t face; float t, u, v; } BkHit;

/* Knob-text calls (G1on: a knob page is on screen). The only global. */
static volatile uint32_t bk_tcalls = 0;

/* Looks, per block: side and top: darkness, texture (4 x 4, bit 4 row +
 * column, row 0 at the top), darkness added on texture bits (signed). */
typedef struct { uint8_t sd; int8_t sk; uint16_t st; uint8_t td; int8_t tk; uint16_t tt; } BkLook;
static const BkLook bk_look[B_N] = {
    {  0,  0, 0x0000u,  0,  0, 0x0000u },  /* air */
    {  6, -5, 0x000Fu,  2,  2, 0x0410u },  /* grass: dirt sides, light grass top band */
    {  6,  2, 0x2104u,  6,  2, 0x2104u },  /* dirt */
    {  5,  2, 0x0420u,  5,  2, 0x0420u },  /* stone */
    {  7,  3, 0x4444u,  4,  3, 0x0660u },  /* wood: a bark stripe, a ring on top */
    {  8,  3, 0x0A50u,  8,  3, 0x0A50u },  /* leaves */
    {  2,  2, 0x0100u,  2,  2, 0x0100u },  /* sand */
    {  5,  8, 0x0660u,  5,  8, 0x0660u },  /* ore: a dark spot in stone */
    {  3,  3, 0x0F00u,  3,  3, 0x0F00u },  /* plank */
    {  6, -4, 0x0F00u,  6, -4, 0x0F00u },  /* brick: light mortar */
    {  1,  6, 0x0000u,  1,  6, 0x0000u },  /* glass: only the edges */
    {  4, -3, 0x0240u,  4, -3, 0x0240u },  /* gold: light glints */
    { 11,  2, 0x0660u, 11,  2, 0x0660u },  /* bedrock */
    {  5,  3, 0x0F00u,  4,  3, 0x00C3u },  /* water: ripples */
};

/* Dig speed (1 / seconds; 0 = can't) and what a dug block gives. */
static const float bk_rate[B_N] = { 0.0f, 2.5f, 2.5f, 0.8f, 1.2f, 5.0f, 3.0f, 0.6f, 1.5f, 0.7f, 2.0f, 0.5f, 0.0f, 0.0f };
static const uint8_t bk_drop[B_N] = { 0, B_DIRT, B_DIRT, B_STONE, B_WOOD, 0, B_SAND, B_ORE, B_PLANK, B_BRICK, B_GLASS, B_GOLD, 0, 0 };
static const char bk_name[B_N][6] = { "", "GRASS", "DIRT", "STONE", "WOOD", "LEAF", "SAND", "ORE", "PLANK", "BRICK", "GLASS", "GOLD", "ROCK", "WATER" };

/* Item knob: the blocks you can place, and their knob texts. */
static const uint8_t bk_items[BK_ITEMS] = { B_DIRT, B_STONE, B_WOOD, B_PLANK, B_BRICK, B_GLASS, B_SAND, B_GOLD };
static const char bk_iname[BK_ITEMS][6] = { "Dirt", "Stone", "Wood", "Plank", "Brick", "Glass", "Sand", "Gold" };

/* Recipes: out, count made, part a x na, part b x nb. */
typedef struct { uint8_t out, n, a, na, b, nb; } BkRecipe;
static const BkRecipe bk_rec[4] = {
    { B_PLANK, 4, B_WOOD, 1, 0, 0 },
    { B_BRICK, 1, B_STONE, 2, 0, 0 },
    { B_GLASS, 1, B_SAND, 2, B_PLANK, 1 },
    { B_GOLD, 1, B_ORE, 4, 0, 0 },
};

/* Pitch limits (sin, cos): up 48 degrees, down 64 degrees. */
#define BK_PS_UP    0.7431f
#define BK_PC_UP    0.6691f
#define BK_PS_DN    (-0.8988f)
#define BK_PC_DN    0.4384f
#define BK_TILT     1.1f                /* rad / s */

/* Cave walk directions (x, z). */
static const int8_t bk_dir[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };

/* 4 x 4 ordered dither: a pixel is dark if its grey > this. */
static const uint8_t bk_bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

/* Cracks while digging, by progress quarter. */
static const uint16_t bk_crack[4] = { 0x0000u, 0x0420u, 0x1668u, 0x7BDEu };

/* Sound segments: start Hz, pitch x per call, calls, the next segment, priority, level x per call. */
typedef struct { float hz, mul; uint16_t calls; uint8_t next, prio; float dec; } BkSeg;
static const BkSeg bk_seg[9] = {
    { 0.0f,    1.0f,    0u,    0u, 0u, 1.0f },     /* none */
    { 180.0f,  0.995f,  60u,   0u, 0u, 0.95f },    /* 1 step / look: a soft tick */
    { 900.0f,  0.995f,  120u,  0u, 1u, 0.97f },    /* 2 dig hit */
    { 320.0f,  0.993f,  600u,  0u, 2u, 0.993f },   /* 3 block breaks: a falling blip */
    { 200.0f,  0.997f,  300u,  0u, 2u, 0.985f },   /* 4 placed: a thud */
    { 660.0f,  1.0f,    400u,  6u, 3u, 0.997f },   /* 5 crafted: two notes up */
    { 990.0f,  1.0f,    900u,  0u, 3u, 0.997f },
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

#pragma FUNC_CANNOT_INLINE(bk_num)
#pragma CODE_SECTION(bk_num, ".text")
static int32_t bk_num(GpScreen *s, int32_t x, int32_t y, uint32_t v)
{
    return gp_num(s, x, y, v, 1u, 1);
}

GP_INLINE(bk_digits)
static inline int32_t bk_digits(uint32_t v)
{
    return v >= 100u ? 3 : v >= 10u ? 2 : 1;
}

#pragma FUNC_CANNOT_INLINE(bk_fill)
#pragma CODE_SECTION(bk_fill, ".text")
static void bk_fill(GpScreen *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t v)
{
    gp_fill(s, x0, y0, x1, y1, v);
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

GP_INLINE(bk_hash)
static inline uint32_t bk_hash(uint32_t x, uint32_t z, uint32_t s)
{
    uint32_t h = x * 374761393u + z * 668265263u + s;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

GP_INLINE(bk_idx)
static inline uint32_t bk_idx(uint32_t x, uint32_t y, uint32_t z)
{
    return (y << 12) | (z << 6) | x;
}

/* Ground height 4..18: value noise on a 16-block grid (0..11) plus a 4-block
 * grid (0..3), bilinear with shifts only. */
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
    return 4 + (int32_t)((v1 * 3u) >> 10) + (int32_t)(v2 >> 4);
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

/* One generation step: g 0..127 = half a row of columns, then a cave each,
 * a tree try each, the spawn. */
#pragma FUNC_CANNOT_INLINE(bk_gen)
#pragma CODE_SECTION(bk_gen, ".text")
static void bk_gen(BkState *st, uint32_t g)
{
    volatile uint8_t *v = st->vox;
    uint32_t s = st->seed, x, z, y, b, r, n, d;
    int32_t h, dx, dz, dy, rr, cx, cy, cz;
    if (g < BK_G_CAVE) {
        z = g >> 1;
        _Pragma("UNROLL(1)")
        for (x = (g & 1u) << 5; x < ((g & 1u) << 5) + 32u; x++) {
            h = bk_height(s, x, z);
            _Pragma("UNROLL(1)")
            for (y = 0u; y < (uint32_t)BK_WY; y++) {
                if (y == 0u) b = B_ROCK;
                else if ((int32_t)y < h - 3) b = ((int32_t)y < h - 4 && (bk_hash(x + (y << 6), z, s ^ 0xA511u) & 15u) == 0u) ? B_ORE : B_STONE;
                else if ((int32_t)y <= h) b = h <= BK_SEA + 1 ? B_SAND : (int32_t)y == h ? B_GRASS : B_DIRT;
                else if ((int32_t)y <= BK_SEA) b = B_WATER;
                else b = B_AIR;
                v[bk_idx(x, y, z)] = (uint8_t)b;
            }
        }
        return;
    }
    if (g < BK_G_TREE) {                /* a cave: a random walk carving 2 x 2 x 2 */
        n = g - BK_G_CAVE;
        cx = 4 + (int32_t)(((bk_hash(n, 11u, s) & 63u) * 56u) >> 6);
        cz = 4 + (int32_t)(((bk_hash(n, 12u, s) & 63u) * 56u) >> 6);
        cy = 3 + (int32_t)(bk_hash(n, 13u, s) & 7u);
        d = bk_hash(n, 14u, s) & 7u;
        _Pragma("UNROLL(1)")
        for (r = 0u; r < 48u; r++) {
            b = bk_hash(n * 64u + r, 17u, s);
            if ((b & 3u) == 0u) d = (d + 1u) & 7u;
            else if ((b & 3u) == 1u) d = (d - 1u) & 7u;
            cx += bk_dir[d][0];
            cz += bk_dir[d][1];
            if (((b >> 4) & 7u) == 0u) cy++;
            else if (((b >> 4) & 7u) == 1u) cy--;
            if (cx < 1) cx = 1; else if (cx > BK_WX - 3) cx = BK_WX - 3;
            if (cz < 1) cz = 1; else if (cz > BK_WX - 3) cz = BK_WX - 3;
            if (cy < 1) cy = 1; else if (cy > BK_WY - 3) cy = BK_WY - 3;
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
    if (g < BK_GEN_END - 1u) {          /* a tree, not near the spawn */
        x = 4u + (((bk_hash(g, 77u, s) & 63u) * 56u) >> 6);
        z = 4u + (((bk_hash(g, 91u, s) & 63u) * 56u) >> 6);
        if (x > 28u && x < 36u && z > 28u && z < 36u) return;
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
    st->px = 32.5f;                     /* spawn on top of the middle column */
    st->pz = 32.5f;
    st->py = (float)(bk_top(st, 32u, 32u) + 1);
    st->vy = 0.0f;
    st->yc = 1.0f;
    st->ys = 0.0f;
    st->ps = 0.0f; st->pc = 1.0f;
    st->tgt = -1;
    st->tprev = -1;
    st->prog = 0.0f;
    _Pragma("UNROLL(1)")
    for (r = 0u; r < B_N; r++) st->inv[r] = 0u;
    st->inv[B_DIRT] = 8u;
}

/* The block at x, y, z: outside the sides and below = bedrock, above = air. */
GP_INLINE(bk_at)
static inline uint32_t bk_at(const BkState *st, int32_t x, int32_t y, int32_t z)
{
    if ((uint32_t)x >= (uint32_t)BK_WX || (uint32_t)z >= (uint32_t)BK_WX || y < 0) return B_ROCK;
    if (y >= BK_WY) return B_AIR;
    return st->vox[bk_idx((uint32_t)x, (uint32_t)y, (uint32_t)z)];
}

/* Does the player's box (0.6 wide, 1.6 high, feet at x, y, z) hit a block?
 * Water doesn't count. */
#pragma FUNC_CANNOT_INLINE(bk_box)
#pragma CODE_SECTION(bk_box, ".text")
static uint32_t bk_box(const BkState *st, float x, float y, float z)
{
    float x0 = x - 0.3f, z0 = z - 0.3f;
    int32_t ix, iy, iz, ix1, iy1, iz1;
    uint32_t b;
    if (x0 < 0.0f || z0 < 0.0f || y < 0.0f) return 1u;
    ix1 = (int32_t)(x + 0.3f);
    iy1 = (int32_t)(y + 1.6f);
    iz1 = (int32_t)(z + 0.3f);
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
 * Past maxd (or BK_STEPS) inside the world: B_N (fog) if `wat`, else 0. */
#pragma FUNC_CANNOT_INLINE(bk_cast)
#pragma CODE_SECTION(bk_cast, ".text")
static uint32_t bk_cast(const BkState *st, float dx, float dy, float dz, float maxd, uint32_t wat, BkHit *h)
{
    const float *e = st->cam;
    float rx = bk_rcp(dx), ry = bk_rcp(dy), rz = bk_rcp(dz), tx, ty, tz, t = 0.0f, a, b;
    int32_t ix = (int32_t)e[0], iy = (int32_t)e[1], iz = (int32_t)e[2], sx, sy, sz, n, c = -1, prev = -1;
    uint32_t face = 0u, blk = 0u;
    sx = dx < 0.0f ? -1 : 1;
    sy = dy < 0.0f ? -1 : 1;
    sz = dz < 0.0f ? -1 : 1;
    tx = (dx < 0.0f ? e[0] - (float)ix : (float)(ix + 1) - e[0]) * rx;
    ty = (dy < 0.0f ? e[1] - (float)iy : (float)(iy + 1) - e[1]) * ry;
    tz = (dz < 0.0f ? e[2] - (float)iz : (float)(iz + 1) - e[2]) * rz;
    if (iy < BK_WY) prev = (int32_t)bk_idx((uint32_t)ix, (uint32_t)iy, (uint32_t)iz);
    _Pragma("UNROLL(1)")
    for (n = 0; n < BK_STEPS; n++) {
        if (tx < ty && tx < tz) { t = tx; tx += rx; ix += sx; face = 0u; }
        else if (ty < tz) { t = ty; ty += ry; iy += sy; face = 1u; }
        else { t = tz; tz += rz; iz += sz; face = 2u; }
        if (t > maxd) return wat ? (uint32_t)B_N : 0u;
        if ((uint32_t)ix >= (uint32_t)BK_WX || (uint32_t)iz >= (uint32_t)BK_WX) return 0u;
        if (iy >= BK_WY) { if (sy > 0) return 0u; continue; }
        if (iy < 0) { blk = B_ROCK; c = -1; break; }
        c = (int32_t)bk_idx((uint32_t)ix, (uint32_t)iy, (uint32_t)iz);
        blk = st->vox[c];
        if (blk && (blk != B_WATER || wat)) break;
        prev = c;
    }
    if (n >= BK_STEPS) return wat ? (uint32_t)B_N : 0u;
    if (face == 1u && sy > 0) face = 3u;
    h->c = c;
    h->p = prev;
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

/* Rays ri .. ri + n - 1 into grey levels: ray (i, j) = pixel (2i, 2j) + the
 * frame's offset `ph`; `full` fills its whole 2 x 2 cell. */
#pragma FUNC_CANNOT_INLINE(bk_rays)
#pragma CODE_SECTION(bk_rays, ".text")
static void bk_rays(BkState *st, uint32_t n)
{
    const float *k = st->cam;
    BkHit h;
    uint32_t ri = st->ri, blk, bit, tex, px, py, o;
    int32_t d, tu, tv;
    float u, v, dx, dy, dz, g;
    const BkLook *l;
    volatile uint8_t *sh = st->shade;
    _Pragma("UNROLL(1)")
    for (; n && ri < BK_NR; n--, ri++) {
        px = ((ri & 63u) << 1) | (st->ph & 1u);
        py = ((ri >> 6) << 1) | (st->ph >> 1);
        u = ((float)(int32_t)px - 63.5f) * BK_HU;
        v = (23.5f - (float)(int32_t)py) * BK_HV;
        dx = k[3] + k[6] * u + k[9] * v;
        dy = k[4] + k[7] * u + k[10] * v;
        dz = k[5] + k[8] * u + k[11] * v;
        h.c = -1;
        blk = bk_cast(st, dx, dy, dz, BK_MAXD, !st->wet, &h);
        if (!blk) d = 0;                                    /* sky: plain white, never dithered */
        else if (blk == B_N) d = BK_FOGG;
        else {
            l = &bk_look[blk];
            tu = (int32_t)(h.u * 4.0f) & 3;
            tv = (int32_t)(h.v * 4.0f) & 3;
            bit = (uint32_t)(tv * 4 + tu);
            if (h.face == 1u) { d = l->td; tex = l->tt; if (tex >> bit & 1u) d += l->tk; }
            else { d = l->sd; tex = l->st; if (tex >> bit & 1u) d += l->sk; d += h.face == 0u ? 2 : h.face == 2u ? 4 : 6; }
            if (h.t < 10.0f && (h.u < 0.07f || h.u > 0.93f || h.v < 0.07f || h.v > 0.93f)) d += 7;   /* thin block edges (not far off: they would shimmer) */
            if (h.c == st->tgt && h.c >= 0) {              /* looked at: outline, cracks */
                if (tu == 0 || tu == 3 || tv == 0 || tv == 3 || (bk_crack[(int32_t)(st->prog * 4.0f) & 3] >> bit & 1u))
                    d = d > 8 ? 0 : 16;
            }
            if (h.t > BK_FOG0) {                            /* fog to white: a short fade, then clear */
                g = (h.t - BK_FOG0) * BK_FOGK;
                if (g > 1.0f) g = 1.0f;
                d = (int32_t)((float)d + ((float)BK_FOGG - (float)d) * g + 0.5f);
            }
        }
        if (st->wet) d += 3;                                /* under water: murky */
        d = d < 0 ? 0 : d > 16 ? 16 : d;
        o = py * BK_VW + px;
        sh[o] = (uint8_t)d;
        if (st->full) {
            sh[o + 1u] = (uint8_t)d;
            sh[o + BK_VW] = (uint8_t)d;
            sh[o + BK_VW + 1u] = (uint8_t)d;
        }
    }
    st->ri = ri;
}

/* Screen columns x0 .. x0 + BK_PACK - 1, byte rows 1..6, from the grey levels. */
#pragma FUNC_CANNOT_INLINE(bk_dither)
#pragma CODE_SECTION(bk_dither, ".text")
static void bk_dither(BkState *st, uint32_t x0)
{
    volatile uint8_t *f = st->scr.frame;
    uint32_t x, b, i, y, v, g, off = (st->fph & 3u) << 2;   /* Bayer thresholds shifted by the frame: a 4-frame cycle */
    _Pragma("UNROLL(1)")
    for (x = x0; x < x0 + BK_PACK; x++)
        _Pragma("UNROLL(1)")
        for (b = 1u; b <= 6u; b++) {
            v = 0u;
            _Pragma("UNROLL(1)")
            for (i = 0u; i < 8u; i++) {
                y = 8u * b + i;
                g = st->shade[(y - 8u) * BK_VW + x];
                if (g > ((bk_bayer[((y & 3u) << 2) | (x & 3u)] + off) & 15u)) v |= 1u << i;
            }
            f[b * GP_W + x] = (uint8_t)v;
        }
}

/* ------------------------------------------------------------ game */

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

/* Make item `it` from its parts: 1 done, 0 not (message set). */
#pragma FUNC_CANNOT_INLINE(bk_craft)
#pragma CODE_SECTION(bk_craft, ".text")
static uint32_t bk_craft(BkState *st, uint32_t it)
{
    const BkRecipe *r;
    uint32_t i;
    st->marg = it;
    st->msg_c = 11025u;                 /* ~2 s */
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 4u; i++) {
        r = &bk_rec[i];
        if (r->out != it) continue;
        if (st->inv[r->a] < r->na || (r->b && st->inv[r->b] < r->nb)) { st->msg = BK_M_NEED; st->marg = i; return 0u; }
        st->inv[r->a] -= r->na;
        if (r->b) st->inv[r->b] -= r->nb;
        st->inv[it] += r->n;
        st->msg = BK_M_CRAFT;
        bk_sound(st, BK_S_CRAFT);
        return 1u;
    }
    st->msg = BK_M_NO;
    return 0u;
}

/* One game step per frame; movement scaled by the time since the last. */
#pragma FUNC_CANNOT_INLINE(bk_tick)
#pragma CODE_SECTION(bk_tick, ".text")
static void bk_tick(BkState *st)
{
    uint32_t held = st->keys.held, press = st->press, it, x, y, z, swim;
    float dt = (float)(int32_t)st->calls * BK_DT, a, c, s, n, d, nx, nz, ny, ox, oz, f, sd, mx, mz;
    BkHit h;
    st->press = 0u;
    st->calls = 0u;
    if (dt > 0.1f) dt = 0.1f;
    if (st->mode == BK_READY) {
        if ((press & (GPK_ENTER | GPK_RHYTHM)) && st->gen >= BK_GEN_END) st->mode = BK_PLAY;
        return;
    }
    if (press & GPK_ENTER) {            /* what the arrows do */
        st->cmode ^= 1u;
        bk_sound(st, BK_S_STEP);
    }
    if (st->cmode && (held & (GPK_UP | GPK_DOWN)) && !((held & GPK_UP) && (held & GPK_DOWN))) {
        a = BK_TILT * dt;               /* tilt: small-angle rotation, renormalised, clamped */
        if (held & GPK_DOWN) a = -a;
        c = 1.0f - 0.5f * a * a;
        s = a - a * a * a * (1.0f / 6.0f);
        n = st->pc * c - st->ps * s;
        st->ps = st->ps * c + st->pc * s;
        st->pc = n;
        n = 1.5f - 0.5f * (st->pc * st->pc + st->ps * st->ps);
        st->pc *= n;
        st->ps *= n;
        if (st->ps > BK_PS_UP) { st->ps = BK_PS_UP; st->pc = BK_PC_UP; }
        if (st->ps < BK_PS_DN) { st->ps = BK_PS_DN; st->pc = BK_PC_DN; }
    }
    if (st->cmode && (held & (GPK_LEFT | GPK_RIGHT))) {  /* turn (CAM mode): slow, then faster; small-angle rotation, renormalised */
        st->turnt += dt;
        a = BK_TURN0 + BK_TURNK * st->turnt;
        if (a > BK_TURN1) a = BK_TURN1;
        a *= (held & GPK_LEFT) ? -dt : dt;
        c = 1.0f - 0.5f * a * a;
        s = a - a * a * a * (1.0f / 6.0f);
        n = st->yc * c - st->ys * s;
        st->ys = st->ys * c + st->yc * s;
        st->yc = n;
        n = 1.5f - 0.5f * (st->yc * st->yc + st->ys * st->ys);
        st->yc *= n;
        st->ys *= n;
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
    if ((press & GPK_HOME) && st->ground && !swim) { st->vy = BK_JUMP; st->ground = 0u; }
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
    if (st->py > 40.0f) st->py = 40.0f;

    bk_camera(st);                      /* the looked-at block (water passed through) */
    st->wet = bk_at(st, (int32_t)st->cam[0], (int32_t)st->cam[1], (int32_t)st->cam[2]) == B_WATER;
    h.c = -1;
    h.p = -1;
    st->tblk = bk_cast(st, st->cam[3], st->cam[4], st->cam[5], BK_REACH, 0u, &h);
    if (!st->tblk) h.c = -1;
    if (h.c != st->tgt) st->prog = 0.0f;
    st->tgt = h.c;
    st->tprev = st->tblk ? h.p : -1;

    if ((held & GPK_MENU) && st->tgt >= 0 && bk_rate[st->tblk] > 0.0f) {      /* dig */
        st->prog += bk_rate[st->tblk] * dt;
        st->hitt -= dt;
        if (st->hitt <= 0.0f) { st->hitt = 0.25f; bk_sound(st, BK_S_HIT); }
        if (st->prog >= 1.0f) {
            it = bk_drop[st->tblk];
            if (it && st->inv[it] < 999u) st->inv[it]++;
            st->vox[st->tgt] = B_AIR;
            st->tgt = -1;
            st->prog = 0.0f;
            bk_sound(st, BK_S_BREAK);
        }
    } else {
        if ((press & GPK_MENU) && st->tgt >= 0) bk_sound(st, BK_S_FAIL);      /* bedrock */
        st->prog = 0.0f;
        st->hitt = 0.0f;
    }

    if ((press & GPK_RHYTHM) && st->tprev >= 0) {                                /* place (also into water) */
        it = bk_items[st->item];
        if (st->inv[it] || bk_craft(st, it)) {
            x = (uint32_t)st->tprev & 63u;
            z = ((uint32_t)st->tprev >> 6) & 63u;
            y = (uint32_t)st->tprev >> 12;
            if (st->px + 0.3f > (float)x && st->px - 0.3f < (float)(x + 1u) &&
                st->pz + 0.3f > (float)z && st->pz - 0.3f < (float)(z + 1u) &&
                st->py < (float)(y + 1u) && st->py + 1.6f > (float)y) {
                bk_sound(st, BK_S_FAIL);                                   /* inside you */
            } else {
                st->vox[st->tprev] = (uint8_t)it;
                st->inv[it]--;
                bk_sound(st, BK_S_PLACE);
            }
        } else {
            bk_sound(st, BK_S_FAIL);
        }
    }
}

/* ------------------------------------------------------------ screens */

/* The block in hand, bottom left of the view: a light ring, a dark frame,
 * the top face over the two side faces, textured and dithered. */
#pragma FUNC_CANNOT_INLINE(bk_icon)
#pragma CODE_SECTION(bk_icon, ".text")
static void bk_icon(BkState *st)
{
    GpScreen *s = &st->scr;
    const BkLook *l = &bk_look[bk_items[st->item]];
    int32_t x, y, g;
    uint32_t bit;
    bk_fill(s, 0, 40, 15, 55, 0);
    bk_fill(s, 1, 41, 14, 55, 1);
    _Pragma("UNROLL(1)")
    for (y = 42; y <= 54; y++)
        _Pragma("UNROLL(1)")
        for (x = 2; x <= 13; x++) {
            bit = ((uint32_t)(y & 3) << 2) | (uint32_t)(x & 3);
            if (y < 46) g = l->td + ((l->tt >> bit & 1u) ? l->tk : 0);
            else g = l->sd + ((l->st >> bit & 1u) ? l->sk : 0) + (x < 8 ? 2 : 4);
            if (y == 46 || x == 8) g += 4;                  /* the cube's edges */
            gp_px(s, x, y, g > (int32_t)bk_bayer[bit]);
        }
}

/* The top and bottom lines over the view: message, item + count, dig bar,
 * a cross in the middle, the block in hand. */
#pragma FUNC_CANNOT_INLINE(bk_draw_hud)
#pragma CODE_SECTION(bk_draw_hud, ".text")
static void bk_draw_hud(BkState *st)
{
    GpScreen *s = &st->scr;
    volatile uint32_t *w = (volatile uint32_t *)s->frame;
    const BkRecipe *r;
    uint32_t i, it = bk_items[st->item];
    int32_t x;
    _Pragma("UNROLL(1)")
    for (i = 0u; i < 32u; i++) { w[i] = 0u; w[224u + i] = 0u; }       /* byte rows 0 and 7 light */
    bk_str(s, 2, 1, st->cmode ? "CAM" : "MOVE", 1);     /* top left: the top right shows the pedal's edited mark */
    if (st->msg_c) {
        if (st->msg == BK_M_CRAFT) {
            x = bk_str(s, 24, 1, "MADE", 1);
            bk_str(s, x + 4, 1, bk_name[st->marg], 1);
        } else if (st->msg == BK_M_NEED) {
            r = &bk_rec[st->marg];
            x = bk_str(s, 24, 1, "NEED", 1);
            x = bk_num(s, x + 4, 1, r->na);
            x = bk_str(s, x + 4, 1, bk_name[r->a], 1);
            if (r->b) {
                x = bk_num(s, x + 4, 1, r->nb);
                bk_str(s, x + 4, 1, bk_name[r->b], 1);
            }
        } else {
            x = bk_str(s, 24, 1, "NO", 1);
            bk_str(s, x + 4, 1, bk_name[st->marg], 1);
        }
    }
    bk_icon(st);
    {                                   /* the item line, centred: width = 4 per character, 4 gaps */
        int32_t wd = 0, n;
        const char *nm = bk_name[it];
        _Pragma("UNROLL(1)")
        while (nm[wd]) wd++;
        wd = 4 * wd + 4 + 4 * bk_digits(st->inv[it]);
        if (it == B_GOLD) wd += 6 + 12 + 4 + 4 * bk_digits(st->inv[B_ORE]);
        n = (132 - wd) >> 1;
        x = bk_str(s, n, 58, nm, 1);
        x = bk_num(s, x + 4, 58, st->inv[it]);
        if (it == B_GOLD) {
            x = bk_str(s, x + 6, 58, "ORE", 1);
            bk_num(s, x + 4, 58, st->inv[B_ORE]);
        }
    }
    if (st->prog > 0.0f) {              /* under the cross */
        bk_fill(s, 48, 38, 80, 43, 0);
        bk_panel(s, 48, 38, 80, 43);
        bk_fill(s, 49, 39, 49 + (int32_t)(st->prog * 30.0f), 42, 1);
    }
    bk_fill(s, 61, 31, 62, 31, 2);      /* the cross, inverted */
    bk_fill(s, 65, 31, 66, 31, 2);
    bk_fill(s, 63, 29, 64, 30, 2);
    bk_fill(s, 63, 32, 64, 33, 2);
}

/* Title (READY): dots, a dark band with the name in big light letters, a
 * box with the start key. 5 steps; 1 when done. */
#pragma FUNC_CANNOT_INLINE(bk_draw_title)
#pragma CODE_SECTION(bk_draw_title, ".text")
static uint32_t bk_draw_title(BkState *st)
{
    static const char nm[10] = "ZOOMCRAFT";
    GpScreen *s = &st->scr;
    volatile uint32_t *w = (volatile uint32_t *)s->frame;
    uint32_t i, g;
    int32_t x, r, q;
    if (st->step == 0u) {
        _Pragma("UNROLL(1)")
        for (i = 0u; i < 256u; i++) w[i] = 0x00440011u;          /* light dots */
        bk_fill(s, 0, 8, GP_W - 1, 27, 1);
        return 0u;
    }
    if (st->step <= 3u) {               /* 4 letters a step, each pixel 3x3 */
        _Pragma("UNROLL(1)")
        for (i = 4u * st->step - 4u; i < 4u * st->step && i < 9u; i++) {
            g = gp_font[(uint32_t)(nm[i] - 'A') + 10u];
            x = 12 + 12 * (int32_t)i;
            _Pragma("UNROLL(1)")
            for (r = 0; r < 5; r++)
                _Pragma("UNROLL(1)")
                for (q = 0; q < 3; q++)
                    if (g >> (14 - 3 * r - q) & 1u)
                        bk_fill(s, x + 3 * q, 10 + 3 * r, x + 3 * q + 2, 12 + 3 * r, 0);
        }
        return 0u;
    }
    bk_panel(s, 18, 36, 109, 50);
    if (st->gen < BK_GEN_END) {
        bk_str(s, 40, 41, "MAKING WORLD", 1);
    } else {
        bk_str(s, 42, 41, "PRESS ENTER", 1);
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
    if (moved) { st->ph = 0u; st->full = 1u; }
    else { st->ph = (st->ph + 1u) & 3u; st->full = 0u; }
    st->ri = 0u;
    st->rs = 1u;
}

/* ------------------------------------------------------------ audio */

void Fx_SFX_ZoomCrft(unsigned int *ctx)
{
    unsigned int *magicSrc = (unsigned int *)(uintptr_t)ctx[12];
    unsigned int *magicDst = (unsigned int *)(uintptr_t)(*(unsigned int *)(uintptr_t)ctx[11]);
    float *params = (float *)(uintptr_t)ctx[1];
    float *fx = (float *)(uintptr_t)ctx[5];      /* read by the tracker, then the sounds written */
    volatile unsigned int *arena = (volatile unsigned int *)(uintptr_t)ctx[3];
    uint32_t *info = (uint32_t *)_Fx_SFX_ZoomCrft_Info;
    uint32_t pic = (uint32_t)(uintptr_t)_Fx_SFX_ZoomCrft_Pic;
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
    gp_scr_service(&st->scr, t, info, shown);
    if (st->scr.since < st->psince && BK_GAP < GP_GAP) st->scr.since = GP_GAP - BK_GAP;   /* a frame was just posted: the next one sooner */
    st->psince = st->scr.since;
    if (fw == ZM_FW_G1ON) {             /* the pedal's buttons: taken while the game is on and shown */
        gp_keys_run(&st->keys, fw, GPK_ARROWS | GPK_MENU | GPK_RHYTHM | GPK_HOME | GPK_ENTER, shown && params[0] >= 0.5f);
        gp_keys_take(&st->keys, &kp, &kr);
        st->press |= kp;
    }
    if (params[0] < 0.5f) return;       /* off */

    k = zm_knob(params[5u + BK_K_SEED], BK_SEED_MAX);
    if (st->sk != k + 1u) {             /* Seed turned (or first look): a new world */
        st->sk = k + 1u;
        st->gen = 0u;
        st->mode = BK_READY;
        st->rs = 0u;
        st->seed = k ? (bk_hash(k, 99u, 0x2545F491u) | 1u) : (now | 1u);
    }
    if (st->gen < BK_GEN_END) { bk_gen(st, st->gen); st->gen++; }   /* the world, a step a call */

    sound = zm_knob(params[5u + BK_K_SOUND], BK_SOUND_MAX);
    st->item = zm_knob(params[5u + BK_K_ITEM], BK_ITEMS - 1u);
    {                                   /* only the game sounds (the guitar muted) */
        float ph = st->sph, inc = st->sinc, v;
        float a = st->scalls ? st->samp * st->sgain : 0.0f;
        _Pragma("UNROLL(1)")
        for (i = 0u; i < 8u; i++) {
            ph += inc;
            if (ph >= 1.0f) ph -= 1.0f;
            v = ph < 0.5f ? a : -a;
            fx[i] = v;
            fx[8u + i] = v;
        }
        st->sph = ph;
    }
    if (st->scalls) {
        st->sinc *= st->smul;
        st->samp *= st->sdec;
        if (--st->scalls == 0u) bk_seg_start(st, bk_seg[st->sseg].next);
    }
    st->sgain = (float)(sound * sound) * 0.00175f;
    if (st->msg_c) st->msg_c--;

    if (!shown) return;
    st->calls++;
    if (st->mode == BK_READY) {
        st->rs = 0u;                    /* the 3D view waits */
        st->rdy = 0u;
        st->dc = 0u;
        if (st->scr.phase != GP_IDLE) return;
        if (st->step == 0u) bk_tick(st);
        done = bk_draw_title(st);
        if (done) { bk_submit(st); st->step = 0u; }
        else st->step++;
        return;
    }
    st->step = 0u;
    if (st->scr.phase == GP_IDLE && st->rdy) {  /* the screen, up to ~50 times a second: the latest grey levels */
        if (st->dc < GP_W) {                    /* dithered with this frame's phase (a call each, instead of rays), */
            bk_dither(st, st->dc);
            st->dc += BK_PACK;
            return;
        }
        bk_draw_hud(st);                        /* then the lines, and out */
        bk_submit(st);
        st->dc = 0u;
        st->fph++;
        return;
    }
    if (st->rs == 0u) {                 /* game step, camera, the rays start */
        bk_frame(st);
        return;
    }
    bk_rays(st, BK_RAYS);               /* rays: also while the last frame is sent */
    if (st->ri >= BK_NR) { st->ri = 0u; st->rs = 0u; st->rdy = 1u; }
}

/* ------------------------------------------------------------ knob texts */

GP_INLINE(bk_cpy)
static inline int bk_cpy(char *s, const char *t)
{
    int n = 0;
    _Pragma("UNROLL(1)")
    while (t[n]) { s[n] = t[n]; n++; }
    s[n] = 0;
    return n;
}

#pragma CODE_SECTION(GetString_BkItem, ".text")
int GetString_BkItem(unsigned int v, char *s)
{
    bk_tcalls++;
    return bk_cpy(s, bk_iname[v < BK_ITEMS ? v : 0u]);
}

/* Seed: "Rnd", 1..99. */
#pragma CODE_SECTION(GetString_BkSeed, ".text")
int GetString_BkSeed(unsigned int v, char *s)
{
    uint32_t d = 0u;
    bk_tcalls++;
    if (!v) { s[0] = 'R'; s[1] = 'n'; s[2] = 'd'; s[3] = 0; return 3; }
    if (v > 99u) v = 99u;
    _Pragma("UNROLL(1)")
    while (v >= 10u) { v -= 10u; d++; }
    if (!d) { s[0] = (char)('0' + v); s[1] = 0; return 1; }
    s[0] = (char)('0' + d); s[1] = (char)('0' + v); s[2] = 0;
    return 2;
}

#pragma CODE_SECTION(GetString_BkSnd, ".text")
int GetString_BkSnd(unsigned int v, char *s)
{
    bk_tcalls++;
    if (!v) { s[0] = 'O'; s[1] = 'f'; s[2] = 'f'; s[3] = 0; return 3; }
    if (v >= 10u) { s[0] = '1'; s[1] = '0'; s[2] = 0; return 2; }
    s[0] = (char)('0' + v); s[1] = 0;
    return 1;
}
