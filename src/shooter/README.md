# Shooter (SFX 542)

<img src="screen.png" width="512" height="256" alt="Shooter title screen">

A first-person shooter and treasure hunt on the effect's screen, played with the
pedal's buttons. Find the chest at the far end of the labyrinth, and shoot your way
through enemies and blocks. It uses the 3D block world of
[ZoomCraft](../zoomcraft/README.md), but is a separate effect: both can be installed.

**In development:** not released yet. Things may still change, the name too.

**G1on family only** (G1on, G1Xon, B1on, B1Xon). It can't be played on MS pedals:
the game does not read their buttons.

## The game

- **Goal:** reach the treasure chest. It lies at the far end of a labyrinth in a
  corner of the map. There is no compass: explore, or shoot a path through the walls.
- **Win:** your time and kills are shown. ENTER makes a new world (with a fixed Seed:
  the same one again).
- **Death:** ENTER puts you back at the start of the same world. Blocks you broke or
  placed stay that way.
- **Enemies:** 24 of them, 8 in the labyrinth and up to 16 on the grass. They come for
  you within 16 blocks, or from up to 24 blocks once hit. They walk straight at you and
  jump over what is in the way. A bite costs 20 % health, at most one a second from
  each enemy.
- **Health:** starts at 100 %. You get 10 % back for each kill, and after every 6 s
  without a bite.
- **Ammo:** 20 bullets for the whole game, no refill, so don't waste them on walls.

## Buttons

The game takes the buttons while the effect is on and its screen is shown. To get them
back, change the patch with the footswitch or turn the effect off.

| Button | What |
|---|---|
| any | start the game from the title screen |
| UP / DOWN | walk forward / back |
| LEFT / RIGHT | step left / right |
| HOME held + UP / DOWN | look up / down |
| HOME held + LEFT / RIGHT | turn (slow at first for aiming, then faster) |
| MENU | fire (hold for more shots) |
| RHYTHM / LOOPER | place the Item block against the block you look at: barricades, stairs |
| ENTER | jump; go on after a win or a death |

Single steps are climbed by themselves. Walking against a higher wall jumps up to 2
blocks. In water you swim slowly; walk against the bank to climb out.

## Knobs

| Knob | What |
|---|---|
| Item | the block to place: Grass, Dirt, Stone, Wood, Leaf, Sand, Ore, Plank, Brick, Glass, Gold |
| Seed | the world: Rnd = a new one each time, 1..99 = always the same one. Turning it starts a new game |
| Level | sound volume: Off, 1..10 |

While the effect is on, the guitar is muted and only the game is heard. The world is kept
in RAM only: a patch change or power cycle loses it.

## Shotgun

One shot is one bullet: 5 pellets with a small spread, range 12 blocks, 0.7 s between
shots. An enemy takes 8 pellets. Blocks break after a number of pellets, and heal if
they are not hit again for 3 s:

| Block | Pellets |
|---|---|
| Leaf, Glass | 1 |
| Grass, Dirt, Sand | 2 |
| Wood, Plank | 4 |
| Stone | 6 |
| Ore | 8 |
| Gold | 12 |
| Brick (labyrinth walls) | 40 |
| Bedrock, Water, Chest | never |

## Build

```
python -B src/shooter/build.py --out P/SHOOTER.ZDL
```

The ZDL needs 8 free flash blocks and declares a DSP cost of 20 of the patch's 210. The
real load is higher: an earlier build took about 41 % of the DSP on average in an
emulator, with single audio calls up to 79 %. Best use it in a patch of its own.

## Pictures

All are edited at 1x. `build.py` turns them into the `shooter_*.h` files (generated,
don't edit).

| File | What | Script |
|---|---|---|
| `screen.png` (128 x 64) | the effect's picture and the title screen | `build.py` |
| `screen_wait.png` (75 x 16) | the box text while the world is made | `screen.py` |
| `sprites.png` | enemy, shotgun, muzzle flash, crosshair: white = light, black = dark, mid grey = transparent | `sprites.py` |
| `textures.png` (16 x 112 used) | the 14 blocks, 8 x 8 each: sides on the left, top on the right, 16 greys | `textures.py` |

Built on the gamepad library (`src/common/gamepad/`).
