"""Block textures: textures.png -> zoomcraft_tex.h (generated; build.py calls this).

textures.png is edited at 1x. The textures are its top-left 16 x 104 pixels:
13 blocks one under the other (8 rows each), in this order:

    Grass, Dirt, Stone, Wood, Leaf, Sand, Ore, Plank, Brick, Glass, Gold,
    Rock (bedrock), Water

Left tile (x 0..7) = the block's sides, right tile (x 8..15) = its top. A
pixel is the block's grey before lighting: white = lightest (0) .. black =
darkest (15), 16 steps of 17 (255 - 17 * level); other values round to the
nearest step. Water's top is drawn by the game (ripples): its right tile is
unused. The grey a texel fades to in the distance is the tile's mean.

The dither tiles are the constant DITHER below (grey g = g dark pixels of a 4 x 4 cell, 1 .. 15; grey 0 =
none, 16 = all). The pattern changes each frame (a 4-frame cycle; frame 0 is the tile): the other 3 frames
are mirrored / turned / moved copies, picked per grey here so that over the 4 frames every pixel is dark
about g / 4 times with no stripes in the average and as few pixels as possible stay dark in two frames in
a row.

Only the textures are read from the PNG. The rest of the sheet (block names on the right, the 16 allowed
greys and the dither tiles at the bottom) is a help drawn by `python -B src/zoomcraft/textures.py --sheet`,
which keeps the textures.
"""

from __future__ import annotations

from pathlib import Path

HERE = Path(__file__).resolve().parent
PNG = HERE / "textures.png"
HEADER = HERE / "zoomcraft_tex.h"
NAMES = ("grass dirt stone wood leaf sand ore plank brick glass gold rock water").split()
DX, DY = 2, 146                                         # the dither tiles' place on the sheet (help only)
BAYER = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)



def load_tiles(png: Path = PNG) -> list[tuple[list[int], list[int]]]:
    """Per block (side, top): 64 levels 0..15, row by row."""
    from PIL import Image
    img = Image.open(png).convert("L")
    want = (16, 8 * len(NAMES))
    assert img.size[0] >= want[0] and img.size[1] >= want[1], f"{png.name} is {img.size}, need at least {want}"
    out = []
    for b in range(len(NAMES)):
        pair = []
        for k in range(2):
            lv = []
            for r in range(8):
                for c in range(8):
                    v = img.getpixel((k * 8 + c, b * 8 + r))
                    lv.append(max(0, min(15, (255 - v + 8) // 17)))
            pair.append(lv)
        out.append(tuple(pair))
    return out


def _bayer_masks() -> list[int]:
    return [sum(1 << i for i in range(16) if BAYER[i] < g) for g in range(17)]


# The dither tiles, grey 0..16: bit row * 4 + column = a pixel that is dark in that grey (the 14
# colours are built from them).
DITHER = (0x0000, 0x0001, 0x0401, 0x4081, 0x0A05, 0x4A41, 0x8525, 0x85A5, 0xA5A5,
          0xA5A7, 0xADA7, 0xEB5B, 0xAF5F, 0xE7FB, 0xEFBF, 0xEFFF, 0xFFFF)


def load_dither() -> list[int]:
    """17 masks (grey 0..16): bit row * 4 + column = a pixel that is dark in that grey."""
    return list(DITHER)


def _refine(fr: list[int], g: int, kern: list[list[float]]) -> list[int]:
    """Frames 1..3 are changed pixel by pixel (frame 0, the drawn tile, stays) to make the cycle
    look even: the 4 frames together, every 2 frames in a row and each frame alone."""
    import math, random
    rnd = random.Random(g)
    cap = (g + 3) // 4

    def quad(dev: list[int]) -> float:
        return sum(dev[i] * dev[j] * kern[i][j] for i in range(16) if dev[i] for j in range(16) if dev[j])

    def cost(f: list[int]) -> float:
        b = [[m >> i & 1 for i in range(16)] for m in f]
        c = [sum(b[k][i] for k in range(4)) for i in range(16)]
        v4 = quad([4 * v - g for v in c]) / 16.0
        v2 = sum(quad([8 * (b[k][i] + b[(k + 1) % 4][i]) - g for i in range(16)]) for k in range(4)) / 256.0
        v1 = sum(quad([16 * b[k][i] - g for i in range(16)]) for k in range(4)) / 1024.0
        ex = sum(max(0, v - cap) for v in c)
        ov = sum(b[k][i] & b[(k + 1) % 4][i] for k in range(4) for i in range(16))
        return v4 + 0.5 * v2 + 0.5 * v1 + 1.0 * ex + 0.5 * ov
    best = None
    for run in range(6):                                          # the first run starts from the given frames, the others from random ones
        cur = list(fr) if run == 0 else [fr[0]] + [sum(1 << i for i in rnd.sample(range(16), g)) for _ in range(3)]
        e = cost(cur)
        if best is None or e < best[0]:
            best = (e, list(cur))
        temp = 0.5 if run == 0 else 2.0
        for it in range(12000):
            k = rnd.randrange(1, 4)
            m = cur[k]
            on = [i for i in range(16) if m >> i & 1]
            off = [i for i in range(16) if not m >> i & 1]
            if not on or not off:
                break
            a, b2 = rnd.choice(on), rnd.choice(off)
            cur[k] = m ^ (1 << a) ^ (1 << b2)
            e2 = cost(cur)
            if e2 < e or rnd.random() < math.exp((e - e2) / temp):
                e = e2
                if e < best[0]:
                    best = (e, list(cur))
            else:
                cur[k] = m
            temp = max(0.01, temp * 0.9996)
    return best[1]


def frames(masks: list[int]) -> list[list[int]]:
    """Per grey 0..16: the 4 patterns of the 4-frame cycle (bit row * 4 + column). Frame 0 is
    the tile as drawn; the others are its mirrored / turned / moved copies, picked so
    that the 4 frames darken every pixel about g / 4 times with no stripes or clumps in
    the average, and so that few pixels stay dark in two frames in a row. Cached in
    dither_frames.json (the search takes a few seconds a grey)."""
    import json, math
    cache_path = HERE / "dither_frames.json"
    cache = json.loads(cache_path.read_text()) if cache_path.exists() else {}

    def bits(m: int) -> list[int]:
        return [m >> i & 1 for i in range(16)]

    def tomask(b: list[int]) -> int:
        return sum(v << i for i, v in enumerate(b))

    def variants(m: int) -> list[int]:
        b = bits(m)
        out: list[int] = []
        for flip in range(2):
            for rot in range(4):
                t = [[b[r * 4 + c] for c in range(4)] for r in range(4)]
                if flip:
                    t = [row[::-1] for row in t]
                for _ in range(rot):
                    t = [list(row) for row in zip(*t[::-1])]
                for sy in range(4):
                    for sx in range(4):
                        v = tomask([t[(r + sy) & 3][(c + sx) & 3] for r in range(4) for c in range(4)])
                        if v not in out:
                            out.append(v)
        return out

    def wrap(dd: int) -> float:                                    # a Gaussian repeated every 4: positive definite, so a uniform average scores best
        return sum(math.exp(-((dd + 4 * n) ** 2) / 2.0) for n in range(-3, 4))
    kern = [[wrap(i % 4 - j % 4) * wrap(i // 4 - j // 4) for j in range(16)] for i in range(16)]
    out = [[0, 0, 0, 0]]
    for g in range(1, 16):
        key = f"{masks[g]:04X}"
        if key in cache:
            out.append(cache[key])
            continue
        v = variants(masks[g])
        assert v[0] == masks[g]
        vb = [bits(m) for m in v]
        n = len(v)
        pt = [[sum(vb[p][i] * kern[i][j] * vb[q][j] for i in range(16) for j in range(16) if vb[p][i] and vb[q][j]) for q in range(n)] for p in range(n)]
        cap = (g + 3) // 4
        cand = []
        for a in range(n):
            for b in range(a, n):
                for c in range(b, n):
                    sq = (0, a, b, c)
                    ex = sum(max(0, vb[0][i] + vb[a][i] + vb[b][i] + vb[c][i] - cap) for i in range(16))   # a pixel dark more often than its share
                    cand.append((sum(pt[p][q] for p in sq for q in sq) + 20 * ex, sq))
        cand.sort()
        best = None
        def pair_j(p: int, q: int) -> float:                           # two frames in a row: the slow display shows about their sum
            dev = [8 * (vb[p][i] + vb[q][i]) - g for i in range(16)]
            return sum(dev[i] * dev[j] * kern[i][j] for i in range(16) for j in range(16)) / 64.0
        for sc, sq in cand[:60]:
            for perm in ((1, 2, 3), (1, 3, 2), (2, 1, 3), (2, 3, 1), (3, 1, 2), (3, 2, 1)):
                seq = (0,) + tuple(sq[k] for k in perm)
                ov = sum(vb[seq[k]][i] & vb[seq[(k + 1) % 4]][i] for k in range(4) for i in range(16))
                pj = sum(pair_j(seq[k], seq[(k + 1) % 4]) for k in range(4))
                kk = (round(sc / 16.0 + 0.5 * pj / 4.0 + 0.5 * ov, 6), seq)
                if best is None or kk < best:
                    best = kk
        res = _refine([v[k] for k in best[1]], g, kern)
        cache[key] = res
        out.append(res)
    cache_path.write_text(json.dumps(cache))
    out.append([0xFFFF] * 4)
    return out


def pattern(lv: list[int]) -> list[int]:
    """8 words, one per row; column c in bits 4c..4c+3."""
    return [sum(lv[r * 8 + c] << (4 * c) for c in range(8)) for r in range(8)]


def header_text(tiles, dither=None) -> str:
    dither = dither or _bayer_masks()
    pats: list[list[int]] = []

    def index(lv):
        p = pattern(lv)
        if p not in pats:
            pats.append(p)
        return pats.index(p)

    rows = ["    { 0, 0, 0, 0 },  /* air */"]
    for name, (s, t) in zip(NAMES, tiles):
        ms = (sum(s) * 2 + 64) // 128
        mt = (sum(t) * 2 + 64) // 128
        rows.append(f"    {{ {index(s)}, {index(t)}, {ms}, {mt} }},  /* {name} */")
    lines = ["/* Generated by textures.py from textures.png: do not edit. */", "",
             f"static const uint32_t bk_tex[{len(pats)}][8] = {{"]
    for p in pats:
        lines.append("    { " + ", ".join(f"0x{w:08X}u" for w in p) + " },")
    lines += ["};", "static const BkTex bk_tx[B_N] = {", *rows, "};", "",
              "/* Dither: per grey 0..16 the dark pixels of a 4 x 4 cell (bit row * 4 + column). */",
              "static const uint16_t bk_dpat[17] = { " + ", ".join(f"0x{v:04X}u" for v in dither) + " };",
              "/* The patterns of the 4 frames of the cycle (frame 0 = the one above). */",
              "static const uint16_t bk_dfr[17][4] = {",
              *["    { " + ", ".join(f"0x{v:04X}u" for v in fr) + " }," for fr in frames(dither)], "};", ""]
    return "\r\n".join(lines)


FONT = {                                                # 3 x 5, bit 2 = left
    "A": (2, 5, 7, 5, 5), "B": (6, 5, 6, 5, 6), "C": (3, 4, 4, 4, 3), "D": (6, 5, 5, 5, 6),
    "E": (7, 4, 6, 4, 7), "F": (7, 4, 6, 4, 4), "G": (3, 4, 5, 5, 3), "H": (5, 5, 7, 5, 5),
    "I": (7, 2, 2, 2, 7), "K": (5, 5, 6, 5, 5), "L": (4, 4, 4, 4, 7), "M": (5, 7, 7, 5, 5),
    "N": (6, 5, 5, 5, 5), "O": (2, 5, 5, 5, 2), "P": (6, 5, 6, 4, 4), "R": (6, 5, 6, 5, 5),
    "S": (3, 4, 2, 1, 6), "T": (7, 2, 2, 2, 2), "U": (5, 5, 5, 5, 7), "W": (5, 5, 7, 7, 5),
    "0": (7, 5, 5, 5, 7), "1": (2, 6, 2, 2, 7), "2": (6, 1, 2, 4, 7), "3": (6, 1, 2, 1, 6),
    "4": (5, 5, 7, 1, 1), "5": (7, 4, 6, 1, 6), "6": (3, 4, 7, 5, 7), "7": (7, 1, 2, 2, 2),
    "8": (7, 5, 7, 5, 7), "9": (7, 5, 7, 1, 6), " ": (0, 0, 0, 0, 0), "=": (0, 7, 0, 7, 0),
    ":": (0, 2, 0, 2, 0), "Y": (5, 5, 2, 2, 2),
}
BG = (222, 228, 245)                                    # the help area (not read)
INK = (40, 50, 110)


def _text(img, x: int, y: int, s: str) -> None:
    for ch in s:
        for r, row in enumerate(FONT[ch]):
            for q in range(3):
                if row >> (2 - q) & 1:
                    img.putpixel((x + q, y + r), INK)
        x += 4


def write_sheet() -> None:
    """Redraw textures.png: the current textures (kept), names on the right,
    the 16 allowed greys at the bottom."""
    from PIL import Image
    tw, th = 16, 8 * len(NAMES)
    tex = Image.open(PNG).convert("L").crop((0, 0, tw, th))
    dith = load_dither()
    img = Image.new("RGB", (128, th + 64), BG)
    for y in range(th):
        for x in range(tw):
            v = tex.getpixel((x, y))
            img.putpixel((x, y), (v, v, v))
    for b, name in enumerate(NAMES):
        _text(img, 19, b * 8 + 2, name.upper())
    _text(img, 0, th + 3, "ALLOWED GREYS 0=LIGHT 15=DARK")
    for n in range(16):
        v = 255 - 17 * n
        for y in range(th + 11, th + 19):
            for x in range(n * 8, n * 8 + 8):
                img.putpixel((x, y), (v, v, v))
        s = str(n)
        _text(img, n * 8 + 4 - 2 * len(s), th + 21 + 6 * (n & 1), s)
    _text(img, 0, th + 35, "DITHER: DARK DOTS PER GREY")
    for g in range(1, 16):
        x0 = 10 + (g - 1) * 7
        for r in range(4):
            for c in range(4):
                v = 0 if dith[g] >> (r * 4 + c) & 1 else 255
                img.putpixel((x0 + c, DY + r), (v, v, v))
        s = str(g)
        _text(img, x0 + 2 - 2 * len(s) + 1, DY + 6 + 6 * (g & 1), s)
    img.save(PNG)
    print(f"  {PNG.name}: sheet drawn ({img.size[0]} x {img.size[1]}), textures kept")


def write_header() -> None:
    text = header_text(load_tiles(), load_dither())
    old = HEADER.read_bytes().decode("latin-1") if HEADER.exists() else None
    if old != text:
        HEADER.write_bytes(text.encode("latin-1"))
        print(f"  {HEADER.name}: written from {PNG.name}")


if __name__ == "__main__":
    import sys
    if "--sheet" in sys.argv:
        write_sheet()
    write_header()
