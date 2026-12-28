"""Chiptune pulse (keys, Chp): 25 % pulse, instant on / off, octave on top. Engine: engine.py / engine.c."""

import math

from inst_lib import SR, coef, lp_coef, rise
from engine import TWO32

ROLE = "keys"
LEVEL = 0.125
LOW = [(n, math.sin(math.pi * n * 0.25) / n, "cos") for n in range(1, 17) if n % 4]
HIGH = list(LOW)
_PRE = 1.0 / 64.0
REC = dict(att=rise(1), rel=coef(8), sh=1, bp0=1.0, b3=0.35, g0=_PRE, post=1.0 / (1.5 * _PRE * 1.35))
