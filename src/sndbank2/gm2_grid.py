"""Render the 100 SndBank 2 sounds (instruments/gm.py gm_mod: velocity, key-follow,
mid band, register tables, transient one-shots) on a phrase with velocities
and a wide register run.

    python -B gm2_grid.py            all -> preview/gm2/<nnn>_<name>.wav + index.txt
    python -B gm2_grid.py 5 13 ...   these GM programs only
    python -B gm2_grid.py --out gm3 65 66 ...   into preview/gm3

Phrase (100 BPM, 64 steps): Am held (vel .9); F stabs (1.0 .5 .8 .4 .9); a C
arpeggio with velocities rising and falling; a run from A1 to C6 (low notes
play the low register's tables, high notes the upper register's).
Each file has the same RMS (peak limited).
"""
from __future__ import annotations

import math
import struct
import sys
import wave
from multiprocessing import Pool
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "preview" / "gm2"       # --out NAME: preview/NAME
SNDBANK = HERE.parent / "sndbank"                # instruments/: engine.py, inst_lib.py
for _d in (HERE, HERE / "instruments", SNDBANK, SNDBANK / "instruments"):
    if str(_d) not in sys.path:
        sys.path.insert(0, str(_d))
from atom_grid import FREQ, NSTEPS, STEP, TAIL  # noqa: E402
from engine import Instrument  # noqa: E402
from gm import GM, PROGRAMS, gm_mod  # noqa: E402
from inst_lib import SR, Voice  # noqa: E402

# (step, MIDI notes, length in steps, velocity); 3 notes = a chord, 1 note = the next voice in turn
PHRASE = ([(0, (57, 60, 64), 15, .9)]
          + [(16 + s, (57, 60, 65), 2, v) for s, v in zip((0, 4, 8, 10, 12), (1.0, .5, .8, .4, .9))]
          + [(32 + 2 * i, (n,), 3, v) for i, (n, v) in enumerate(
              zip((60, 64, 67, 72, 67, 64, 60, 64), (.5, .7, .9, 1.0, .8, .6, .4, .7)))]
          + [(48 + 2 * i, (n,), 2, .8) for i, n in enumerate((33, 45, 57, 64, 72, 81, 84, 72))])


def play(inst) -> list:
    voices = [Voice() for _ in range(3)]
    at = {}
    for st, notes, ln, vel in PHRASE:
        at.setdefault(st, []).append((notes, ln, vel))
    out, rr = [], 0
    for step in range(NSTEPS + (TAIL + STEP - 1) // STEP):
        for notes, ln, vel in at.get(step, ()):
            if len(notes) == 3:
                for v, n in zip(voices, notes):
                    v.trigger(FREQ[n], ln * STEP - STEP // 4, vel)
            else:
                voices[rr % 3].trigger(FREQ[notes[0]], ln * STEP - STEP // 4, vel)
                rr += 1
        for _ in range(STEP):
            s = 0.0
            for v in voices:
                s += inst.render(v)
                v.gate -= 1
            out.append(s)
    return out


def slug(n: int) -> str:
    return f"{n:03d}_" + "".join(c if c.isalnum() else "_" for c in GM[n - 1][1].lower()).strip("_")


def job(a: tuple) -> str:
    n, out = a
    m = gm_mod(n)
    x = play(Instrument(m))
    rms = math.sqrt(sum(s * s for s in x) / len(x)) or 1.0
    peak = max(abs(s) for s in x) or 1.0
    if peak != peak or peak > 1e6:
        return f"{slug(n)} BROKEN (peak {peak})"
    g = min(0.12 / rms, 0.9 / peak)
    with wave.open(str(out / f"{slug(n)}.wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s * g)) * 32767)) for s in x))
    r = m.REC
    feat = []
    if m.MID:
        feat.append("mid")
    if hasattr(m, "LOW2"):
        feat.append("reg")
    if r.get("tg"):
        feat.append("tr")
    return f"{n:3d} {m.name:44s} rms {rms:.3f}  peak {peak:.3f}  {' '.join(feat)}"


def main() -> None:
    global OUT
    argv = sys.argv[1:]
    if argv[:1] == ["--out"]:
        OUT = HERE / "preview" / argv[1]
        argv = argv[2:]
    OUT.mkdir(parents=True, exist_ok=True)
    args = [int(a) for a in argv]
    want = args or list(PROGRAMS)
    with Pool() as pool:
        lines = pool.map(job, [(n, OUT) for n in want])
    print("\n".join(lines))
    if not args:
        (OUT / "index.txt").write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
