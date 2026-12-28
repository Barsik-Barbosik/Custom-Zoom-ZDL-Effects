"""Theatre organ (keys, ThO): round flute pipes with a deep tremulant (6.2 Hz:
pitch and level), soft speech. Engine: engine.py / engine.c. Table: low half the
flute, high half a sine (a quiet 4th harmonic, read at ip2)."""

from inst_lib import SR, coef, rise
from engine import TWO32

ROLE = "keys"
LEVEL = 0.163
LOW = [(1, 1.0, "sin"), (2, 0.35, "sin"), (3, 0.05, "sin")]
HIGH = [(1, 1.0, "sin")]
_D = 0.011              # tremulant pitch depth
_PRE = 1.0 / 64.0
REC = dict(pa=(1.0 - _D) * TWO32, pb=8.0 * _D, pc=(4.0 - _D) * TWO32, r0=1, m2=0,
           rot=int(6.2 / SR * TWO32), t0=0.78, ts=-0.22,
           att=rise(35), rel=coef(170),
           g0=_PRE, r2=0.10, post=1.0 / (1.5 * _PRE * 1.3))
