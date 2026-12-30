/*
 * drumfile.h -- DrumBox 2's drum set file: loaded from the pedal's flash into
 * the ctx[3] arena, checked, then used in place through DBEng's pointers.
 * G1on / G1Xon 1.21, B1on / B1Xon 1.30 only (OS functions by address; other
 * firmware: nothing is called, status DF_FW). File format: drumset.py.
 *
 * The load runs in the Kit knob's edit handler, a task: the OS file functions
 * take a mutex, never call them from the audio call. _init runs the handler
 * too (params[0] still 0), so the file loads when a patch opens. Not in the
 * first ~24 s after power-on (TSCH 0): a load that hangs would hang the pedal
 * again at every boot. Turning Kit loads the file then.
 */
#ifndef DRUMFILE_H
#define DRUMFILE_H

#define DF_MAGIC   0x46324244u          /* "DB2F" */
#define DF_ROOM    16384u               /* buffer in the arena, the biggest file */
#define DF_FILE_MAGIC 0x32584244u       /* "DBX2" */
#define DF_HEAD    100u                 /* header bytes: 32 + 4 per section */
#define DF_NSEC    17u
#define DF_NAMES   16u                  /* section of the kit names */

enum { DF_NONE, DF_LOADING, DF_OK, DF_FW, DF_NOFILE, DF_SIZE, DF_READ, DF_SUM, DF_FORMAT };

typedef struct DBFile {
    uint32_t magic;
    uint32_t stat;                      /* the audio call uses the rest at DF_OK only */
    uint32_t sum;                       /* the file's check word B: a new file renders the kit again */
    uint32_t kits;
    int32_t  size;                      /* the OS functions' *size */
    DBEng    eng;                       /* section pointers, file order */
    const uint8_t *names;               /* right after eng: section DF_NAMES */
    uint32_t magic2;
} DBFile;
typedef char df_eng_fits[(sizeof(DBEng) == 4u * DF_NAMES) ? 1 : -1];

/* The arena's top: file buffer (128-byte lines), DBFile, DBState. */
#define DF_CTL(stateBase)  ((stateBase) - sizeof(DBFile))
#define DF_BUF(stateBase)  ((DF_CTL(stateBase) - DF_ROOM) & ~(uintptr_t)127u)

#define DF_U32(a) (*(const volatile uint32_t *)(uintptr_t)(a))

typedef int32_t (*DfLookup)(const char *name, int32_t *size);
typedef int32_t (*DfLoad)(const char *name, void *buf, int32_t *size);
typedef int32_t (*DfReadKnob)(uint32_t slot, uint32_t col);
typedef void (*DfSetParam)(float *dst, float target, float rate);

static const char df_name[12] = "DRUMS2.BIN";

#ifdef DB2_BENCH    /* emulator: the file is a table, the audio call loads it */
#include "bench_file.h"
#define DF_LOOKUP(n, s)  (*(s) = (int32_t)sizeof(df_bench), 0)
DB_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(df_bench_load))
DB_EXPAND_PRAGMA(CODE_SECTION(df_bench_load, ".text"))
static int32_t df_bench_load(const char *name, void *buf, int32_t *size)
{
    uint32_t i;
    (void)name;
#pragma UNROLL(1)
    for (i = 0u; i < sizeof(df_bench) / 4u; i++)
        ((volatile uint32_t *)buf)[i] = df_bench[i];
    *size = (int32_t)sizeof(df_bench);
    return 1;
}
#define DF_LOAD df_bench_load
#define DF_FW_OK 1
#else
#define DF_LOOKUP ZDL_PTR(DfLookup, 0xC00BF320u)    /* 0 = found, *size = bytes */
#define DF_LOAD   ZDL_PTR(DfLoad, 0xC00B75E0u)      /* 1 = ok; reads the whole file whatever *size says */
#define DF_FW_OK \
    (DF_U32(0xC00BF320u) == 0x10104810u && DF_U32(0xC00BF328u) == 0x1FB88412u &&   /* lookup */ \
     DF_U32(0xC00B75E0u) == 0x101FF010u && DF_U32(0xC00B75E4u) == 0x07BF005Au &&   /* load */ \
     DF_U32(0xC00B760Cu) == 0x1FE7C313u && DF_U32(0xC00B762Cu) == 0x1FE78213u && \
     DF_U32(0xC00AB418u) == 0x10382C10u && DF_U32(0xC00AB434u) == 0x0100146Eu &&   /* fopen */ \
     DF_U32(0xC00AB230u) == 0x10386810u && DF_U32(0xC00AB240u) == 0x00003B6Eu &&   /* fread */ \
     DF_U32(0xC00AB4F8u) == 0x01BC54F6u && DF_U32(0xC00AB500u) == 0x00003B6Eu)     /* fclose */
#endif

/* Load and check the file; returns the new status. */
DB_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(df_load))
DB_EXPAND_PRAGMA(CODE_SECTION(df_load, ".text"))
/* no -ms3 here: it calls through pointers by __c6xabi_call_stub */
DB_EXPAND_PRAGMA(FUNCTION_OPTIONS(df_load, "--opt_for_space=1"))
static uint32_t df_load(volatile DBFile *f, uint32_t buf)
{
    volatile const uint32_t *w = ZDL_PTR(volatile const uint32_t *, buf);
    uint32_t i, n, a = 0u, b = 0u, prev = DF_HEAD, bad = 0u;

    if (!DF_FW_OK) return DF_FW;
    f->size = 0;
    if (DF_LOOKUP(df_name, (int32_t *)&f->size) != 0) return DF_NOFILE;
    n = (uint32_t)f->size;
    if (n < DF_HEAD + 4u || n > DF_ROOM || (n & 3u) != 0u) return DF_SIZE;
    if (DF_LOAD(df_name, ZDL_PTR(void *, buf), (int32_t *)&f->size) != 1) return DF_READ;
    if (w[0] != DF_FILE_MAGIC || w[1] != ((DF_HEAD << 16) | 1u) || w[2] != n) return DF_FORMAT;
#pragma UNROLL(1)
    for (i = 5u; i < n >> 2; i++) {
        a += w[i];
        b += a;
    }
    if (a != w[3] || b != w[4]) return DF_SUM;
    /* counts: lanes; bands, segments, synth params, sections as compiled in */
    if (w[5] >> 24 != DB_NUM_LANES || (w[5] & 255u) - 1u > 99u ||
        w[6] != (DB_NUM_BANDS | DB_NUM_SEG << 8 | DB_SYN_NP << 16 | DF_NSEC << 24)) return DF_FORMAT;
#pragma UNROLL(1)
    for (i = 0u; i < DF_NSEC; i++) {
        uint32_t o = w[8u + i];
        bad |= (o < prev) | (o >= n) | (o & 3u);
        prev = o;
        ((volatile uint32_t *)&f->eng)[i] = buf + o;
    }
    if (bad) return DF_FORMAT;
    f->kits = w[5] & 255u;
    f->sum = b;
    return DF_OK;
}

/* The Kit knob's edit handler: the shared knob body's job, then the load. */
DB_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(db_edit_kit))
DB_EXPAND_PRAGMA(CODE_SECTION(db_edit_kit, ".text"))
DB_EXPAND_PRAGMA(FUNCTION_OPTIONS(db_edit_kit, "--opt_for_space=1"))
void db_edit_kit(unsigned int *ctx, unsigned int col)
{
    float *params = ZDL_PTR(float *, ctx[1]);
    volatile unsigned int *desc = ZDL_PTR(volatile unsigned int *, ctx[3]);
    volatile DBFile *f;
    uintptr_t base, end, sb;

    ZDL_PTR(DfSetParam, ctx[7])(params + 3u + col,
        (float)ZDL_PTR(DfReadKnob, ctx[31])(ctx[0], col) * 0.01f, 705.6f);
    if (!desc) return;
    base = desc[0];
    end = desc[1];
    if (base == 0u || end <= base + 262144u || (end & 3u) != 0u) return;
    sb = end - sizeof(DBState);
    f = (volatile DBFile *)DF_CTL(sb);
    if (!(params[0] >= 0.5f)) {         /* _init (or the effect is off) */
        uint32_t lo = TSCL;             /* reading TSCL latches TSCH */
        (void)lo;
        f->magic = f->magic2 = 0u;
        f->stat = DF_NONE;
        f->magic2 = DF_MAGIC;
        f->magic = DF_MAGIC;
        db_drv = (int)(uintptr_t)f;
        if (TSCH == 0u) return;
    } else if (f->magic != DF_MAGIC || f->magic2 != DF_MAGIC || f->stat == DF_OK) {
        return;
    }
    f->stat = DF_LOADING;
    f->stat = df_load(f, (uint32_t)DF_BUF(sb));
}

#endif /* DRUMFILE_H */
