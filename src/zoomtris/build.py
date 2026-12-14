"""Build ZoomTris.ZDL: a falling-block game played with the guitar (SFX 528).

  python -B src/zoomtris/build.py --out P          # P = scratchpad until a release
  python -B src/zoomtris/build.py --nop --out P    # knobs and cover only, the audio call is a NOP

Knobs: 1 Ctrl (Notes: the guitar plays; Pedal: the pedal's arrow buttons play,
the pitch tracker is off), 2-5 Left, Right, Down, Turn: the buttons' notes (0 "--", 1..64 =
E1..G6; defaults E2, G2, A2, E4: low E open / 3rd fret = Left / Right, A
string open = Down, high e open = Turn); turning one also learns it (play
the note within ~4 s). 6 Level (the sounds' and the tune's volume, Off / 1..10),
7 Input (Mute: only the game sounds; Play: sounds added to the guitar). The game draws the
whole screen: the firmware's knobs are a blank 1x1 graphic in the corners
(columns 1, 126, 127 of the top row block stay light). See zoomtris.c and
src/common/gamepad/README.md.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
sys.path.insert(0, str(PROJECT / "build"))            # linker, screen_image, zdl_build

from screen_image import Canvas  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402

FXID = 528
ZMENU = PROJECT / "src" / "common" / "zmenu"
GAMEPAD = PROJECT / "src" / "common" / "gamepad"
CPUPROBE = PROJECT / "src" / "common" / "cpuprobe"
KNOB_SLOTS = [(1, 0), (126, 0), (127, 0)]                # blank 1x1 knobs, outside the frame
SPACE = 3      # --opt_for_space: loops pipeline only as SPLOOP (interruptible); at 1 the tracker's got DINT
NOTE_LO = 28                                            # mirrors GP_NOTE_LO (knob 1 = MIDI 28)
NOTE_N = 64                                             # mirrors GP_NOTE_N


def note_knob(midi: int) -> int:
    return midi - NOTE_LO + 1


SCREEN = HERE / "screen.png"                            # 128x64, pixels darker than mid-grey = dark


def make_screen() -> bytes:
    """Static cover = screen.png (the default logo, edited by hand)."""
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


def build(out_zdl: Path, nop: bool = False, defines: list = ()) -> None:
    from linker import LinkerConfig, link, params_from_manifest  # noqa: E402

    def knob(name: str, mx: int, getstr: str, d: int = 0) -> dict:
        return {"name": name, "type": "knob", "max": mx, "default": d, "scale": "enum",
                "audio_min": 0.0, "audio_max": float(mx), "audio_default": float(d),
                "getstr": getstr}

    params = [
        knob("Ctrl", 1, "GetString_ZtCtrl", 0),         # Notes: the guitar plays; Pedal: the pedal's arrow buttons (G1on family)
        knob("Left", NOTE_N, "GetString_ZtNote", note_knob(40)),   # E2 (turning it also learns it)
        knob("Right", NOTE_N, "GetString_ZtNote", note_knob(43)),  # G2
        knob("Down", NOTE_N, "GetString_ZtNote", note_knob(45)),   # A2
        knob("Turn", NOTE_N, "GetString_ZtNote", note_knob(64)),   # E4
        knob("Level", 10, "GetString_ZtSnd", 5),        # sounds and tune: Off, 1..10 (gain = k^2 x 0.00175 / 0.0012)
        knob("Input", 1, "GetString_ZtMute", 1),        # Play: the guitar is heard with the sounds, Mute: only the sounds
    ]
    obj = HERE / "zoomtris.obj"
    compile_c(HERE / "zoomtris.c", obj, include=[ZMENU, GAMEPAD, CPUPROBE], defines=list(defines), space=SPACE)
    link(LinkerConfig(
        effect_name="ZoomTris",
        audio_func_name="Fx_SFX_ZoomTris",
        gid=7,
        fxid=FXID,
        params=params_from_manifest(params),
        obj_path=obj,
        output_path=out_zdl,
        fxid_version=b"1.11",
        flags_byte=1,
        screen_image=make_screen(),
        # no firmware knobs on the picture: own blank 1x1 knob graphic (11 frames)
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS)],
        knob_bitmap=(1, 1, 11, bytes(11)),
        init_call_loop=True,            # linker size options, as AutoKnob 2 / MelodyBox / SongBox
        drop_ti_abs_symbols=True,
        dynamic_entries=17,
        rela_const_base=True,
        anon_edit_syms=True,
        rela_text_base=True,
        drop_empty_shdrs=True,
        anon_abi_syms="ZT_BENCH=1" not in defines,      # the emulator finds the audio function by its name
        overlap_zero_tail=True,
        audio_nop=nop,
        dsp_cost=40.0,                                  # measured: ~19 % of a call playing (emulator bench), ~2.1 per 1 % of the 210 budget
        **link_common(),
    ))
    obj.unlink(missing_ok=True)


def main() -> None:
    args = sys.argv[1:]
    nop = "--nop" in args
    if nop:
        args.remove("--nop")
    defines = []                                        # emulator bench (ZT_BENCH, never in a release): --bench, --DNAME=VALUE
    if "--cpuprobe" in args:                            # load meter into the first Floppy's knob field 1 (cpuprobe.h)
        args.remove("--cpuprobe")
        defines.append("ZT_CPUPROBE=1")
    if "--bench" in args:
        args.remove("--bench")
        defines.append("ZT_BENCH=1")
    defines += [a[3:] for a in args if a.startswith("--D")]
    args = [a for a in args if not a.startswith("--D")]
    if len(args) == 2 and args[0] == "--out":
        out = Path(args[1]).resolve()
    else:
        sys.exit("usage: python -B src/zoomtris/build.py [--nop] --out P")
    out.parent.mkdir(parents=True, exist_ok=True)
    build(out, nop, defines)


if __name__ == "__main__":
    for stream_ in (sys.stdout, sys.stderr):
        stream_.reconfigure(encoding="utf-8", errors="replace")
    main()
