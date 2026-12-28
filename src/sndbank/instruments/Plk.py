"""Pluck (keys record only; on Syn.py's saw table): the plain gated
record of Tri.py with a fast decay while the note is held (-60 dB after
400 ms: a pluck), 2 ms attack, 50 ms release. Also plays its kit's bass,
unchanged."""

from inst_lib import coef, rise

ROLE = "keys"
LEVEL = 0.244               # its attack as loud as the electric piano's: it is
                            # short, so an equal level sounds much quieter
_PRE = 1.0 / 64.0
REC = dict(att=rise(2), dec=coef(400), rel=coef(50),
           g0=_PRE, post=1.0 / (1.5 * _PRE))
