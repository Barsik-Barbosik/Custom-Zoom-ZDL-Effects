"""Synth bass (keys, SyB): bright at the strike, closes fast. Engine: engine.py / engine.c."""

from inst_lib import SR, coef, lp_coef, rise
from engine import TWO32

ROLE = "keys"
LEVEL = 0.144
LOW = [(1, 1.0, "sin"), (2, 0.5, "sin")]
HIGH = [(n, 1.0 / n, "sin") for n in range(2, 17)]
_DC = lp_coef(20.0)
REC = dict(att=rise(2), rel=coef(70), dec=coef(2500), ma=coef(220), m0=1.0, r2=0.12, q2=1.1,
           g0=0.45, e=0.05, la=1.0 - _DC, dc=_DC, post=1.6 * (1.0 - _DC))
