"""One candidate per General MIDI program (112 of the first 14 families), built
on the one wavetable engine: not sample-accurate imitations, but each sound's
typical recipe (spectrum, envelope, detune, vibrato, noise, pitch motion).
Uses the model-only engine extensions (engine.py EXTRA: pitch envelope, FM,
noise) through newvoices.py; archetypes.py's _add() builds the record.

GM[n - 1] = (family, name, thunk); gm(n) = (role, LOW, HIGH, REC, name).
Basses sit at pa 0.5 (an octave below the keys phrase), as on synthesizers.

V(): additive voice. LOW = the atom (k: split at harmonic k, the upper part
is HIGH, phase-locked); `high` + `hr`: a second table at ratio hr (detune
pair, a fifth, a bell partial). r2 = HIGH's steady gain, b2 / bms = a part
that decays (a filter envelope), q2 / swms = a part that swells in. env =
E(attack ms, decay ms | None, release ms). vibr, tr = (Hz, depth); pe = (amount, ms)
pitch envelope; nz = dict(level, hz, kind, burst, burst_ms) noise; drive =
"mild" | "fuzz".
"""

from __future__ import annotations

import math

from archetypes import _add, _fit
from atoms import ATOMS, FREE, PRE, R, series, trem, vib
from engine import TSC_PEAK, TSO_PEAK, _peak
from inst_lib import coef, rise
from newvoices import fm, noise_rec
from synths import _cap, _norm


def S(n, p=1.0):
    return series(range(1, n + 1), lambda h: h ** -p)


def O(n, p=1.0):
    return series(range(1, 2 * n, 2), lambda h: h ** -p)


def FT(c, w, n=12):
    return series(range(1, n + 1), lambda h: 0.4 / h + math.exp(-((h - c) / w) ** 2))


def neg(t):
    return [(h, -a, k) for h, a, k in t]


def sin(*hs):
    """Sines at harmonics 1, 2, 3 ... with the given amplitudes (cos for negative h)."""
    return [(abs(h), a, "cos" if h < 0 else "sin") for h, a in hs]


SIN = [(1, 1.0, "sin")]
E_ = lambda a, d=None, r=60.0: dict(att=rise(a), rel=coef(r), **({"dec": coef(d)} if d else {}))  # noqa: E731
DRV = {"mild": (0.2, dict(e=0.03, dcblock=True)), "fuzz": (0.8, dict(e=0.08, dcblock=True))}


def V(atom, *, k=None, high=None, hr=None, r2=0.0, b2=0.0, bms=100.0, q2=0.0, swms=120.0,
      env, pa=1.0, vibr=None, tr=None, pe=None, nz=None, drive=None, bands=True):
    if k:
        low, hi = [t for t in atom if t[0] <= k], [t for t in atom if t[0] > k]
    else:
        low, hi = atom, list(high or [])
    low, hi = _norm(_cap(low, 8)), (_norm(_cap(hi, 6)) if hi else [])
    if not hi:
        r2 = b2 = q2 = 0.0
    mid = []
    c = {}
    if bands and k and hi and b2 and q2 == 0.0 and len(hi) >= 2:
        # three bands: LOW sustains, MID (the first half of the upper harmonics) decays
        # at 2.2 x bms, HIGH at bms: each band's gain x its peak / the whole's
        cut = hi[len(hi) // 2 - 1][0]
        mid, hi2 = [t for t in hi if t[0] <= cut], [t for t in hi if t[0] > cut]
        if mid and hi2:
            p, pm, ph = _peak(hi), _peak(mid), _peak(hi2)
            c = dict(c0=r2 * pm / p, c1=b2 * pm / p, bd2=coef(bms * 2.2), bq0=1.0)
            hi, r2, b2 = hi2, r2 * ph / p, b2 * ph / p
        else:
            mid = []
    rec = dict(env, pa=R(pa), pc=R(pa * (hr or 1.0)))
    rec.update(c)
    if hr:
        rec.update(FREE)
    if r2:
        rec.update(r2=r2)
    if b2:
        rec.update(b2=b2, bp0=1.0, bdec=coef(bms))
    if q2:
        rec.update(q2=q2, bp0=1.0, bdec=coef(3000), ma=coef(swms), mb=1.0 - coef(swms))
    if nz:
        n = noise_rec(nz.get("level", 0.0), nz.get("hz", 3000), nz.get("kind", "lp"),
                      nz.get("burst", 0.0), nz.get("burst_ms", 0.0))
        if b2 or q2:
            n["bdec"] = rec["bdec"]
        rec.update(n)
    if pe:
        rec.update(pe=pe[0], bp0=1.0, bdec=coef(pe[1]))
    rate = vibr[0] if vibr else (tr[0] if tr else 0)
    if vibr:
        rec.update(vib(vibr[0], vibr[1], pa, pa * (hr or 1.0)))
    if tr:
        rec.update(trem(rate, tr[1]))
    pre, extra = DRV[drive] if drive else (PRE, {})
    lo, hi2, rc = _add(low, hi, rec, pre, **extra)
    return "keys", lo, hi2, rc, dict(MID=mid)


def F(ratio, beta, env, keep=1.0, decay=None, pa=1.0, free=False, swell_ms=None, vibr=None,
      pe=None, nz=None):
    _, lo, hi, rc, _d = fm(ratio, beta, env, keep=keep, decay=decay, free=free, pa=pa,
                           swell_ms=swell_ms)
    if vibr:
        rc.update(vib(vibr[0], vibr[1], pa, pa * ratio))
    if nz:
        rc.update(noise_rec(nz.get("level", 0.0), nz.get("hz", 3000), nz.get("kind", "lp"),
                            nz.get("burst", 0.0), nz.get("burst_ms", 0.0)))
    if pe:
        rc.update(pe=pe[0], bp0=1.0, bdec=coef(pe[1]))
    return "keys", lo, hi, rc, {}


A = ATOMS
TICK = dict(level=0.0, hz=4500, kind="hp", burst=1.0, burst_ms=12)
BREATH = dict(level=0.12, hz=3000, kind="lp")
DRAW = sin((1, 1.0), (2, 0.8), (3, 0.6), (4, 0.4), (6, 0.3), (8, 0.2))
ORG = sin((1, 1.0), (2, 0.5), (3, 0.3), (4, 0.2))

GM = [
    # --- Piano
    ("Piano", "Acoustic Grand Piano", lambda: V(S(12, 1.2), k=2, r2=.08, b2=1.2, bms=400, env=E_(.8, 3000, 200))),
    ("Piano", "Bright Acoustic Piano", lambda: V(S(14, .8), k=3, r2=.15, b2=1.3, bms=500, env=E_(.5, 2500, 150))),
    ("Piano", "Electric Grand Piano", lambda: F(1.0, 1.6, E_(.8, 2200, 120), keep=.3, decay=500)),
    ("Piano", "Honky-tonk Piano", lambda: V(S(10, 1.0), high=S(10, 1.0), hr=1.012, r2=.9, env=E_(.8, 2200, 150))),
    ("Piano", "Electric Piano 1", lambda: F(1.0, 1.2, E_(1, 2600, 150), keep=.35, decay=900)),
    ("Piano", "Electric Piano 2", lambda: F(1.0, 3.0, E_(.8, 1800, 120), keep=.15, decay=200)),
    ("Piano", "Harpsichord", lambda: V(S(14, .7), env=E_(.5, 900, 25), nz=TICK)),
    ("Piano", "Clavinet", lambda: F(2.0, 2.5, E_(.8, 400, 40), keep=.3, decay=150)),
    # --- Chromatic percussion
    ("Chromatic Percussion", "Celesta", lambda: V(SIN, high=SIN, hr=4.0, r2=.3, b2=.8, bms=60, pa=2, env=E_(.5, 2500, 300))),
    ("Chromatic Percussion", "Glockenspiel", lambda: V(SIN, high=SIN, hr=2.76, r2=.3, b2=.8, bms=100, pa=4, env=E_(.4, 3500, 800))),
    ("Chromatic Percussion", "Music Box", lambda: F(3.0, 1.3, E_(.5, 1500, 100), keep=0.0, decay=130, pa=2)),
    ("Chromatic Percussion", "Vibraphone", lambda: V(SIN, high=SIN, hr=4.0, r2=.12, b2=.6, bms=80, env=E_(.8, 4500, 500), tr=(5.0, .3))),
    ("Chromatic Percussion", "Marimba", lambda: V(SIN, high=SIN, hr=4.0, b2=.9, bms=70, env=E_(.5, 800, 80))),
    ("Chromatic Percussion", "Xylophone", lambda: V(sin((1, 1.0), (2, .15)), high=SIN, hr=3.0, b2=1.0, bms=40, pa=2, env=E_(.3, 400, 40), nz=TICK)),
    ("Chromatic Percussion", "Tubular Bells", lambda: V(SIN, high=SIN, hr=2.76, r2=.35, b2=.4, bms=1500, env=E_(.5, 5500, 1500))),
    ("Chromatic Percussion", "Dulcimer", lambda: V(S(10, 1.0), high=S(10, 1.0), hr=1.004, r2=.8, env=E_(.5, 1400, 80))),
    # --- Organ
    ("Organ", "Drawbar Organ", lambda: V(DRAW, env=E_(4, None, 40), nz=dict(level=0, hz=3000, kind="hp", burst=.5, burst_ms=8))),
    ("Organ", "Percussive Organ", lambda: V(sin((1, 1.0), (2, .6), (3, .8), (4, .4), (6, .2)), k=2, r2=.15, b2=1.0, bms=250, env=E_(3, None, 40))),
    ("Organ", "Rock Organ", lambda: V(DRAW, env=E_(3, None, 50), drive="fuzz")),
    ("Organ", "Church Organ", lambda: V(sin((1, 1.0), (2, .7), (3, .5), (4, .4), (5, .3), (6, .2), (8, .15)), env=E_(35, None, 350), nz=dict(level=0, hz=2500, kind="lp", burst=.8, burst_ms=60))),
    ("Organ", "Reed Organ", lambda: V(FT(3, 1.2), high=FT(3, 1.2), hr=1.004, r2=.6, env=E_(35, None, 120))),
    ("Organ", "Accordion", lambda: V(S(10, .9), high=S(10, .9), hr=1.01, r2=.9, env=E_(20, None, 80))),
    ("Organ", "Harmonica", lambda: V(A["pulse25"], env=E_(25, None, 70), vibr=(5, .004), nz=dict(level=.12, hz=3500, kind="lp"))),
    ("Organ", "Tango Accordion", lambda: V(FT(4, 1.5), high=FT(4, 1.5), hr=1.006, r2=.7, env=E_(40, None, 100), nz=dict(level=.08, hz=3000, kind="lp"))),
    # --- Guitar
    ("Guitar", "Acoustic Guitar (nylon)", lambda: V(S(10, 1.3), k=2, r2=.05, b2=1.0, bms=150, env=E_(.5, 1800, 100), nz=dict(level=0, hz=2500, kind="lp", burst=.5, burst_ms=10))),
    ("Guitar", "Acoustic Guitar (steel)", lambda: V(S(14, .8), k=3, r2=.1, b2=1.3, bms=250, env=E_(.4, 2200, 100), nz=TICK)),
    ("Guitar", "Electric Guitar (jazz)", lambda: V(S(6, 1.6), k=1, r2=.05, b2=.6, bms=120, env=E_(1, 2500, 150))),
    ("Guitar", "Electric Guitar (clean)", lambda: V(S(10, 1.1), high=S(10, 1.1), hr=1.0035, r2=.9, env=E_(.8, 2500, 150))),
    ("Guitar", "Electric Guitar (muted)", lambda: V(S(10, 1.0), k=2, r2=.05, b2=1.2, bms=40, env=E_(.5, 140, 25), pe=(.3, 20))),
    ("Guitar", "Overdriven Guitar", lambda: V(S(12, 1.0), env=E_(.8, 3500, 100), drive="mild")),
    ("Guitar", "Distortion Guitar", lambda: V(S(12, .8), env=E_(1, 6000, 80), drive="fuzz")),
    ("Guitar", "Guitar Harmonics", lambda: V(sin((1, 1.0), (2, .15)), pa=4, env=E_(.5, 2000, 200))),
    # --- Bass (an octave down)
    ("Bass", "Acoustic Bass", lambda: V(S(8, 1.4), k=2, r2=.05, b2=.8, bms=100, pa=.5, env=E_(1, 900, 60), pe=(.15, 20))),
    ("Bass", "Electric Bass (finger)", lambda: V(S(8, 1.8), pa=.5, env=E_(2, 1100, 80))),
    ("Bass", "Electric Bass (pick)", lambda: V(S(10, 1.0), k=2, r2=.05, b2=1.3, bms=120, pa=.5, env=E_(.8, 900, 60))),
    ("Bass", "Fretless Bass", lambda: V(S(6, 1.5), pa=.5, env=E_(5, 1600, 100), vibr=(5, .004), pe=(-.06, 70))),
    ("Bass", "Slap Bass 1", lambda: V(S(12, .7), k=1, r2=.05, b2=1.5, bms=50, pa=.5, env=E_(.5, 500, 40), pe=(.4, 25), nz=TICK)),
    ("Bass", "Slap Bass 2", lambda: F(3.0, 3.0, E_(.5, 350, 40), keep=.1, decay=60, pa=.5)),
    ("Bass", "Synth Bass 1", lambda: V(S(12, 1.0), k=2, r2=.05, b2=1.5, bms=200, pa=.5, env=E_(1, 600, 50), drive="mild")),
    ("Bass", "Synth Bass 2", lambda: F(1.0, 2.5, E_(.5, 700, 50), keep=.2, decay=200, pa=.5)),
    # --- Strings
    ("Strings", "Violin", lambda: V(S(14, .9), env=E_(45, None, 120), vibr=(5.5, .007), nz=dict(level=.05, hz=3500, kind="lp"))),
    ("Strings", "Viola", lambda: V(FT(3, 1.5), pa=.667, env=E_(50, None, 130), vibr=(5.2, .006))),
    ("Strings", "Cello", lambda: V(S(12, 1.0), pa=.5, env=E_(60, None, 150), vibr=(5, .005))),
    ("Strings", "Contrabass", lambda: V(S(8, 1.2), pa=.25, env=E_(70, None, 150), vibr=(4.5, .004))),
    ("Strings", "Tremolo Strings", lambda: V(S(12, 1.0), env=E_(30, None, 120), tr=(12, .5))),
    ("Strings", "Pizzicato Strings", lambda: V(S(10, 1.1), k=2, r2=.05, b2=1.2, bms=60, env=E_(.5, 250, 30))),
    ("Strings", "Orchestral Harp", lambda: V(O(6, 1.5), env=E_(.6, 2200, 100), nz=dict(level=0, hz=3000, kind="lp", burst=.5, burst_ms=10))),
    ("Strings", "Timpani", lambda: V(SIN, pa=.5, env=E_(.5, 1000, 60), pe=(.4, 120), nz=dict(level=0, hz=1500, kind="lp", burst=.6, burst_ms=40))),
    # --- Ensemble
    ("Ensemble", "String Ensemble 1", lambda: V(S(12, 1.0), high=S(12, 1.0), hr=1.005, r2=.9, env=E_(60, None, 250))),
    ("Ensemble", "String Ensemble 2", lambda: V(S(12, 1.0), high=S(12, 1.0), hr=1.005, r2=.9, env=E_(300, None, 500))),
    ("Ensemble", "Synth Strings 1", lambda: V(S(12, 1.0), high=neg(S(12, 1.0)), hr=1.0015, r2=1.0, env=E_(150, None, 300))),
    ("Ensemble", "Synth Strings 2", lambda: V(S(12, 1.0), high=S(12, 1.0), hr=1.011, r2=.8, env=E_(200, None, 400), vibr=(.5, .004))),
    ("Ensemble", "Choir Aahs", lambda: V(A["vox_ah"], high=A["vox_ah"], hr=1.004, r2=.7, env=E_(120, None, 300), vibr=(5, .006), nz=dict(level=.06, hz=2500, kind="lp"))),
    ("Ensemble", "Voice Oohs", lambda: V(A["vox_oo"], high=A["vox_oo"], hr=1.004, r2=.7, env=E_(120, None, 300), vibr=(5, .006))),
    ("Ensemble", "Synth Voice", lambda: F(2.0, 1.3, E_(60, None, 200), vibr=(5.5, .006))),
    ("Ensemble", "Orchestra Hit", lambda: V(S(12, .8), high=S(8, .8), hr=1.5, r2=.9, b2=.5, bms=300, env=E_(1, 700, 80), nz=dict(level=0, hz=2500, kind="lp", burst=1.2, burst_ms=300))),
    # --- Brass
    ("Brass", "Trumpet", lambda: F(1.0, 3.0, E_(15, None, 80), keep=.1, decay=3000, swell_ms=60, vibr=(5, .004))),
    ("Brass", "Trombone", lambda: F(1.0, 2.5, E_(20, None, 100), keep=.1, decay=3000, swell_ms=90, pa=.5)),
    ("Brass", "Tuba", lambda: F(1.0, 1.5, E_(30, None, 100), keep=.2, decay=3000, swell_ms=100, pa=.25)),
    ("Brass", "Muted Trumpet", lambda: V(FT(6, 1.0), env=E_(20, None, 60), vibr=(5, .004))),
    ("Brass", "French Horn", lambda: F(1.0, 1.6, E_(60, None, 150), keep=.3, decay=3000, swell_ms=150, pa=.5)),
    ("Brass", "Brass Section", lambda: V(A["brass"], high=A["brass"], hr=1.006, r2=.9, env=E_(30, None, 100))),
    ("Brass", "Synth Brass 1", lambda: V(S(12, 1.0), k=2, r2=.1, q2=.9, swms=120, env=E_(8, None, 80))),
    ("Brass", "Synth Brass 2", lambda: V(S(12, .8), high=S(12, .8), hr=1.007, r2=.8, env=E_(20, None, 100), pe=(-.05, 50), drive="mild")),
    # --- Reed
    ("Reed", "Soprano Sax", lambda: V(FT(5, 1.5), env=E_(20, None, 70), vibr=(5.5, .005), nz=dict(level=.1, hz=3000, kind="lp"))),
    ("Reed", "Alto Sax", lambda: V(FT(4, 1.5), pa=.75, env=E_(20, None, 70), vibr=(5.5, .005), nz=dict(level=.1, hz=3000, kind="lp"))),
    ("Reed", "Tenor Sax", lambda: V(FT(3.5, 1.5), pa=.5, env=E_(25, None, 80), vibr=(5, .005), nz=dict(level=.1, hz=2500, kind="lp"))),
    ("Reed", "Baritone Sax", lambda: V(FT(3, 1.5), pa=.25, env=E_(30, None, 90), vibr=(4.5, .004), nz=dict(level=.1, hz=2000, kind="lp"))),
    ("Reed", "Oboe", lambda: V(FT(7, .9), env=E_(25, None, 70), vibr=(5.5, .006), nz=dict(level=.04, hz=3000, kind="lp"))),
    ("Reed", "English Horn", lambda: V(FT(5, 1.2), pa=.75, env=E_(30, None, 80), vibr=(5, .005))),
    ("Reed", "Bassoon", lambda: V(FT(3, 1.3), pa=.5, env=E_(30, None, 80), vibr=(4.8, .005))),
    ("Reed", "Clarinet", lambda: V(A["hollow"], env=E_(15, None, 60), nz=dict(level=.06, hz=3000, kind="lp"))),
    # --- Pipe
    ("Pipe", "Piccolo", lambda: V(sin((1, 1.0), (-2, .1)), pa=4, env=E_(15, None, 50), nz=dict(level=.15, hz=5000, kind="lp", burst=1.0, burst_ms=30))),
    ("Pipe", "Flute", lambda: V(A["flute"], pa=2, env=E_(35, None, 80), vibr=(5, .004), nz=dict(level=.12, hz=3000, kind="lp", burst=1.0, burst_ms=40))),
    ("Pipe", "Recorder", lambda: V(sin((1, 1.0), (3, .08)), pa=2, env=E_(15, None, 50), nz=dict(level=.05, hz=3500, kind="lp", burst=1.0, burst_ms=25))),
    ("Pipe", "Pan Flute", lambda: V(sin((1, 1.0), (-2, .1)), pa=2, env=E_(40, None, 100), nz=dict(level=.5, hz=2500, kind="lp", burst=1.0, burst_ms=60))),
    ("Pipe", "Blown Bottle", lambda: V(SIN, env=E_(60, None, 150), nz=dict(level=1.2, hz=1200, kind="lp"))),
    ("Pipe", "Shakuhachi", lambda: V(sin((1, 1.0), (-2, .15)), env=E_(50, None, 150), vibr=(5, .008), pe=(-.07, 90), nz=dict(level=.5, hz=3000, kind="lp"))),
    ("Pipe", "Whistle", lambda: V(SIN, pa=4, env=E_(25, None, 60), vibr=(6, .01), nz=dict(level=.08, hz=5000, kind="lp"))),
    ("Pipe", "Ocarina", lambda: V(A["tri"], pa=2, env=E_(30, None, 90), vibr=(4.5, .004))),
    # --- Synth lead
    ("Synth Lead", "Lead 1 (square)", lambda: V(A["square"], high=A["square"], hr=1.004, r2=.7, env=E_(4, None, 60))),
    ("Synth Lead", "Lead 2 (sawtooth)", lambda: V(S(12, 1.0), high=S(12, 1.0), hr=1.005, r2=.8, env=E_(4, None, 60))),
    ("Synth Lead", "Lead 3 (calliope)", lambda: V(ORG, env=E_(10, None, 50), nz=dict(level=0, hz=3500, kind="lp", burst=1.2, burst_ms=50))),
    ("Synth Lead", "Lead 4 (chiff)", lambda: V(S(10, 1.0), env=E_(4, None, 60), nz=dict(level=0, hz=4000, kind="hp", burst=1.5, burst_ms=30))),
    ("Synth Lead", "Lead 5 (charang)", lambda: V(S(12, .9), env=E_(.8, 2500, 100), drive="fuzz", pe=(.1, 20))),
    ("Synth Lead", "Lead 6 (voice)", lambda: V(A["vox_ah"], env=E_(15, None, 80), vibr=(5.5, .007))),
    ("Synth Lead", "Lead 7 (fifths)", lambda: V(S(12, 1.0), high=S(12, 1.0), hr=1.5, r2=1.0, env=E_(4, None, 60))),
    ("Synth Lead", "Lead 8 (bass + lead)", lambda: V(S(12, 1.0), high=S(8, 1.0), hr=4.0, r2=.8, pa=.5, env=E_(4, None, 60))),
    # --- Synth pad
    ("Synth Pad", "Pad 1 (new age)", lambda: V(sin((1, 1.0), (2, .2)), high=SIN, hr=4.0, r2=.1, b2=.7, bms=1500, env=E_(400, None, 800))),
    ("Synth Pad", "Pad 2 (warm)", lambda: V(S(8, 1.6), high=S(8, 1.6), hr=1.004, r2=.9, env=E_(500, None, 800))),
    ("Synth Pad", "Pad 3 (polysynth)", lambda: V(S(12, 1.0), k=2, r2=.1, b2=1.2, bms=500, env=E_(5, 1500, 200))),
    ("Synth Pad", "Pad 4 (choir)", lambda: V(A["vox_ah"], high=A["vox_ah"], hr=1.006, r2=.8, env=E_(500, None, 900), vibr=(4.5, .005), nz=dict(level=.1, hz=2000, kind="lp"))),
    ("Synth Pad", "Pad 5 (bowed)", lambda: V(sin((1, 1.0), (-2, .1)), high=SIN, hr=2.76, r2=.15, env=E_(300, None, 700))),
    ("Synth Pad", "Pad 6 (metallic)", lambda: F(1.414, 2.5, E_(200, None, 800), free=True)),
    ("Synth Pad", "Pad 7 (halo)", lambda: V(A["vox_oo"], high=A["vox_oo"], hr=1.007, r2=.8, env=E_(400, None, 900))),
    ("Synth Pad", "Pad 8 (sweep)", lambda: V(S(12, 1.0), k=1, r2=.05, q2=1.0, swms=500, env=E_(300, None, 600))),
    # --- Synth effects
    ("Synth Effects", "FX 1 (rain)", lambda: V(sin((1, 1.0), (2, .3)), pa=2, env=E_(.5, 1800, 150), pe=(.5, 350))),
    ("Synth Effects", "FX 2 (soundtrack)", lambda: V(S(8, 1.3), high=S(8, 1.3), hr=1.5, r2=.8, env=E_(500, None, 900))),
    ("Synth Effects", "FX 3 (crystal)", lambda: F(5.0, 2.0, E_(.5, 3500, 800), keep=.1, decay=1200, pa=2)),
    ("Synth Effects", "FX 4 (atmosphere)", lambda: V(O(5, 1.3), k=1, r2=.05, b2=.5, bms=400, env=E_(.8, 3500, 300))),
    ("Synth Effects", "FX 5 (brightness)", lambda: V(S(6, 1.2), high=SIN, hr=8.0, r2=.2, b2=.6, bms=1500, env=E_(150, None, 900))),
    ("Synth Effects", "FX 6 (goblins)", lambda: V(S(8, 1.2), env=E_(600, None, 900), vibr=(.7, .04), nz=dict(level=.6, hz=1800, kind="lp"))),
    ("Synth Effects", "FX 7 (echoes)", lambda: V(SIN, pa=2, env=E_(.5, 2200, 200), pe=(1.0, 600))),
    ("Synth Effects", "FX 8 (sci-fi)", lambda: F(1.5, 2.0, E_(400, None, 900), free=True)),
    # --- Ethnic
    ("Ethnic", "Sitar", lambda: F(2.0, 3.0, E_(.5, 2200, 100), keep=.6, decay=1500)),
    ("Ethnic", "Banjo", lambda: V(S(12, .9), k=2, r2=.1, b2=1.2, bms=100, env=E_(.4, 550, 40), pe=(.2, 15), nz=TICK)),
    ("Ethnic", "Shamisen", lambda: V(S(12, .8), k=1, r2=.05, b2=1.4, bms=60, env=E_(.4, 750, 40), pe=(.3, 25), nz=dict(level=0, hz=2500, kind="hp", burst=1.0, burst_ms=60))),
    ("Ethnic", "Koto", lambda: V(S(6, 1.4), k=1, r2=.05, b2=.9, bms=80, env=E_(.5, 1500, 100), pe=(.04, 80), nz=TICK)),
    ("Ethnic", "Kalimba", lambda: V(SIN, high=SIN, hr=5.4, b2=.8, bms=60, pa=2, env=E_(.4, 1500, 150))),
    ("Ethnic", "Bag pipe", lambda: V(FT(6, 1.5), high=FT(6, 1.5), hr=.5, r2=.7, env=E_(25, None, 50))),
    ("Ethnic", "Fiddle", lambda: V(S(14, .8), env=E_(30, None, 80), vibr=(6, .008), pe=(-.08, 60), nz=dict(level=.12, hz=3000, kind="lp"), drive="mild")),
    ("Ethnic", "Shanai", lambda: V(FT(7, .8), high=FT(7, .8), hr=1.01, r2=.6, env=E_(25, None, 80), vibr=(5.5, .006))),
]
assert len(GM) == 112
DROP = (102, 103, 98, 94, 87, 78, 77, 76, 23, 56, 59, 68)       # GM programs not in SndBank 2
PROGRAMS = [n for n in range(1, len(GM) + 1) if n not in DROP]  # its 100 sounds, in order


# ---------------------------------------------------------------- realism layer
# velocity (vb: brightness, vl: level), key-follow of the decays (kd), a
# transient one-shot per sound (transients.py name, level), a second table
# set for the upper register (REG_HZ and up: fewer, softer partials)
FAM = {"Piano": (.7, .5, .35), "Chromatic Percussion": (.8, .5, .3), "Organ": (0, .15, 0),
       "Guitar": (.7, .5, .25), "Bass": (.6, .5, .15), "Strings": (.5, .4, 0),
       "Ensemble": (.3, .3, 0), "Brass": (.8, .5, 0), "Reed": (.6, .4, 0), "Pipe": (.4, .4, 0),
       "Synth Lead": (.3, .4, 0), "Synth Pad": (.2, .2, 0), "Synth Effects": (.3, .3, .2),
       "Ethnic": (.7, .5, .25)}
KD = {5: .2, 6: .2, 46: .3, 47: .3, 48: 0.0}           # key-follow overrides (the electric pianos, pizzicato, harp, timpani)
VB = {5: 1.0, 6: 1.0, 3: 1.0, 8: 1.0, 11: 1.0, 38: 1.0, 40: 1.0, 55: 1.0, 99: 1.0}   # FM sounds: velocity moves the index
TRANS_OF = {                                           # GM program -> (one-shot, level)
    1: ("hammer", .5), 2: ("hammer", .7), 3: ("click", .3), 4: ("hammer", .7), 5: ("mallet", .25),
    6: ("mallet", .3), 7: ("pick", 1.0), 8: ("pick", .8),
    9: ("ting", .4), 10: ("ting", .8), 11: ("ting", .5), 12: ("mallet", .5), 13: ("mallet", 1.0),
    14: ("stick", 1.0), 15: ("ting", .3), 16: ("pick", .7),
    17: ("click", .6), 18: ("click", .6), 19: ("click", .6), 20: ("chiff", .6), 21: ("chiff", .2),
    22: ("click", .3), 24: ("chiff", .3), 25: ("pick", .6), 26: ("pick", 1.0), 27: ("pick", .4),
    28: ("pick", .6), 29: ("pick", .6), 30: ("pick", .5), 31: ("pick", .4), 32: ("pick", .3),
    33: ("fret", .7), 34: ("fret", .5), 35: ("pick", .6), 36: ("fret", .4), 37: ("pick", 1.0),
    38: ("stick", .8), 41: ("bow", .6), 42: ("bow", .6), 43: ("bow", .7), 44: ("bow", .7),
    45: ("bow", .4), 46: ("pick", .8), 47: ("pick", .5), 48: ("hammer", .8), 49: ("bow", .3),
    57: ("lip", .5), 58: ("lip", .5), 60: ("lip", .4), 61: ("lip", .3), 62: ("lip", .5),
    65: ("chiff", .35), 66: ("chiff", .35), 67: ("chiff", .35), 69: ("chiff", .25), 70: ("chiff", .25),
    71: ("chiff", .3), 72: ("chiff", .3), 73: ("chiff", .5), 74: ("chiff", .5), 75: ("chiff", .5),
    79: ("chiff", .2), 80: ("chiff", .3), 83: ("chiff", .5), 84: ("chiff", .7), 85: ("pick", .5),
    99: ("ting", .5), 105: ("pick", .8), 106: ("pick", 1.0), 107: ("pick", 1.0), 108: ("pick", .8),
    109: ("mallet", .6), 110: ("chiff", .2), 111: ("bow", .7), 112: ("chiff", .3),
}
NOISE_AM = 0.7                                         # how much of a noise bed is multiplied by the tone (engine.py nm)
try:
    import json as _json
    import os as _os
    from pathlib import Path as _Path
    NOISE_CAL = _json.loads((_Path(__file__).with_name("noise_cal.json")).read_text())
    if _os.environ.get("GM_NOISE_OLD"):             # the noise before the calibration / tone shaping (for A/B previews)
        NOISE_CAL, NOISE_AM = {}, 0.0
except OSError:
    NOISE_CAL = {}
REG_HZ = 262.0
REG_KEEP = 10                                          # the upper register's highest harmonic (a tilt of h^-0.4 below)


def _reg(terms):
    return [(h, a * h ** -0.4, kind) for h, a, kind in terms if h <= REG_KEEP]


def gm_mod(n: int):
    """GM program n as an engine module: LOW / HIGH / MID (+ LOW2 / HIGH2 / MID2) / REC / name."""
    import types
    from transients import ID as TID
    fam, name, thunk = GM[n - 1]
    role, lo, hi, rc, ex = thunk()
    rc = dict(rc)
    mid = ex.get("MID", []) if isinstance(ex, dict) else []
    vb, vl, kd = FAM[fam]
    rc.update(vb=VB.get(n, vb), vl=vl, kd=KD.get(n, kd))
    if n in TRANS_OF:
        tn, lev = TRANS_OF[n]
        rc.update(tr=TID[tn], tg=lev * PRE / 127.0, tw=0.25)
        if not rc.get("n0"):
            rc["n1"] = 0.0                              # the one-shot replaces a noise tick
    if rc.get("n0"):
        rc["nm"] = NOISE_AM / (PRE * 1.2)               # a breath fused with the tone, not hiss
    cal = NOISE_CAL.get(str(n))                         # noise_cal.py: levels against the tone
    if cal:
        for key, fld in (("bed", "n0"), ("burst", "n1"), ("shot", "tg")):
            if key in cal and rc.get(fld):
                rc[fld] *= min(1.0, cal[key])           # only ever turned down
    mod = types.SimpleNamespace(__name__=f"gm{n}", LOW=lo, HIGH=hi, MID=mid, REC=rc, name=f"{fam}: {name}")
    if not rc.get("mx") and len(lo) + len(mid) + len(hi) >= 3 and lo:
        mod.LOW2, mod.HIGH2, mod.MID2 = _fit(_reg(lo), TSO_PEAK), _fit(_reg(hi), TSC_PEAK), _fit(_reg(mid), TSC_PEAK)
        rc["ksf"] = REG_HZ
    return mod


def gm(n: int) -> tuple:
    """(role, LOW, HIGH, REC, name) of GM program n (1..112); gm_mod() has the rest."""
    m = gm_mod(n)
    return "keys", m.LOW, m.HIGH, m.REC, m.name
