/* The instrument record SsInst of SndBank 2's engine (engine2.c; Python:
 * engine.py FLOATS + EXTRA floats, then INTS + mx, in this order; gen.py
 * writes the record words). SongBox's engine (src/songbox/instruments/
 * engine.h) plus the model's extensions: pitch envelope, FM / ring mod,
 * noise, velocity / key-follow, a mid band, register tables, one-shots. */

typedef struct {
    float pa, pb, pc;           /* phase steps x inc: ip (pa + pb tf), ip2 (pc + pb tf), both x (1 + pe bp) */
    float att, dec, rel;        /* level envelope; lp2 *= dec (1 at a new note) */
    float bdec, ma, mb;         /* bp *= bdec; menv = menv ma + bp mb */
    float g0, g1;               /* s0 = env (g0 + g1 menv) vsl */
    float r2, q2, b2, b3;       /* second read x s0 (r2 + q2 menv + b2 bp) vsb, third x s0 b3 bp */
    float e;                    /* soft clip's even part */
    float la, dc;               /* DC blocker: lp = lp la + y dc (la 0: off) */
    float t0, ts, tt, post;     /* piece gain (t0 + ts sin + tt tri) x post */
    float bp0, mk, m0;          /* new note: bp = bp0, menv = menv mk + m0 */
    float pe;                   /* pitch envelope: steps x (1 + pe bp) */
    float rc;                   /* ring mod: x = s0 low (rc + s1 high) */
    float n0, n1, nk, na, nb;   /* noise: sn = env (n0 + n1 bp) vsl, nl += nk (n - nl), x += sn (na n + nb nl) */
    float vb, vl;               /* velocity: vsb = 1 - vb + vb vel (high, mid, FM index), vsl = 1 - vl + vl vel (level) */
    float kst, k0;              /* key-follow: dk = k0 kst^note (decay rates x dk); kst 1: none */
    float c0, c1, bd2, bq0;     /* mid band: x s0 (c0 + c1 bq) vsb, bq = bq0 at a note, bq *= bd2 */
    float ksf;                  /* upper register from this phase step on (0: none) */
    float tg, tw;               /* transient one-shot: x += tg vsl shot[tp], tp += tw */
    float nm;                   /* noise x (1 + nm tone): the noise follows the tone's harmonics */
    uint32_t rot, sh, r0, m2;   /* LFO step; third read at ip << sh; new note: ip2 = ip2 r0 + ip m2 */
    uint32_t mx;                /* 0 high added, 1 FM (low read at ip + high s1), 2 ring mod */
    uint32_t tr;                /* transient: 1 + index of the one-shot in SsConst.tr_lib, 0 none */
} SsInst;

/* A record's levels over a block of SS_BLK samples (ss_wt_build, from the
 * record): the per-sample recurrences SS_BLK times in one step. */
#define SS_BLK 16u
typedef struct {
    float dec8, bdec8, ma8;     /* dec, bdec, ma ^ SS_BLK */
    float bd28;                 /* bd2 ^ SS_BLK */
    float rel8, at8;            /* env factor gate closed: rel ^ SS_BLK, open: (1 - att) ^ SS_BLK */
    float se, sm;               /* att sum (1 - att)^(SS_BLK-j) dec^j, mb sum ma^(SS_BLK-j) bdec^j (j 1..SS_BLK) */
} SsBlk;
