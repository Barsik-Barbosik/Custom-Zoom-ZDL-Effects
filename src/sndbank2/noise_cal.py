"""Calibrate the noise and transient levels of the GM sounds (instruments/gm.py)
against their own tones, writing instruments/noise_cal.json (factors on n0 /
n1 / tg).

    python -B noise_cal.py

One note (A3, velocity .8) per sound, the tone alone vs with one noise part:
  bed    the steady breath noise (n0) vs the tone's RMS 0.3-0.6 s
  burst  the noise burst (n1) vs the tone's RMS in the first 60 ms
  shot   the transient one-shot (tg) vs the tone's RMS in the first 60 ms
Targets are in dB below the tone (TARGET_*): a breath bed around -35 dB, a
chiff -12 dB, one-shots by kind.
"""
from __future__ import annotations

import json
import math
import sys
import types
from multiprocessing import Pool
from pathlib import Path

HERE = Path(__file__).resolve().parent
SNDBANK = HERE.parent / "sndbank"                # instruments/: engine.py, inst_lib.py
for _d in (HERE, HERE / "instruments", SNDBANK, SNDBANK / "instruments"):
    if str(_d) not in sys.path:
        sys.path.insert(0, str(_d))
from engine import Instrument  # noqa: E402
from gm import GM, PROGRAMS, gm_mod  # noqa: E402
from inst_lib import SR, Voice  # noqa: E402
from transients import ID  # noqa: E402

OUT = HERE / "instruments" / "noise_cal.json"
BED = {65: -34, 66: -34, 67: -34, 68: -40, 73: -34, 74: -34, 75: -34, 53: -38, 54: -38, 92: -38,
       41: -40, 42: -40, 43: -40, 44: -40, 111: -36}
BED_DEFAULT = -36
BURST = {73: -12, 74: -12, 75: -12}
BURST_DEFAULT = -14
SHOT = {"hammer": -8, "pick": -8, "bow": -14, "chiff": -15, "mallet": -9, "click": -12,
        "lip": -14, "fret": -10, "stick": -8, "ting": -10}


def render(m, kill):
    rec = dict(m.REC)
    for k in kill:
        rec[k] = 0.0
    mm = types.SimpleNamespace(**m.__dict__)
    mm.REC = rec
    inst = Instrument(mm)
    v = Voice()
    v.trigger(220.0, int(0.7 * SR), 0.8)
    out = []
    for _ in range(int(0.9 * SR)):
        out.append(inst.render(v))
        v.gate -= 1
    return out


def rms(x, a, b):
    seg = x[int(a * SR):int(b * SR)]
    return math.sqrt(sum(s * s for s in seg) / len(seg))


def extra(x, clean, a, b):
    return math.sqrt(max(0.0, rms(x, a, b) ** 2 - rms(clean, a, b) ** 2))


def job(n):
    m = gm_mod(n)
    r = m.REC
    if not (r.get("n0") or r.get("n1") or r.get("tg")):
        return n, None
    clean = render(m, ("n0", "n1", "tg"))
    ts, ta = rms(clean, .3, .6), rms(clean, 0, .06)
    res = {}
    if r.get("n0"):
        e = extra(render(m, ("n1", "tg")), clean, .3, .6)
        if e > 1e-9 and ts > 1e-9:
            res["bed"] = ts * 10 ** (BED.get(n, BED_DEFAULT) / 20.0) / e
    if r.get("n1"):
        e = extra(render(m, ("n0", "tg")), clean, 0, .06)
        if e > 1e-9 and ta > 1e-9:
            res["burst"] = ta * 10 ** (BURST.get(n, BURST_DEFAULT) / 20.0) / e
    if r.get("tg"):
        name = next(k for k, v in ID.items() if v == r["tr"])
        e = extra(render(m, ("n0", "n1")), clean, 0, .06)
        if e > 1e-9 and ta > 1e-9:
            res["shot"] = ta * 10 ** (SHOT[name] / 20.0) / e
    return n, {k: round(v, 4) for k, v in res.items()}


def main() -> None:
    old = OUT.exists()
    if old:
        OUT.unlink()                    # measure from the uncalibrated levels
    with Pool() as pool:
        rows = pool.map(job, PROGRAMS)
    cal = {str(n): r for n, r in rows if r}
    OUT.write_text(json.dumps(cal, indent=0, sort_keys=True))
    for n, r in rows:
        if r:
            print(f"{n:3d} {GM[n - 1][1]:28s} " + "  ".join(f"{k} x{v:.3f}" for k, v in r.items()))


if __name__ == "__main__":
    main()
