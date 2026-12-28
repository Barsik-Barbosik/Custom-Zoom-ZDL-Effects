"""Variations of the string model (bass, guitar): one voice function driven by
a parameter set, so a C port is a table row. Previews only.

  python -B src/sndbank/string_vars.py      # WAVs -> src/sndbank/preview/
"""

from __future__ import annotations

import math
import random
import sys
from pathlib import Path

import string_proto as sp
from string_proto import SR, body, comb, hz, onepole, play, save, string

# t60: seconds at E1 (bass) / E2 (guitar), less per semitone up (dk); off: damped;
# a: string loss low-pass (higher = darker); soft: excitation low-pass;
# pos: pluck position; pick: pickup position (0 = none); click: a hard strike
# mixed in; fret: the string is limited here (buzz); drive: output clip
BASS = dict(low=28, dk=0.05, off=0.09, click=0.0, fret=0.0, drive=0.0, body=False)
GTR = dict(low=40, dk=0.06, off=0.2, click=0.0, fret=0.0, drive=0.0, body=False)
VARS = {
    "bass_Finger": dict(BASS, t60=4.0, a=0.35, soft=0.85, pos=0.27, pick=0.22),
    "bass_Picked": dict(BASS, t60=4.0, a=0.16, soft=0.45, pos=0.11, pick=0.14, click=0.25, drive=1.3),
    "bass_Muted": dict(BASS, t60=0.7, a=0.50, soft=0.75, pos=0.13, pick=0.16, click=0.15),
    "bass_Slap": dict(BASS, t60=3.0, a=0.07, soft=0.15, pos=0.07, pick=0.10, click=0.9, fret=0.45, drive=1.5),
    "gtr_Nylon": dict(GTR, t60=3.0, a=0.34, soft=0.78, pos=0.24, pick=0.0, body=True),
    "gtr_PalmMute": dict(GTR, t60=0.45, a=0.42, soft=0.40, pos=0.10, pick=0.13, off=0.05, drive=2.2),
    "gtr_Clean": dict(GTR, t60=5.0, a=0.13, soft=0.35, pos=0.14, pick=0.19),
}


def voice(p: dict):
    def v(m: int, held: int, n: int, vel: float, rng: random.Random) -> list:
        f = hz(m)
        per = int(SR / f)
        exc = onepole([rng.uniform(-1.0, 1.0) for _ in range(per)], p["soft"])
        pk = max(abs(x) for x in exc)
        exc = [x / pk * 0.8 for x in exc]
        w = max(3, int(0.06 * per))
        for i in range(w):
            exc[i] += p["click"] * math.sin(math.pi * i / w) * 2.0
        exc = comb(exc + [0.0] * per, max(1, int(p["pos"] * per)), 1.0)
        t60 = max(0.3, p["t60"] * (1.0 - p["dk"] * 0.2 * (m - p["low"])))
        y = string(f, [x * vel for x in exc], n, held, t60, p["off"], p["a"])
        pk = max(map(abs, y[:4 * per]))     # a set level into the frets / drive (C: a gain per row)
        y = [x * 0.8 * vel / pk for x in y]
        if p["fret"]:                       # the string hits the frets while it swings wide
            fr = p["fret"]
            y = [x if abs(x) < fr else math.copysign(fr + 0.25 * (abs(x) - fr), x) for x in y]
        if p["pick"]:
            y = comb(y, max(1, int(p["pick"] * per)), 1.0)
        if p["drive"]:
            out = []
            for x in y:
                x = max(-1.0, min(1.0, p["drive"] * x))
                out.append(x * (1.0 - x * x / 3.0))
            y = out
        return y
    return v


def bass_events() -> list:
    """A rock line in E / A / D, then held notes and an octave figure."""
    ev = []
    for bar, root in enumerate((28, 28, 33, 35)):
        for k, off in enumerate((0, 0, 12, 0, 0, 10, 7, 5)):
            ev.append((bar * 4 + k * 0.5, 0.45, root + off, 0.95 if k % 4 == 0 else 0.7))
    for i, m in enumerate((28, 31, 33, 38)):                 # long notes
        ev.append((16 + i * 2, 1.9, m, 0.9))
    for bar in range(2):                                     # syncopated octaves
        for at, ln, m in ((0, 0.3, 33), (0.75, 0.2, 45), (1.5, 0.3, 33), (2.0, 0.2, 45),
                          (2.5, 0.4, 36), (3.0, 0.3, 38), (3.5, 0.4, 40)):
            ev.append((24 + bar * 4 + at, ln, m, 0.85))
    ev.append((32, 3.0, 28, 1.0))
    return ev


CHORDS = [(45, 52, 57, 60, 64), (41, 48, 53, 57, 60), (48, 52, 55, 60, 64), (43, 50, 55, 59, 62)]


def arp_events() -> list:
    ev = []
    for i, ch in enumerate(CHORDS):
        for k, j in enumerate((0, 2, 3, 4, 3, 2, 3, 4)):
            ev.append((i * 4 + k * 0.5, 4 - k * 0.5, ch[j], 0.9 if k == 0 else 0.65))
    for i, ch in enumerate(CHORDS):
        for at, vel in ((0, 1.0), (1, 0.8), (1.5, 0.6), (2.5, 0.6), (3, 0.8), (3.5, 0.6)):
            ev += [(16 + i * 4 + at + k * 0.03, 0.45, m, vel) for k, m in enumerate(ch)]
    ev += [(32 + k * 0.04, 4.0, m, 0.9) for k, m in enumerate(CHORDS[0])]
    return ev


def mute_events() -> list:
    """Eighth-note power chords, then the low string alone."""
    ev = []
    for bar, root in enumerate((40, 40, 45, 43, 40, 40, 45, 47)):
        for k in range(8):
            vel = 1.0 if k in (0, 3, 6) else 0.65
            ev.append((bar * 4 + k * 0.5, 0.4, root, vel))
            ev.append((bar * 4 + k * 0.5, 0.4, root + 7, vel))
    ev += [(32, 3.0, 40, 1.0), (32, 3.0, 47, 1.0), (32, 3.0, 52, 1.0)]
    return ev


def pbs_old() -> list:
    """The current precision bass (wavetable engine) on the same line."""
    here = Path(__file__).resolve().parent
    sys.path[:0] = [str(here), str(here / "instruments")]
    import engine
    import sets
    from inst_lib import Voice
    inst = engine.Instrument(sets.load("FgB"))
    b = 60.0 / 100.0 * SR
    out = [0.0] * int(37.0 * b)
    for at, ln, m, _vel in bass_events():
        v = Voice()
        v.trigger(hz(m), int(ln * b))
        s = int(at * b)
        for i in range(min(len(out) - s, int(ln * b) + SR // 4)):
            out[s + i] += inst.render(v)
            v.gate -= 1
    return out


if __name__ == "__main__":
    sp.OUT.mkdir(parents=True, exist_ok=True)
    for name, p in VARS.items():
        fn = voice(p)
        cents = []
        for m in (p["low"], p["low"] + 12, p["low"] + 24):
            x = fn(m, SR, 12000, 0.9, random.Random(2))[2000:]
            per = SR / hz(m)
            span = len(x) - int(per * 1.1) - 2
            ac = {lg: sum(x[i] * x[i + lg] for i in range(span))
                  for lg in range(int(per * 0.94), int(per * 1.06) + 2)}
            b = max(ac, key=ac.get)
            l, c, r = ac.get(b - 1, ac[b]), ac[b], ac.get(b + 1, ac[b])
            best = b + (0.5 * (l - r) / (l - 2 * c + r) if l - 2 * c + r else 0.0)
            cents.append(1200 * math.log2(per / best))
        print(name, "cents off", " ".join(f"{c:+.0f}" for c in cents))
        ev = bass_events() if name.startswith("bass") else mute_events() if "Mute" in name else arp_events()
        x = play(fn, ev, 100.0, 37.0)
        if p["body"]:
            x = body(x, [(105, 12, 2.0), (210, 10, 1.6), (430, 6, 0.8), (2800, 1.5, 0.5)], 0.7)
        save(name, x)
    save("bass_PBs_old", pbs_old())
