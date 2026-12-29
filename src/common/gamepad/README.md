# gamepad — the guitar as a game controller

gamepad is a C library for ZDL games. It is not an effect itself: a game
includes `gamepad.h`, and the guitar becomes its controller. Played notes
are buttons: hold a learned note and its button is held. The game draws on
the effect's own screen.

Status: the guitar and the screen work on a B1Xon; the pedal's buttons
(`gp_keys.h`) work on a B1Xon too, and their MS tables are untested. First user:
[ZoomTris](../../zoomtris/README.md).

## Parts

| Header | Does |
|---|---|
| `gp_pitch.h` | Pitch tracker: the note being played (MIDI number with fraction), whether one is played, the level |
| `gp_map.h` | Bindings note → button (LEFT, RIGHT, A, B by default; define `GP_NBIND` up to 6 for UP / DOWN), learning a note, note names |
| `gp_keys.h` | The pedal's own buttons (arrows, and with `GPK_CODE 1` ENTER, HOME, MENU, RHYTHM+LOOPER) as game buttons: the OS is stopped from acting on them while the game shows, the state is read from the OS button mask. Arrows proven on the B1Xon (first user ZoomTris); the MS-70CDR / MS-50G / MS-60B tables (`GPK_MS 1`) come from the firmware images only and are untested on a pedal; ENTER, HOME, MENU and RHYTHM+LOOPER are G1on only |
| `gp_screen.h` | A live picture on the effect's screen (~30 frames/s). **MS pedals:** constant redrawing at this rate locks the pedal's buttons, see "MS pedals" below |
| `gp_draw.h` | Clear, fills, boxes, a 3x5 font, numbers |

## Use

```c
#define ZM_STREAM      1                 /* zmenu's firmware table and knob writes */
#define ZM_DESC        _Fx_SFX_MyGame_Desc
#define ZM_MAGIC       0x...u
#define ZM_FLOPPY_FXID 530u
#include "zmenu.h"
#include "gamepad.h"
```

Add `src/common/zmenu` and `src/common/gamepad` to `compile_c(include=[...])`.
Then keep a `GpPitch`, a `GpMap`, a `GpLearn` and a `GpScreen` in the
effect's state in `ctx[3]`, and every audio call:

1. `gp_pitch_run(&pitch, ctx[5], gate)` and `gp_map_update(&map, &pitch)`.
   Then `map.held` holds the buttons down now. `map.pressed` and
   `map.released` hold the buttons that changed in this call; OR them
   together until the game's next step.
2. Read the bindings from their knobs with `gp_bind_knob` (one knob per
   button).
3. Learning: call `gp_learn_start` when the learn knob turns, and
   `gp_learn_run` every call. When it returns a note, write it into the
   button's knob with `zm_set_col` and `params[]`.
4. Screen: call `gp_scr_away`, `gp_scr_shown` and `gp_scr_service` every
   call. While `phase == GP_IDLE` and the picture shows, draw into `frame`
   (spread over a few calls) and call `gp_scr_submit`.

ZoomTris (`src/zoomtris/zoomtris.c`) does all of this in one audio function.

### The pedal's buttons

`gp_keys_init(&k)` once, then every audio call `gp_keys_run(&k, fw, GPK_ARROWS,
shown)` (`fw` = `zm_fw_ok()`, `shown` = the effect is on screen) and
`gp_keys_take(&k, &pressed, &released)` (or `k.held`). The OS stops acting on a
button only while the game is shown; `gp_keys.h` writes a table word only
when it holds the known stock value, and gives them back when the effect is
not shown. Define `GPK_CODE 0` (arrows only, about 400 B smaller) and
`GPK_MS 1` (the MS tables) before `gamepad.h`. Details and the leftover risk
(an upload while buttons are taken) are in the header's comment.

## Controls

- **Pitch:** the tracker after Choral's (YIN-style: running means of the
  squared difference at 5512.5 Hz, lags 40 Hz .. 1.1 kHz, no divide).
  - A note counts once about 6 ms of readings agree within ~0.4 semitone
    and the level is over the gate.
  - It is let go as soon as the level drops under the gate.
  - A new attack drops the note until the new one is read, so picking the
    same note again is a new press.
  - The tracker is monophonic: chords and ringing open strings may read
    wrong. Mute the strings to let go of a button.
- **Bindings:** `{kind, note, button}`.
  - v1 has one kind, `GP_K_NOTE`: the button is held while that note
    sounds, ±0.4 semitone.
  - Later kinds go into `gp_map_update` as new cases without changing the
    table or its storage. `GP_K_ZONE` would be below / above a center note
    = LEFT / RIGHT. `GP_K_SLIDER` would be pitch = position, giving `axis`.
- **Knob storage:** one knob per button.
  - Value 0 = none, 1..64 = MIDI 28..91 (E1..G6).
  - The knob shows the note's name (`gp_note_name`: "E2", "A#3", "--").
  - The values are saved with the patch like any knob, and can be learned or
    turned by hand.
  - Values over 64 are left for the other kinds.

## Screen

After themanro's `zvis.h` (MIT): the frame is encoded to Zoom RLE 32 bytes
per call into a double buffer, then the effect's cover pointer (imageInfo
word 5) is pointed at it and a redraw is woken.

- **Frame:** 128x64, 8 row blocks x 128 columns, bit 0 on top, set bit =
  dark.
- **Firmware:** uses zmenu's table (`zm_fws`). Hardware-tested on the G1on
  family; the MS rows (MS-70CDR, MS-50G, MS-60B) work in an emulator, untested on real pedals.
- **G1on family:** the picture shows on the logo page only.
  - On a knob page the OS calls the effect's knob-text callbacks. The effect
    counts those calls in its one global; calls seen lately mean a knob page
    is up, so nothing is drawn.
- **Static cover:** the linker's `_<audio>_Pic` symbol. It goes back after
  ~1 s off screen and after a patch switch.
- **Full-screen games:** use a blank 1x1 knob graphic in the corners
  (`knob_bitmap=(1, 1, 11, bytes(11))`, positions (1, 0), (126, 0),
  (127, 0)), and keep those 3 column bytes of the top row block light.

## Rules

- Force-inlined helpers. A game that draws text in several places wraps
  `gp_text` / `gp_num` in one out-of-line `.text` function of its own.
- No globals, no stack arrays, no integer or float divide, no libm.
- Loops that store into the state use volatile pointers or `UNROLL(1)`.
- Build the effect at `--opt_for_space=3`. At 1 the tracker's loops
  pipeline with DINT / RINT; at 3 they become SPLOOP. The one
  function-pointer call (`gp_scr_post`, the redraw) is out of line and
  built at 1 by its own `FUNCTION_OPTIONS`, so it is a direct branch and
  doesn't go through `__c6xabi_call_stub`.

## Credits

- Pitch tracker: Choral, `zoom-ms-zdl-effects-pack`, MIT, Luca Matturro.
- Screen publishing: `zvis.h`, `ZoomMultistompZDL_themanro`, MIT, Roman
  Rusinov.

## MS pedals: don't redraw all the time

On the MS-70CDR (stock 2.10, in an emulator) a screen that is redrawn all the
time keeps the OS from reading the buttons: the picture moves, but the effect
type, cursor and MENU buttons do nothing.

| Case | Buttons |
|---|---|
| ZoomTris (up to ~30 frames/s, a frame only when something changed) | work |
| ZoomCraft (~50 frames/s, all the time, also on its title screen) | locked |
| ZoomCraft slowed to ~5 frames/s | work |

So on MS pedals submit a frame only when the picture changed, or stay near 5
frames/s (rates between 5 and 30 were not tried). To slow it down raise `GP_GAP`
**and** `GP_KP_GAP`: the counter stops at `GP_KP_GAP` (736), so with a larger
`GP_GAP` alone no frame is ever shown. The B1Xon has no such problem. None of
this was tried on a real MS pedal.

An effect that must redraw all the time can still read the buttons itself
(`gp_keys.h`, `GPK_MSKN 1`: arrows, knob pushes, footswitch) and stop drawing for
about a second when `keys.foot` is set: the OS then turns the effect off as usual
(ZoomCraft does this).
