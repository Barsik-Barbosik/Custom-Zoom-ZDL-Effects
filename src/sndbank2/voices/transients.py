"""Transient one-shots for the engine (engine.py record fields tr / tg / tw):
short attack sounds played once at the start of a note, in front of the tone
(piano hammer, pick snap, bow scrape, breath chiff, mallet knock, key click,
lip buzz, fret noise, stick, bell ting). Each is LEN signed 8-bit samples at
an eighth of the 44.1 kHz rate x 2 (tw 0.25 = 11 kHz: 400 samples = 36 ms),
built here from a fixed noise generator, so the data is deterministic.

LIB[id] = (name, [int8 x LEN]); id 0 = none. On the pedal: 1 B a sample.
"""

from __future__ import annotations

import math

LEN = 400
RATE = 11025.0


class _Noise:
    def __init__(self, seed):
        self.s = seed

    def __call__(self):
        self.s = (self.s * 1664525 + 1013904223) & 0xFFFFFFFF
        return (self.s - (1 << 32 if self.s & 0x80000000 else 0)) / 2147483648.0


def _env(i, a_ms, d_ms):
    t = i / RATE * 1000.0
    up = min(1.0, t / a_ms) if a_ms > 0 else 1.0
    return up * math.exp(-t / d_ms * 3.0)


def _lp(xs, k):
    y, out = 0.0, []
    for x in xs:
        y += k * (x - y)
        out.append(y)
    return out


def _noise(seed, a_ms, d_ms, lo=None, hi=None):
    """Noise x envelope, band-limited: low-pass hi (one-pole k), minus low-pass lo."""
    n = _Noise(seed)
    xs = [n() * _env(i, a_ms, d_ms) for i in range(LEN)]
    if hi is not None:
        xs = _lp(xs, hi)
    if lo is not None:
        xs = [a - b for a, b in zip(xs, _lp(xs, lo))]
    return xs


def _sine(f, d_ms, amp=1.0, a_ms=0.0):
    return [amp * math.sin(2 * math.pi * f * i / RATE) * _env(i, a_ms, d_ms) for i in range(LEN)]


def _mix(*parts):
    return [sum(p[i] for p in parts) for i in range(LEN)]


def _q(xs):
    pk = max(abs(x) for x in xs) or 1.0
    return [int(round(127.0 * x / pk)) for x in xs]


RECIPES = (
    ("hammer", lambda: _mix(_sine(90, 12, 0.7), [x * 0.9 for x in _noise(1, 0.3, 8, None, 0.25)])),
    ("pick", lambda: _mix(_noise(2, 0.1, 2.5, 0.3, None), _sine(2500, 4, 0.4))),
    ("bow", lambda: _noise(3, 6, 30, 0.05, 0.35)),
    ("chiff", lambda: _noise(4, 3, 25, None, 0.35)),
    ("mallet", lambda: _mix(_sine(900, 5, 1.0), [x * 0.6 for x in _noise(5, 0.2, 3, None, 0.3)])),
    ("click", lambda: _mix(_sine(2200, 2, 1.0), _noise(6, 0.1, 1, 0.3, None))),
    ("lip", lambda: _mix(_noise(7, 2, 12, 0.03, 0.2), _sine(1200, 10, 0.3))),
    ("fret", lambda: _mix(_noise(8, 1, 15, None, 0.1), _sine(400, 8, 0.5))),
    ("stick", lambda: _mix(_sine(3500, 6, 1.0), _sine(5000, 4, 0.5), _noise(9, 0.1, 1.5, 0.3, None))),
    ("ting", lambda: _mix(_sine(5200, 20, 1.0), _sine(5450, 20, 0.6))),
)
LIB = {0: ("none", [0] * LEN)}
for _i, (_n, _f) in enumerate(RECIPES, 1):
    LIB[_i] = (_n, _q(_f()))
ID = {n: i for i, (n, _s) in LIB.items()}
