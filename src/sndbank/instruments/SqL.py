"""Square lead (keys, SqL): odd harmonics, pitch vibrato. Engine: engine.py / engine.c."""

from inst_lib import SR, coef, lp_coef, rise
from engine import TWO32

ROLE = "keys"
LEVEL = 0.093
LOW = [(n, 1.0 / n, "sin") for n in range(1, 20, 2)]
HIGH = [(1, 1.0, "sin")]
_D, _PRE = 0.006, 1.0 / 64.0
REC = dict(pa=(1.0 - _D) * TWO32, pc=(1.0 - _D) * TWO32, pb=8.0 * _D, rot=int(5.5 / SR * TWO32),
           att=rise(8), rel=coef(120), g0=_PRE, post=1.0 / (1.5 * _PRE))
