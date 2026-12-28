"""60s combo organ (keys, VxO): thin and bright, weak low drawbar, octaves and
reedy upper harmonics, 6 Hz vibrato, no click. Engine: engine.py / engine.c.
Table: low half only."""

from inst_lib import SR, coef, rise
from engine import TWO32

ROLE = "keys"
LEVEL = 0.06
LOW = [(1, 0.7, "sin"), (2, 1.0, "cos"), (3, 0.35, "sin"), (4, 0.8, "sin"),
       (5, 0.2, "cos"), (6, 0.35, "cos"), (8, 0.55, "sin"), (10, 0.15, "cos"),
       (12, 0.2, "sin"), (16, 0.2, "cos")]
_D = 0.007              # vibrato pitch depth
_PRE = 1.0 / 64.0
REC = dict(pa=(1.0 - _D) * TWO32, pb=8.0 * _D, pc=(1.0 - _D) * TWO32,
           rot=int(6.0 / SR * TWO32), att=rise(4), rel=coef(45),
           g0=_PRE, post=1.0 / (1.5 * _PRE))
