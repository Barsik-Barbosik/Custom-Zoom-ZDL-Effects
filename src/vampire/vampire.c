/*
 * Vampire -- plays a NAM capture and a cabinet IR from files on the pedal
 * (.AMP, made by vampire_files.py; .WAV, made by it or any cabinet .wav).
 * Knobs: Amp and Cab (off or a file, by name), Qual (22k .. 48k: the network's
 * sample rate), In, Out, Mix.
 *
 * Amp and Cab step through the files in alphabetical order. A knob's value =
 * place << 8 | a code made from the file's name (0 = off), so a saved patch finds
 * its file again when others came or went: the nearest one with the code. The
 * places are spread over 1..31, the last file has 31: the knob is then fully up.
 * (A lower maximum instead would make the pedal load a higher saved value as 0.) The pedal turns
 * the value by small steps; the handler takes that as one file up or down and
 * writes the new file's value into the knob (ac_pick).
 *
 * Mono (L + R) / 2 * In -> network -> cabinet -> * Out -> both sides. A part
 * that is off or has no file is skipped; without both the sound is dry.
 *
 * A knob's edit handler (a task) reads the file into the bank the audio call
 * doesn't play and sets `want`; the audio call fades that part out, changes
 * the bank and fades it in (~3 ms each). The network also clears its history
 * and runs unheard for AC_WARM samples first. While `hold` is set the audio
 * call changes no bank.
 *
 * Arena (ctx[3]): AC_LEAD bytes free, AcSound, file buffer; AcState at the
 * end, below the midibus port and the fxinfo block (last 384 B).
 *
 * A capture is made for its own rate (mostly 48 kHz). The network runs slower,
 * so each of its delays is shortened to match (ac_delays): else its tone shifts.
 *
 * Qual loads the capture again: each bank has the delays of its own rate.
 *
 * The network plays a copy of the bank (`live`): with the weights elsewhere in
 * relation to its history the pedal's cache makes it up to a fifth slower.
 *
 * The network works on blocks of two calls, half of its layers per call (a2net.h):
 * its sound comes 16 samples late.
 *
 * While a network runs the cabinet plays AC_SHORT samples of its file instead of
 * AC_TAPS: both at full length take more time than the G1on has.
 *
 * AC_NOP: does nothing. AC_PASS: loads, but plays the first sample of the IR
 * only. AC_BENCH: emulator, the files are tables and the audio call loads
 * them. AC_PROBE: load meter in the own slot's knob fields 7 (mean %) and 8
 * (worst call %) (cpuprobe.h).
 */
#include <stdint.h>
#include <c6x.h>
#include "zfile.h"
#include "a2net.h"
#ifdef AC_PROBE
#define CP_WIN        1024u             /* 0.19 s per report */
#define CP_WIN_SH     10u
#define CP_SPLIT
#include "cpuprobe.h"
#endif

#pragma CODE_SECTION(Fx_SFX_Vampire, ".audio")

#define AC_PTR(t, w)  ((t)(uintptr_t)(w))
#define AC_MAGIC      0x4143423Eu       /* change with the layout */
#define AC_LEAD       16384u            /* stock delays read the arena's start first: leave it */
#define AC_TAIL       384u
#define AC_ROOM       16384u            /* file buffer; of a longer .wav only the start is read */
#define AC_NRS        31                /* files per knob */
#define AC_WEIGHTS    1871u
#define AC_WARM       8192u             /* unheard samples after a change */
#define AC_CLEAR      512u              /* history floats cleared per call */
#define AC_FILE       1024u             /* samples in a file */
#define AC_TAPS       1024u             /* samples played */
#ifndef AC_SHORT
#define AC_SHORT      512u              /* the same beside a network; multiple of 8 */
#endif
#define AC_RING       1024u             /* >= AC_TAPS */
#define AC_FADE       (1.0f / 128.0f)   /* bank change */
#define AC_SMOOTH     0.004f
#define AC_ID1        0x31464341u       /* "ACF1" */
#define AC_HEAD       48u
#define AC_RIFF       0x46464952u       /* "RIFF" */
#define AC_WAVE       0x45564157u       /* "WAVE" */
#define AC_FMT        0x20746D66u       /* "fmt " */
#define AC_DATA       0x61746164u       /* "data" */
#define AC_ZCAB       0x6261637Au       /* "zcab": a .wav made by vampire_files.py */
#define AC_CABHEAD    84u               /* its samples */
#define AC_NOKNOB     0xFFFFFFFFu
#define AC_OFF        2u                /* bank: no cabinet */

/* The state for the knob text (the callback gets no ctx); .fardata, 4 bytes. */
static volatile uint32_t ac_ui = 0u;

enum { AC_IDLE, AC_LOADED, AC_WAIT, AC_NOFILE, AC_BAD, AC_FW };
enum { AC_AMP, AC_CAB, AC_QUAL };       /* the parts, then Qual */
#define AC_COL_QUAL   4u                /* Qual's knob column: 2 = the first knob */

/* Qual: a sample at 44.1 kHz = `in` units, a sample of the network = `net` units. */
typedef struct {
    float    hz, perIn, perNet;         /* perX = 1 / units */
    int32_t  in, net;
    int32_t  downI, downR;              /* net / in: whole, rest */
    int32_t  upI, upR;                  /* in / net */
    int32_t  least;                     /* the network's samples per call, at least */
    int32_t  frac;                      /* 1 = the network's samples per call vary: down reads a sample later, up one earlier */
} AcRate;
enum { AC_22K, AC_33K, AC_44K, AC_48K, AC_NRATES };
static const AcRate ac_rates[AC_NRATES] = {
    { 22050.0f, 1.0f, 0.5f, 1, 2, 2, 0, 0, 1, 4, 0 },
    { 33075.0f, 1.0f / 3.0f, 0.25f, 3, 4, 1, 1, 0, 3, 6, 0 },
    { 44100.0f, 1.0f, 1.0f, 1, 1, 1, 0, 1, 0, 8, 0 },          /* not resampled */
    { 48000.0f, 1.0f / 160.0f, 1.0f / 147.0f, 160, 147, 0, 147, 1, 13, 8, 1 }
};
typedef struct {
    float   xin[3], yout[3];            /* the last samples of the call before */
    int32_t at;                         /* the next network sample's place in the call, units */
    uint32_t half;                      /* 0 / 1: the first / second call of a block */
    int32_t n[2], start[2];             /* the block's two calls: samples, `at` */
    int32_t nOut, startOut, skip;       /* the second call of the block that comes out */
} AcResample;

typedef struct {                        /* a capture, double-word aligned */
    float    w[A2_WEIGHTS + 1u];
    uint16_t d[A2_DELAYS];
} AcAmp;
#define AC_AMPWORDS   (sizeof(AcAmp) / 4u)

typedef struct {                        /* double-word aligned */
    float fir[2][AC_TAPS];
    float brief[2][AC_SHORT];           /* the same, faded out by AC_SHORT */
    float x[2u * AC_RING + 8u];         /* the cabinet's input, newest first, written twice */
    AcAmp live;                         /* the capture that plays, a copy of its bank */
    AcAmp amp0;                         /* bank 0 */
    A2Net net;
    AcResample rs;
    AcAmp amp1;                         /* bank 1 */
} AcSound;
#define AC_BANK(snd, bank) ((bank) ? &(snd)->amp1 : &(snd)->amp0)

typedef struct {
    uint32_t knob;                      /* the knob's value, AC_NOKNOB = not known */
    char     text[8];                   /* the file's name for the knob */
    uint32_t cur;                       /* bank that plays (audio) */
    uint32_t want;                      /* bank to play (handler) */
    uint32_t stat;
    uint32_t nr;                        /* the file asked for last, its place in the list */
    float    fade;
} AcPart;

typedef struct {
    uint32_t magic;
    AcPart   part[2];
    uint32_t hold;                      /* handler at work: no bank change */
    uint32_t pos;                       /* newest sample in x */
    uint32_t clear, warm;               /* network: floats cleared, samples run */
    uint32_t rate;                      /* the network's, AC_22K .. */
    uint32_t hz[2];                     /* the banks' rates */
    float    in, out, mix;              /* smoothed */
#ifdef AC_PROBE
    CpMeter  cp;
#endif
    uint32_t fw;                        /* zf_firmware() */
    uint32_t job, bank;                 /* the part and the bank the file is for */
    ZfFile   file;
    uint32_t key[2];
    uint8_t  code[AC_NRS + 1u];         /* of the list's files, from 1 on */
    uint32_t magic2;
} AcState;

typedef int32_t (*AcReadKnob)(uint32_t slot, uint32_t col);
typedef void (*AcSetParam)(float *dst, float target, float rate);

#pragma FUNC_ALWAYS_INLINE(ac_state)
static inline volatile AcState *ac_state(const unsigned int *ctx)
{
    volatile unsigned int *d = AC_PTR(volatile unsigned int *, ctx[3]);
    uint32_t base, end;

    if (!d) return 0;
    base = d[0];
    end = d[1];
    if (base == 0u || end < base || end - base < AC_LEAD + sizeof(AcSound) + AC_ROOM + 1024u || (end & 3u) != 0u) return 0;
    return AC_PTR(volatile AcState *, (end - AC_TAIL - sizeof(AcState)) & ~7u);
}

#pragma FUNC_ALWAYS_INLINE(ac_base)
static inline uint32_t ac_base(const unsigned int *ctx)
{
    return (AC_PTR(volatile unsigned int *, ctx[3])[0] + AC_LEAD + 127u) & ~127u;
}
#define AC_SOUND(ctx) AC_PTR(AcSound *, ac_base(ctx))
#define AC_BUF(ctx)   (ac_base(ctx) + ((sizeof(AcSound) + 127u) & ~127u))

#pragma FUNC_CANNOT_INLINE(ac_setup)
#pragma CODE_SECTION(ac_setup, ".text")
static void ac_setup(const unsigned int *ctx, volatile AcState *st)
{
    volatile float *x = AC_SOUND(ctx)->x;
    uint32_t i;

    st->magic = 0u;
#pragma UNROLL(1)
    for (i = 0u; i < 2u * AC_RING + 8u; i++) x[i] = 0.0f;
#pragma UNROLL(1)
    for (i = 0u; i < sizeof(AcState) / 4u; i++) AC_PTR(volatile uint32_t *, st)[i] = 0u;
    st->part[AC_AMP].cur = st->part[AC_AMP].want = AC_OFF;
    st->part[AC_CAB].cur = st->part[AC_CAB].want = AC_OFF;
    st->part[AC_AMP].knob = st->part[AC_CAB].knob = AC_NOKNOB;
    st->fw = zf_firmware();
    st->in = st->out = 1.0f;
    st->magic2 = AC_MAGIC;
    st->magic = AC_MAGIC;
}

#ifdef AC_BENCH
#include "bench_file.h"                 /* ac_bench_amp[], ac_bench_cab[]; ac_bench_at[], ac_bench_size[] per cabinet */
#pragma FUNC_CANNOT_INLINE(ac_read)
#pragma CODE_SECTION(ac_read, ".text")
static uint32_t ac_read(ZfFile *f0)
{
    const char *name = f0->name;
    uint32_t i, k = 10u * (uint32_t)(name[3] - '0') + (uint32_t)(name[4] - '0') - 1u;
    uint32_t amp = name[0] == 'A', n = amp ? sizeof(ac_bench_amp) : ac_bench_size[k < AC_BENCH ? k : 0u];
    const uint32_t *f = amp ? ac_bench_amp : ac_bench_cab + ac_bench_at[k < AC_BENCH ? k : 0u];
    if (k >= (amp ? 1u : AC_BENCH)) return ZF_NOFILE;
    f0->size = (int32_t)n;
    if (n > f0->room) n = f0->room;
#pragma UNROLL(1)
    for (i = 0u; i < (n + 3u) / 4u; i++) ((volatile uint32_t *)f0->buf)[i] = f[i];
    f0->got = n;
    return ZF_OK;
}
#else
#define ac_read zf_load
#endif

/* The network's tap delays (oldest first) for a capture made at `rate`, in
 * samples at the network's rate; never longer than the original ones. */
#pragma FUNC_CANNOT_INLINE(ac_delays)
#pragma CODE_SECTION(ac_delays, ".text")
static void ac_delays(volatile uint16_t *d, uint32_t rate, float hz)
{
    float r = (float)(int32_t)rate, q = _rcpsp(r), f;
    uint32_t l, t, k, dil;

    q = q * (2.0f - r * q);
    q = q * (2.0f - r * q);
    f = hz * q;
    if (!(f < 1.0f)) f = 1.0f;
#pragma UNROLL(1)
    for (l = 0u; l <= A2_LAYERS; l++) {
        k = a2_taps[l];
        dil = a2_dil[l];
#pragma UNROLL(1)
        for (t = k; t > 0u; t--)
            *d++ = (uint16_t)(int32_t)((float)(int32_t)((t - 1u) * dil) * f + 0.5f);
    }
}

/* ---- cabinet .wav ---- */

typedef struct {
    volatile const uint8_t *data;
    uint32_t n;                         /* samples of a channel in the buffer */
    uint32_t frame, bytes;              /* per sample of all channels, of one */
    uint32_t isFloat;
} AcWav;

/* n bytes, little endian, at the top of a word. */
#pragma FUNC_CANNOT_INLINE(ac_top)
#pragma CODE_SECTION(ac_top, ".text")
static uint32_t ac_top(volatile const uint8_t *p, uint32_t n)
{
    uint32_t i, v = 0u;
#pragma UNROLL(1)
    for (i = 0u; i < n; i++) v = (v >> 8) | ((uint32_t)p[i] << 24);
    return v;
}

/* Sample i of the first channel; 0 outside the file. */
#pragma FUNC_CANNOT_INLINE(ac_sample)
#pragma CODE_SECTION(ac_sample, ".text")
static float ac_sample(const AcWav *w, int32_t i)
{
    uint32_t v;
    if ((uint32_t)i >= w->n) return 0.0f;
    v = ac_top(w->data + (uint32_t)i * w->frame, w->bytes);
    return w->isFloat ? _itof(v) : (float)(int32_t)v * (1.0f / 2147483648.0f);
}

/* Find the format and the samples. Returns the sample rate, 0 = can't be used. */
#pragma FUNC_CANNOT_INLINE(ac_parse)
#pragma CODE_SECTION(ac_parse, ".text")
static uint32_t ac_parse(AcWav *w, volatile const uint8_t *b, uint32_t got)
{
    uint32_t at = 12u, tag, size, rate = 0u, code, ch, i;

    if (got < 12u || ac_top(b, 4u) != AC_RIFF || ac_top(b + 8, 4u) != AC_WAVE) return 0u;
    while (at + 8u <= got) {
        tag = ac_top(b + at, 4u);
        size = ac_top(b + at + 4u, 4u);
        at += 8u;
        if (tag == AC_DATA) {
            if (!rate) return 0u;
            w->data = b + at;
            if (size > got - at) size = got - at;
            i = 0u;
#pragma UNROLL(1)
            while (size >= w->frame) { size -= w->frame; i++; }
            w->n = i;
            return rate;
        }
        if (size > got - at) return 0u;
        if (tag == AC_FMT) {
            if (size < 16u) return 0u;
            code = ac_top(b + at, 2u) >> 16;
            if (code == 0xFFFEu && size >= 26u) code = ac_top(b + at + 24u, 2u) >> 16;
            ch = ac_top(b + at + 2u, 2u) >> 16;
            rate = ac_top(b + at + 4u, 4u);
            w->frame = ac_top(b + at + 12u, 2u) >> 16;
            i = ac_top(b + at + 14u, 2u) >> 16;         /* bits */
            w->bytes = i >> 3;
            w->isFloat = code == 3u;
            if (code == 3u ? i != 32u : code != 1u || (i != 16u && i != 24u && i != 32u)) return 0u;
            if (ch - 1u > 7u || w->frame != ch * w->bytes || (rate != 44100u && rate != 48000u)) return 0u;
        }
        at += size + (size & 1u);
    }
    return 0u;
}

/* The value between samples i and i + 1 (f = 0 < part < 1): sin(pi t) / (pi t)
 * over AC_SINC samples on each side, with the window (1 - (t / AC_SINC)^2)^2. */
#define AC_SINC       24
#pragma FUNC_CANNOT_INLINE(ac_between)
#pragma CODE_SECTION(ac_between, ".text")
static float ac_between(const AcWav *w, int32_t i, float f)
{
    float a = (f > 0.5f ? 1.0f - f : f) * 3.14159265f, a2 = a * a, sum = 0.0f, t, q, u;
    float sn = a * (1.0f + a2 * (-1.0f / 6.0f + a2 * (1.0f / 120.0f + a2 * (-1.0f / 5040.0f + a2 * (1.0f / 362880.0f)))));
    int32_t k;
#pragma UNROLL(1)
    for (k = 1 - AC_SINC; k <= AC_SINC; k++) {
        t = f - (float)k;               /* never 0 */
        q = _rcpsp(t);
        q = q * (2.0f - t * q);
        q = q * (2.0f - t * q);
        u = t * (1.0f / (float)AC_SINC);
        u = 1.0f - u * u;
        q *= u * u * ac_sample(w, i + k);
        sum += k & 1 ? -q : q;
    }
    return sum * sn * 0.318309886f;
}

/* Any cabinet .wav -> h[AC_FILE], as vampire_files.py does it: leading silence
 * off, 44.1 kHz, the end faded out, average gain 200 Hz .. 3 kHz = 0 dB. */
#pragma FUNC_CANNOT_INLINE(ac_original)
#pragma CODE_SECTION(ac_original, ".text")
static uint32_t ac_original(volatile const uint8_t *b, uint32_t got, uint32_t size, volatile float *h)
{
    AcWav w;
    uint32_t i, k, rate = ac_parse(&w, b, got);
    int32_t at, part;
    float top = 0.0f, v, power, fc, fs, g;

    if (!rate) return AC_BAD;
#pragma UNROLL(1)
    for (i = 0u; i < w.n; i++) {
        v = _fabsf(ac_sample(&w, (int32_t)i));
        if (!(v < 1.0e6f)) return AC_BAD;
        if (v > top) top = v;
    }
    if (top < 1.0e-6f) return AC_BAD;
#pragma UNROLL(1)
    for (i = 0u; !(_fabsf(ac_sample(&w, (int32_t)i)) > top * 1.0e-3f); i++) ;
    if (got < size && i + AC_FILE + AC_FILE / 8u > w.n) return AC_BAD;  /* starts too late for the buffer */
    w.data += i * w.frame;
    w.n -= i;

    at = part = 0;                      /* 48 / 44.1 = 160 / 147 */
#pragma UNROLL(1)
    for (i = 0u; i < AC_FILE; i++) {
        v = part ? ac_between(&w, at, (float)part * (1.0f / 147.0f)) : ac_sample(&w, at);
        if (i >= AC_FILE - AC_FILE / 10u) {
            g = (float)(int32_t)(AC_FILE - 1u - i) * (1.0f / (float)(AC_FILE / 10u));
            v *= g * g * (3.0f - 2.0f * g);
        }
        h[i] = v;
        at++;
        if (rate == 48000u) {
            part += 13;
            if (part >= 147) { part -= 147; at++; }
        }
    }

    power = 0.0f;                       /* at 200, 300 .. 3,000 Hz */
    fc = 0.99959403f;                   /* cos, sin of 2 pi 200 / 44,100 */
    fs = 0.02849132f;
#pragma UNROLL(1)
    for (k = 0u; k < 29u; k++) {
        float c = 1.0f, s = 0.0f, re = 0.0f, im = 0.0f;
#pragma UNROLL(1)
        for (i = 0u; i < AC_FILE; i++) {
            v = h[i];
            re += v * c;
            im += v * s;
            v = c * fc - s * fs;
            s = s * fc + c * fs;
            c = v;
        }
        power += re * re + im * im;
        v = fc * 0.99989850f - fs * 0.01424710f;        /* + 100 Hz */
        fs = fs * 0.99989850f + fc * 0.01424710f;
        fc = v;
    }
    power *= 1.0f / 29.0f;
    if (!(power > 1.0e-12f)) return AC_BAD;
    g = _rsqrsp(power);
    g = g * (1.5f - 0.5f * power * g * g);
    g = g * (1.5f - 0.5f * power * g * g);
#pragma UNROLL(1)
    for (i = 0u; i < AC_FILE; i++) h[i] = h[i] * g;
    return AC_LOADED;
}

/* The running sums of the words from..end - 1. 0 = they match a and b. */
#pragma FUNC_CANNOT_INLINE(ac_sums)
#pragma CODE_SECTION(ac_sums, ".text")
static uint32_t ac_sums(volatile const uint32_t *w, uint32_t from, uint32_t end, uint32_t a, uint32_t b)
{
    uint32_t x = 0u, y = 0u;
#pragma UNROLL(1)
    for (; from < end; from++) {
        x += w[from];
        y += x;
    }
    return (x ^ a) | (y ^ b);
}

#ifndef AC_BENCH
static const char ac_ext[2][4] = { "AMP", "WAV" };

/* The name in st->key as the knob's text: 6 characters, MS pedals have room for 5. */
#pragma FUNC_CANNOT_INLINE(ac_name)
#pragma CODE_SECTION(ac_name, ".text")
static void ac_name(volatile AcState *st, uint32_t part)
{
    uint32_t i, top = st->fw == 1u ? 6u : 5u;
#pragma UNROLL(1)
    for (i = 0u; i < 8u; i++)
        st->part[part].text[i] = i < top ? (char)(st->key[i >> 2] >> (24u - 8u * (i & 3u))) : 0;
}
#endif

/* Check the file in the buffer, its data into st->bank. Returns the status; i = zf_load's. */
#pragma FUNC_CANNOT_INLINE(ac_unpack)
#pragma CODE_SECTION(ac_unpack, ".text")
static uint32_t ac_unpack(const unsigned int *ctx, volatile AcState *st, uint32_t i)
{
    volatile const uint32_t *w = AC_PTR(volatile const uint32_t *, AC_BUF(ctx));
    AcSound *snd = AC_SOUND(ctx);
    uint32_t got = st->file.got, size = (uint32_t)st->file.size, part = st->job, bank = st->bank;

    if (i != ZF_OK) return i == ZF_FW ? AC_FW : i == ZF_NOFILE ? AC_NOFILE : AC_BAD;
    if (part == AC_AMP) {
        if (size != AC_HEAD + 4u * AC_WEIGHTS || w[0] != AC_ID1 || w[1] != 1u || w[2] != size || w[5] != AC_WEIGHTS
            || w[7] - 8000u > 184000u || ac_sums(w, 5u, size >> 2, w[3], w[4])) return AC_BAD;
        {
            volatile uint32_t *d = (volatile uint32_t *)AC_BANK(snd, bank)->w;
#pragma UNROLL(1)
            for (i = 0u; i < AC_WEIGHTS; i++) d[i] = w[AC_HEAD / 4u + i];
        }
        ac_delays(AC_BANK(snd, bank)->d, w[7], ac_rates[st->hz[bank]].hz);
    } else {
        volatile float *h = snd->fir[bank], *b2 = snd->brief[bank];
        float fade = 1.0f;
        if (got >= AC_CABHEAD && w[9] == AC_ZCAB) {     /* converted: ready to play */
            volatile const int16_t *s = AC_PTR(volatile const int16_t *, AC_BUF(ctx) + AC_CABHEAD);
            float scale = *AC_PTR(volatile const float *, &w[13]);
            if (size != AC_CABHEAD + 2u * AC_FILE || ac_sums(w, 13u, size >> 2, w[11], w[12])) return AC_BAD;
#pragma UNROLL(1)
            for (i = 0u; i < AC_FILE; i++) h[i] = (float)s[i] * scale;
        } else {
            i = ac_original(AC_PTR(volatile const uint8_t *, AC_BUF(ctx)), got, size, h);
            if (i != AC_LOADED) return i;
        }
#pragma UNROLL(1)
        for (i = 0u; i < AC_TAPS; i++) {
#ifdef AC_PASS
            h[i] = i ? 0.0f : 1.0f;
#endif
            if (i < AC_SHORT) {
                if (i >= AC_SHORT - AC_SHORT / 8u) fade -= 8.0f / (float)AC_SHORT;
                b2[i] = h[i] * fade;
            }
        }
    }
    return AC_LOADED;
}

/* Knob value -> the network's rate. */
#pragma FUNC_ALWAYS_INLINE(ac_limit)
static inline uint32_t ac_limit(uint32_t v) { return v < AC_NRATES ? v : AC_NRATES - 1u; }

#pragma FUNC_ALWAYS_INLINE(ac_rate)
static inline uint32_t ac_rate(const unsigned int *ctx)
{
#ifdef AC_BENCH
    return ac_limit((uint32_t)(int32_t)(AC_PTR(float *, ctx[1])[3u + AC_COL_QUAL] * 100.0f + 0.5f));
#else
    return ac_limit((uint32_t)AC_PTR(AcReadKnob, ctx[31])(ctx[0], AC_COL_QUAL));
#endif
}

/* File nr of the part's list, 0 = off: 1 = st->file is ready for ac_read, then
 * comes ac_done; 0 = nothing to read, all done. */
#pragma FUNC_CANNOT_INLINE(ac_begin)
#pragma CODE_SECTION(ac_begin, ".text")
static uint32_t ac_begin(const unsigned int *ctx, volatile AcState *st, uint32_t part, int32_t nr)
{
    volatile AcPart *p = &st->part[part];
    volatile char *t = st->file.name;
    uint32_t bank, stat = AC_IDLE;

    if (nr < 0) nr = 0;
    if (nr > AC_NRS) nr = AC_NRS + 1;
    st->hold = 1u;                      /* cur stays from here on */
    p->nr = (uint32_t)nr;
    if (nr > 0) {
        bank = p->cur == 0u;            /* the bank that doesn't play */
        if (part == AC_AMP) {
            st->rate = ac_rate(ctx);
            st->hz[bank] = st->rate;
        }
        st->job = part;
        st->bank = bank;
        st->file.fw = st->fw;
        st->file.buf = AC_PTR(void *, AC_BUF(ctx));
        st->file.room = AC_ROOM;
#ifdef AC_BENCH
        bank = nr >= 20 ? 2u : nr >= 10;
        t[0] = part == AC_AMP ? 'A' : 'C';
        t[3] = (char)('0' + bank);
        t[4] = (char)('0' + nr - 10 * (int32_t)bank);
        return 1u;
#else
        if (!st->fw) stat = AC_FW;
        else if (nr > AC_NRS || !zf_find(st->fw, ac_ext[part], (uint32_t)nr, st->key, t)) stat = AC_NOFILE;
        else {
            ac_name(st, part);
            return 1u;
        }
#endif
    }
    p->stat = stat;
    p->want = AC_OFF;
    st->hold = 0u;
    return 0u;
}

/* After ac_read, err = its status. */
#pragma FUNC_CANNOT_INLINE(ac_done)
#pragma CODE_SECTION(ac_done, ".text")
static void ac_done(const unsigned int *ctx, volatile AcState *st, uint32_t err)
{
    volatile AcPart *p = &st->part[st->job];
    uint32_t stat = ac_unpack(ctx, st, err);

    p->stat = stat;
    p->want = stat == AC_LOADED ? st->bank : AC_OFF;
    st->hold = 0u;
}

#ifdef AC_BENCH
#pragma FUNC_CANNOT_INLINE(ac_change)
#pragma CODE_SECTION(ac_change, ".text")
static void ac_change(const unsigned int *ctx, volatile AcState *st, uint32_t part, int32_t nr)
{
    if (ac_begin(ctx, st, part, nr)) ac_done(ctx, st, ac_read((ZfFile *)&st->file));
}
#endif

#ifndef AC_BENCH
/* A file's code, 16..239, from its name. */
#pragma FUNC_ALWAYS_INLINE(ac_code)
static inline uint32_t ac_code(const volatile uint32_t *key)
{
    uint32_t h = (key[0] ^ (key[1] * 0x9E3779B1u)) * 0x85EBCA6Bu;
    return 16u + (((h >> 16) * 224u) >> 16);
}

/* Where the slots' knob values are: the OS's table and its patch record. */
static const uint32_t ac_tab[ZF_NOS] = { 0x1181B370u, 0xC009C1A0u, 0xC009C1A0u, 0xC008C838u };
static const uint32_t ac_rec[ZF_NOS] = { 0x1181B160u, 0xC009BF58u, 0xC009BF58u, 0xC008C6A0u };

/* Knob value v -> the file's number in the list, 0 = off, AC_NRS + 1 = its file
 * is gone. The knob gets the file's value of now: after a turn, and when a patch
 * loads whose list was another one. */
#pragma FUNC_CANNOT_INLINE(ac_pick)
#pragma CODE_SECTION(ac_pick, ".text")
static uint32_t ac_pick(const unsigned int *ctx, volatile AcState *st, uint32_t part, uint32_t col, uint32_t v, uint32_t old, uint32_t was)
{
    volatile AcPart *p = &st->part[part];
    uint32_t place = v >> 8, code = v & 255u, i, n, d, at, rest, dist = 99u, nr = AC_NRS + 1u, below = 0u;
    uint32_t turn = AC_PTR(float *, ctx[1])[0] >= 0.5f ? 4096u : 16u;   /* off: it can be a patch that loads */

    p->knob = v;
    if (v == 0u) return 0u;
    if (!st->fw) return 1u;             /* ac_begin tells why */
#pragma UNROLL(1)
    for (n = 0u; n < AC_NRS && zf_find(st->fw, ac_ext[part], n + 1u, st->key, st->file.name); n++)
        st->code[n + 1u] = (uint8_t)ac_code(st->key);
    if (n == 0u) return nr;
    at = rest = 0u;
#pragma UNROLL(1)
    for (i = 1u; i <= n; i++) {         /* at = i * 31 / n */
        rest += AC_NRS;
#pragma UNROLL(1)
        while (rest >= n) { rest -= n; at++; }
        if (old != AC_NOKNOB && at <= old >> 8) below = i;
        d = at > place ? at - place : place - at;
        if (st->code[i] == code && d < dist) { dist = d; nr = i; }
    }
    if (dist == 0u) return nr;
    if (old != AC_NOKNOB && v != old && v - old + turn <= 2u * turn) {   /* a turn; fast ones make bigger steps */
        if (was > AC_NRS) was = below;                  /* the file was gone */
        nr = p->stat == AC_WAIT ? was : v > old ? was + 1u : was ? was - 1u : 0u;       /* after power-on: the saved file */
        if (nr > n) nr = n;
    } else if (place == 0u) nr = v <= n ? v : AC_NRS + 1u;       /* a plain number */
    if (nr > n) return nr;
    at = rest = 0u;
#pragma UNROLL(1)
    for (i = 0u; i < nr; i++) {
        rest += AC_NRS;
#pragma UNROLL(1)
        while (rest >= n) { rest -= n; at++; }
    }
    v = nr ? at << 8 | st->code[nr] : 0u;
    p->knob = v;
    if (ctx[0] < 6u) {
        d = 44u * ctx[0] + 4u * col;
        *AC_PTR(volatile uint32_t *, ac_tab[st->fw - 1u] + d) = v;
        *AC_PTR(volatile uint32_t *, ac_rec[st->fw - 1u] + d) = v;
    }
    return nr;
}
#endif

/* The edit handler's work: the parameter, then what to load. The knob's own part
 * is step 0; 1 = st->file is to be read, then comes the next step. _init runs the
 * handlers too, Amp first, with params[0] still 0: Amp then starts from a
 * clean state. A turn while the effect is off looks the same, so it also
 * loads the cabinet again (step 1). MS pedals: no load in the first 2^32 CPU cycles after
 * power-on (TSCH 0; 14 s): a load that hangs would hang the pedal again at
 * every start, and nobody tried it there. A turn of the knob loads then. The
 * G1on family loads at power-on. */
#pragma FUNC_CANNOT_INLINE(ac_step)
#pragma CODE_SECTION(ac_step, ".text")
static uint32_t ac_step(const unsigned int *ctx, uint32_t col, uint32_t step)
{
    float *params = AC_PTR(float *, ctx[1]);
    volatile AcState *st = ac_state(ctx);
    uint32_t part = col - 2u, off = !(params[0] >= 0.5f);
    int32_t v = AC_PTR(AcReadKnob, ctx[31])(ctx[0], col + step);
#ifndef AC_BENCH
    uint32_t old = AC_NOKNOB, was = 0u;
#endif

    if (step == 0u) {
        AC_PTR(AcSetParam, ctx[7])(params + 3u + col, (float)v * 0.01f, 705.6f);
        if (!st) return 0u;
        ac_ui = (uint32_t)(uintptr_t)st;
#ifndef AC_BENCH
        if (part != AC_QUAL && st->magic == AC_MAGIC && st->magic2 == AC_MAGIC) {
            old = st->part[part].knob;
            was = st->part[part].nr;
        }
#endif
        if (off && part == AC_AMP) ac_setup(ctx, st);
    } else if (!st || !off || part != AC_AMP) return 0u;
    if (st->magic != AC_MAGIC || st->magic2 != AC_MAGIC) return 0u;
    if (part == AC_QUAL) {              /* the capture again, unless it has this rate */
        v = (int32_t)st->part[AC_AMP].nr;
        if (v == 0 || st->part[AC_AMP].stat == AC_WAIT || st->rate == ac_rate(ctx)) return 0u;
        return ac_begin(ctx, st, AC_AMP, v);
    }
    part += step;
    if (off && part == AC_CAB && st->part[part].stat == AC_LOADED && st->part[part].knob == (uint32_t)v) return 0u;
#ifndef AC_BENCH
    v = (int32_t)ac_pick(ctx, st, part, col + step, (uint32_t)v, old, was);
    if (st->part[part].stat == AC_LOADED && st->part[part].nr == (uint32_t)v) return 0u;    /* the end of the list */
#endif
#ifndef AC_NOGUARD
    {
        uint32_t lo = TSCL;             /* reading TSCL latches TSCH */
        (void)lo;
        if (off && st->fw != 1u && TSCH == 0u && v > 0) { st->part[part].stat = AC_WAIT; st->part[part].nr = (uint32_t)v; return 0u; }
    }
#endif
    return ac_begin(ctx, st, part, v);
}

/* The edit handler of Amp, Cab and Qual (col 2, 3, 4). The file is read right
 * from here, with none of the big functions above it on the stack: see zf_load. */
#pragma FUNC_CANNOT_INLINE(ac_edit)
#pragma CODE_SECTION(ac_edit, ".text")
void ac_edit(const unsigned int *ctx, unsigned int col)
{
    if (ac_step(ctx, col, 0u)) ac_done(ctx, ac_state(ctx), ac_read((ZfFile *)&ac_state(ctx)->file));
    if (ac_step(ctx, col, 1u)) ac_done(ctx, ac_state(ctx), ac_read((ZfFile *)&ac_state(ctx)->file));
}

/* One step of a part's bank change; returns the fade's step per sample. */
#pragma FUNC_ALWAYS_INLINE(ac_bank)
static inline float ac_bank(volatile AcState *st, volatile AcPart *p, uint32_t *changed)
{
    *changed = 0u;
    if (p->cur == p->want) return AC_FADE;
    if (p->fade <= 0.0f && !st->hold) {
        p->cur = p->want;
        *changed = 1u;
        return AC_FADE;
    }
    return -AC_FADE;
}

#define AC_CLIP01(x)  (0.5f * (_fabsf(x) - _fabsf((x) - 1.0f) + 1.0f))

/* The 8 samples of a call through the FIR: taps outside, 8 sums in registers. */
#pragma FUNC_ALWAYS_INLINE(ac_fir)
static inline void ac_fir(const float * restrict h, const float * restrict x, float * restrict y, int taps)
{
    float y0 = 0.0f, y1 = 0.0f, y2 = 0.0f, y3 = 0.0f, y4 = 0.0f, y5 = 0.0f, y6 = 0.0f, y7 = 0.0f;
    int t;
#pragma MUST_ITERATE(8, , 8)
    for (t = 0; t < taps; t++) {        /* x[7 - i + t] = input i samples into the call, t back */
        float c = h[t];
        y7 += c * x[t];     y6 += c * x[t + 1]; y5 += c * x[t + 2]; y4 += c * x[t + 3];
        y3 += c * x[t + 4]; y2 += c * x[t + 5]; y1 += c * x[t + 6]; y0 += c * x[t + 7];
    }
    y[0] = y0; y[1] = y1; y[2] = y2; y[3] = y3; y[4] = y4; y[5] = y5; y[6] = y6; y[7] = y7;
}

/* n points on the Catmull-Rom curve through m: the first `at` units behind
 * m[j + 1], then every wi samples + wr units; a sample = `one` units, per = 1 / one. */
#pragma FUNC_ALWAYS_INLINE(ac_curve)
static inline void ac_curve(const float * restrict m, float * restrict out, int32_t j, int32_t at,
                            int32_t one, int32_t wi, int32_t wr, float per, int32_t n)
{
    int32_t i;
#pragma UNROLL(1)
#pragma MUST_ITERATE(4, 9)
    for (i = 0; i < n; i++) {
        const float *p = m + j;
        float f = (float)at * per, a = p[0], b = p[1], c = p[2], d = p[3];
        float k1 = 0.5f * (c - a);
        float k2 = (a - 2.5f * b) + (2.0f * c - 0.5f * d);
        float k3 = 0.5f * (d - a) + 1.5f * (b - c);
        int32_t carry;
        out[i] = ((k3 * f + k2) * f + k1) * f + b;
        at += wr;
        carry = at >= one;
        at -= one & -carry;
        j += wi + carry;
    }
}

/* 8 samples -> the network's 4, 6, 8 or 9. Returns how many. */
#pragma FUNC_ALWAYS_INLINE(ac_down)
static inline uint32_t ac_down(AcResample *r, const AcRate *q, const float *in, float * restrict x)
{
    float e[11];
    int32_t i, n = 0, at = r->at, end = 8 * q->in - at, one = q->in;

    e[0] = r->xin[0]; e[1] = r->xin[1]; e[2] = r->xin[2];
#pragma UNROLL(1)
    for (i = 0; i < 8; i++) ((volatile float *)e)[3 + i] = in[i];
    r->xin[0] = in[5]; r->xin[1] = in[6]; r->xin[2] = in[7];
#pragma UNROLL(1)
    for (i = 0; i < 9; i++) n += i * q->net < end;
    r->at = at + n * q->net - 8 * one;
    ac_curve(e, x, 1 - q->frac, at, one, q->downI, q->downR, q->perIn, n);
    return (uint32_t)n;
}

/* n samples of the network -> 8. start = ac_down's `at` for them. */
#pragma FUNC_ALWAYS_INLINE(ac_up)
static inline void ac_up(AcResample *r, const AcRate *q, const float *y, float * restrict out, int32_t n, int32_t start)
{
    float m[12];
    int32_t i, j = 0, at = 0, one = q->net;

    if (q->frac) {                      /* one - the first network sample's place in the call */
        at = one - start;
        if (at >= one) { at -= one; j = 1; }
    }
    m[0] = r->yout[0]; m[1] = r->yout[1]; m[2] = r->yout[2];
#pragma UNROLL(1)
    for (i = 0; i < n; i++) ((volatile float *)m)[3 + i] = y[i];
#pragma UNROLL(1)
    for (i = 0; i < 3; i++) ((volatile float *)r->yout)[i] = m[n + i];
    ac_curve(m, out, j, at, one, q->upI, q->upR, q->perNet, 8);
}

/* The network over in[8] -> out[8]; 0 while it clears its history or warms up. */
#pragma FUNC_ALWAYS_INLINE(ac_net)
static inline uint32_t ac_net(volatile AcState *st, AcSound *snd, uint32_t bank, const float *in, float *out)
{
    A2Net *net = &snd->net;
    uint32_t i, n = st->clear, bad = 0u, rate = st->hz[bank];

    if (n < A2_HIST) {
        volatile float *h = net->hist;
        uint32_t end = n + AC_CLEAR < A2_HIST ? n + AC_CLEAR : A2_HIST;
#pragma UNROLL(1)
        for (i = n; i < end; i++) h[i] = 0.0f;
        {                               /* and copy the capture, 1 word per 8 floats */
            const volatile uint32_t *from = (const volatile uint32_t *)AC_BANK(snd, bank);
            volatile uint32_t *to = (volatile uint32_t *)&snd->live;
            uint32_t last = (end + 7u) >> 3;
            if (last > AC_AMPWORDS) last = AC_AMPWORDS;
#pragma UNROLL(1)
            for (i = n >> 3; i < last; i++) to[i] = from[i];
        }
        st->clear = end;
        if (end == A2_HIST) {
            volatile uint32_t *l = net->pos;
#pragma UNROLL(1)
            for (i = 0u; i < 24u; i++) l[i] = 0u;
#pragma UNROLL(1)
            for (i = 0u; i < sizeof(AcResample) / 4u; i++) ((volatile uint32_t *)&snd->rs)[i] = 0u;
            net->w = snd->live.w;
            net->d = snd->live.d;
            net->wMid = 0;              /* no block yet */
            st->warm = 0u;
        }
        return 0u;
    }
    {   /* A block = two calls. This call: half of the layers, and 8 samples of the block before out. */
        AcResample *r = &snd->rs;
        const AcRate *q = &ac_rates[rate];
        uint32_t half = r->half;
        int32_t skip = 0, nOut = r->nOut, start = r->startOut;
        float *x = net->x;

        if (!half) {                    /* finish the block before: it needs its x */
            if (net->wMid) a2_run(net, 1u, r->n[0] + r->n[1]);
            else r->n[0] = r->n[1] = (int32_t)ac_rates[rate].least;
            nOut = r->n[0];
            start = r->start[0];
            r->nOut = r->n[1];
            r->startOut = r->start[1];
            r->skip = nOut;
        } else {
            skip = r->skip;
            x += r->n[0];
        }
        r->start[half] = r->at;
        if (rate == AC_44K) {
#pragma UNROLL(1)
            for (i = 0u; i < 8u; i++) ((volatile float *)x)[i] = in[i];
            r->n[half] = 8;
        } else r->n[half] = (int32_t)ac_down(r, q, in, x);
        if (half) a2_run(net, 0u, r->n[0] + r->n[1]);
        r->half = half ^ 1u;
        if (rate == AC_44K) {
#pragma UNROLL(1)
            for (i = 0u; i < 8u; i++) ((volatile float *)out)[i] = net->y[skip + (int32_t)i];
        } else ac_up(r, q, net->y + skip, out, nOut, start);
    }
#pragma UNROLL(1)
    for (i = 0u; i < 8u; i++) bad |= !(_fabsf(((volatile float *)out)[i]) < 16.0f);
    if (bad) { st->clear = 0u; return 0u; }     /* start over */
    if (st->warm < AC_WARM) { st->warm += 8u; return 0u; }
    return 1u;
}

void Fx_SFX_Vampire(unsigned int *ctx)
{
    float *params = AC_PTR(float *, ctx[1]);
    float *fx = AC_PTR(float *, ctx[5]);
    volatile AcState *st;
    volatile AcPart *amp, *cab;
    AcSound *snd;
    float a[8], y[8], fa, fc, sa, sc, in, out, mix, inTo, outTo, mixTo;
    uint32_t pos, chg, heard = 0u;
    int i;
#ifdef AC_PROBE
    uint32_t start = TSCL;
#endif

    *AC_PTR(unsigned int *, *AC_PTR(unsigned int *, ctx[11])) = *AC_PTR(unsigned int *, ctx[12]);
#ifndef AC_NOP
    st = ac_state(ctx);
    if (!st) return;
    if (st->magic != AC_MAGIC || st->magic2 != AC_MAGIC) ac_setup(ctx, st);
    amp = &st->part[AC_AMP];
    cab = &st->part[AC_CAB];
#ifdef AC_BENCH
    {
        uint32_t v = (uint32_t)(int32_t)(params[5] * 100.0f + 0.5f), c = (uint32_t)(int32_t)(params[6] * 100.0f + 0.5f);
        if (v != amp->nr || (v && st->rate != ac_rate(ctx))) ac_change(ctx, st, AC_AMP, (int32_t)v);
        if (c != cab->nr) ac_change(ctx, st, AC_CAB, (int32_t)c);
    }
#endif
    if (params[0] < 0.5f) return;
    snd = AC_SOUND(ctx);

    sa = ac_bank(st, amp, &chg);
    if (chg) st->clear = 0u;
    sc = ac_bank(st, cab, &chg);
    fa = amp->fade;
    fc = cab->fade;

    in = st->in;
    inTo = params[8];
    inTo = inTo < 0.0f ? 0.0f : inTo > 2.0f ? 2.0f : inTo;
#pragma UNROLL(1)
    for (i = 0; i < 8; i++) {
        in += AC_SMOOTH * (inTo - in);
        ((volatile float *)a)[i] = 0.5f * (fx[i] + fx[i + 8]) * in;
    }
    st->in = in;

    if (amp->cur != AC_OFF) heard = ac_net(st, snd, amp->cur, a, y);
    if (!heard) fa = 0.0f;
    else {
#pragma UNROLL(1)
        for (i = 0; i < 8; i++) {
            fa += sa;
            fa = AC_CLIP01(fa);
            ((volatile float *)a)[i] += fa * (y[i] - a[i]);
        }
    }
    amp->fade = fa;

    pos = (st->pos - 8u) & (AC_RING - 1u);
    st->pos = pos;
    {
        volatile float *x = snd->x;
#pragma UNROLL(1)
        for (i = 0; i < 8; i++) x[pos + 7 - i] = x[pos + AC_RING + 7 - i] = a[i];
        if (pos == 0u) {                /* a window that starts at the end reads 7 past it */
#pragma UNROLL(1)
            for (i = 0; i < 8; i++) x[2u * AC_RING + i] = x[i];
        }
    }
    if (cab->cur == AC_OFF) fc = 0.0f;
    else {
        uint32_t brief = amp->cur != AC_OFF;
        ac_fir(brief ? snd->brief[cab->cur] : snd->fir[cab->cur], snd->x + pos, y, brief ? (int)AC_SHORT : (int)AC_TAPS);
#pragma UNROLL(1)
        for (i = 0; i < 8; i++) {
            fc += sc;
            fc = AC_CLIP01(fc);
            ((volatile float *)a)[i] += fc * (y[i] - a[i]);
        }
    }
    cab->fade = fc;

    if (fa > 0.0f || fc > 0.0f) {       /* else dry */
        float wet = fa > fc ? fa : fc;
        out = st->out;
        mix = st->mix;
        outTo = params[9];              /* knob / 100: 1 = the files' level */
        outTo = outTo < 0.0f ? 0.0f : outTo > 1.5f ? 1.5f : outTo;
        mixTo = params[10];
        mixTo = wet * (mixTo < 0.0f ? 0.0f : mixTo > 1.0f ? 1.0f : mixTo);
#pragma UNROLL(1)
        for (i = 0; i < 8; i++) {
            float l = fx[i], r = fx[i + 8], v;
            out += AC_SMOOTH * (outTo - out);
            mix += AC_SMOOTH * (mixTo - mix);
            v = a[i] * out;
            ((volatile float *)fx)[i] = l + mix * (v - l);      /* volatile: no DINT / RINT */
            ((volatile float *)fx)[i + 8] = r + mix * (v - r);
        }
        st->out = out;
        st->mix = mix;
    } else st->mix = 0.0f;

#ifdef AC_PROBE
    st->cp.slot = ctx[0] + 1u;
    cp_endf(&st->cp, TSCL - start, 8u);
#endif
#endif
}

/* Amp, Cab: "Off" or the file's name; when the file isn't playing, why: "Turn" (not
 * loaded after power-on, a turn loads it), "None" (no such file), "Bad", "OS?". */
#pragma FUNC_CANNOT_INLINE(ac_text)
#pragma CODE_SECTION(ac_text, ".text")
static int ac_text(uint32_t part, unsigned int v, char *s)
{
    static const char txt[4][8] = { "Turn", "None", "Bad", "OS?" };
    static const uint8_t len[4] = { 4, 4, 3, 3 };
    volatile const AcState *st = AC_PTR(volatile const AcState *, ac_ui);
    uint32_t c, i, ok = st && st->magic == AC_MAGIC && st->magic2 == AC_MAGIC;

    if (v == 0u || (ok && st->part[part].knob == 0u)) {
        s[0] = 'O'; s[1] = 'f'; s[2] = 'f'; s[3] = 0;
        return 3;
    }
    c = ok ? st->part[part].stat : AC_WAIT;
    if (c >= AC_WAIT && c <= AC_FW) {
        const char *t = txt[c - AC_WAIT];
        _mem4(s) = _mem4_const(t);
        _mem4(s + 4) = _mem4_const(t + 4);
        return len[c - AC_WAIT];
    }
#pragma UNROLL(1)
    for (i = 0u; i < 7u && st->part[part].text[i]; i++) s[i] = st->part[part].text[i];
    s[i] = 0;
    return (int)i;
}

int GetString_AcAmp(unsigned int v, char *s) { return ac_text(AC_AMP, v, s); }
int GetString_AcCab(unsigned int v, char *s) { return ac_text(AC_CAB, v, s); }

/* Qual: the network's sample rate. */
int GetString_AcQual(unsigned int v, char *s)
{
    static const char txt[AC_NRATES][4] = { "22k", "33k", "44k", "48k" };
    _mem4(s) = _mem4_const(txt[ac_limit(v)]);
    return 3;
}
