"""Sound candidates by category: each of the 8 archetypes has its own recipe
ranges, so the sounds differ in role and kind, not only in colour (the pure
random generator of synths.py clustered in the middle). Uses the engine's
model-only extensions too (engine.py EXTRA: pitch envelope, FM, ring mod,
noise) through newvoices.py's builders.

  sub     sub basses: 1-2 octaves down (pa 0.25 / 0.5), sine + drop, FM, tri, soft saw
  pluck   plucked / struck strings: a table whose upper part decays (filter
          envelope), optional pitch snap and noise tick
  bell    mallets, bells, glass, metal: inharmonic partials allowed (2.76, 5.4,
          8.9 ...) on a fast-decaying second table; FM and ring-mod bells; up to
          2 octaves up
  pad     supersaw (same table twice, detune ~1.005), PWM (the second copy
          subtracted at a slowly beating detune), FM pad with a detuned modulator
  stab    short chords: detuned saws, FM brass, pulses, drive
  lead    solos: vibrato, pitch scoop, optional detune, octave up
  blip    zaps and blips: a big pitch envelope, 1-2 octaves up
  chiff   a tone with a click / breath at the start: noise burst or a
          high-ratio table on a very fast decay

arch(cat, i) is deterministic: (role, LOW, HIGH, REC, description).
"""

from __future__ import annotations

import random

from atoms import FREE, PRE, R, make, vib
from engine import TSC_PEAK, TSO_PEAK, _peak
from inst_lib import coef, rise
from newvoices import ORGAN, SAW, SIN, TRI, fm, noise_rec, pluck, ring, ringmod, swell
from synths import FAMILIES, LOW_TERMS, _cap, _norm

INHARM = (1.59, 2.76, 3.93, 4.07, 5.4, 6.7, 8.9)
CATS = ("sub", "pluck", "bell", "pad", "stab", "lead", "blip", "chiff")


def _fit(terms, units):
    """Shrink the largest term until it fits an int16 once the table's peak is
    scaled to units (cancelling terms can peak below their largest one)."""
    terms = list(terms)
    while terms and max(abs(t[1]) for t in terms) * units / _peak(terms) > 32000.0:
        k = max(range(len(terms)), key=lambda j: abs(terms[j][1]))
        terms[k] = (terms[k][0], terms[k][1] * 0.95, terms[k][2])
    return terms


def _add(low, high, rec, pre=PRE, **extra):
    """make() for added tables: post undoes the sum of the reads' gains."""
    low, high = _fit(low, TSO_PEAK), _fit(high, TSC_PEAK)
    reads = 1.0 + sum(abs(rec.get(k, 0.0)) for k in ("r2", "q2", "b2", "b3", "c0", "c1"))
    return make(low, high, pre=pre, reads=reads, peak=1.0, **rec, **extra)


def _atom(r, fams=FAMILIES, n=LOW_TERMS):
    name, t = r.choice(fams)(r)
    return name, _norm(_cap(t, n))


def _negate(terms):
    return [(h, -a, k) for h, a, k in terms]


def _drive(r, p):
    """(pre, extra) for a drive probability p: mild or fuzz."""
    if r.random() >= p:
        return PRE, {}
    if r.random() < 0.5:
        return r.uniform(0.12, 0.3), dict(e=r.uniform(0.02, 0.05), dcblock=True)
    return r.uniform(0.5, 1.0), dict(e=r.uniform(0.05, 0.1), dcblock=True)


# ------------------------------------------------------------------ categories

def sub(r):
    pa = r.choice((0.25, 0.25, 0.5))
    kind = r.choice(("drop", "drop", "fm", "tri", "soft"))
    if kind == "drop":
        low = SIN + ([(2, r.uniform(0.1, 0.4), "sin")] if r.random() < 0.6 else [])
        pe, ms = r.uniform(1.0, 3.0), r.uniform(60, 200)
        env = pluck(r.uniform(400, 1400), r.uniform(0.8, 3.0), r.uniform(40, 120))
        lo, hi, rc = make(low, [], pre=PRE, pa=R(pa), pc=R(pa), pe=pe, bp0=1.0, bdec=coef(ms), **env)
        return "keys", lo, hi, rc, f"sub drop pa{pa:g} pe{pe:.1f}/{ms:.0f}ms"
    if kind == "fm":
        ratio, beta = r.choice((1.0, 1.0, 2.0)), r.uniform(1.0, 3.0)
        env = r.choice((pluck(r.uniform(400, 900), 1.0, 60.0), swell(8.0, 60.0)))
        _, lo, hi, rc, d = fm(ratio, beta, env, keep=0.2, decay=r.uniform(100, 400), pa=pa)
        return "keys", lo, hi, rc, f"{d} pa{pa:g}"
    if kind == "tri":
        pre, extra = _drive(r, 0.5)
        lo, hi, rc = _add(TRI, [], dict(pluck(r.uniform(500, 1500), 1.5, 80.0), pa=R(pa), pc=R(pa)), pre, **extra)
        return "keys", lo, hi, rc, f"tri sub pa{pa:g}" + (" driven" if extra else "")
    k = r.randint(2, 3)                         # a soft saw: few harmonics + a filter-like decay
    atom = [(n, 1.0 / n, "sin") for n in range(1, 9)]
    low, high = [t for t in atom if t[0] <= k], [t for t in atom if t[0] > k]
    rec = dict(pluck(r.uniform(300, 900), 1.0, 60.0), pa=R(pa), pc=R(pa), r2=r.uniform(0.0, 0.2),
               b2=r.uniform(0.8, 1.6), bp0=1.0, bdec=coef(r.uniform(60, 250)))
    lo, hi, rc = _add(low, high, rec)
    return "keys", lo, hi, rc, f"soft saw sub <= {k} pa{pa:g}"


def pluckc(r):
    fname, atom = _atom(r)
    k = r.randint(1, 3)
    low = [t for t in atom if t[0] <= k] or atom[:1]
    high = [t for t in atom if t[0] > k]
    if not high:
        high = [t for t in atom if t[0] > 1] or atom
    pa = r.choice((1.0, 1.0, 2.0))
    ms = r.uniform(40, 500)
    rec = dict(pluck(r.uniform(150, 1400), r.uniform(0.5, 2.0), r.uniform(40, 200)), pa=R(pa), pc=R(pa),
               r2=r.uniform(0.0, 0.15), b2=r.uniform(0.8, 1.6), bp0=1.0, bdec=coef(ms))
    desc = [f"pluck {fname} <={k}", f"filter {ms:.0f}ms", f"pa{pa:g}"]
    if r.random() < 0.3:
        pe = r.uniform(0.1, 0.5)
        rec.update(pe=pe)
        desc.append(f"snap {pe:.2f}")
    if r.random() < 0.3:
        hz = r.uniform(2000, 7000)
        n = noise_rec(0.0, hz, r.choice(("lp", "hp")), burst=r.uniform(0.3, 1.0), burst_ms=ms)
        rec.update(n)
        desc.append(f"tick {hz:.0f}Hz")
    lo, hi, rc = _add(low, high, rec)
    return "keys", lo, hi, rc, " | ".join(desc)


def bell(r):
    pa = r.choice((1.0, 2.0, 2.0, 4.0))
    kind = r.choice(("add", "add", "fm", "ring"))
    ratio = r.choice(INHARM)
    d = r.uniform(1200, 5000)
    env = ring(d, r.uniform(500, 2500))
    if kind == "add":
        low = r.choice((SIN, SIN, ORGAN[:2], TRI))
        rec = dict(env, **FREE, pa=R(pa), pc=R(pa * ratio), r2=r.uniform(0.05, 0.3), b2=r.uniform(0.6, 1.2),
                   bp0=1.0, bdec=coef(r.uniform(30, 400)))
        lo, hi, rc = _add(low, SIN, rec)
        return "keys", lo, hi, rc, f"bell add x{ratio:g} pa{pa:g} ring {d:.0f}"
    if kind == "fm":
        _, lo, hi, rc, dd = fm(ratio, r.uniform(2.0, 5.0), env, keep=r.uniform(0.0, 0.3),
                               decay=r.uniform(300, 2500), free=True, pa=pa)
        return "keys", lo, hi, rc, f"{dd} pa{pa:g}"
    _, lo, hi, rc, dd = ringmod(SIN, SIN, ratio, 0.0, env)
    rc.update(pa=R(pa), pc=R(pa * ratio))
    return "keys", lo, hi, rc, f"{dd} pa{pa:g}"


def pad(r):
    kind = r.choice(("super", "pwm", "pwm", "fm"))
    n = r.randint(6, 12)
    atom = [(h, h ** -r.uniform(0.7, 1.2), "sin") for h in range(1, n + 1)]
    env = swell(r.uniform(150, 600), r.uniform(300, 1200))
    if kind == "super":
        x = 1.0 + r.choice((-1, 1)) * r.uniform(0.003, 0.012)
        rec = dict(env, **FREE, pa=R(1.0), pc=R(x), r2=r.uniform(0.7, 1.0))
        lo, hi, rc = _add(atom, atom, rec)
        return "keys", lo, hi, rc, f"supersaw x{x:.4f}"
    if kind == "pwm":
        x = 1.0 + r.uniform(0.0005, 0.003)
        rec = dict(env, **FREE, pa=R(1.0), pc=R(x), r2=1.0)
        lo, hi, rc = _add(atom, _negate(atom), rec)
        return "keys", lo, hi, rc, f"pwm x{x:.4f} (beat {220 * (x - 1):.2f} Hz at A3)"
    x = 2.0 + r.uniform(0.001, 0.008)
    _, lo, hi, rc, d = fm(x, r.uniform(1.0, 2.5), env, free=True)
    return "keys", lo, hi, rc, f"fm pad x{x:.4f}"


def stab(r):
    kind = r.choice(("super", "fm", "pulse"))
    env = pluck(r.uniform(80, 300), r.uniform(1.0, 4.0), r.uniform(15, 40))
    pre, extra = _drive(r, 0.4)
    if kind == "fm":
        ratio, beta = r.choice((1.0, 2.0, 3.0)), r.uniform(2.0, 4.0)
        _, lo, hi, rc, d = fm(ratio, beta, env, keep=0.2, decay=r.uniform(60, 250))
        return "keys", lo, hi, rc, f"stab {d}"
    fname, atom = _atom(r, (FAMILIES[3], FAMILIES[7], FAMILIES[8]), 8)
    if kind == "super":
        x = 1.0 + r.choice((-1, 1)) * r.uniform(0.004, 0.01)
        rec = dict(env, **FREE, pa=R(1.0), pc=R(x), r2=r.uniform(0.7, 1.0))
        lo, hi, rc = _add(atom, atom, rec, pre, **extra)
        return "keys", lo, hi, rc, f"stab super {fname} x{x:.4f}"
    rec = dict(env, pa=R(1.0), pc=R(1.0))
    lo, hi, rc = _add(atom, [], rec, pre, **extra)
    return "keys", lo, hi, rc, f"stab {fname}" + (" driven" if extra else "")


def lead(r):
    fname, atom = _atom(r, (FAMILIES[3], FAMILIES[4], FAMILIES[5], FAMILIES[7]), 8)
    pa = r.choice((1.0, 1.0, 2.0))
    env = swell(r.uniform(3, 12), r.uniform(50, 150))
    rec = dict(env)
    desc = [f"lead {fname}", f"pa{pa:g}"]
    low, high, pc = atom, [], pa
    if r.random() < 0.35:
        x = pa * (1.0 + r.choice((-1, 1)) * r.uniform(0.003, 0.01))
        low, high, pc = atom, atom, x
        rec.update(FREE, r2=r.uniform(0.6, 1.0))
        desc.append(f"detune x{x / pa:.4f}")
    rate, depth = r.uniform(4.5, 6.5), r.uniform(0.004, 0.012)
    rec.update(vib(rate, depth, pa, pc))
    desc.append(f"vib {rate:.1f}Hz {depth:.3f}")
    if r.random() < 0.5:
        pe, ms = -r.uniform(0.05, 0.3), r.uniform(50, 150)
        rec.update(pe=pe, bp0=1.0, bdec=coef(ms))
        desc.append(f"scoop {pe:.2f}/{ms:.0f}ms")
    lo, hi, rc = _add(low, high, rec)
    return "keys", lo, hi, rc, " | ".join(desc)


def blip(r):
    low = r.choice((SIN, TRI, SAW[:4]))
    pa = r.choice((1.0, 2.0, 2.0, 4.0))
    pe = r.choice((1, -1)) * r.uniform(0.4, 1.0) * (4.0 if r.random() < 0.5 else 1.0)
    if pe < -0.9:
        pe = -0.9
    pe = min(pe, 6.0 / pa)
    ms = r.uniform(25, 120)
    env = pluck(r.uniform(80, 500), r.uniform(0.5, 2.0), r.uniform(20, 80))
    lo, hi, rc = _add(low, [], dict(env, pa=R(pa), pc=R(pa), pe=pe, bp0=1.0, bdec=coef(ms)))
    return "keys", lo, hi, rc, f"blip pa{pa:g} pe{pe:+.2f}/{ms:.0f}ms"


def chiff(r):
    tone = r.choice((ORGAN, SIN + [(2, 0.25, "cos")], SIN + [(3, 0.3, "sin")], TRI))
    env = r.choice((organ_env(r), pluck(r.uniform(300, 900), 1.0, 60.0)))
    ms = r.uniform(15, 80)
    if r.random() < 0.6:
        hz = r.uniform(1500, 6000)
        kind = r.choice(("lp", "hp"))
        rec = dict(env, pa=R(1.0), pc=R(1.0))
        rec.update(noise_rec(r.uniform(0.0, 0.3), hz, kind, burst=r.uniform(1.0, 2.5), burst_ms=ms))
        lo, hi, rc = _add(tone, [], rec)
        return "keys", lo, hi, rc, f"chiff noise {kind} {hz:.0f}Hz {ms:.0f}ms"
    x = r.choice((4.0, 5.0, 6.0, 8.0, 9.0, 2.76, 5.4))
    rec = dict(env, **FREE, pa=R(1.0), pc=R(x), r2=0.0, b2=r.uniform(1.0, 2.0), bp0=1.0, bdec=coef(ms))
    lo, hi, rc = _add(tone, SIN, rec)
    return "keys", lo, hi, rc, f"chiff partial x{x:g} {ms:.0f}ms"


def organ_env(r):
    return dict(att=rise(r.uniform(3, 8)), rel=coef(r.uniform(40, 90)))


BUILD = dict(sub=sub, pluck=pluckc, bell=bell, pad=pad, stab=stab, lead=lead, blip=blip, chiff=chiff)


def arch(cat: str, i: int) -> tuple:
    """(role, LOW, HIGH, REC, description) of candidate i of a category."""
    return BUILD[cat](random.Random(f"{cat}-{i}"))
