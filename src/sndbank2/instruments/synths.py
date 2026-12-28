"""Generated "synth" candidates for SongBox / SndBank sound exploration: not
imitations of real instruments, but random combinations along the axes the
engine offers (engine.py's docstring), to get sounds that differ from each
other, not only in brightness. Every candidate is plain engine data (LOW /
HIGH terms + REC, like atoms.py), so it plays on the one engine unchanged.

synth(i) is deterministic (seeded by i). A candidate picks, from random
choices:
  table      one spectral family (FAMILIES: odd, prime, comb, pulse, formant,
             sparse, even, saw, fold), at most 8 terms (pedal: 4 B a term)
  mode       split (HIGH = the atom's upper harmonics, phase-locked), free
             (HIGH = a second small table on its own phase at a ratio:
             detune, musical interval or inharmonic partial) or single
  brightness HIGH's gain over time: static, decay, swell (+ a tick)
  envelope   organ, pluck, ring, swell, stab, bloom (attack / decay / release)
  motion     none, vibrato, deep warble, fast vibrato (FM-like), tremolo,
             vibrato + tremolo
  drive      none, mild, fuzz (soft-clip colour + DC blocker)
  pitch      the note's ratio pa: one octave down, the note, an octave up
synth_grid.py (_private/backup/sndbank2-explore-scripts-20261209/) renders them and picks the most different ones.
"""

from __future__ import annotations

import math
import random
import re

from atoms import FREE, PRE, R, make, series, split, trem, vib
from engine import _peak
from inst_lib import coef, rise

MUSICAL = (1.25, 1.333, 1.5, 1.667)     # intervals that do not sound dissonant
MAX_DETUNE = 0.012                      # a partial this far off a whole ratio beats, more sounds out of tune
MAX_H = 20              # highest harmonic (the table is 512 words per cycle)
LOW_TERMS = 8
HIGH_TERMS = 5
SIN, COS = "sin", "cos"


# ------------------------------------------------------------------ tables

def _norm(terms: list) -> list:
    pk = _peak(terms) if terms else 0.0
    return [(h, a / pk, k) for h, a, k in terms] if pk else list(terms)


def _cap(terms: list, n: int) -> list:
    terms = [t for t in terms if t[0] <= MAX_H and abs(t[1]) >= 0.004]
    if len(terms) > n:
        terms = sorted(sorted(terms, key=lambda t: -abs(t[1]))[:n], key=lambda t: t[0])
    return terms


def fam_odd(r):
    k, p = r.randint(2, 6), r.uniform(0.4, 2.2)
    return f"odd{k}", [(2 * i + 1, (2 * i + 1) ** -p, SIN) for i in range(k)]


def fam_prime(r):
    k = r.randint(3, 7)
    pr = (1, 2, 3, 5, 7, 11, 13)[:k]
    return f"prime{k}", [(h, 1.0 if h == 1 else r.uniform(0.3, 1.0),
                          SIN if h == 1 else r.choice((SIN, COS))) for h in pr]


def fam_comb(r):
    s, k = r.randint(2, 4), r.randint(3, 6)
    return f"comb{s}", [(1 + s * i, 1.0 / (1 + 0.5 * i), SIN) for i in range(k)]


def fam_pulse(r):
    p = r.randint(3, 13)
    return f"pulse{p}", series(range(1, 17), lambda n: math.sin(math.pi * n / p) / n)


def fam_formant(r):
    c, w = r.uniform(2.0, 9.0), r.uniform(0.7, 1.6)
    return f"formant{c:.0f}", series(range(1, 13), lambda n: 0.4 / n + math.exp(-((n - c) / w) ** 2))


def fam_sparse(r):
    hs = sorted(r.sample(range(2, 14), r.randint(2, 4)))
    return "sparse", [(1, 1.0, SIN)] + [(h, r.uniform(0.3, 1.0), r.choice((SIN, COS))) for h in hs]


def fam_even(r):
    k, p = r.randint(3, 5), r.uniform(0.3, 1.5)
    return f"even{k}", [(1, r.uniform(0.1, 0.6), SIN)] + [(2 * i, i ** -p, COS) for i in range(1, k + 1)]


def fam_saw(r):
    k, p = r.randint(5, 14), r.uniform(0.3, 1.6)
    return f"saw{k}", series(range(1, k + 1), lambda n: n ** -p)


def fam_fold(r):
    a, n = r.uniform(1.5, 5.0), 128
    w = [math.sin(a * math.sin(2 * math.pi * i / n)) for i in range(n)]
    return f"fold{a:.1f}", [(h, 2.0 / n * sum(w[i] * math.sin(2 * math.pi * h * i / n)
                                              for i in range(n)), SIN) for h in range(1, 14)]


FAMILIES = (fam_odd, fam_prime, fam_comb, fam_pulse, fam_formant, fam_sparse,
            fam_even, fam_saw, fam_fold)


# ------------------------------------------------------------------ envelopes

def env_organ(r):
    a, l = r.uniform(2, 8), r.uniform(20, 90)
    return f"organ a{a:.0f} r{l:.0f}", dict(att=rise(a), rel=coef(l))


def env_pluck(r):
    a, d, l = r.uniform(0.5, 2), r.uniform(150, 1500), r.uniform(40, 200)
    return f"pluck d{d:.0f} r{l:.0f}", dict(att=rise(a), dec=coef(d), rel=coef(l))


def env_ring(r):
    d, l = r.uniform(2000, 6000), r.uniform(400, 3000)
    return f"ring d{d:.0f} r{l:.0f}", dict(att=rise(0.5), dec=coef(d), rel=coef(l))


def env_swell(r):
    a, l = r.uniform(80, 600), r.uniform(200, 1000)
    return f"swell a{a:.0f} r{l:.0f}", dict(att=rise(a), rel=coef(l))


def env_stab(r):
    a, d, l = r.uniform(1, 5), r.uniform(100, 400), r.uniform(15, 40)
    return f"stab d{d:.0f}", dict(att=rise(a), dec=coef(d), rel=coef(l))


def env_bloom(r):
    a, d, l = r.uniform(30, 120), r.uniform(800, 2500), r.uniform(100, 500)
    return f"bloom a{a:.0f} d{d:.0f}", dict(att=rise(a), dec=coef(d), rel=coef(l))


ENVS = (env_organ, env_pluck, env_pluck, env_ring, env_swell, env_stab, env_bloom)


# ------------------------------------------------------------------ the generator

def consonant(desc: str) -> bool:
    """False when the recipe's free second table sits at a ratio that is
    neither near a whole multiple (within MAX_DETUNE) nor a musical interval."""
    m = re.search(r" x(\d+\.\d+)", desc)
    if not m:
        return True
    x = float(m.group(1))
    return any(abs(x - q) < 0.002 for q in MUSICAL) or abs(x / round(x) - 1.0) <= MAX_DETUNE


def synth(i: int) -> tuple:
    """(role, LOW, HIGH, REC, description) of generated candidate i."""
    r = random.Random(7919 * i + 13)
    fname, atom = r.choice(FAMILIES)(r)
    atom = _norm(_cap(atom, 10))
    mode = r.choices(("split", "free", "single"), (3, 5, 2))[0]
    pa0 = r.choice((0.5, 1.0, 1.0, 1.0, 2.0))
    rec: dict = {}
    desc = [fname]

    low, high, pc0, reads = atom, [], pa0, 1.0
    if mode == "split":
        lo, hi = split(atom, r.randint(1, 3))
        if lo and hi:
            low, high = lo, hi
            desc.append(f"split<={max(t[0] for t in lo)}")
        else:
            mode = "single"
    if mode == "free":
        hname, ht = r.choice(FAMILIES)(r)
        high = _norm(_cap(ht, HIGH_TERMS))
        low = _norm(_cap(atom, LOW_TERMS))
        kind = r.choices(("detune", "musical", "inharm"), (3, 3, 5))[0]
        if kind == "detune":
            ratio = 1.0 + r.choice((-1, 1)) * r.uniform(0.002, 0.02)
        elif kind == "musical":
            ratio = r.choice((1.25, 1.333, 1.5, 1.667, 2.0, 3.0, 4.0))
        else:
            ratio = r.choice((1.19, 1.414, 2.32, 2.76, 3.5, 3.93, 4.07, 5.4, 6.7, 7.1))
        pc0 = pa0 * ratio
        rec.update(FREE)
        desc.append(f"free {hname} x{ratio:.3f}")
    elif mode == "single":
        low = _norm(_cap(atom, LOW_TERMS))
        desc.append("single")
    rec.update(pa=R(pa0), pc=R(pc0))
    if pa0 != 1.0:
        desc.append(f"pa{pa0:g}")

    # brightness (HIGH's gain over time)
    if high:
        bm = r.choice(("static", "decay", "decay", "swell"))
        if bm == "static":
            rec.update(r2=r.uniform(0.3, 1.1))
        elif bm == "decay":
            rec.update(r2=r.uniform(0.05, 0.4), b2=r.uniform(0.5, 1.5), bp0=1.0,
                       bdec=coef(r.uniform(30, 600)))
            if r.random() < 0.3:
                rec.update(b3=r.uniform(0.3, 1.0), sh=r.randint(1, 3))
        else:
            m = r.uniform(60, 400)
            rec.update(r2=r.uniform(0.05, 0.3), q2=r.uniform(0.6, 1.4), bp0=1.0,
                       bdec=coef(r.uniform(600, 3000)), ma=coef(m), mb=1.0 - coef(m))
        desc.append(bm)
        reads = 1.0 + rec.get("r2", 0.0) + rec.get("b2", 0.0) + rec.get("q2", 0.0) + rec.get("b3", 0.0)

    # envelope
    ed, er = r.choice(ENVS)(r)
    rec.update(er)
    desc.append(ed)

    # motion
    mo = r.choices(("none", "vib", "warble", "fast", "trem", "both"), (4, 2, 1, 1, 2, 1))[0]
    if mo != "none":
        if mo == "vib" or mo == "both":
            rate, depth = r.uniform(3.0, 9.0), r.uniform(0.002, 0.012)
        elif mo == "warble":
            rate, depth = r.uniform(0.6, 2.5), r.uniform(0.03, 0.08)
        elif mo == "fast":
            rate, depth = r.uniform(8.0, 14.0), r.uniform(0.01, 0.04)
        else:
            rate, depth = r.uniform(2.0, 14.0), 0.0
        if mo == "trem" or mo == "both":
            td = r.uniform(0.3, 0.9)
            rec.update(trem(rate, td))
            desc.append(f"trem {rate:.1f}Hz {td:.2f}")
        if depth:
            rec.update(vib(rate, depth, pa0, pc0 if mode == "free" else pa0))
            desc.append(f"{mo} {rate:.1f}Hz {depth:.3f}")

    # drive
    dr = r.choices(("none", "mild", "fuzz"), (11, 5, 4))[0]
    pre, extra = PRE, {}
    if dr == "mild":
        pre, extra = r.uniform(0.12, 0.3), dict(e=r.uniform(0.02, 0.05), dcblock=True)
    elif dr == "fuzz":
        pre, extra = r.uniform(0.5, 1.2), dict(e=r.uniform(0.05, 0.1), dcblock=True)
    if dr != "none":
        desc.append(dr)

    lo, hi, rc = make(low, high, pre=pre, reads=reads, peak=1.0, **extra, **rec)
    return "keys", lo, hi, rc, " | ".join(desc)
