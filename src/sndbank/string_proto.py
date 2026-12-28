"""Plucked / struck string model (extended Karplus-Strong), Python prototype for
a second SndBank engine: previews of a guitar, a clavinet and a piano.

  python -B src/sndbank/string_proto.py      # WAVs -> src/sndbank/preview/

A string = a delay line with a loss low-pass, a fraction-of-a-sample all-pass
(tuning) and, for the piano, two more all-passes (stiffness: partials a little
sharp). Per sample only multiply / add; everything else is set up at a note on
(a C port would take it from tables). The guitar's body and the piano's
soundboard are filters on the instrument's mix, not per voice.
"""

from __future__ import annotations

import cmath
import math
import random
import struct
import wave
from pathlib import Path

SR = 44100
OUT = Path(__file__).resolve().parent / "preview"


def hz(m: float) -> float:
    return 440.0 * 2.0 ** ((m - 69) / 12.0)


def onepole(x: list, a: float) -> list:
    y, out = 0.0, []
    for v in x:
        y = (1.0 - a) * v + a * y
        out.append(y)
    return out


def phase_delay(w: float, a: float, c: float, nap: int) -> tuple:
    """(delay in samples, gain) of the loss filter and the nap stiffness all-passes at w."""
    z = cmath.exp(-1j * w)
    lp = (1.0 - a) / (1.0 - a * z)
    ap = ((c + z) / (1.0 + c * z)) ** nap
    d = -cmath.phase(lp) / w - nap * cmath.phase((c + z) / (1.0 + c * z)) / w
    return d, abs(lp * ap)


def string(f: float, exc: list, n: int, held: int, t60: float, t60_off: float,
           a: float, c: float = 0.0, nap: int = 0) -> list:
    """One string: f Hz, excitation exc, n samples, damped after held samples."""
    w = 2.0 * math.pi * f / SR
    d, g = phase_delay(w, a, c, nap)
    rest = SR / f - d
    size = int(rest - 0.1)
    frac = rest - size                       # 0.1 .. 1.1
    eta = (1.0 - frac) / (1.0 + frac)
    rho = min(0.99995, 10.0 ** (-3.0 / (f * t60)) / g)
    rho_off = min(rho, 10.0 ** (-3.0 / (f * t60_off)))
    buf = [0.0] * size
    k, lp, x1, y1 = 0, 0.0, 0.0, 0.0
    s = [0.0] * (2 * nap)
    out = [0.0] * n
    ne = len(exc)
    r = rho
    for i in range(n):
        if i == held:
            r = rho_off
        v = buf[k]
        lp = (1.0 - a) * v + a * lp
        v = lp
        for j in range(nap):                 # y = c x + x1 - c y1
            y = c * v + s[2 * j] - c * s[2 * j + 1]
            s[2 * j], s[2 * j + 1] = v, y
            v = y
        y = eta * v + x1 - eta * y1
        x1, y1 = v, y
        buf[k] = r * y + (exc[i] if i < ne else 0.0)
        out[i] = buf[k]
        k += 1
        if k == size:
            k = 0
    return out


def comb(x: list, delay: int, g: float) -> list:
    """x - g x[delay ago]: pick / hammer / pickup position."""
    return [v - g * (x[i - delay] if i >= delay else 0.0) for i, v in enumerate(x)]


def guitar(m: int, held: int, n: int, vel: float, rng: random.Random) -> list:
    """Steel-string acoustic: a picked (noise + edge) excitation near the bridge."""
    f = hz(m)
    p = int(SR / f)
    exc = [rng.uniform(-1.0, 1.0) for _ in range(p)]
    exc = onepole(exc, 0.55 - 0.25 * vel)
    mean = sum(exc) / p
    exc = comb([v - mean for v in exc] + [0.0] * p, max(1, int(0.14 * p)), 1.0)
    t60 = max(1.0, 5.0 - 0.07 * (m - 40))
    y = string(f, exc, n, held, t60, 0.25, 0.18)
    return [v * vel for v in y]


def clav(m: int, held: int, n: int, vel: float, rng: random.Random) -> list:
    """Clavinet: a narrow hard strike, a bright string, a pickup near the end."""
    f = hz(m)
    p = SR / f
    w = max(3, int(0.08 * p))
    exc = [vel * (math.sin(math.pi * i / w) + 0.25 * rng.uniform(-1.0, 1.0)) for i in range(w)]
    y = string(f, exc, n, held, max(0.8, 3.0 - 0.04 * (m - 40)), 0.06, 0.04)
    y = comb(y, max(1, int(0.11 * p)), 1.0)                  # pickup
    out, lo = [], 0.0
    for v in y:                                              # thin it, a little drive
        lo += 0.03 * (v - lo)
        x = max(-1.0, min(1.0, 1.6 * (v - lo)))
        out.append(x * (1.0 - x * x / 3.0))
    return out


def piano(m: int, held: int, n: int, vel: float, rng: random.Random) -> list:
    """Two detuned stiff strings (one below A2) hit by a felt hammer."""
    f = hz(m)
    p = SR / f
    w = max(8, int(SR * 0.001 * max(0.5, 3.2 - 0.04 * (m - 33)) * (1.35 - 0.5 * vel)))
    exc = [0.5 - 0.5 * math.cos(2.0 * math.pi * i / w) for i in range(w)]
    exc = [v + 0.04 * rng.uniform(-1.0, 1.0) * v for v in exc]
    exc = comb(exc + [0.0] * int(p), max(1, int(0.122 * p)), 1.0)
    exc = [v * vel * 6.0 / w ** 0.5 for v in exc]
    t60 = max(1.2, 11.0 - 0.13 * (m - 33))
    a = max(0.03, 0.30 - 0.004 * (m - 33))
    c = -max(0.0, 0.42 - 0.009 * (m - 33))                   # stiffness, less up high
    cents = (0.0,) if m < 45 else (-0.7, 0.9)
    y = [0.0] * n
    for d in cents:
        for i, v in enumerate(string(f * 2.0 ** (d / 1200.0), exc, n, held, t60, 0.3, a, c, 2)):
            y[i] += v / len(cents)
    return y


def body(x: list, modes: list, dry: float) -> list:
    """dry x + resonances (Hz, Q, gain): the guitar body / piano soundboard."""
    out = [dry * v for v in x]
    for f, q, g in modes:
        w = 2.0 * math.pi * f / SR
        al = math.sin(w) / (2.0 * q)
        b0, a1, a2 = al / (1 + al), -2.0 * math.cos(w) / (1 + al), (1 - al) / (1 + al)
        x1 = x2 = y1 = y2 = 0.0
        for i, v in enumerate(x):
            y = b0 * (v - x2) - a1 * y1 - a2 * y2
            x2, x1, y2, y1 = x1, v, y1, y
            out[i] += g * y
    return out


def play(voice, events: list, bpm: float, total: float) -> list:
    """events: (start beat, length beats, note, velocity)."""
    b = 60.0 / bpm * SR
    n = int(total * b)
    out = [0.0] * n
    rng = random.Random(1)
    for at, ln, m, vel in events:
        s, held = int(at * b), int(ln * b)
        for i, v in enumerate(voice(m, held, min(n - s, held + SR), vel, rng)):
            out[s + i] += v
    return out


def guitar_song() -> list:
    ev = []
    chords = [(45, 52, 57, 60, 64), (41, 48, 53, 57, 60), (48, 52, 55, 60, 64), (43, 50, 55, 59, 62)]
    for i, ch in enumerate(chords):                          # arpeggios
        for k, j in enumerate((0, 2, 3, 4, 3, 2, 3, 4)):
            ev.append((i * 4 + k * 0.5, 4 - k * 0.5, ch[j], 0.9 if k == 0 else 0.65))
    for i, ch in enumerate(chords):                          # strums
        for at, up, vel in ((0, 0, 1.0), (1, 0, 0.8), (1.5, 1, 0.55), (2.5, 1, 0.55), (3, 0, 0.8), (3.5, 1, 0.55)):
            for k, m in enumerate(reversed(ch) if up else ch):
                ev.append((16 + i * 4 + at + k * 0.03, 0.45, m, vel))
    for k, m in enumerate(chords[0]):
        ev.append((32 + k * 0.04, 4.0, m, 0.9))
    x = play(guitar, ev, 100.0, 37.0)
    return body(x, [(105, 12, 2.0), (210, 10, 1.6), (430, 6, 0.8), (2800, 1.5, 0.5)], 0.7)


def clav_song() -> list:
    ev = []
    riff = [(0, 40, 1.0), (0.5, 52, 0.6), (0.75, 40, 0.5), (1.5, 50, 0.8), (1.75, 52, 0.9),
            (2.25, 40, 0.5), (2.5, 43, 0.8), (3.0, 45, 0.9), (3.5, 46, 0.6), (3.75, 47, 0.9)]
    for bar in range(6):
        for at, m, vel in riff:
            ev.append((bar * 4 + at, 0.2, m + (5 if bar in (2, 3) else 0), vel))
        if bar >= 2:
            for at in (1.0, 3.25):
                for m in (64, 67, 71):
                    ev.append((bar * 4 + at, 0.18, m + (5 if bar in (2, 3) else 0), 0.55))
    for m in (40, 52, 64, 67, 71):
        ev.append((24, 3.0, m, 0.9))
    return play(clav, ev, 100.0, 28.0)


def piano_song() -> list:
    ev = []
    chords = [(45, 57, 60, 64), (41, 57, 60, 65), (48, 55, 60, 64), (43, 55, 59, 62)]
    for i, (bass, *ch) in enumerate(chords):                 # held chords
        ev.append((i * 2, 1.9, bass - 12 if bass > 44 else bass, 0.8))
        ev.append((i * 2, 1.9, bass, 0.7))
        ev += [(i * 2, 1.9, m, 0.7) for m in ch]
    for i, (bass, *ch) in enumerate(chords):                 # rock eighths
        for k in range(8):
            ev += [(8 + i * 4 + k * 0.5, 0.42, m + 12, 0.85 if k % 2 == 0 else 0.6) for m in ch]
        for at in (0, 2):
            ev.append((8 + i * 4 + at, 1.8, bass, 0.9))
    for k, m in enumerate((69, 72, 76, 74, 72, 69, 67, 69, 76, 81, 84, 88)):   # line
        ev.append((24 + k * 0.5, 0.6, m, 0.8))
    ev += [(30, 4.0, m, 0.85) for m in (33, 45, 57, 60, 64, 69)]
    x = play(piano, ev, 100.0, 35.0)
    return body(x, [(120, 3, 0.5), (340, 3, 0.35), (900, 2, 0.2)], 1.0)


def save(name: str, x: list) -> None:
    lp, y = 0.0, []
    for v in x:                                              # DC blocker
        lp += 0.003 * (v - lp)
        y.append(v - lp)
    g = 0.85 / max(abs(v) for v in y)
    with wave.open(str(OUT / (name + ".wav")), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(v * g * 32767)) for v in y))
    rms = math.sqrt(sum(v * v for v in y) / len(y)) * g
    print(f"{name}: {len(y) / SR:.1f} s, rms {rms:.3f}")


def check_tuning() -> None:
    """Cents off per instrument, by autocorrelation of one note."""
    for fn in (guitar, clav, piano):
        res = []
        for m in (40, 52, 64, 76, 88):
            x = fn(m, SR, 12000, 0.8, random.Random(2))[4000:]
            p = SR / hz(m)
            span = len(x) - int(p * 1.1) - 2

            def ac(lag):
                return sum(x[i] * x[i + lag] for i in range(span))

            lags = range(max(2, int(p * 0.94)), int(p * 1.06) + 2)
            vals = {lg: ac(lg) for lg in lags}
            best = max(vals, key=vals.get)
            l, c, r = ac(best - 1), ac(best), ac(best + 1)
            per = best + 0.5 * (l - r) / (l - 2 * c + r)
            res.append(f"{m}: {1200 * math.log2(p / per):+.0f}")
        print(f"{fn.__name__} cents off  " + "  ".join(res))


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    check_tuning()
    save("string_Guitar", guitar_song())
    save("string_Clav", clav_song())
    save("string_Piano", piano_song())
