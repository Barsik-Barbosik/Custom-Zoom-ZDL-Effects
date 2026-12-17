"""Build ZoomCrft.ZDL (ZoomCraft): a 3D block world played with the pedal buttons (SFX 529).

  python -B src/zoomcraft/build.py --out P          # P = scratchpad until a release
  python -B src/zoomcraft/build.py --nop --out P    # knobs and cover only, the audio call is a NOP

Played with the pedal's buttons (G1on family): arrows move / turn / tilt,
HOME held + arrows = camera, MENU dig, RHYTHM place, ENTER jump.
Knobs: 1 Item (block to place), 2 Seed (Rnd / 1..99: the world), 3 Level
(sound volume, Off / 1..10). The game draws the whole screen: the firmware's knobs
are a blank 1x1 graphic in the corners (columns 1, 126, 127 of the top row
block stay light). See zoomcraft.c and src/common/gamepad/README.md.
"""

from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
sys.path.insert(0, str(PROJECT / "build"))            # linker, screen_image, zdl_build

import textures  # noqa: E402
from screen_image import Canvas  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402

FXID = 529
NAME = "ZoomCrft"                                      # a probe build can take another name and id (--pal14)
ZMENU = PROJECT / "src" / "common" / "zmenu"
GAMEPAD = PROJECT / "src" / "common" / "gamepad"
KNOB_SLOTS = [(1, 0), (126, 0), (127, 0)]                # blank 1x1 knobs, outside the frame
SPACE = 3      # --opt_for_space: loops pipeline only as SPLOOP (interruptible)

FONT = {                                                # mirrors gp_font (3x5, bit 2 = left)
    "B": (6, 5, 6, 5, 6), "L": (4, 4, 4, 4, 7), "O": (2, 5, 5, 5, 2), "K": (5, 5, 6, 5, 5),
    "A": (2, 5, 7, 5, 5), "N": (6, 5, 5, 5, 5), "D": (6, 5, 5, 5, 6),
    "Z": (7, 1, 2, 4, 7), "M": (5, 7, 7, 5, 5), "C": (3, 4, 4, 4, 3), "R": (6, 5, 6, 5, 5), "F": (7, 4, 6, 4, 4), "T": (7, 2, 2, 2, 2),
}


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
    """Static cover = the title screen (bk_draw_title): light dots, a dark
    band with the name in light 3x3-pixel letters, a framed box below."""
    c = Canvas()
    for y in range(64):                                 # dots 0x00440011
        for x in range(0, 128, 2):
            if y % 4 == (0 if x % 4 == 0 else 2):
                c.px(x, y)
    for y in range(8, 28):
        c.hline(0, 127, y)
    for i, ch in enumerate("ZOOMCRAFT"):
        x0 = 12 + 12 * i
        for r, row in enumerate(FONT[ch]):
            for q in range(3):
                if row >> (2 - q) & 1:
                    for y in range(10 + 3 * r, 13 + 3 * r):
                        c.hline(x0 + 3 * q, x0 + 3 * q + 2, y, 0)
    x0, y0, x1, y1 = 18, 36, 109, 50                    # bk_panel
    for y in range(y0, y1 + 1):
        c.hline(x0, x1, y, 0)
    c.hline(x0 + 1, x1 - 1, y0)
    c.hline(x0 + 1, x1 - 1, y1)
    c.vline(x0, y0 + 1, y1 - 1)
    c.vline(x1, y0 + 1, y1 - 1)
    c.draw_text("PRESS ENTER", 42, 41)
    for x, y in KNOB_SLOTS:                             # blank knobs: light (the game clears them too)
        for z in range(8):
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
    textures.write_header()                             # textures.png -> zoomcraft_tex.h
    src = HERE / "zoomcraft.c"
    obj = HERE / "zoomcraft.obj"
    if NAME != "ZoomCrft":                              # same code under another effect name: a copy with the names changed
        src = HERE / "zoomcraft_probe.c"
        obj = HERE / "zoomcraft_probe.obj"
        src.write_bytes(
            (HERE / "zoomcraft.c").read_bytes().decode("latin-1").replace("ZoomCrft", NAME).encode("latin-1"))
    if FXID != 529:                                     # probe builds under another id: the slot check must match
        defines += (f"BK_FXID={FXID}u",)
    compile_c(src, obj, include=[ZMENU, GAMEPAD], space=SPACE, defines=list(defines))
    if src.name == "zoomcraft_probe.c":
        src.unlink(missing_ok=True)
    link(LinkerConfig(
        effect_name=NAME,
        audio_func_name=f"Fx_SFX_{NAME}",
        gid=7,
        fxid=FXID,
        params=params_from_manifest(params),
        obj_path=obj,
        output_path=out_zdl,
        fxid_version=b"0.05",
        flags_byte=1,
        screen_image=make_bars_cover() if probe_bars else make_screen(),
        # no firmware knobs on the picture: own blank 1x1 knob graphic (11 frames)
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS[:len(params)])],
        knob_bitmap=(1, 1, 11, bytes(11)),
        overlap_zero_tail=True,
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
    defines = ()
    import mixlevels
    if "--pal14" in args:                               # probe: the bar screen with the 14 colours, one knob (Mode), own name and id
        global NAME, FXID
        args.remove("--pal14")
        defines += ("BK_PAL=1",)
        mixlevels.write_palette_header(mixlevels.PALETTE14)
        NAME, FXID = "ZoomP14", 1022
    else:                                               # the game: 14 colours (mixlevels.GREY14 maps the 17 greys)
        defines += ("BK_P14=1",)
        mixlevels.write_p14_header()
    if "--move" in args:                                # test builds: how a moving view is drawn (0, 1, 2)
        i = args.index("--move")
        defines += (f"BK_MOVEMODE={args[i + 1]}",)
        del args[i:i + 2]
    if len(args) == 2 and args[0] == "--out":
        out = Path(args[1]).resolve()
    else:
        sys.exit("usage: python -B src/zoomcraft/build.py [--nop] --out P")
    out.parent.mkdir(parents=True, exist_ok=True)
    build(out, nop, defines)


if __name__ == "__main__":
    for stream_ in (sys.stdout, sys.stderr):
        stream_.reconfigure(encoding="utf-8", errors="replace")
    main()
