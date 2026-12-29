#!/usr/bin/env python3
"""Build MIDIGATE.ZDL: USB MIDI <-> midibus gateway (SFX 529, G1on family; MS pedals untested).

  python -B build.py --out P            # release: ../../dist/MidiGate.ZDL
  python -B build.py --probe --out P    # + counters through Floppy's record row (qread.py)
"""

from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
sys.path.insert(0, str(PROJECT / "build"))

from screen_image import Canvas  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402

FXID = 529
INCLUDE = [PROJECT / "src" / "common" / d for d in ("midibus", "fxinfo", "zmenu")]
KNOB_SLOTS = [(1, 0), (126, 0), (127, 0)]


SCREEN = HERE / "screen.png"                            # 128x64, pixels darker than mid-grey = dark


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
            if c.pixels[y + z][x]:
                print(f"  screen.png: pixel {x},{y + z} is in a blank knob's column: made light")
                c.pixels[y + z][x] = 0
    return encode_rle(c)


def build(out_zdl: Path, probe: bool) -> None:
    from linker import LinkerConfig, link, params_from_manifest  # noqa: E402

    params = [
        {"name": "In", "type": "knob", "max": 1, "default": 1, "scale": "enum",
         "audio_min": 0.0, "audio_max": 1.0, "audio_default": 1.0, "getstr": "GetString_MgOnOff"},
        {"name": "Out", "type": "knob", "max": 1, "default": 1, "scale": "enum",
         "audio_min": 0.0, "audio_max": 1.0, "audio_default": 1.0, "getstr": "GetString_MgOnOff"},
        {"name": "PC", "type": "knob", "max": 1, "default": 1, "scale": "enum",
         "audio_min": 0.0, "audio_max": 1.0, "audio_default": 1.0, "getstr": "GetString_MgPc"},
        # MIDI channel 1 (a USB keyboard): instrument (run-time max = the sound list's), volume
        {"name": "Ch1", "type": "knob", "max": 126, "default": 0, "scale": "enum",
         "audio_min": 0.0, "audio_max": 126.0, "audio_default": 0.0, "getstr": "GetString_MgSnd"},
        {"name": "Vol1", "type": "knob", "max": 100, "default": 50, "scale": "enum",
         "audio_min": 0.0, "audio_max": 100.0, "audio_default": 50.0},
    ]
    obj = HERE / "midigate.obj"
    compile_c(HERE / "midigate.c", obj, include=INCLUDE, defines=["MG_PROBE"] if probe else [])
    link(LinkerConfig(
        effect_name="MidiGate",
        audio_func_name="Fx_SFX_MidiGate",
        gid=7,
        fxid=FXID,
        params=params_from_manifest(params),
        obj_path=obj,
        output_path=out_zdl,
        fxid_version=b"1.15",
        flags_byte=1,
        screen_image=make_screen(),
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS)],
        knob_bitmap=(1, 1, 11, bytes(11)),
        dsp_cost=8.0,                                   # measured: ~3.6 % of a call (emulator bench), ~2.1 per 1 %
        **link_common(),
    ))


def main() -> None:
    args = sys.argv[1:]
    probe = "--probe" in args
    if probe:
        args.remove("--probe")
    if len(args) != 2 or args[0] != "--out":
        sys.exit("usage: python -B build.py [--probe] --out P  ")
    out = Path(args[1]).resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    build(out, probe)
    print(f"\n[midigate] done -> {out}")


if __name__ == "__main__":
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="replace")
    main()
