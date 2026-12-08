"""Own voices for SndBank 2's sounds 101..127: pitched, musical sounds the
GM table lacks (no noise-only effects), built with gm.py's V() / F() on the
one wavetable engine. OWN[i] = (family, name, thunk), like GM; own_grid.py
appends them to gm.GM as programs 113.. for previews (gm.py is not changed
until sounds are picked).
"""

from __future__ import annotations

from gm import A, E_, F, FT, ORG, S, SIN, TICK, V, sin

OWN = [
    # --- Bass
    ("Bass", "Sub Bass", lambda: V(sin((1, 1.0), (2, .12)), pa=.5, env=E_(3, 1400, 80))),
    ("Bass", "Acid Bass", lambda: V(S(12, 1.0), k=2, r2=.05, b2=2.0, bms=120, pa=.5, env=E_(1, 450, 40), drive="fuzz", pe=(.1, 15))),
    ("Bass", "Wobble Bass", lambda: V(S(8, 1.2), pa=.5, env=E_(5, None, 80), tr=(5.5, .7))),
    ("Bass", "FM Growl Bass", lambda: F(2.0, 3.5, E_(1, 900, 60), keep=.3, decay=400, pa=.5)),
    ("Bass", "Square Bass", lambda: V(A["square"], pa=.5, env=E_(2, None, 60))),
    ("Bass", "Organ Bass", lambda: V(ORG, pa=.5, env=E_(3, None, 50))),
    ("Bass", "Moog Bass", lambda: V(S(12, 1.0), k=2, r2=.1, b2=2.5, bms=120, pa=.5, env=E_(1, 1500, 60), drive="mild", pe=(.08, 12))),
    ("Bass", "Reese Bass", lambda: V(S(10, 1.0), high=S(10, 1.0), hr=1.008, r2=.9, pa=.5, env=E_(5, None, 80), drive="mild")),
    # --- Tuned percussion
    ("Chromatic Percussion", "Steel Pan", lambda: V(sin((1, 1.0), (2, .8)), high=SIN, hr=3.0, r2=.4, b2=.5, bms=300, env=E_(1, 1400, 200), tr=(6, .15))),
    ("Chromatic Percussion", "Agogo", lambda: V(SIN, high=SIN, hr=2.37, r2=.8, pa=2, env=E_(.3, 350, 40), nz=TICK)),
    ("Chromatic Percussion", "Wood Tone", lambda: V(SIN, high=SIN, hr=2.2, r2=.3, b2=.5, bms=20, pa=2, env=E_(.2, 130, 20), pe=(.15, 10))),
    ("Chromatic Percussion", "Tinkle Bell", lambda: V(SIN, high=SIN, hr=5.4, r2=.4, b2=.6, bms=200, pa=4, env=E_(.3, 2200, 400))),
    ("Chromatic Percussion", "Melodic Tom", lambda: V(SIN, pa=.5, env=E_(.5, 450, 40), pe=(.5, 80), nz=dict(level=0, hz=1500, kind="lp", burst=.5, burst_ms=30))),
    ("Chromatic Percussion", "Toy Piano", lambda: V(sin((1, 1.0), (2, .3)), high=SIN, hr=4.5, r2=.5, b2=.6, bms=80, pa=2, env=E_(.3, 900, 60))),
    ("Chromatic Percussion", "Ring Bell", lambda: F(3.5, 2.0, E_(.5, 3000, 600), keep=.2, decay=1500, free=True)),
    # --- Synth lead
    ("Synth Lead", "Zap Lead", lambda: V(S(10, 1.0), env=E_(2, 600, 60), pe=(1.5, 70))),
    ("Synth Lead", "Chip Pluck", lambda: V(A["pulse25"], env=E_(.5, 300, 30))),
    ("Synth Lead", "Hoover", lambda: V(S(10, .8), high=S(10, .8), hr=1.01, r2=.9, env=E_(10, None, 120), pe=(-.35, 150), drive="mild")),
    ("Synth Lead", "Vowel Wah", lambda: V(FT(5, 1.0), k=3, r2=.05, q2=1.0, swms=300, env=E_(20, None, 80))),
    ("Synth Lead", "Saw Pluck", lambda: V(S(12, 1.0), high=S(12, 1.0), hr=1.006, r2=.9, env=E_(.5, 900, 60))),
    ("Synth Lead", "Choir Stab", lambda: V(A["vox_ah"], high=A["vox_ah"], hr=1.004, r2=.7, env=E_(5, 350, 60))),
    # --- Synth pad
    ("Synth Pad", "Glass Pad", lambda: F(3.5, 1.0, E_(450, None, 900))),
    ("Synth Pad", "Hollow Pad", lambda: V(A["hollow"], high=A["hollow"], hr=1.005, r2=.8, env=E_(600, None, 900), vibr=(.5, .004))),
    ("Synth Pad", "Glass Harmonica", lambda: V(sin((1, 1.0), (3, .1)), pa=2, env=E_(120, None, 400), vibr=(5, .003))),
    ("Synth Pad", "Pulse Pad", lambda: V(A["pulse25"], high=A["pulse25"], hr=1.006, r2=.9, env=E_(250, None, 500))),
    ("Synth Pad", "Tape Flute", lambda: V(A["flute"], high=A["flute"], hr=1.006, r2=.7, env=E_(25, None, 300), vibr=(.6, .004))),
]
