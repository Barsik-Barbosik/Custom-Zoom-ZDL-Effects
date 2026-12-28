"""Ballad organ (keys, WhO): only the lowest drawbar and a whistle on top (harmonic
16), slow rotary (1.1 Hz: pitch and level). Engine: engine.py / engine.c.
Table: low half the low drawbar, high half a sine (the whistle, read at ip2)."""

from inst_lib import SR, coef, rise
from engine import TWO32

ROLE = "keys"
LEVEL = 0.139
LOW = [(1, 1.0, "sin"), (2, 0.25, "cos")]
HIGH = [(1, 1.0, "sin")]
_D = 0.003              # rotary pitch depth
_PRE = 1.0 / 64.0
REC = dict(pa=(1.0 - _D) * TWO32, pb=8.0 * _D, pc=(16.0 - _D) * TWO32, r0=1, m2=0,
           rot=int(1.1 / SR * TWO32), t0=1.0, tt=-0.2,
           att=rise(6), rel=coef(110),
           g0=_PRE, r2=0.22, post=1.0 / (1.5 * _PRE * 1.3))
