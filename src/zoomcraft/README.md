# ZoomCraft (SFX 529, effect name ZoomCrft)

A 3D block world on the effect's screen, played with the pedal's buttons: explore,
dig blocks and build. G1on family only (the buttons are read from
the G1on's OS); MS pedals not supported.

- **World:** 64 x 64 blocks, 24 high: hills, stone and ore below, caves,
  lakes, sand, trees. The Seed knob picks it: Rnd = a new world each time,
  1..99 = always the same world (turning Seed makes the new world at once).
  Your changes are kept in RAM only: a patch change or power cycle loses them.
- **View:** ray-cast 3D at full screen resolution with ordered dithering for
  grey levels. The dither pattern changes every frame (a 4-frame cycle) and
  the picture is refreshed about 50 times a second, so the greys look steadier
  (temporal dithering); the scene itself updates about 24 times a second.
  While you move the picture is a little coarser and sharpens
  when you stand still. The view fills screen rows 0..55 (no top line). Blocks
  have 8 x 8 textures (bricks, planks, cobble, bark, ...) that fade to their
  average grey in the distance, black edges on shapes, darker corners, shadows
  on top faces, soft fog, rippled water, far ground and two hill ranges on the
  horizon, and a sky that is grey at the horizon and white overhead. The
  looked-at block shows cracks while you dig it. A light cross with a dark ring
  marks the middle; the block in hand is named on the bottom line.
- **Controls** (taken from the OS while the effect is on and shown; leave
  with a footswitch patch change or by turning the effect off from another
  screen):

  | Button | What |
  |---|---|
  | HOME | hold it and the arrows turn the camera (release: the arrows walk again) |
  | UP / DOWN | walk forward / back (back is slower). With HOME held: tilt the view smoothly, up to 48 degrees up and 64 down |
  | LEFT / RIGHT | strafe left / right. With HOME held: turn the view (starts slow for aiming, speeds up while held) |
  | ENTER | jump |
  | MENU | dig (hold); harder blocks take longer, bedrock can't be dug |
  | RHYTHM / LOOPER | place the Item block against the block you look at (also into water) |

  One-block steps are climbed by themselves, walking forward against a higher
  wall jumps (up to 2 blocks); in water you swim slowly and walking against the
  bank climbs out.

- **Sandbox:** no inventory and no crafting: every block is always there to
  place, as many as you like.
- **Sounds:** steps, digging, breaking, placing. While the effect is
  on, the guitar is muted.

| Knob | What |
|---|---|
| Item | the block to place: Grass, Dirt, Stone, Wood, Leaf, Sand, Ore, Plank, Brick, Glass, Gold |
| Seed | the world: Rnd, 1..99 |
| Level | sound volume (Off, 1..10) |

Built on the gamepad library (`src/common/gamepad/`).

## Block textures

`textures.png` (16 x 104, grayscale, edit at 1x) holds every block's 8 x 8
look: 13 blocks one under the other (Grass, Dirt, Stone, Wood, Leaf, Sand, Ore,
Plank, Brick, Glass, Gold, Rock, Water), sides on the left, top on the right.
White = lightest .. black = darkest (16 steps). `build.py` turns it into
`zoomcraft_tex.h` (generated, don't edit); see `textures.py`.
