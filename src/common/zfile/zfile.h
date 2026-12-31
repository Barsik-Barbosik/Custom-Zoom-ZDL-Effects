/*
 * zfile.h -- read a file from the pedal's flash into RAM with the OS's own
 * functions (open / read / close, as the OS's ZDL loader uses them).
 *
 * Firmware: G1on / G1Xon 1.21, B1on / B1Xon 1.30, MS-70CDR 2.10, MS-50G 3.10,
 * MS-60B 2.10. Found by code words at the functions; on any other firmware
 * nothing is called and the status is ZF_FW.
 *
 * Call only from a task (a knob's edit handler, also when _init runs it),
 * never from the audio call: the OS functions take a mutex. The name is upper
 * case, at most 12 characters with the extension. No globals.
 *
 *     uint32_t got, size;
 *     if (zf_read("CAB01.WAV", buf, room, &got, &size) == ZF_OK) ...    // got < size: only the start
 *
 * The callers need FUNCTION_OPTIONS --opt_for_space=1 if the file is built
 * with -ms3 (else the calls through pointers go by __c6xabi_call_stub).
 */
#ifndef ZFILE_H
#define ZFILE_H
#include <stdint.h>

#define ZF_DO_PRAGMA(x) _Pragma(#x)
#define ZF_PRAGMA(x) ZF_DO_PRAGMA(x)

enum { ZF_OK, ZF_FW, ZF_NOFILE, ZF_SIZE, ZF_OPEN, ZF_READ };

typedef struct { uint32_t addr, word0, off, word1; } ZfFn;     /* code words at addr and addr + off */
typedef struct { ZfFn lookup, open, read, close; } ZfOs;

typedef int32_t (*ZfLookup)(const char *name, int32_t *size);  /* 0 = found */
typedef int32_t (*ZfOpen)(int32_t *handle, const char *name, int32_t mode, int32_t size);  /* mode 0 = read; 0 = ok */
typedef int32_t (*ZfRead)(int32_t handle, void *buf, uint32_t len, uint32_t *got);         /* 0 = ok */
typedef int32_t (*ZfClose)(int32_t handle);

#define ZF_NOS 4
static const ZfOs zf_os[ZF_NOS] = {
    { { 0xC00BF320u, 0x10104810u, 8u, 0x1FB88412u }, { 0xC00AB418u, 0x10382C10u, 28u, 0x0100146Eu },     /* G1on family */
      { 0xC00AB230u, 0x10386810u, 16u, 0x00003B6Eu }, { 0xC00AB4F8u, 0x01BC54F6u, 8u, 0x00003B6Eu } },
    { { 0xC00D9620u, 0x100FD410u, 8u, 0x1FC7B412u }, { 0xC00C85CCu, 0x1031E010u, 28u, 0x0100286Eu },     /* MS-70CDR 2.10 */
      { 0xC00C83F0u, 0x10321C10u, 16u, 0x0000746Eu }, { 0xC00C86ACu, 0x01BC54F6u, 4u, 0x0000746Eu } },
    { { 0xC00D9BC0u, 0x100FB410u, 8u, 0x1FC72C12u }, { 0xC00C834Cu, 0x1032C410u, 28u, 0x0100286Eu },     /* MS-50G 3.10 */
      { 0xC00C8170u, 0x10330010u, 16u, 0x0000786Eu }, { 0xC00C842Cu, 0x01BC54F6u, 4u, 0x0000786Eu } },
    { { 0xC00C9DC0u, 0x100FB810u, 8u, 0x1FC6E812u }, { 0xC00B8C0Cu, 0x1031F010u, 28u, 0x01002A6Eu },     /* MS-60B 2.10 */
      { 0xC00B8A30u, 0x10322C10u, 16u, 0x0000766Eu }, { 0xC00B8CECu, 0x01BC54F6u, 4u, 0x0000766Eu } }
};

/* The running firmware: 1 G1on family, 2 MS-70CDR, 3 MS-50G, 4 MS-60B, 0 other. */
ZF_PRAGMA(FUNC_CANNOT_INLINE(zf_firmware))
ZF_PRAGMA(CODE_SECTION(zf_firmware, ".text"))
static uint32_t zf_firmware(void)
{
    uint32_t i, k;
    for (i = 0u; i < ZF_NOS; i++) {
        const ZfFn *f = &zf_os[i].lookup;
        uint32_t bad = 0u;
#pragma UNROLL(1)
        for (k = 0u; k < 4u; k++) {
            bad |= *(const volatile uint32_t *)(uintptr_t)f[k].addr ^ f[k].word0;
            bad |= *(const volatile uint32_t *)(uintptr_t)(f[k].addr + f[k].off) ^ f[k].word1;
        }
        if (!bad) return i + 1u;
    }
    return 0u;
}

/* A file to load; everything in here, so that the call needs little stack. */
typedef struct {
    uint32_t fw;                        /* zf_firmware(), 0 = nothing is called */
    void    *buf;
    uint32_t room;                      /* of a bigger file only the first `room` bytes are read */
    uint32_t got;                       /* out: bytes read */
    int32_t  size;                      /* out: the file's size */
    int32_t  handle, err;
    char     name[16];
} ZfFile;

/* Read the file. An empty one is ZF_SIZE.
 *
 * Stack: a patch loaded over USB runs its _init in the OS's MIDI task, which has
 * 2,048 bytes; a stock patch leaves about 250 of them, and the OS functions called
 * from here go as deep as the OS's own ZDL load. So call it from a small function
 * right below the edit handler, not from the bottom of the effect's own calls. */
ZF_PRAGMA(FUNC_CANNOT_INLINE(zf_load))
ZF_PRAGMA(CODE_SECTION(zf_load, ".text"))
ZF_PRAGMA(FUNCTION_OPTIONS(zf_load, "--opt_for_space=1"))
static uint32_t zf_load(ZfFile *f)
{
    f->got = 0u;
    f->size = 0;
    if (!f->fw) return ZF_FW;
    if (((ZfLookup)(uintptr_t)zf_os[f->fw - 1u].lookup.addr)(f->name, &f->size) != 0) return ZF_NOFILE;
    if (f->size <= 0) return ZF_SIZE;
    if ((uint32_t)f->size < f->room) f->room = (uint32_t)f->size;
    if (((ZfOpen)(uintptr_t)zf_os[f->fw - 1u].open.addr)(&f->handle, f->name, 0, 0) != 0) return ZF_OPEN;
    f->err = ((ZfRead)(uintptr_t)zf_os[f->fw - 1u].read.addr)(f->handle, f->buf, f->room, &f->got);
    ((ZfClose)(uintptr_t)zf_os[f->fw - 1u].close.addr)(f->handle);
    return f->err != 0 || f->got != f->room ? ZF_READ : ZF_OK;
}

/* The same with arguments, ~100 bytes more stack. *got = bytes read, *whole = the file's size. */
ZF_PRAGMA(FUNC_CANNOT_INLINE(zf_read))
ZF_PRAGMA(CODE_SECTION(zf_read, ".text"))
static uint32_t zf_read(const char *name, void *buf, uint32_t room, uint32_t *got, uint32_t *whole)
{
    ZfFile f;
    uint32_t i, stat;

    f.fw = zf_firmware();
    f.buf = buf;
    f.room = room;
#pragma UNROLL(1)
    for (i = 0u; i < 15u && name[i]; i++) ((volatile char *)f.name)[i] = name[i];
    ((volatile char *)f.name)[i] = 0;
    stat = zf_load(&f);
    *got = stat == ZF_OK ? f.got : 0u;
    *whole = (uint32_t)f.size;
    return stat;
}

/* ---- the pedal's file list ----
 *
 * The OS keeps it in RAM: a u16 entry count, ZF_ENTRIES bytes behind it the
 * entries of 32 bytes: +10 = 1 and +11 not 0 = in use, +16 name (12 chars, zero filled). */
#define ZF_ENTRIES 0x16u
static const uint32_t zf_list[ZF_NOS] = { 0xC00642A2u, 0xC0089AA2u, 0xC0089AA2u, 0xC0079BB2u };

/* File number nr (1..) with the extension ext ("AMP", 3 capitals), sorted by
 * name, upper = lower case. fw = zf_firmware(), not 0. key[2] = the name
 * without extension in capitals, 4 characters a word, first one on top.
 * name[13] = the file name as zf_read needs it. 0 = no such file. */
ZF_PRAGMA(FUNC_CANNOT_INLINE(zf_find))
ZF_PRAGMA(CODE_SECTION(zf_find, ".text"))
static uint32_t zf_find(uint32_t fw, const char *ext, uint32_t nr, volatile uint32_t *key, volatile char *name)
{
#ifdef ZF_LIST
    uint32_t at = (uint32_t)(uintptr_t)ZF_LIST;
#else
    uint32_t at = zf_list[fw - 1u];
#endif
    uint32_t n = *(const volatile uint16_t *)(uintptr_t)at, i, k, c, hi, lo, bestHi, bestLo, best, lastHi = 0u, lastLo = 0u;
    volatile const uint8_t *e;

    at += ZF_ENTRIES;
    if (n > 512u) return 0u;
#pragma UNROLL(1)
    for (; nr > 0u; nr--) {             /* the smallest name behind the last one */
        best = 0u;
        bestHi = bestLo = 0xFFFFFFFFu;
#pragma UNROLL(1)
        for (i = 0u; i < n; i++) {
            e = (volatile const uint8_t *)(uintptr_t)(at + 32u * i);
            if (e[10] != 1u || e[11] == 0u) continue;
            hi = lo = 0u;
#pragma UNROLL(1)
            for (k = 0u; k < 9u; k++) {
                c = e[16u + k];
                if (c == '.' || c == 0u) break;
                if (c - 'a' < 26u) c -= 32u;
                if (k < 4u) hi |= c << (24u - 8u * k);
                else if (k < 8u) lo |= c << (56u - 8u * k);
            }
            if (k == 0u || k > 8u || c != '.') continue;
#pragma UNROLL(1)
            for (c = 0u; c < 3u; c++) if ((e[17u + k + c] & 0xDFu) != (uint8_t)ext[c]) break;
            if (c < 3u || (k < 8u && e[20u + k] != 0u)) continue;
            if (hi < lastHi || (hi == lastHi && lo <= lastLo)) continue;
            if (hi < bestHi || (hi == bestHi && lo < bestLo)) { bestHi = hi; bestLo = lo; best = i + 1u; }
        }
        if (!best) return 0u;
        lastHi = bestHi;
        lastLo = bestLo;
    }
    key[0] = lastHi;
    key[1] = lastLo;
    e = (volatile const uint8_t *)(uintptr_t)(at + 32u * (best - 1u) + 16u);
#pragma UNROLL(1)
    for (i = 0u; i < 12u; i++) name[i] = (char)e[i];
    name[12] = 0;
    return 1u;
}

#endif /* ZFILE_H */
