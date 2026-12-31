"""Build Shooter.ZDL: a shooter and treasure hunt in a 3D block world (SFX 542, G1on family only).

  python -B src/shooter/build.py --out P          # P = scratchpad until a release
  python -B src/shooter/build.py --nop --out P    # knobs and cover only, the audio call is a NOP

Played with the pedal's buttons (G1on family): arrows move / turn / tilt,
HOME held + arrows = camera, MENU fire the shotgun, RHYTHM place a block, ENTER jump.
Find the treasure chest in the labyrinth; enemies hunt you.
Knobs: 1 Item (block to place), 2 Seed (Rnd / 1..99: the world), 3 Level
(sound volume, Off / 1..10). The game draws the whole screen: the firmware's knobs
are a blank 1x1 graphic in the corners (columns 1, 126, 127 of the top row
block stay light). See shooter.c and src/common/gamepad/README.md.
"""

from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
sys.path.insert(0, str(PROJECT / "build"))            # linker, screen_image, zdl_build

import textures  # noqa: E402
import screen  # noqa: E402
import sprites  # noqa: E402
from screen_image import Canvas  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402

FXID = 542
NAME = "Shooter"                                      # a probe build can take another name and id (--pal14)
ZMENU = PROJECT / "src" / "common" / "zmenu"
GAMEPAD = PROJECT / "src" / "common" / "gamepad"
KNOB_SLOTS = [(1, 0), (126, 0), (127, 0)]                # blank 1x1 knobs, outside the frame
SPACE = 3      # --opt_for_space: loops pipeline only as SPLOOP (interruptible)


def make_bars_cover() -> bytes:
    """Probe cover: the palette's bars drawn with frame 0 of each colour (no cycle)."""
    import mixlevels
    g = mixlevels.LAST
    c = Canvas()
    for i, m in enumerate(g["frame0"]):
        for y in range(56):
            for x in range(g["left"] + i * g["w"], g["left"] + (i + 1) * g["w"]):
                if m >> (((y & 3) << 2) | (x & 3)) & 1:
                    c.px(x, y)
    for i in range(len(g["frame0"])):                   # the numbers under the bars, as on the live screen
        n = str(i + 1)
        c.draw_text(n, g["left"] + g["w"] * i + (g["w"] - (7 if i >= 9 else 3)) // 2, 58)
    return encode_rle(c)


def make_screen() -> bytes:
    """Static cover = screen.png; the game decodes it for the live title too (bk_draw_title)."""
    c = Canvas()
    for y, row in enumerate(screen.load(screen.SCREEN, c.W, c.H)):
        for x, v in enumerate(row):
            c.px(x, y, v)
    for x, y in KNOB_SLOTS:                             # blank knobs: light (the game clears them too)
        for z in range(8):
            if c.pixels[y + z][x]:
                print(f"  screen.png: pixel {x},{y + z} is in a blank knob's column: made light")
                c.pixels[y + z][x] = 0
    return encode_rle(c)


def build(out_zdl: Path, nop: bool = False, defines: tuple = ()) -> None:
    from linker import LinkerConfig, link, params_from_manifest  # noqa: E402

    def knob(name: str, mx: int, getstr: str, d: int = 0) -> dict:
        return {"name": name, "type": "knob", "max": mx, "default": d, "scale": "enum",
                "audio_min": 0.0, "audio_max": float(mx), "audio_default": float(d),
                "getstr": getstr}

    probe_bars = "BK_PAL=1" in defines                  # the bar probe needs no game knobs: a single one, Mode
    params = [
        knob("Item", 10, "GetString_BkItem", 0),        # Grass .. Gold
        knob("Seed", 99, "GetString_BkSeed", 0),        # world: Rnd (new each load), 1..99 (always the same)
        knob("Level", 10, "GetString_BkSnd", 5),        # game sounds: Off, 1..10 (gain = k^2 x 0.00175)
    ]
    if probe_bars:
        params = [knob("Mode", 10, "GetString_BkSnd", 0)]   # Off = the cycle, 1 = frame 0 only
    textures.write_header()                             # textures.png -> shooter_tex.h
    screen.write_header()                               # screen_wait.png -> shooter_wait.h
    sprites.write_header()                              # sprites.png -> shooter_spr.h
    src = HERE / "shooter.c"
    obj = HERE / "shooter.obj"
    if NAME != "Shooter":                              # same code under another effect name: a copy with the names changed
        src = HERE / "shooter_probe.c"
        obj = HERE / "shooter_probe.obj"
        src.write_bytes(
            (HERE / "shooter.c").read_bytes().decode("latin-1").replace("Shooter", NAME).encode("latin-1"))
    if FXID != 542:                                     # probe builds under another id: the slot check must match
        defines += (f"BK_FXID={FXID}u",)
    compile_c(src, obj, include=[ZMENU, GAMEPAD], space=SPACE, defines=list(defines))
    if src.name == "shooter_probe.c":
        src.unlink(missing_ok=True)
    link(LinkerConfig(
        effect_name=NAME,
        audio_func_name=f"Fx_SFX_{NAME}",
        gid=7,
        fxid=FXID,
        params=params_from_manifest(params),
        obj_path=obj,
        output_path=out_zdl,
        fxid_version=b"0.08",
        flags_byte=1,
        screen_image=make_bars_cover() if probe_bars else make_screen(),
        # no firmware knobs on the picture: own blank 1x1 knob graphic (11 frames)
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS[:len(params)])],
        knob_bitmap=(1, 1, 11, bytes(11)),
        overlap_zero_tail=True,
        init_call_loop=not probe_bars,  # linker size options, as ZoomTris / MelodyBox / SongBox (needs 2+ knobs: not the one-knob bar probe)
        drop_ti_abs_symbols=True,
        dynamic_entries=17,
        rela_const_base=True,
        anon_edit_syms=True,
        rela_text_base=True,
        drop_empty_shdrs=True,
        anon_abi_syms="BK_BENCH=1" not in defines,      # the emulator finds the audio function by its name
        audio_nop=nop,
        dsp_cost=20.0,                                  # unmeasured placeholder (as PadBall)
        **link_common(),
    ))
    obj.unlink(missing_ok=True)


def main() -> None:
    args = sys.argv[1:]
    nop = "--nop" in args
    if nop:
        args.remove("--nop")
    defines = []
    import mixlevels
    if "--bench" in args:                               # emulator bench (BK_BENCH, never in a release): --DNAME=VALUE sets its options
        args.remove("--bench")
        defines.append("BK_BENCH=1")
    defines += [a[3:] for a in args if a.startswith("--D")]
    args = [a for a in args if not a.startswith("--D")]
    if "--pal14" in args:                               # probe: the bar screen with the 14 colours, one knob (Mode), own name and id
        global NAME, FXID
        args.remove("--pal14")
        defines.append("BK_PAL=1")
        mixlevels.write_palette_header(mixlevels.PALETTE14)
        NAME, FXID = "ZoomP14", 1022
    else:                                               # the game: 14 colours (mixlevels.GREY14 maps the 17 greys)
        defines.append("BK_P14=1")
        mixlevels.write_p14_header()
    if "--move" in args:                                # test builds: how a moving view is drawn (0, 1, 2)
        i = args.index("--move")
        defines.append(f"BK_MOVEMODE={args[i + 1]}")
        del args[i:i + 2]
    if len(args) == 2 and args[0] == "--out":
        out = Path(args[1]).resolve()
    else:
        sys.exit("usage: python -B src/shooter/build.py [--nop] --out P")
    out.parent.mkdir(parents=True, exist_ok=True)
    build(out, nop, defines)


if __name__ == "__main__":
    for stream_ in (sys.stdout, sys.stderr):
        stream_.reconfigure(encoding="utf-8", errors="replace")
    main()
