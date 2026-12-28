"""Acid (keys, Acd): a narrow group of upper harmonics that sweeps away (the\nengine has no resonant filter). Engine: engine.py / engine.c."""

from inst_lib import SR, coef, lp_coef, rise
from engine import TWO32

ROLE = "keys"
LEVEL = 0.133
LOW = [(n, 1.0 / n, "sin") for n in range(1, 7)]
HIGH = [(7, 0.5, "sin"), (8, 0.9, "cos"), (9, 1.0, "sin"), (10, 0.7, "cos"), (11, 0.4, "sin")]
_DC = lp_coef(20.0)
REC = dict(att=rise(2), rel=coef(60), dec=coef(1500), ma=coef(130), m0=1.0, r2=0.05, q2=1.4,
           g0=0.7, e=0.08, la=1.0 - _DC, dc=_DC, post=1.0 - _DC)
