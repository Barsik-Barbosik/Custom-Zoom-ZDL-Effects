"""Hand-designed sounds that use the engine's model-only extensions
(engine.py EXTRA): pitch envelope (pe), FM (mx 1), ring mod / AM (mx 2) and
noise (n0, n1, nk, na, nb). Not additive "presets": each family works in a
different way, so the sounds differ in kind.

NEW: name -> (role, LOW, HIGH, REC, description); new_grid.py renders them (_private/backup/sndbank2-explore-scripts-20261209/).
Levels: FM index in radians (beta), noise level relative to a unit tone.
"""

from __future__ import annotations

import math

from atoms import FREE, PRE, R, make, series
from inst_lib import coef, lp_coef, rise

TAU = 2.0 * math.pi
SIN = [(1, 1.0, "sin")]
SAW = series(range(1, 9), lambda n: 1.0 / n)
TRI = series(range(1, 12, 2), lambda n: (-1.0 if n % 4 == 3 else 1.0) / (n * n))
ORGAN = [(1, 1.0, "sin"), (2, 0.5, "sin"), (3, 0.3, "sin"), (4, 0.2, "sin")]


# ------------------------------------------------------------------ envelopes

def pluck(d, a=0.8, r=60.0):
    return dict(att=rise(a), dec=coef(d), rel=coef(r))


def organ(a=4.0, r=60.0):
    return dict(att=rise(a), rel=coef(r))


def swell(a, r):
    return dict(att=rise(a), rel=coef(r))


def ring(d, r):
    return dict(att=rise(0.5), dec=coef(d), rel=coef(r))


# ------------------------------------------------------------------ builders

def fm(ratio, beta, env, keep=1.0, decay=None, car=SIN, mod=SIN, free=False,
       pa=1.0, swell_ms=None, desc=""):
    """Phase modulation: modulator at ratio x the note, peak index beta
    radians. keep = the part of beta that stays; the rest decays (decay ms)
    or, with swell_ms, grows over swell_ms (a brass-like bloom)."""
    cyc = beta / TAU
    rec = dict(env, mx=1, pa=R(pa), pc=R(pa * ratio))
    if free:
        rec.update(FREE)
    if swell_ms:
        m = coef(swell_ms)
        rec.update(r2=cyc * keep, q2=cyc * (1.0 - keep), bp0=1.0, bdec=coef(decay or 3000),
                   ma=m, mb=1.0 - m)
    elif decay:
        rec.update(r2=cyc * keep, b2=cyc * (1.0 - keep), bp0=1.0, bdec=coef(decay))
    else:
        rec.update(r2=cyc)
    lo, hi, rc = make(car, mod, pre=PRE, peak=1.0, **rec)
    return "keys", lo, hi, rc, desc or f"FM x{ratio:g} beta {beta:g}"


def glide(low, pe, ms, env, pa=1.0, desc=""):
    """A pitch envelope: starts at (1 + pe) x the note (pe < 0: below) and
    settles in about ms."""
    lo, hi, rc = make(low, [], pre=PRE, pa=R(pa), pc=R(pa), pe=pe, bp0=1.0,
                      bdec=coef(ms), **env)
    return "keys", lo, hi, rc, desc or f"pitch env {pe:+g} over {ms:g} ms"


def ringmod(low, high, ratio, rc, env, free=True, depth=1.0, desc=""):
    """Multiply LOW by HIGH (ratio x the note): sidebands at the sum and
    difference. rc = the constant added to the modulator (0 = pure ring)."""
    rec = dict(env, mx=2, pa=R(1.0), pc=R(ratio), r2=depth, rc=rc)
    if free:
        rec.update(FREE)
    lo, hi, rc2 = make(low, high, pre=PRE, peak=1.0, **rec)
    return "keys", lo, hi, rc2, desc or f"ring x{ratio:g} rc {rc:g}"


def noise_rec(level, hz=None, kind="lp", burst=0.0, burst_ms=0.0):
    """Noise fields: kind lp (low-pass at hz), hp, white; burst = an extra
    level that decays in burst_ms (needs bp0 / bdec)."""
    r = dict(n0=level * PRE, n1=burst * PRE)
    if kind == "lp":
        r.update(nk=lp_coef(hz), na=0.0, nb=1.0)
    elif kind == "hp":
        r.update(nk=lp_coef(hz), na=1.0, nb=-1.0)
    else:
        r.update(nk=0.0, na=1.0, nb=0.0)
    if burst:
        r.update(bp0=1.0, bdec=coef(burst_ms))
    return r


def noisy(low, level, hz, kind, env, tone=1.0, burst=0.0, burst_ms=0.0, pe=0.0, pe_ms=0.0,
          desc=""):
    """A tone (LOW x tone; none: a pure noise voice) plus noise."""
    rec = dict(env, **noise_rec(level, hz, kind, burst, burst_ms))
    if pe:
        rec.update(pe=pe, bp0=1.0, bdec=coef(pe_ms or burst_ms))
    if low and tone:
        lo, hi, rc = make(low, [], pre=PRE, peak=1.0, **rec)
        rc["g0"] *= tone
    else:
        lo, hi, rc = [], [], make([], [], pre=PRE, peak=1.0, g0=0.0, **rec)[2]
    return "keys", lo, hi, rc, desc


# ------------------------------------------------------------------ the sounds

NEW = {
    # --- FM: the second table bends the first one's phase
    "fm_epiano": fm(1.0, 2.2, pluck(1400, r=80), keep=0.25, decay=700, desc="FM e-piano 1:1"),
    "fm_tine": fm(3.0, 1.3, pluck(900), keep=0.0, decay=130, desc="FM music-box tine 3:1"),
    "fm_bell": fm(3.5, 4.0, ring(4500, 1500), keep=0.15, decay=2500, free=True,
                  desc="FM bell 3.5:1 (inharmonic)"),
    "fm_brass": fm(1.0, 3.0, organ(15.0, 60.0), keep=0.1, decay=3000, swell_ms=60,
                   desc="FM brass 1:1, index blooms"),
    "fm_clav": fm(2.0, 2.5, pluck(400, r=40), keep=0.3, decay=150, desc="FM clav 2:1"),
    "fm_liquid": fm(2.003, 1.6, swell(300, 500), free=True, desc="FM pad, modulator 2.003:1 (slow phasing)"),
    "fm_bass": fm(1.0, 2.5, pluck(600, r=50), keep=0.2, decay=200, pa=0.5, desc="FM bass 1:1"),
    "fm_rasp": fm(0.5, 4.0, organ(6.0, 60.0), desc="FM rasp, sub modulator 0.5:1"),
    "fm_wood": fm(4.0, 1.5, pluck(300), keep=0.0, decay=90, desc="FM wood 4:1"),
    "fm_gong": fm(1.414, 5.0, ring(5000, 1800), keep=0.3, decay=1200, free=True,
                  desc="FM gong 1.414:1 (inharmonic)"),

    # --- pitch envelope
    "pe_zap": glide(SIN, 5.0, 70, pluck(500), desc="laser zap, 6x down in 70 ms"),
    "pe_tom": glide(SIN, 1.2, 90, pluck(450), pa=0.5, desc="tom, octave down + 1.2x glide"),
    "pe_scoop": glide(SAW, -0.35, 150, organ(4.0, 80.0), desc="saw lead scooping up from below"),
    "pe_snap": glide(SAW, 0.5, 15, pluck(900), desc="saw pluck with a 15 ms pitch snap"),
    "pe_sub": glide(SIN, 3.0, 160, pluck(900), pa=0.5, desc="sub drop (808-like)"),
    "pe_bubble": glide(SIN, -0.7, 40, pluck(200), desc="bubble blip up"),

    # --- ring mod / AM
    "ring_bell": ringmod(SIN, SIN, 1.41, 0.0, ring(3000, 1000), desc="pure ring, sine x sine 1.41 (metal bell)"),
    "ring_hollow": ringmod(SAW, SIN, 2.0, 0.4, organ(5.0, 60.0), free=False, depth=0.6,
                           desc="saw AM by a locked octave sine (hollow)"),
    "ring_tri": ringmod(TRI, TRI, 2.76, 0.0, ring(2500, 800), desc="tri x tri 2.76 (steel drum-like)"),
    "ring_fifth": ringmod(SAW, SIN, 0.5, 0.0, organ(5.0, 60.0), free=False,
                          desc="saw x sub sine, ring (fifth-like organ)"),

    # --- noise
    "nz_wind": noisy([], 3.0, 900, "lp", swell(400, 600), desc="wind: low-passed noise, swells"),
    "nz_breath": noisy(SIN + [(2, 0.25, "cos")], 1.2, 2500, "lp", organ(30.0, 90.0), burst=1.5,
                       burst_ms=80, desc="breathy flute, noise chiff"),
    "nz_hat": noisy([], 1.0, 7000, "hp", pluck(70, 0.3, 20.0), desc="hi-hat: high-passed noise"),
    "nz_snare": noisy(SIN, 1.4, 1200, "hp", pluck(220, 0.3, 20.0), tone=0.5, pe=0.6, pe_ms=40,
                      desc="snare: HP noise + gliding tone"),
    "nz_chiff": noisy(ORGAN, 0.2, 4000, "lp", organ(5.0, 60.0), burst=1.5, burst_ms=30,
                      desc="organ with a noise chiff"),
    "nz_pad": noisy(SAW, 1.0, 600, "lp", swell(250, 500), tone=0.6, desc="saw pad + noise bed"),
}
