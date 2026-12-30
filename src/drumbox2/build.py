#!/usr/bin/env python3
"""Build DrumBox2.ZDL (in development, SFX 523) and its drum file.

DrumBox's patterns, manifest and synth drum code are used from
../drumbox (never written there); generated headers go to DIR/gen/.

Usage:
  python -B build.py --out DIR           # DIR/DRUMBOX2.ZDL + DIR/DRUMS2.BIN
  python -B build.py --bench --out DIR   # emulator build, the file as a table
"""

from __future__ import annotations

import json
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
DRUMBOX = HERE.parent / "drumbox"
for p in (PROJECT / "build", DRUMBOX, DRUMBOX / "patterns", HERE):
    sys.path.insert(0, str(p))

import drumset  # noqa: E402
import kits  # noqa: E402
import patterns as pt  # noqa: E402
from manifest_params import write_param_header  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402

FXID = 523
FILE_NAME = "DRUMS2.BIN"


def make_screen() -> bytes:
    """screen.png: DrumBox's picture with a 2 (dark pixels = set bits)."""
    from PIL import Image
    from screen import check_slots
    from screen_image import Canvas
    img = Image.open(HERE / "screen.png").convert("L")
    if img.size != (128, 64):
        raise ValueError(f"screen.png is {img.size}, need 128x64")
    c = Canvas()
    for y in range(64):
        for x in range(128):
            c.px(x, y, 1 if img.getpixel((x, y)) <= 127 else 0)
    check_slots(c)
    return encode_rle(c)


def write_kit_header(gen: Path) -> None:
    """drumbox_kits.h with DBEng as pointers into the file and no tables."""
    out = gen / "drumbox_kits.h"
    kits.write_header(out)              # and drumbox_synth.h next to it
    t = out.read_text()
    a, e = t.index("typedef struct DBEng {"), t.index("} DBEng;")
    decl = re.sub(r"^    (\w+) (\w+)\[\d+\];", r"    const \1 *\2;", t[a:e], flags=re.M)
    tail = t.index("#endif /* DRUMBOX_KITS_H */")
    out.write_text(t[:a] + decl + "} DBEng;\n\n" + t[tail:])


def manifest() -> dict:
    m = json.loads((DRUMBOX / "manifest.json").read_text())
    knobs = {
        "BeatA": (len(pt.BEATS) - 1, pt.beat_index(pt.DEFAULT_BEAT_A)),
        "FillA": (len(pt.FILLS) - 1, pt.fill_index(pt.DEFAULT_FILL_A)),
        "LenA": (len(pt.LENGTHS) - 1, pt.length_index(pt.DEFAULT_LEN_A)),
        "BeatB": (len(pt.BEATS) - 1, pt.beat_index(pt.DEFAULT_BEAT_B)),
        "FillB": (len(pt.FILLS) - 1, pt.fill_index(pt.DEFAULT_FILL_B)),
        "LenB": (len(pt.LENGTHS) - 1, pt.length_index(pt.DEFAULT_LEN_B)),
        "Kit": (kits.KNOB_MAX, 0),
    }
    for prm in m["params"]:
        if prm["name"] in knobs:
            prm["max"], prm["default"] = knobs[prm["name"]]
            prm["audio_default"] = prm["default"] / 100.0     # raw = knob / 100
        if prm["name"] == "Kit":
            prm["edit"] = "db_edit_kit"
    return m


def main() -> None:
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="replace")
    args = sys.argv[1:]
    bench = "--bench" in args
    if bench:
        args.remove("--bench")
    if len(args) != 2 or args[0] != "--out":
        sys.exit("[drumbox2] usage: python -B build.py [--bench] --out DIR")
    out = Path(args[1]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    gen = out / "gen"
    gen.mkdir(exist_ok=True)

    m = manifest()
    write_param_header(m, gen / "drumbox_params.h", "DRUMBOX")
    pt.write_header(gen / "drumbox_patterns.h")
    write_kit_header(gen)
    data = drumset.pack()
    drumset.unpack(data)
    (out / FILE_NAME).write_bytes(data)
    defines = ["DB_FOLLOW=1", f"DB_ID=0x{(7 << 24) | FXID:X}u"]
    if bench:
        words = struct.unpack(f"<{len(data) // 4}I", data)
        (gen / "bench_file.h").write_text(
            f"static const uint32_t df_bench[{len(words)}] = {{\n"
            + ",\n".join(f"0x{w:08X}u" for w in words) + "\n};\n")
        defines.append("DB2_BENCH=1")

    from linker import LinkerConfig, link, params_from_manifest  # noqa: E402
    from screen import KNOB_SLOTS  # noqa: E402

    obj = out / "DRUMBOX2.obj"
    compile_c(HERE / "drumbox2.c", obj, defines=defines, include=[gen, DRUMBOX], space=3)
    cfg = LinkerConfig(
        effect_name="DrumBox2",
        audio_func_name="Fx_SFX_DrumBox2",
        gid=7,
        fxid=FXID,
        params=params_from_manifest(m["params"]),
        obj_path=obj,
        output_path=out / "DRUMBOX2.ZDL",
        fxid_version=b"0.02",
        flags_byte=1,
        screen_image=make_screen(),
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS)],
        knob_bitmap=(1, 1, 11, bytes(11)),
        anon_edit_syms=True,
        dsp_cost=m["dsp_cost"],
        **link_common(),
    )
    cfg.drop_ti_abs_symbols = True
    cfg.dynamic_entries = 17
    link(cfg)
    print(f"\n[drumbox2] done -> {out}")


if __name__ == "__main__":
    main()
