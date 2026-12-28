"""Shared helpers for SndBank's instruments (instruments/*.py) and the preview scripts.

DSP-legal per sample: multiply / add, parabolic sine, no division or libm
(coef() / lp_coef() run once, as the C constants in sndbank_instr.h).
"""

from __future__ import annotations

import math

SR = 44100
WT_BITS = 9     # 512 words: a call's reads touch a quarter of the cache lines of 2048
WT_N = 1 << WT_BITS   # wavetable words per cycle (instruments with TABLE; + 1 guard word)
WT_OFS = 6464.0    # a word's high half + this: the word reads as a tiny float (silent)


def psin(p: float) -> float:
    """sin(2 pi p), p in [0, 1): parabolic approximation (as db_sin)."""
    x = p * 2.0 - 1.0                              # -1..1
    y = 4.0 * x * (1.0 - (x if x >= 0.0 else -x))
    y = 0.225 * (y * (y if y >= 0.0 else -y) - y) + y
    return -y


def wrap(p: float) -> float:
    return p - int(p) if p >= 0.0 else p - int(p) + 1.0


def tri(v, inc: float) -> float:
    """Triangle LFO in v.p3 (inc = Hz / SR), -1..1 (as ss_tri)."""
    v.p3 = wrap(v.p3 + inc)
    x = v.p3 - 0.5
    return 4.0 * (x if x >= 0.0 else -x) - 1.0


def clip(x: float) -> float:
    """Cubic soft clip of x clamped to -1..1 (as ss_clip)."""
    y = abs(x + 1.0) - abs(x - 1.0)                 # 2 clamp1(x) (C: branch-free)
    return y * (0.75 - 0.0625 * y * y)


def rise(ms: float) -> float:
    """Attack coefficient: env += (1 - env) * rise(ms)."""
    return 1.0 - coef(ms)


def coef(ms: float) -> float:
    """Per-sample decay factor reaching -60 dB after ms."""
    return 10.0 ** (-3.0 / (ms * 0.001 * SR))


def lp_coef(hz: float) -> float:
    return 1.0 - math.exp(-2.0 * math.pi * hz / SR)


class Voice:
    """One voice (sndbank.c SsVoice): phase increment f per sample, gate in
    samples (counts down), state the instruments share."""

    def __init__(self):
        self.on = False
        self.gate = 0
        self.f = 0.0
        self.p = self.p2 = self.p3 = 0.0
        self.ip = self.ip2 = self.ip3 = 0          # integer phases (2^32 = a cycle)
        self.env = 0.0
        self.menv = 0.0
        self.lp = 0.0
        self.lp2 = 0.0
        self.bp = 0.0
        self.att = 1.0
        self.bk = 0                                 # engine.py: sample in the block
        self.nz, self.nl = 1, 0.0                   # engine.py noise: generator, low-pass state
        self.vel = 1.0                              # engine.py: velocity 0..1 and what a note derives from it
        self.vsl = self.vsb = self.dk = 1.0
        self.vs = 1.0                               # engine.py: strike height (sndbank.c sb_ep_vel)
        self.vd = 1.0                               # engine.py: drive (sndbank.c sb_ep_vel)
        self.bq = 0.0
        self.reg = 0
        self.tp = 1e9                               # transient one-shot position (none until a note)

    def trigger(self, f: float, length: int, vel: float = 1.0):
        self.vel = vel
        self.on = True
        self.f = f * (1.0 / SR)
        self.gate = length
        self.menv = 1.0
        self.att = 0.0
