"""The 14-colour palette: mixed-count dither levels, the game header and the bar probe header (build.py, build.py --pal14).

A level is a TOTAL of dark dots over the 4 frames of the cycle (0..64), split as evenly as
possible between the frames (e.g. 25 -> 6 6 6 7). So a level can sit between two single-count
greys. Frames start from the dither tiles (textures.DITHER) for each count and are then improved by the same
kind of search as textures.frames (even average, even pairs, few repeats).
"""

from __future__ import annotations

import json
import math
import random
from pathlib import Path

import textures

HERE = Path(__file__).resolve().parent
CACHE = HERE / "mix_frames.json"


def counts(t: int) -> list[int]:
    b, r = divmod(t, 4)
    return {0: [b] * 4, 1: [b + 1, b, b, b], 2: [b + 1, b, b + 1, b], 3: [b + 1, b, b + 1, b + 1]}[r]


def _wrap(dd: int) -> float:
    return sum(math.exp(-((dd + 4 * n) ** 2) / 2.0) for n in range(-3, 4))


KERN = [[_wrap(i % 4 - j % 4) * _wrap(i // 4 - j // 4) for j in range(16)] for i in range(16)]


def _quad(dev: list[int]) -> float:
    return sum(dev[i] * dev[j] * KERN[i][j] for i in range(16) if dev[i] for j in range(16) if dev[j])


def search(t: int, tiles: list[int]) -> list[int]:
    ck = counts(t)
    rnd = random.Random(1000 + t)
    cap = (t + 15) // 16

    def cost(f: list[int]) -> float:
        b = [[m >> i & 1 for i in range(16)] for m in f]
        c = [sum(b[k][i] for k in range(4)) for i in range(16)]
        v4 = _quad([16 * v - t for v in c]) / 256.0
        v2 = sum(_quad([8 * (b[k][i] + b[(k + 1) % 4][i]) - (ck[k] + ck[(k + 1) % 4]) for i in range(16)]) for k in range(4)) / 256.0
        v1 = sum(_quad([16 * b[k][i] - ck[k] for i in range(16)]) for k in range(4)) / 1024.0
        ex = sum(max(0, v - cap) for v in c)
        ov = sum(b[k][i] & b[(k + 1) % 4][i] for k in range(4) for i in range(16))
        return v4 + 0.5 * v2 + 0.5 * v1 + 1.0 * ex + 0.5 * ov

    best = None
    for run in range(3):
        if run == 0:
            cur = [tiles[c] if 0 <= c <= 15 else 0xFFFF for c in ck]
        else:
            cur = [sum(1 << i for i in rnd.sample(range(16), c)) for c in ck]
        e = cost(cur)
        if best is None or e < best[0]:
            best = (e, list(cur))
        temp = 1.0
        for _ in range(9000):
            k = rnd.randrange(4)
            m = cur[k]
            on = [i for i in range(16) if m >> i & 1]
            off = [i for i in range(16) if not m >> i & 1]
            if not on or not off:
                continue
            a, b2 = rnd.choice(on), rnd.choice(off)
            cur[k] = m ^ (1 << a) ^ (1 << b2)
            e2 = cost(cur)
            if e2 < e or rnd.random() < math.exp((e - e2) / temp):
                e = e2
                if e < best[0]:
                    best = (e, list(cur))
            else:
                cur[k] = m
            temp = max(0.01, temp * 0.9995)
    return best[1]


def level_frames(t: int, tiles: list[int], fr: list[list[int]]) -> list[int]:
    if t % 4 == 0 and 0 < t < 64:
        return list(fr[t // 4])                       # all 4 frames the same count: the single-grey cycle
    if t == 0:
        return [0, 0, 0, 0]
    cache = json.loads(CACHE.read_text()) if CACHE.exists() else {}
    key = f"{t}:" + ",".join(f"{m:04X}" for m in tiles[1:16])
    if key not in cache:
        cache[key] = search(t, tiles)
        CACHE.write_text(json.dumps(cache))
    return cache[key]


BAYER0 = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]

# The palette picked from the calibration photos: (kind, value).
#   old = the first dither (Bayer thresholds shifted by 4 a frame), value = grey 0..16
#   new = the tiles in textures.DITHER with their searched cycle, value = grey 0..16
#   mix = a total of dark dots over the 4 frames (0..64)
PALETTE = [("old", 0), ("new", 2), ("new", 3),
           ("new", 5), ("old", 6), ("new", 7), ("old", 8), ("old", 10), ("old", 12), ("old", 16)]
# Colours tried and dropped from the first 14 (not in the build; put one back into PALETTE to use it).
# Brightness is an estimate from the Lin photo curve (old Bayer measured, the others assumed by dot count).
RESERVE = [("old", 2),      # ~103, same dots as new 2 (a Bayer look)
           ("mix", 13),     # ~92, 13 dots over 4 frames (4 3 3 3), between new 3 and new 4
           ("mix", 15),     # ~87, 15 dots over 4 frames (4 3 4 4)
           ("new", 4)]      # ~84, between new 3 and new 5
# The first 14 (the 10 picked + the 4 dropped), lightest to darkest by dots.
PALETTE14 = [("old", 0), ("old", 2), ("new", 2), ("new", 3), ("mix", 13), ("mix", 15), ("new", 4),
             ("new", 5), ("old", 6), ("new", 7), ("old", 8), ("old", 10), ("old", 12), ("old", 16)]


SWAPPED = [("mix", 15), ("new", 4), ("new", 5), ("new", 7)]       # colours 6, 7, 8, 10 of the 14


def palette_frames(kind: str, v: int, tiles: list[int], fr: list[list[int]]) -> list[int]:
    """The 4 frames of a colour, in the order A B C D; the colours in SWAPPED play A B D C (on the pedal the
    first order shows a scan wave on them, the other does not)."""
    if kind == "old":
        f = [sum(1 << i for i in range(16) if (BAYER0[i] + 4 * k) & 15 < v) for k in range(4)]
    elif kind == "new":
        f = list(fr[v])
    else:
        f = level_frames(v, tiles, fr)
    return [f[0], f[1], f[3], f[2]] if (kind, v) in SWAPPED else f


LAST: dict = {}                                         # the last palette written: bars' frame 0, width, left edge


def write_palette_header(pal: list | None = None) -> None:
    tiles = textures.load_dither()
    fr = textures.frames(tiles)
    ent = [(k, v, palette_frames(k, v, tiles, fr)) for k, v in (pal or PALETTE)]
    ent.sort(key=lambda e: (sum(bin(m).count("1") for m in e[2]), e[0] != "old", e[0] == "mix"))
    n = len(ent)
    w = 120 // n                                        # as wide as the screen allows, margins >= 4 px
    left = 4 if 4 + n * w + 8 <= 128 else (128 - n * w) // 2      # keep 8 px free on the right for the pedal's arrow icon when it fits
    r = -(-4096 // w)                                   # px / w as (px * r) >> 12, exact for px < 128
    assert all((p * r) >> 12 == p // w for p in range(128))
    out = ["/* Generated by mixlevels.py (build.py --pal14, calibration probe only): one bar per picked colour, more dots = darker.",
           "   bk_mfr row 0 = white (grey 17, the margins), rows 1.. = the colours (grey 18..). */",
           f"#define BK_PALN {len(ent)}", f"#define BK_MIXN {len(ent) + 1}",
           f"#define BK_PALW {w}u", f"#define BK_PAL0 {left}u", f"#define BK_PALR {r}u",
           "static const uint16_t bk_mfr[BK_MIXN][4] = {",
           "    { 0x0000u, 0x0000u, 0x0000u, 0x0000u },  /* white */"]
    for k, v, f in ent:
        out.append("    { " + ", ".join(f"0x{m:04X}u" for m in f) + f" }},  /* {k} {v} */")
    out += ["};", ""]
    (HERE / "zoomcraft_mix.h").write_bytes("\n".join(out).replace("\n", "\r\n").encode("latin-1"))
    for k, v, f in ent:
        print(f"  {k:4} {v:2}  dots per frame {[bin(m).count('1') for m in f]}")
    LAST.update(frame0=[f[0] for k, v, f in ent], w=w, left=left)
    print("  zoomcraft_mix.h: palette written")


# The Lin photo curve: brightness by dark dots (old Bayer, 0..16); 14..16 dots look the same.
LIN = [111, 106, 103, 94, 84, 81, 73, 64, 54, 46, 41, 34, 30, 25, 21, 22, 22]
OLD_TONE = [0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 15, 16]      # the game's grey -> dots curve before the palette


def brightness(kind: str, v: int) -> float:
    if kind == "mix":
        v = v / 4.0
    i = int(v)
    return LIN[i] if i >= 16 else LIN[i] + (LIN[i + 1] - LIN[i]) * (v - i)


# The game's 17 greys (0 light .. 16 dark) -> a colour of PALETTE14, numbered 1..14 as the bars on the pedal
# (lightest to darkest, the order of write_palette_header's sort).
GREY14 = [1, 3, 4, 5, 6, 7, 8, 8, 9, 10, 10, 11, 11, 12, 12, 13, 14]


def sort_palette(pal: list) -> list:
    tiles = textures.load_dither()
    fr = textures.frames(tiles)
    ent = [(k, v, palette_frames(k, v, tiles, fr)) for k, v in pal]
    ent.sort(key=lambda e: (sum(bin(m).count("1") for m in e[2]), e[0] != "old", e[0] == "mix"))
    return ent


def write_p14_header(pal: list | None = None) -> None:
    """The game with the 14 colours: each grey takes the colour GREY14 names; the dither plays that
    colour's 4 frames."""
    ent = sort_palette(pal or PALETTE14)
    assert len(ent) == len(PALETTE14) and len(GREY14) == 17 and all(1 <= c <= len(ent) for c in GREY14)
    tone = [c - 1 for c in GREY14]
    out = ["/* Generated by mixlevels.py (write_p14_header): the 14 colours for the game. */",
           f"#define BK_P14N {len(ent)}",
           "static const uint8_t bk_p14t[17] = { " + ", ".join(str(t) for t in tone) + " };      /* grey -> colour */",
           "static const uint16_t bk_pfr[BK_P14N][4] = {"]
    for k, v, f in ent:
        out.append("    { " + ", ".join(f"0x{m:04X}u" for m in f) + f" }},  /* {k} {v} */")
    out += ["};", ""]
    (HERE / "zoomcraft_p14.h").write_bytes("\n".join(out).replace("\n", "\r\n").encode("latin-1"))
    print("  grey -> colour:", tone)
    print("  zoomcraft_p14.h: written")
