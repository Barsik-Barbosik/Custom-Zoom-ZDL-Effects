"""Bright tine e-piano (keys, Tin): a clear "ting" (16 x the note) at the
strike, two reads a few cents apart (chorus), light tremolo. Engine: engine.py
/ engine.c. Table: low half the tone, high half a sine (detuned second read,
bell at ip << 4)."""

from inst_lib import SR, coef, rise

from engine import TWO32

ROLE = "keys"
LEVEL = 0.12
LOW = [(1, 1.0, "sin"), (2, 0.22, "cos"), (3, 0.14, "sin"), (5, 0.05, "cos")]
HIGH = [(1, 1.0, "sin")]
_ATT = rise(3)
_PRE = 0.3
REC = dict(pa=0.998 * TWO32, pc=1.003 * TWO32, r0=1, m2=0, sh=4,
           att=_ATT, dec=coef(2800), rel=coef(150),
           bdec=coef(500), ma=1.0 - _ATT, mb=_ATT, bp0=1.0, mk=1.0,
           g0=_PRE, g1=0.15, r2=0.5, q2=0.1, b3=0.22,
           rot=int(5.0 / SR * TWO32), t0=0.93, ts=-0.07, post=1.0 / (1.5 * _PRE))
