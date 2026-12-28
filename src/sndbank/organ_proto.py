"""Organ candidates on the wavetable engine (instruments/engine.py,
only fields the C record has), next to SndBank's organs: the same phrase at
equal loudness. Previews only.

  python -B src/sndbank/organ_proto.py      # WAVs -> src/sndbank/preview/
"""

from __future__ import annotations

import array
import math
import sys
import types
import wave
from multiprocessing import Pool
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / "instruments")]

import engine  # noqa: E402
import sets  # noqa: E402
from engine import TWO32  # noqa: E402
from inst_lib import SR, Voice, coef, rise  # noqa: E402

OUT = HERE / "preview"
PRE = 1.0 / 64.0                                        # clear of the clip


def lin(reads: float = 1.0) -> dict:
    return dict(g0=PRE, post=1.0 / (1.5 * PRE * reads))


def vib(hz: float, depth: float, a: float = 1.0, b: float = 1.0) -> dict:
    return dict(pa=(a - depth) * TWO32, pc=(b - depth) * TWO32, pb=8.0 * depth, rot=int(hz / SR * TWO32))


# name: (what, LOW, HIGH, record)
SOUNDS = {
    "Chu": ("church pipe organ: principals and a bright mixture, two ranks, slow speech, long release",
            [(1, 0.35, "sin"), (2, 1.0, "sin"), (4, 0.75, "cos"), (6, 0.35, "sin"), (8, 0.5, "sin"),
             (12, 0.35, "cos"), (16, 0.3, "sin"), (24, 0.12, "sin")],
            [(2, 1.0, "sin"), (4, 0.5, "sin"), (6, 0.3, "cos"), (8, 0.3, "sin"), (10, 0.12, "sin"), (12, 0.15, "cos")],
            dict(pa=TWO32, pc=1.0035 * TWO32, r0=1, m2=0, att=rise(45), rel=coef(450), r2=0.7, **lin(1.6))),
    "Thr": ("theatre organ: round flute pipes with a deep tremulant",
            [(1, 1.0, "sin"), (2, 0.35, "sin"), (3, 0.05, "sin")], [(1, 1.0, "sin")],
            dict(vib(6.2, 0.011, 1.0, 4.0), r0=1, m2=0, ts=-0.22, t0=0.78, att=rise(35), rel=coef(170), r2=0.10,
                 **lin(1.3))),
    "Har": ("harmonium: two reeds a little apart, nasal, soft start",
            [(n, (1.0 if n % 2 else 0.55) / n ** 0.75, "sin" if n % 3 else "cos") for n in range(1, 15)],
            [(n, 1.0 / n ** 0.9, "sin") for n in range(1, 13)],
            dict(pa=0.9985 * TWO32, pc=1.0025 * TWO32, r0=1, m2=0, att=rise(70), rel=coef(130), r2=0.75,
                 **lin(1.7))),
    "Whs": ("ballad organ: only the lowest and the top drawbar, slow rotary",
            [(1, 1.0, "sin"), (2, 0.25, "cos")], [(1, 1.0, "sin")],
            dict(vib(1.1, 0.003, 1.0, 16.0), r0=1, m2=0, tt=-0.2, t0=1.0, att=rise(6), rel=coef(110), r2=0.22,
                 **lin(1.3))),
    "Flu": ("small chamber organ: stopped wooden pipes, hollow, a chiff at the start",
            [(1, 1.0, "sin"), (3, -0.30, "sin"), (5, 0.07, "sin")], [(1, 1.0, "sin")],
            dict(pa=TWO32, pc=2.0 * TWO32, r0=0, m2=2, sh=2, att=rise(18), rel=coef(120), bp0=1.0, bdec=coef(70),
                 r2=0.12, b2=0.25, b3=0.30, **lin(1.3))),
}
NOW = ("JzO", "ThO", "VxO", "RkO", "WhO")              # SndBank's organs


def events() -> list:
    """(beat, length, notes): a melody, then held and played chords."""
    ev = [(at, ln, (m,)) for at, ln, m in ((0, 0.9, 60), (1, 0.45, 64), (1.5, 0.45, 67), (2, 1.8, 72))]
    ev += [(4, 1.9, (57, 60, 64)), (6, 1.9, (53, 57, 60))]
    ev += [(8 + k * 0.5, 0.35, (55, 59, 62)) for k in range(4)]
    ev += [(10, 2.8, (48, 55, 60, 64))]
    return ev


def make(name: str):
    if name in NOW:
        return engine.Instrument(sets.load(name))
    _what, low, high, rec = SOUNDS[name]
    return engine.Instrument(types.SimpleNamespace(__name__=name, LOW=low, HIGH=high, REC=rec))


def render(name: str) -> list:
    inst = make(name)
    b = 60.0 / 100.0 * SR
    n = int(14 * b)
    out = [0.0] * n
    voices = [Voice() for _ in range(8)]
    ages = [0] * 8
    starts = {}
    for at, ln, notes in events():
        starts.setdefault(int(at * b), []).extend((m, int(ln * b)) for m in notes)
    for t in range(n):
        for m, ln in starts.get(t, ()):
            i = min(range(8), key=lambda j: (voices[j].gate > 0, ages[j]))
            voices[i].trigger(440.0 * 2.0 ** ((m - 69) / 12.0), ln)
            ages[i] = t + 1
        s = 0.0
        for v in voices:
            if v.on and (v.gate > 0 or v.att < 1.0 or v.env > 1e-4):
                s += inst.render(v)
                v.gate -= 1
        out[t] = s
    return out


def loud(x: list) -> float:
    """K-weighted RMS (BS.1770 filters)."""
    k = math.tan(math.pi * 1681.974450955533 / SR)
    q, vh = 0.7071752369554196, 10 ** (3.999843853973347 / 20)
    vb = vh ** 0.4996667741545416
    n = 1 + k / q + k * k
    f = [((vh + vb * k / q + k * k) / n, 2 * (k * k - vh) / n, (vh - vb * k / q + k * k) / n,
          2 * (k * k - 1) / n, (1 - k / q + k * k) / n)]
    k, q = math.tan(math.pi * 38.13547087602444 / SR), 0.5003270373238773
    n = 1 + k / q + k * k
    f.append((1.0, -2.0, 1.0, 2 * (k * k - 1) / n, (1 - k / q + k * k) / n))
    for b0, b1, b2, a1, a2 in f:
        x1 = x2 = y1 = y2 = 0.0
        y = []
        for v in x:
            w = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
            x2, x1, y2, y1 = x1, v, y1, w
            y.append(w)
        x = y
    return math.sqrt(sum(v * v for v in x) / len(x))


def job(name: str) -> tuple:
    x = render(name)
    return x, loud(x), max(map(abs, x))


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    names = list(SOUNDS) + list(NOW)
    with Pool(3) as p:
        res = p.map(job, names, 1)
    target = min(0.1, min(0.95 * r / pk for _x, r, pk in res))
    for name, (x, r, pk) in zip(names, res):
        with wave.open(str(OUT / ("organ_%s%s.wav" % (name, "_now" if name in NOW else ""))), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(SR)
            w.writeframes(array.array("h", (int(a * target / r * 32767) for a in x)).tobytes())
        print(name, "raw loudness %.4f peak %.2f" % (r, pk * target / r))
