"""Fifth lead (keys, Fth): a saw and its fifth, vibrato. Engine: engine.py / engine.c."""

from inst_lib import SR, coef, lp_coef, rise
from engine import TWO32

ROLE = "keys"
LEVEL = 0.106
LOW = [(n, 1.0 / n, "sin") for n in range(1, 17)]
HIGH = list(LOW)
_D, _PRE = 0.004, 0.2
REC = dict(pa=(1.0 - _D) * TWO32, pc=(1.498 - _D) * TWO32, pb=8.0 * _D, rot=int(5.0 / SR * TWO32),
           att=rise(10), rel=coef(160), r2=0.8, g0=_PRE, post=1.0 / (1.5 * _PRE * 1.6))
