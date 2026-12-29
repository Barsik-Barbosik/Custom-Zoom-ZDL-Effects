"""Build SndBank2.ZDL (size probe): SndBank with a 100-sound bank (src/sndbank2/).

  python -B src/sndbank2/gen.py                       # writes sndbank2_instr.h (GM programs 1..112 without gen.DROP)
  python -B src/sndbank2/build.py --out P             # P = scratchpad

SndBank (src/sndbank/) with the sounds of instruments/gm.py (gen.py) on
the model's engine extensions (engine2.c). See sndbank2.c. Probe: not for
the pedal yet (all wavetables built at once, info record too long).
"""

from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
sys.path.insert(0, str(PROJECT / "build"))            # linker, screen_image, zdl_build
sys.path.insert(0, str(PROJECT / "src" / "common" / "zmenu"))    # zmenu_gen (field widths)

from screen_image import Canvas  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402
from zmenu_gen import FLOPPY_MAXES  # noqa: E402

FXID = 532
ZMENU = PROJECT / "src" / "common" / "zmenu"
NOTEBUS = PROJECT / "src" / "common" / "notebus"
MIDIBUS = PROJECT / "src" / "common" / "midibus"
FXINFO = PROJECT / "src" / "common" / "fxinfo"
CPUPROBE = PROJECT / "src" / "common" / "cpuprobe"
SNDBANK = PROJECT / "src" / "sndbank"                 # instruments/inst_lib.h
SPACE = 3                                               # --opt_for_space, as SongBox (the engine's loops)
DSP_COST = 40.0                                         # measured: ~17-19 % of a call (chain meter, emulator bench), ~2.1 per 1 % of the 210 budget
KNOB_SLOTS = [(1, 0), (126, 0), (127, 0)]                # blank 1x1 knobs, outside the frame
SCREEN = HERE / "screen.png"                              # 128x64, pixels darker than mid-grey = dark


def make_screen() -> bytes:
    from PIL import Image
    img = Image.open(SCREEN).convert("L")
    assert img.size == (128, 64), f"{SCREEN.name} is {img.size}, need 128x64"
    c = Canvas()
    for y in range(64):
        for x in range(128):
            c.px(x, y, 1 if img.getpixel((x, y)) <= 127 else 0)
    for x, y in KNOB_SLOTS:
        assert not any(c.pixels[y + z][x] for z in range(8)), f"knob slot {x},{y} not light"
    return encode_rle(c)


def build(out_zdl: Path, cpuprobe: bool = False, cpuparts: bool = False, chain: bool = False, vox: bool = False) -> None:
    from linker import LinkerConfig, link, params_from_manifest  # noqa: E402

    # names and texts "Data" (one shared getstr)
    params = [{"name": "Data", "type": "knob", "max": (1 << w) - 1, "default": 0, "store": True,
               "scale": "enum", "audio_min": 0.0, "audio_max": 100.0, "audio_default": 0.0,
               "edit": "Sb_LockEdit", "getstr": "GetString_SbData"}
              for w in FLOPPY_MAXES]
    obj = HERE / "sndbank2.obj"
    defines = ["CP_FIELD=8"] if cpuprobe else []          # load meter in Floppy knob 8 (cpuprobe.h)
    if cpuparts:                                          # parts in its own row, knobs 1-8 (SB_PART)
        defines = ["CP_FIELD=8", "SB_PARTS=1"]
    if "--novox" in sys.argv:                             # probe: no voice runs (SB_NOVOX)
        defines += ["SB_NOVOX=1"]
    if "--rt" in sys.argv:                                # first voice against later voices (SB_RT, with --vox)
        defines += ["SB_RT=1"]
    if "--cold" in sys.argv:                              # cold test (SB_COLD, with --vox)
        defines += ["SB_COLD=1"]
    for a in sys.argv:                                    # emulator bench (SB_BENCH): own notes, sounds a,b,c on channels 1-3
        if a.startswith("--bench"):
            b = (a.split("=", 1)[1] if "=" in a else "50,1,33").split(",")
            defines += ["SB_BENCH=1", f"SB_B1={b[0]}u", f"SB_B2={b[1]}u", f"SB_B3={b[2]}u"]
    defines += [a[3:] for a in sys.argv if a.startswith("--D")]     # experiments: --DNAME=VALUE
    if vox:                                               # voice probe (SB_VOX): the voice's parts into the first Floppy row
        defines += ["SB_VOX=1"]
    if chain:                                             # chain meter stamp (chainmeter.h)
        defines += ["CH_STAMP=1", "CH_REPORT=1"]       # stamp + report (the reporter lives here)
    compile_c(HERE / "sndbank2.c", obj, include=[HERE, ZMENU, NOTEBUS, MIDIBUS, FXINFO, SNDBANK, CPUPROBE],
              defines=defines, space=SPACE)
    link(LinkerConfig(
        effect_name="SndBank2",
        audio_func_name="Fx_SFX_SndBank2",
        gid=7,
        fxid=FXID,
        params=params_from_manifest(params),
        obj_path=obj,
        output_path=out_zdl,
        fxid_version=b"1.02",
        flags_byte=1,
        screen_image=make_screen(),
        # no firmware knobs on the picture: own blank 1x1 knob graphic (11 frames)
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS)],
        knob_bitmap=(1, 1, 11, bytes(11)),
        dsp_cost=DSP_COST,
        **link_common(),
    ))
    obj.unlink(missing_ok=True)


def main() -> None:
    args = sys.argv[1:]
    cpuprobe = "--cpuprobe" in args
    cpuparts = "--cpuparts" in args
    chain = "--chain" in args
    vox = "--vox" in args
    args = [a for a in args if a not in ("--cpuprobe", "--cpuparts", "--chain", "--vox", "--cold", "--rt", "--novox")
            and not a.startswith("--bench") and not a.startswith("--D")]
    if len(args) == 2 and args[0] == "--out":
        out = Path(args[1]).resolve()
    else:
        sys.exit("usage: python -B src/sndbank/build.py --out P")
    out.parent.mkdir(parents=True, exist_ok=True)
    build(out, cpuprobe, cpuparts, chain, vox)


if __name__ == "__main__":
    for stream_ in (sys.stdout, sys.stderr):
        stream_.reconfigure(encoding="utf-8", errors="replace")
    main()
