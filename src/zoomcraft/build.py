"""Build ZoomCrft.ZDL (ZoomCraft): a 3D block world played with the guitar (SFX 529).

  python -B src/zoomcraft/build.py --out P          # P = scratchpad until a release
  python -B src/zoomcraft/build.py --nop --out P    # knobs and cover only, the audio call is a NOP

Knobs: 1-6 TurnL, Fwd, TurnR, Look, Dig, Place: the buttons' notes (0 "--",
1..64 = E1..G6; defaults E2, A2, G2, D3, G3, E4: the open strings, low E
3rd fret = TurnR); turning one also learns it (play the note within ~4 s).
7 Item (block to place), 8 Seed (Rnd / 1..99: the world), 9 Level (sound
volume, Off / 1..10). The game draws the whole screen: the firmware's knobs
are a blank 1x1 graphic in the corners (columns 1, 126, 127 of the top row
block stay light). See zoomcraft.c and src/common/gamepad/README.md.
"""

from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
sys.path.insert(0, str(PROJECT / "build"))            # linker, screen_image, zdl_build

from screen_image import Canvas  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402

FXID = 529
ZMENU = PROJECT / "src" / "common" / "zmenu"
GAMEPAD = PROJECT / "src" / "common" / "gamepad"
KNOB_SLOTS = [(1, 0), (126, 0), (127, 0)]                # blank 1x1 knobs, outside the frame
SPACE = 3      # --opt_for_space: loops pipeline only as SPLOOP (interruptible)
NOTE_LO = 28                                            # mirrors GP_NOTE_LO (knob 1 = MIDI 28)
NOTE_N = 64                                             # mirrors GP_NOTE_N

FONT = {                                                # mirrors gp_font (3x5, bit 2 = left)
    "B": (6, 5, 6, 5, 6), "L": (4, 4, 4, 4, 7), "O": (2, 5, 5, 5, 2), "K": (5, 5, 6, 5, 5),
    "A": (2, 5, 7, 5, 5), "N": (6, 5, 5, 5, 5), "D": (6, 5, 5, 5, 6),
    "Z": (7, 1, 2, 4, 7), "M": (5, 7, 7, 5, 5), "C": (3, 4, 4, 4, 3), "R": (6, 5, 6, 5, 5), "F": (7, 4, 6, 4, 4), "T": (7, 2, 2, 2, 2),
}


def note_knob(midi: int) -> int:
    return midi - NOTE_LO + 1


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
    x0, y0, x1, y1 = 18, 33, 109, 60                    # bk_panel
    for y in range(y0, y1 + 1):
        c.hline(x0, x1, y, 0)
    c.hline(x0 + 1, x1 - 1, y0)
    c.hline(x0 + 1, x1 - 1, y1)
    c.vline(x0, y0 + 1, y1 - 1)
    c.vline(x1, y0 + 1, y1 - 1)
    c.draw_text("GUITAR", 52, 37)
    c.draw_text("DIG BUILD CRAFT", 34, 49)
    for x, y in KNOB_SLOTS:                             # blank knobs: light (the game clears them too)
        for z in range(8):
            c.pixels[y + z][x] = 0
    return encode_rle(c)


def build(out_zdl: Path, nop: bool = False) -> None:
    from linker import LinkerConfig, link, params_from_manifest  # noqa: E402

    def knob(name: str, mx: int, getstr: str, d: int = 0) -> dict:
        return {"name": name, "type": "knob", "max": mx, "default": d, "scale": "enum",
                "audio_min": 0.0, "audio_max": float(mx), "audio_default": float(d),
                "getstr": getstr}

    params = [
        knob("TurnL", NOTE_N, "GetString_BkNote", note_knob(40)),  # E2 (turning it also learns it)
        knob("Fwd", NOTE_N, "GetString_BkNote", note_knob(45)),    # A2
        knob("TurnR", NOTE_N, "GetString_BkNote", note_knob(43)),  # G2
        knob("Look", NOTE_N, "GetString_BkNote", note_knob(50)),   # D3: view Ahead > Down > Feet > Up
        knob("Dig", NOTE_N, "GetString_BkNote", note_knob(55)),    # G3
        knob("Place", NOTE_N, "GetString_BkNote", note_knob(64)),  # E4
        knob("Item", 7, "GetString_BkItem", 0),         # Dirt .. Gold
        knob("Seed", 99, "GetString_BkSeed", 0),        # world: Rnd (new each load), 1..99 (always the same)
        knob("Level", 10, "GetString_BkSnd", 5),        # game sounds: Off, 1..10 (gain = k^2 x 0.00175)
    ]
    obj = HERE / "zoomcraft.obj"
    compile_c(HERE / "zoomcraft.c", obj, include=[ZMENU, GAMEPAD], space=SPACE)
    link(LinkerConfig(
        effect_name="ZoomCrft",
        audio_func_name="Fx_SFX_ZoomCrft",
        gid=7,
        fxid=FXID,
        params=params_from_manifest(params),
        obj_path=obj,
        output_path=out_zdl,
        fxid_version=b"0.01",
        flags_byte=1,
        screen_image=make_screen(),
        # no firmware knobs on the picture: own blank 1x1 knob graphic (11 frames)
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS)],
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
    if len(args) == 2 and args[0] == "--out":
        out = Path(args[1]).resolve()
    else:
        sys.exit("usage: python -B src/zoomcraft/build.py [--nop] --out P")
    out.parent.mkdir(parents=True, exist_ok=True)
    build(out, nop)


if __name__ == "__main__":
    for stream_ in (sys.stdout, sys.stderr):
        stream_.reconfigure(encoding="utf-8", errors="replace")
    main()
