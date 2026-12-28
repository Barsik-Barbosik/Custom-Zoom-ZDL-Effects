"""Python mirror of the electric piano voice (epvoice.h: ReP, TiP, Phs, Sut, DxP, Drt); keep in step, line by line where it can be.

  python -B ep_proto.py OUT.wav [ReP|TiP|Phs|Sut|DxP|Drt]   # E3 soft to hard, held low / middle / high notes

u = a (sin p + ch sin p2): the reed / tine, its swing a by velocity and key,
p2 a few cents up. The pickup bends it: ReP (plate) y = u / (1 - u), TiP
(coil) y = a cos p z / (1 + z^2)^2, z = 0.45 + u (the flux's change, the tine
off centre). So soft notes are nearly pure, hard ones rich, and a note gets
purer as it dies. Levels step once per block of BLK samples and ramp inside.
"""
from __future__ import annotations

import math

SR, BLK = 44100, 8
# kind (pickup); swing at velocity 100 and its limit; second read; decays (ms to -60 dB: fast, slow, release, attack), the
# fast part; tremolo Hz, depth; one-pole (part per sample, 1 = none; Sut: low-pass, TiP: treble lift); volume correction c0 + c1 x (plate: x^3)
ROWS = {"ReP": dict(kind="plate", a=0.64, amax=0.82, ch=0.12, tf=350, ts=3200, fast=0.40, rel=120, att=4.5, hz=6.5, td=0.15, lp=1.0, c=(1.33, 0.265)),
        "TiP": dict(kind="coil", a=0.62, amax=1.50, ch=0.15, tf=500, ts=4200, fast=0.35, rel=160, att=2.4, hz=5.0, td=0.07, lp=0.1924, c=(5.7, 1.27)),
        # TiP into a phaser (Phaser: once, on the sum)
        "Phs": dict(kind="coil", a=0.70, amax=1.50, ch=0.15, tf=500, ts=4200, fast=0.35, rel=160, att=2.4, hz=0.0, td=0.0, lp=1.0, c=(3.379, 0.804)),
        # suitcase: softer, longer, deep slow tremolo
        "Sut": dict(kind="coil", a=0.44, amax=1.50, ch=0.08, tf=800, ts=6000, fast=0.35, rel=240, att=2.4, hz=4.0, td=0.32, lp=0.3096, c=(4.418, 0.781)),
        # 80s digital: FM, a body bent by its own frequency + a tine bent at 14 x the note, a few cents apart
        "DxP": dict(kind="fm", a=1.0, amax=1.0, ch=0.0, tf=700, ts=3200, fast=0.40, rel=200, att=7.8, hz=0.0, td=0.0, lp=1.0, c=(0.879, 0.240)),
        # ReP into a small amp (strvoice.h sb_amp: once, on the sum; its tremolo 5.5 Hz, 0.10 behind it)
        "Drt": dict(kind="plate", a=0.70, amax=0.82, ch=0.12, tf=350, ts=3200, fast=0.40, rel=120, att=4.5, hz=0.0, td=0.0, lp=1.0, c=(1.120, 0.175))}


def psin(x: float) -> float:
    """sin(pi x), x in -1..1 (C: the phase as a signed int)."""
    y = 4.0 * x * (1.0 - abs(x))
    return 0.225 * (y * abs(y) - y) + y


def wrap(p: float) -> float:
    return (p + 1.0) % 2.0 - 1.0


def curve(x: float) -> float:
    return 0.05 + 0.95 * x * x


def corr(n: str, x: float) -> float:
    """Volume at E3 as the curve's at every velocity."""
    c0, c1 = ROWS[n]["c"]
    c = c0 + c1 * min(x, 1.06) ** 3 if ROWS[n]["kind"] == "plate" else c0 + c1 * x
    return c * (1.0 - 0.0228 * (13.58 * max(0.0, x - 0.8) ** 2) ** 2) if n == "TiP" else c     # its treble lift


def note(n: str, m: int, vel: int, hold: int, total: int) -> list:
    r = ROWS[n]
    wur, fm = r["kind"] == "plate", r["kind"] == "fm"
    x = vel * 0.01
    k = 8.404 * math.exp(-0.38123 * (127 - m) / 12.0)                       # 2^(0.55 (m - 60) / 12): high notes die sooner
    rate = 6.9078 * BLK / (SR * 0.001)
    d1, d2, dr = (math.exp(-rate / r["tf"] * k), math.exp(-rate / r["ts"] * k), math.exp(-rate / r["rel"]))
    da = math.exp(-rate / r["att"])
    a = r["a"] * 3.3636 * math.exp(-0.24260 * m / 12.0) * x * (0.72 + 0.28 * x if wur else 1.0)
    hs = -1.0 if r["lp"] < 1.0 else 0.0     # the one-pole's use: -1 = low-pass; > 0 = treble lift
    if n == "TiP":                          # harder than 80: more treble; than 100: a wider swing (~x^2.2)
        if x > 1.0:
            a *= x * (0.8 + 0.2 * x)
        hs = 13.58 * max(0.0, x - 0.8) ** 2
    a = 1.0 if fm else min(a, r["amax"])
    d3, d4 = math.exp(-rate / 1500.0 * k), math.exp(-rate / 420.0 * k)      # FM: the two bends and their decays
    i1 = min(3.0, 0.95 * 2.8284 * math.exp(-0.0173287 * m) * x * (0.6 + 0.4 * x))
    i2 = 0.75 * x * (0.27 + 0.73 * x)
    if wur:
        c = math.sqrt(1.0 - a * a)
        g = c * (1.0 + c) / (2.0 * a)                                       # the pickup's fundamental = 1
    else:
        g = 1.0 / a
    g *= curve(x) * corr(n, x)
    inc = 2.0 * 440.0 * 2.0 ** ((m - 69) / 12.0) / SR
    if inc * 14.0 > 0.635:
        i2 = 0.0
    p = p2 = pt = lp = lv = lo = 0.0
    gl = None
    # C: the one-pole, the DC blocker and the tremolo run once on the sum of a sound's notes (ep_bus)
    e1, e2, at, rel = r["fast"], 1.0 - r["fast"], 0.0, 1.0
    out = []
    for t in range(0, total, BLK):
        e1 *= d1
        e2 *= d2
        at = 1.0 - (1.0 - at) * da
        i1 *= d3
        i2 *= d4
        if t >= hold:
            rel *= dr
        l1 = a * (e1 + e2) * at * rel
        st = (l1 - lv) / BLK
        g1 = g * (1.0 - r["td"] * (1.0 + psin(wrap(pt))))
        gt = g1 if gl is None else gl                                       # from the last block's gain to this one's
        dg, gl = (g1 - gt) / BLK, g1
        pt += 2.0 * r["hz"] * BLK / SR
        for _ in range(BLK):
            p, p2, lv = wrap(p + inc), wrap(p2 + inc * 1.00173441), lv + st
            u = lv * (math.sin(math.pi * p) + r["ch"] * math.sin(math.pi * p2))      # C: turned by a table, no sine
            if fm:
                y = lv * (0.72 * psin(wrap(p + i1 / math.pi * math.sin(math.pi * p))) + 0.42 * psin(wrap(p2 + i2 / math.pi * math.sin(14.0 * math.pi * p))))
            elif wur:
                y = u / (1.0 - u)
            else:
                z = 0.45 + u
                b = 1.0 / (1.0 + z * z)
                y = lv * math.cos(math.pi * p) * z * b * b
            lo += r["lp"] * (y - lo)
            y += hs * (y - lo)
            gt += dg
            out.append(gt * (y - lp))
            lp += 0.0028 * (y - lp)
    return out


def phaser(o: list) -> list:
    """Phs: 4 all-passes swept 280 .. 1900 Hz at 0.45 Hz, feedback 0.35, + the dry sound (coefficient per block)."""
    z, last, out, a = [0.0] * 4, 0.0, [], 0.0
    for i, y in enumerate(o):
        if i % BLK == 0:
            s = 0.5 - 0.5 * psin(wrap(2.0 * 0.45 * i / SR + 0.5))
            w = math.pi * 1900.0 / SR * math.exp(-1.91486 * (1.0 - s))
            w += w * w * w * (1.0 / 3.0)                                    # tan
            a = (w - 1.0) / (w + 1.0)
        v = y + 0.35 * last
        for k in range(4):
            u = a * v + z[k]
            z[k] = v - a * u
            v = u
        last = v
        out.append(y + v)
    return out


def amp(o: list, low: float = 0.012) -> list:
    """Drt: strvoice.h sb_amp (OvD: low 0.03): low cut, uneven clip, 3.5 kHz speaker, DC out."""
    lo = x1 = x2 = y1 = y2 = dc = 0.0
    out = []
    for y in o:
        lo += low * (y - lo)
        c = max(-1.0, min(1.0, y - lo + 0.12)) - 0.12
        c *= 1.0 - c * c * (1.0 / 3.0)
        v = 0.048107272 * (c + 2.0 * x1 + x2) - 0.580157451 * y2 + 1.387728363 * y1
        x2, x1, y2, y1 = x1, c, y1, v
        dc += 0.012 * (v - dc)
        out.append(v - dc)
    return out


if __name__ == "__main__":
    import array
    import sys
    import wave
    n = sys.argv[2] if len(sys.argv) > 2 else "ReP"
    o = []
    for m, v in [(52, v) for v in (30, 50, 70, 90, 110, 127)] + [(33, 95), (57, 95), (81, 95)]:
        o += note(n, m, v, 30000, 36000)
    o = phaser(o) if n == "Phs" else amp([1.4 * y for y in o]) if n == "Drt" else o
    k = 29000.0 / max(map(abs, o))
    with wave.open(sys.argv[1], "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(SR)
        w.writeframes(array.array("h", [int(y * k) for y in o]).tobytes())
