"""Synth sound candidates on the wavetable engine (instruments/engine.py,
only fields the C record has). Previews only.

  python -B src/sndbank/synth_proto.py      # WAVs -> src/sndbank/preview/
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
from inst_lib import SR, Voice, coef, lp_coef, rise  # noqa: E402

OUT = HERE / "preview"
_DC = lp_coef(20.0)


def lin(drive: float = 1.0 / 64.0, reads: float = 1.0) -> dict:
    """g0 / post of a record that stays clear of the clip."""
    return dict(g0=drive, post=1.0 / (1.5 * drive * reads))


def vib(hz: float, depth: float, a: float = 1.0, b: float = 1.0) -> dict:
    """Pitch vibrato: the two reads at a and b times the note."""
    return dict(pa=(a - depth) * TWO32, pc=(b - depth) * TWO32, pb=8.0 * depth, rot=int(hz / SR * TWO32))


SAW = [(n, 1.0 / n, "sin") for n in range(1, 17)]
SQUARE = [(n, 1.0 / n, "sin") for n in range(1, 20, 2)]
PULSE = [(n, math.sin(math.pi * n * 0.25) / n, "cos") for n in range(1, 17) if n % 4]
SINE = [(1, 1.0, "sin")]

# name: (what, LOW, HIGH, record)
SOUNDS = {
    "SqL": ("square lead with vibrato", SQUARE, SINE,
            dict(vib(5.5, 0.006), att=rise(8), rel=coef(120), **lin())),
    "Chp": ("chiptune pulse, instant on and off, octave on top", PULSE, PULSE,
            dict(att=rise(1), rel=coef(8), sh=1, bp0=1.0, b3=0.35, **lin(reads=1.35))),
    "SyB": ("synth bass: bright at the strike, closes fast", [(1, 1.0, "sin"), (2, 0.5, "sin")],
            [(n, 1.0 / n, "sin") for n in range(2, 17)],
            dict(att=rise(2), rel=coef(70), dec=coef(2500), ma=coef(220), m0=1.0, r2=0.12, q2=1.1, g0=0.45,
                 e=0.05, la=1.0 - _DC, dc=_DC, post=1.6 * (1.0 - _DC))),
    "Acd": ("acid: a squelchy peak that sweeps away", [(n, 1.0 / n, "sin") for n in range(1, 7)],
            [(7, 0.5, "sin"), (8, 0.9, "cos"), (9, 1.0, "sin"), (10, 0.7, "cos"), (11, 0.4, "sin")],
            dict(att=rise(2), rel=coef(60), dec=coef(1500), ma=coef(130), m0=1.0, r2=0.05, q2=1.4, g0=0.7,
                 e=0.08, la=1.0 - _DC, dc=_DC, post=1.0 * (1.0 - _DC))),
    "Pad": ("warm pad: slow swell, detuned, slowly opening", [(1, 1.0, "sin"), (2, 0.5, "sin"), (3, 0.3, "sin")], SAW,
            dict(pa=0.996 * TWO32, pc=1.005 * TWO32, r0=1, m2=0, att=rise(700), rel=coef(900),
                 ma=coef(2500), m0=1.0, r2=0.55, q2=-0.5, **lin(reads=1.5))),
    "Gls": ("glass bell: two partials that don't match, long ring", SINE, SINE,
            dict(pc=2.76 * TWO32, att=rise(2), dec=coef(2600), rel=coef(900), bp0=1.0, bdec=coef(700),
                 r2=0.25, b2=0.5, sh=2, b3=0.15, **lin(reads=1.6))),
    "Fth": ("fifth lead: a saw and its fifth", SAW, SAW,
            dict(vib(5.0, 0.004, 1.0, 1.498), att=rise(10), rel=coef(160), r2=0.8, **lin(0.2, 1.6))),
    "Gat": ("gated synth: the level chopped in eighths", SAW, SAW,
            dict(pa=0.997 * TWO32, pc=1.004 * TWO32, r0=1, m2=0, rot=int(5.0 / SR * TWO32),
                 t0=0.5, ts=0.5, att=rise(5), rel=coef(120), r2=0.8, g0=1.0 / 64.0, post=1.0 / (1.5 / 64.0 * 1.8))),
    "Hvr": ("wide detuned lead, deep slow wobble", SAW, SQUARE,
            dict(vib(3.2, 0.016, 0.99, 1.012), att=rise(30), rel=coef(200), r2=0.9, **lin(0.3, 1.5))),
}


def events() -> list:
    """The same notes for all: a low line, a melody, held chords."""
    ev = []
    for bar, root in enumerate((33, 33, 29, 31)):
        for k, off in enumerate((0, 0, 12, 0, 7, 0, 10, 12)):
            ev.append((bar * 4 + k * 0.5, 0.42, (root + off,)))
    for at, ln, m in ((0, 0.5, 69), (0.5, 0.5, 72), (1, 1.5, 76), (2.5, 0.5, 74), (3, 1, 72),
                      (4, 0.5, 69), (4.5, 0.5, 72), (5, 3, 74), (8, 1, 81), (9, 1, 79), (10, 2, 76)):
        ev.append((16 + at, ln, (m,)))
    for i, ch in enumerate([(57, 60, 64), (53, 57, 60), (55, 60, 64), (55, 59, 62)]):
        ev.append((28 + i * 4, 3.9, ch))
    return ev


def render(name: str) -> list:
    if name.endswith("_old"):
        mod = sets.load("Syn") if name.startswith("Syn") else sets.load("Plk", "rec")
        tab = sets.load("Syn")
        inst = engine.Instrument(mod, tab)
    else:
        _what, low, high, rec = SOUNDS[name]
        inst = engine.Instrument(types.SimpleNamespace(__name__=name, LOW=low, HIGH=high, REC=rec))
    b = 60.0 / 100.0 * SR
    n = int(46 * b)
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
            if v.on:
                s += inst.render(v)
                v.gate -= 1
        out[t] = s
    return out


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    names = list(SOUNDS) + ["Syn_old", "Plk_old"]
    with Pool() as p:
        res = p.map(render, names)
    st = [(math.sqrt(sum(a * a for a in x) / len(x)), max(map(abs, x))) for x in res]
    target = min(0.12, min(0.97 * r / pk for r, pk in st))
    for name, x, (r, pk) in zip(names, res, st):
        with wave.open(str(OUT / ("syn_%s.wav" % name)), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(SR)
            w.writeframes(array.array("h", (int(a * target / r * 32767) for a in x)).tobytes())
        print(name, "rms %.3f peak %.2f raw %.4f" % (target, pk * target / r, r))
