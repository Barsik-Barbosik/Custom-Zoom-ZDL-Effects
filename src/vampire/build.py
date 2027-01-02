#!/usr/bin/env python3
"""Build Vampire.ZDL (in development, SFX 517).

Usage:
  python -B build.py --out P                    # P = .../VAMPIRE.ZDL
  python -B build.py --bench AMP CAB [CAB ...] --out P  # emulator build, the files as tables (Amp 1, Cab 1, 2 ..)
  options: --nop, --pass (first test builds), --probe (load meter, knobs Mean and Worst), --noguard (loads at power-on: emulator only)
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
sys.path.insert(0, str(PROJECT / "build"))

from screen_image import Canvas  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402

FXID = 517
# Without these the compiler cannot pipeline the network's main loops (3x the cycles).
FLAGS = ["--fp_mode=strict", "--fp_reassoc=off"]
KNOB_SLOTS = [(1, 0), (126, 0), (127, 0)]                # blank 1x1 knobs, outside the picture
SCREEN = HERE / "screen.png"                            # 128x64, pixels darker than mid-grey = dark
KNOBS = [("Amp", 8191, 0, "GetString_AcAmp"), ("Cab", 8191, 0, "GetString_AcCab"), ("Gain", 100, 50, None),
         ("Reso", 24, 12, "GetString_AcDb"), ("Mid", 24, 12, "GetString_AcDb"), ("Pres", 24, 12, "GetString_AcDb"),
         ("Qual", 3, 2, "GetString_AcQual"), ("IRLen", 3, 1, "GetString_AcLen"), ("Level", 150, 100, None)]
METER = [("Mean", 100, 0, "GetString_AcMean"), ("Worst", 100, 0, "GetString_AcWorst")]     # --probe: for Reso and Mid


def make_screen() -> bytes:
    """Static cover = screen.png (the logo, edited by hand)."""
    from PIL import Image
    img = Image.open(SCREEN).convert("L")
    assert img.size == (128, 64), f"{SCREEN.name} is {img.size}, need 128x64"
    c = Canvas()
    for y in range(64):
        for x in range(128):
            c.px(x, y, 1 if img.getpixel((x, y)) <= 127 else 0)
    for x, y in KNOB_SLOTS:                             # the blank knobs' columns stay light
        for z in range(8):
            assert not c.pixels[y + z][x], f"screen.png: pixel {x},{y + z} is in a blank knob's column"
    return encode_rle(c)


def main() -> None:
    for s in (sys.stdout, sys.stderr):
        s.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--bench", type=Path, nargs="+")
    ap.add_argument("--probe", action="store_true")
    ap.add_argument("--nop", action="store_true")
    ap.add_argument("--pass", dest="passthru", action="store_true")
    ap.add_argument("--noguard", action="store_true")
    ap.add_argument("--space", type=int, default=0)
    a = ap.parse_args()
    out = a.out.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    include = [HERE, PROJECT / "src/common/zfile", PROJECT / "src/common/cpuprobe"]
    defines = [d for d, on in (("AC_NOP", a.nop), ("AC_PASS", a.passthru), ("AC_NOGUARD", a.noguard),
                                ("AC_PROBE", a.probe), (f"AC_BENCH={len(a.bench or []) - 1}u", a.bench)) if on]
    if a.bench:
        gen = out.parent / "gen"
        gen.mkdir(exist_ok=True)
        text, cabs, at, size = "", b"", [], []
        for path in a.bench[1:]:                        # the effect reads at most 40 KB
            raw = path.read_bytes()
            at.append(len(cabs) // 4)
            size.append(len(raw))
            cabs += raw[:40960] + bytes(-len(raw[:40960]) % 4)
        text += f"static const uint32_t ac_bench_at[] = {{ {', '.join(map(str, at))} }};\n"
        text += f"static const uint32_t ac_bench_size[] = {{ {', '.join(map(str, size))} }};\n"
        for name, raw in (("amp", a.bench[0].read_bytes()), ("cab", cabs)):
            words = struct.unpack(f"<{len(raw) // 4}I", raw)
            text += (f"static const uint32_t ac_bench_{name}[{len(words)}] = {{\n"
                     + ",\n".join(f"0x{w:08X}u" for w in words) + "\n};\n")
        (gen / "bench_file.h").write_text(text)
        include.append(gen)

    from linker import LinkerConfig, link, params_from_manifest  # noqa: E402

    params = []
    for name, top, default, text in KNOBS[:3] + METER + KNOBS[5:] if a.probe else KNOBS:
        p = {"name": name, "type": "knob", "max": top, "default": default, "scale": "enum",
             "audio_min": 0.0, "audio_max": float(top), "audio_default": default / 100.0}
        if text:
            p["getstr"] = text
        if name in ("Amp", "Cab", "Qual"):
            p["edit"] = "ac_edit"
        params.append(p)
    params[0]["store"] = params[1]["store"] = True      # place in the file list << 8 | code of the name
    obj = out.with_suffix(".obj")
    compile_c(HERE / "vampire.c", obj, defines=defines, include=include, space=a.space,
              flags=FLAGS)
    link(LinkerConfig(
        effect_name="VAmpIRe",
        audio_func_name="Fx_SFX_Vampire",
        gid=7,
        fxid=FXID,
        params=params_from_manifest(params),
        obj_path=obj,
        output_path=out,
        fxid_version=b"0.03",
        flags_byte=1,
        screen_image=make_screen(),
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS)],
        knob_bitmap=(1, 1, 11, bytes(11)),
        anon_edit_syms=True,
        dsp_cost=150.0,
        **link_common(),
    ))
    print(f"\n[vampire] done -> {out}")


if __name__ == "__main__":
    main()
