# ZoomCraft (SFX 529, effect name ZoomCrft)

A 3D block world on the effect's screen, played with the guitar: explore,
dig blocks, craft and build. Works on the B1Xon (first version); MS pedals
untested.

- **World:** 64 x 64 blocks, 24 high: hills, stone and ore below, caves,
  lakes, sand, trees. The Seed knob picks it: Rnd = a new world each time,
  1..99 = always the same world (turning Seed makes the new world at once).
  Your changes are kept in RAM only: a patch change or power cycle loses them.
- **View:** ray-cast 3D at full screen resolution with ordered dithering for
  grey levels. While you move the picture is a little coarser and sharpens
  when you stand still. Block edges, distance fog, a sky that darkens
  upwards with drifting clouds and a sun. The looked-at block gets an
  outline. The block in your hand shows bottom left.
- **Move:** Fwd walks; one-block steps are climbed by themselves, and
  pushing Fwd against a higher wall jumps (up to 2 blocks). Turning starts
  slow for aiming and speeds up while held. In water you swim slowly; Fwd
  against the bank climbs out.
- **Look:** each Look note steps the view: Ahead, Down, Feet (to dig down),
  Up.
- **Dig:** hold the Dig note. Harder blocks take longer; bedrock can't be
  dug.
- **Place:** play the Place note to put the Item block against the block you
  look at (also into water).
- **Craft:** automatic. Placing an item you have none of makes it from its
  parts: Wood -> 4 Plank, 2 Stone -> Brick, 2 Sand + 1 Plank -> Glass,
  4 Ore -> Gold. If parts are missing, the top line says what is needed.
- **Sounds:** steps, digging, breaking, placing, crafting. While the effect is
  on, the guitar is muted.

| Knob | What |
|---|---|
| TurnL, Fwd, TurnR, Look, Dig, Place | the note for each button (defaults E2, A2, G2, D3, G3, E4). Turn a knob, then play and hold the note within ~4 s: it is learned |
| Item | the block to place: Dirt, Stone, Wood, Plank, Brick, Glass, Sand, Gold |
| Seed | the world: Rnd, 1..99 |
| Level | sound volume (Off, 1..10) |

Put it first in the chain: the game hears what comes before it. Built on the
gamepad library (`src/common/gamepad/`).
