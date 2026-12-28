"""More string sounds: a second clavinet, overdriven guitar, harpsichord, harp,
banjo. Previews only.

  python -B src/sndbank/string_more.py      # WAVs -> src/sndbank/preview/
"""

from __future__ import annotations

import array
import math
import wave

import string_proto as sp
from string_proto import SR, body, comb, hz, play, string
from string_vars import CHORDS, GTR, arp_events, voice

VARS = {
    "str_Harpsi": dict(GTR, t60=3.5, a=0.03, soft=0.05, pos=0.07, pick=0.09, click=0.8, off=0.07, dk=0.04),
    "str_Harp": dict(GTR, t60=4.5, a=0.22, soft=0.80, pos=0.47, pick=0.0, off=1.2),
    "str_Banjo": dict(GTR, t60=1.1, a=0.06, soft=0.20, pos=0.08, pick=0.0, click=0.3),
}
LEAD = dict(GTR, t60=9.0, a=0.14, soft=0.45, pos=0.13, pick=0.0, off=0.12, dk=0.03)


def clav2(m: int, held: int, n: int, vel: float, rng) -> list:
    """The clavinet with the other pickup: rounder, woodier, less bite."""
    per = SR / hz(m)
    w = max(3, int(0.16 * per))
    exc = [vel * (math.sin(math.pi * i / w) + 0.1 * rng.uniform(-1.0, 1.0)) for i in range(w)]
    y = string(hz(m), exc, n, held, max(0.8, 2.6 - 0.04 * (m - 40)), 0.06, 0.16)
    y = comb(y, max(1, int(0.33 * per)), 1.0)
    out, lo = [], 0.0
    for v in y:
        lo += 0.012 * (v - lo)
        x = max(-1.0, min(1.0, 1.1 * (v - lo)))
        out.append(x * (1.0 - x * x / 3.0))
    return out


def amp(x: list, gain: float) -> list:
    """An overdriven amp on the sum: low cut, clip, speaker (3.5 kHz)."""
    pk = max(map(abs, x))
    lo, y = 0.0, []
    for v in x:
        v /= pk
        lo += 0.03 * (v - lo)
        d = max(-1.0, min(1.0, gain * (v - lo) + 0.12)) - 0.12      # a little uneven
        y.append(d - d * d * d / 3.0)
    w = 2.0 * math.pi * 3500.0 / SR
    al, c = math.sin(w) / (2.0 * 0.9), math.cos(w)
    b0, a1, a2 = (1 - c) / 2 / (1 + al), -2 * c / (1 + al), (1 - al) / (1 + al)
    x1 = x2 = y1 = y2 = lo = 0.0
    out = []
    for v in y:
        o = b0 * (v + 2 * x1 + x2) - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, o
        lo += 0.012 * (o - lo)
        out.append(o - lo)
    return out


def drive_events() -> list:
    """Power chords, palm-short and held, then a lead line."""
    ev = []
    for bar, root in enumerate((40, 43, 45, 40)):
        for at, ln in ((0, 1.4), (1.5, 0.4), (2.0, 0.4), (2.5, 1.4)):
            ev += [(bar * 4 + at, ln, m, 0.8) for m in (root, root + 7, root + 12)]
    for at, ln, m in ((0, 0.5, 64), (0.5, 0.5, 67), (1, 1.5, 69), (2.5, 0.5, 67), (3, 1, 64),
                      (4, 0.5, 62), (4.5, 0.5, 64), (5, 3, 71), (8, 1, 76), (9, 1, 74),
                      (10, 0.5, 71), (10.5, 0.5, 69), (11, 3, 64)):
        ev.append((16 + at, ln, m, 0.9))
    ev += [(30, 5.0, m, 0.9) for m in (40, 47, 52)]
    return ev


def save_level(name: str, x: list, rms: float = 0.09) -> None:
    lp, y = 0.0, []
    for v in x:
        lp += 0.003 * (v - lp)
        y.append(v - lp)
    g = rms / math.sqrt(sum(v * v for v in y) / len(y))
    g = min(g, 0.95 / max(map(abs, y)))
    with wave.open(str(sp.OUT / (name + ".wav")), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(array.array("h", (int(v * g * 32767) for v in y)).tobytes())
    print(name, "rms %.3f" % (g * math.sqrt(sum(v * v for v in y) / len(y))))


if __name__ == "__main__":
    sp.OUT.mkdir(parents=True, exist_ok=True)
    for name, p in VARS.items():
        x = play(voice(p), arp_events(), 100.0, 37.0)
        if name == "str_Banjo":
            x = body(x, [(280, 6, 1.0), (650, 5, 0.9), (1900, 3, 0.8)], 0.6)
        if name == "str_Harp":
            x = body(x, [(180, 4, 0.5), (500, 3, 0.3)], 1.0)
        save_level(name, x)
    for name, gain in (("str_Crunch", 3.0), ("str_Overdrive", 12.0)):
        save_level(name, amp(play(voice(LEAD), drive_events(), 100.0, 36.0), gain))
    first = sp.clav
    for name, fn in (("str_Clav1", first), ("str_Clav2", clav2)):    # the same riff
        sp.clav = fn
        save_level(name, sp.clav_song())
