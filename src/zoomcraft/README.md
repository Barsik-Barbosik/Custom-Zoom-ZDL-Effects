# ZoomCraft (SFX 529, effect name ZoomCrft)

A 3D block world on the effect's screen, played with the pedal's buttons: explore,
dig blocks, craft and build. G1on family only (the buttons are read from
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
  | ENTER | toggle what the arrows do: MOVE (start) or CAM (a click sounds) |
  | UP / DOWN | MOVE: walk forward / back (back is slower). CAM: tilt the view smoothly, up to 48 degrees up and 64 down |
  | LEFT / RIGHT | MOVE: strafe left / right. CAM: turn the view (starts slow for aiming, speeds up while held) |
  | HOME | jump |
  | MENU | dig (hold); harder blocks take longer, bedrock can't be dug |
  | RHYTHM / LOOPER | place the Item block against the block you look at (also into water) |

  One-block steps are climbed by themselves, walking forward against a higher
  wall jumps (up to 2 blocks); in water you swim slowly and walking against the
  bank climbs out.

- **Craft:** automatic. Placing an item you have none of makes it from its
  parts: Wood -> 4 Plank, 2 Stone -> Brick, 2 Sand + 1 Plank -> Glass,
  4 Ore -> Gold. If parts are missing, a low buzz sounds.
- **Sounds:** steps, digging, breaking, placing, crafting. While the effect is
  on, the guitar is muted.

| Knob | What |
|---|---|
| Item | the block to place: Dirt, Stone, Wood, Plank, Brick, Glass, Sand, Gold |
| Seed | the world: Rnd, 1..99 |
| Level | sound volume (Off, 1..10) |

Built on the gamepad library (`src/common/gamepad/`).
