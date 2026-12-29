# Changelog

## release-2026-12-30: ZoomCraft 0.10 (beta)

ZoomCraft only (the other effects of the earlier releases are unchanged). ZDL
header `0.10`, effect id SFX 541 as before.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `ZoomCrft.ZDL` | 28,967 B | 8 | 20 | `abf2a609b1c81b532e803e40a47e5a1449af6a52b3770854300d9309c8e674cd` |

**Still a beta** for the G1on family (G1on, G1Xon, B1on, B1Xon); tested on a B1Xon
1.30 so far.

### ZoomCraft 0.10

- **Any button starts the game** (was ENTER only).
- **New title screen:** "PRESS ANY KEY" blinks, and the logo sits lower, clear of
  the pedal's "EDITED" sign.
- **MS pedals (experimental):** the game now has controls there: arrows walk,
  knob 1 pressed and held + arrows turn the view, knob 2 push digs, knob 3 push
  places a block, and the footswitch turns the effect off as usual. All of these
  worked in an emulator with the stock firmware of the MS-70CDR (2.10), MS-50G (3.10)
  and MS-60B (2.10), without audio dropouts, in runs of a few seconds. Never tried on
  a real MS pedal.

## release-2026-12-29 (second): ZoomCraft 0.05 (beta)

ZoomCraft only, its first release (the other effects of the earlier releases are
unchanged). ZDL header `0.05`, effect id SFX 541.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `ZoomCrft.ZDL` | 27,943 B | 7 | 20 | `b3dbfa3232ab7743dee2af37169287403b24fde2c9bd7219f704dff840cc23e1` |

**Beta:** this is not the final game. Things may still change, and there may be
bugs.

**Works on the G1on family only** (G1on, G1Xon, B1on, B1Xon); tested on a B1Xon 1.30
so far. Don't install it on an MS pedal
(MS-70CDR, MS-50G, MS-60B): the game can't be started there, and in an emulated
MS-70CDR (stock 2.10) its constant redrawing locked the effect type, cursor and
MENU buttons.

### ZoomCraft 0.05

- **A 3D block world on the pedal's screen,** played with the pedal's own
  buttons: walk, jump, swim, dig blocks and build. No inventory and no crafting:
  every block is always there to place.
- **World:** 64 x 64 blocks, 24 high, with hills, caves, lakes and trees. The
  Seed knob picks it: Rnd = a new world each time, 1-99 = always the same one.
- **Knobs:** Item (the block to place), Seed, Level (sound volume).
- **Your changes to the world are not saved:** a patch change or power cycle
  loses them.
- The guitar is muted while the effect is on.
- Buttons and details: `src/zoomcraft/README.md`.

## release-2026-12-29: MidiGate 1.15, SndBank 1.13.0, SndBank2 1.0.2, MelodyBox 1.13.0

MidiGate, both sound banks and MelodyBox (the other effects of the earlier
releases are unchanged). ZDL headers: MidiGate `1.15`, SndBank `1.13`,
SndBank2 `1.02`, MelodyBox `1.13`; effect ids as before.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `MidiGate.ZDL` | 16,331 B | 4 | 8 | `2073dccfce01c0c3b9aad59df83865d40bd44ef1ca9730c8b8342fe08ad96273` |
| `SndBank.ZDL` | 28,723 B | 8 | 24 | `29938cf9029a93e0e1e3cd8a1ab89ce5ab8b12c26e70765b2d8157d70d234f82` |
| `SndBank2.ZDL` | 31,419 B | 8 | 40 | `20fd01085a00365333297c3827bf62302a8e107389b93fbcc790cf8be4df29e4` |
| `MeloBox.ZDL` | 32,582 B | 8 | 25 | `78101fb7ad7866cb604c5d090cd4a7e0420e2fccd26e5fc133b5fa21be15d269` |

**Update these effects together.** MelodyBox moved to other MIDI channels, and
an older MelodyBox would keep setting its own sound on the keyboard's channel.
SongBox 1.19.0 stays as it is.

| MIDI channel | Used by |
|---|---|
| 1 | a USB keyboard through MidiGate |
| 2 | free |
| 3, 4 | SongBox |
| 5, 6 | MelodyBox (was 1, 2) |
| 7, 8 | a second MelodyBox (was 5, 6) |

Tested on the B1Xon 1.30: a keyboard over USB with MidiGate + SndBank, the
smallest chain for MIDI in. The other changes were tested only in an emulator
running the firmware of the MS pedals. Untested on real MS pedals.

### MidiGate 1.15 (the last release was 0.11)

- **Choose the keyboard's sound on the pedal:** the new knob Ch1 sets the
  instrument of MIDI channel 1 by name, from the list of the SndBank or
  SndBank2 in the patch (`---` without one). Vol1 sets its volume (0-100, 50 =
  about the normal volume). Key velocity works as before.
- A program button or volume control on the keyboard takes over until the knob
  is turned or the patch is loaded again.
- **MS pedals:** supports the MS-70CDR 2.10, MS-50G 3.10 and MS-60B 2.10 on the
  stock firmware. Notes in and out, the PC knob, Ch1 and Vol1 passed in the
  emulator; untested on a real MS pedal. Together with MIDISTOMP it is untested
  and may conflict with its MIDI routing.
- Needs 4 flash blocks (was 3).
- **Patches saved with 0.11** may load with Vol1 at 0, which is silent: set
  Vol1 and save the patch once.

### SndBank 1.13.0

- Plays MIDI channels 1-8 (was 1-6).
- The channel volume (CC 7) has fine steps instead of 20. SongBox and MelodyBox
  sound as loud as before.

### SndBank2 1.0.2

- Plays MIDI channels 1-8 (was 1-6).

### MelodyBox 1.13.0

- Plays on MIDI channels 5 and 6, a second MelodyBox on 7 and 8, so channel 1
  is free for a keyboard. If you record MelodyBox in a DAW through MidiGate,
  change the channels of your tracks.
- A second MelodyBox needs SndBank 1.13.0 or SndBank2 1.0.2; with an older bank
  it uses its own simple voices.
- Saved melodies stay as they are.

## release-2026-12-28 (second): SndBank 1.12.0, MidiGate 0.11

SndBank and MidiGate only (the other effects of the earlier releases are unchanged).
ZDL headers: SndBank `1.12`, effect id SFX 531 as before; MidiGate `0.11`, SFX 529.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `SndBank.ZDL` | 28,787 B | 8 | 24 | `57af1db3fdd35fd30290df52338cd43180150a33454aab5ad84d0d9c425822c8` |
| `MidiGate.ZDL` | 11,535 B | 3 | 8 | `01d4c023caa32892b0592763aa863f920b4584e4664b72b92564bc0948e0d3f6` |

Tested on the B1Xon 1.30; untested on the MS pedals. MidiGate is for the G1on
family only and does nothing on an MS pedal. Use SndBank with SongBox 1.19.0
and MelodyBox 1.12.0 or newer.

**The sound numbers changed:** Tin is now sound 7, and every sound from Clv on
moved up by 6. Pick the sounds of saved songs and melodies again (not the
organs and Ree, the former Wur), then save the patch.

### SndBank 1.12.0

- **34 sounds (were 28):** six new electric pianos.
  - ReP and TiP (P = pickup): a model of a reed / tine in front of a pickup.
    Soft notes are nearly pure, hard ones bark, and high notes die away sooner
    than low ones
  - Phs: tine piano through a slow phaser
  - Sut: suitcase piano, deep slow tremolo
  - DxP: 80s digital piano (FM)
  - Drt: reed piano through a small overdriven amp
- The electric pianos of 1.11 stay: Wur is now called Ree, Tin keeps its name.
- **Key velocity:** soft keys play quieter, hard ones a little louder (a
  keyboard over MidiGate). On the electric pianos the tone follows too. The
  organs keep one volume. SongBox and MelodyBox send velocity 100, the normal
  volume, so their songs are as loud as before.
- **No more clicks at the start of low bass notes** (FgB, WmB, Tri, SyB): they
  came and went from note to note.
- The new pianos need more DSP time than the other sounds, Phs the most
  (measured in an emulator).
- Known: Ree can click a little when a low note is struck again while it still
  rings.

### MidiGate 0.11 (first release)

A gateway between the pedal's USB MIDI port and our effects. It works on the
stock Zoom firmware of the G1on family, without MIDISTOMP (which has no build
for these pedals):

- A keyboard or DAW on a computer or phone plays SndBank in the patch, with key velocity.
- The notes and the clock of MelodyBox and SongBox go out over USB, so a DAW can record them.
- PC knob: by default the pedal ignores Program Change messages from USB while MidiGate is on, so a program button does not switch the patch.

New since 0.10 (source only until now):

- A host that closes and reopens its USB MIDI connection (an Android app switching source / target) no longer silences the pedal until the patch is reloaded: MidiGate sends even when the pedal's USB code shows no endpoints, and takes back a packet that the host does not collect within about 2 seconds (sent again once, then dropped).
- One Active Sensing byte (FE) about every 30 seconds while nothing else is sent: the pedal kept answering System Exclusive requests for 200 seconds without a keepalive program in one test (should help, tested only briefly).
- Tested on the B1Xon 1.30 with a PC and a phone; untested on other pedals or hosts.
- DSP cost 8 (was 4, an estimate): its load was measured in an emulator, about 3.6 % of an audio call.

## release-2026-12-28: SndBank 1.11.0

SndBank only (the other effects of the earlier releases are unchanged).
ZDL header: SndBank `1.11`, effect id SFX 531 as before.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `SndBank.ZDL` | 21,059 B | 6 | 24 | `fdb4bf456fe513cbda557262262596a707f1339f8d43587f7445df5f56d6e80f` |

Tested on the B1Xon 1.30; untested on the MS pedals. Use it with SongBox
1.19.0 and MelodyBox 1.12.0 or newer.

**The sound numbers changed: pick the sounds of your saved songs and melodies
again**, then save the patch. A new song in SongBox starts with organs for
both parts (BASS: JzO, KEYS: VxO) until you choose others.

### SndBank 1.11.0

- **28 sounds (were 9)** with 3-character names, grouped by kind:
  - organs: JzO, ThO (theatre), VxO (60s combo), RkO, WhO (low drawbar and a
    whistle on top)
  - electric pianos: Wur, Tin
  - clavinets and harpsichord: Clv (round), Cl2 (bright), Hps
  - guitars and harp: Gtr (steel-string), ClG (clean electric), NyG (nylon),
    OvD (overdriven), Hrp
  - basses: FgB (finger), WmB (warm), RdB (round, long), Tri, SyB (synth)
  - mallets: Mar, Kal
  - synths: Syn, SqL, Chp, Fth, Acd, Plk
- The old sounds have new names: PB is FgB, Tr is Tri, OJ is JzO, OR is RkO,
  EP is Wur, Mr is Mar, Kl is Kal, Sy is Syn, Pk is Plk.
- **New string engine** (a plucked-string model) for the guitars, clavinets,
  harpsichord and harp.
- **Volumes matched:** the sounds are about equally loud at the same setting.
  The pluck, marimba, kalimba and synth are clearly louder than before.
- **Repeated notes and chords keep their voices** instead of taking new ones
  while the old ones still ring: fewer voices at once, and a ringing string is
  not cut off. This and faster code lower the DSP load, which should help
  against crackles in heavy patches (measured in an emulator only).

## release-2026-12-17: ZoomTris 1.12.0

ZoomTris only (the other effects of the earlier releases are unchanged).
ZDL header: ZoomTris `1.12`, effect id SFX 540 (was 528).

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `ZoomTris.ZDL` | 21,686 B | 6 | 40 | `b2e947226843e7608c7bfc3d132596ead7e13258c48bb2b489182dbc191b7a9a` |

Tested on the B1Xon 1.30; untested on other pedals.

**The effect id changed from 528 to 540.**

### ZoomTris 1.12.0

- The letter S in the big font has full top and bottom rows.
- The drum fill in the middle of the tune (bar 4) ends on a double snare: a fourth hit halfway through the last eighth.
- Newer title picture.

### MidiGate 0.10 (source only, not in `dist/`)

The USB MIDI gateway for the G1on family (SFX 529, `src/midigate/`): notes in and out over USB, and a PC knob that makes the pedal ignore Program Change messages from the computer (default: ignore). Tested on the B1Xon 1.30 only. The title picture is a hand-edited `screen.png` (the MIDI DIN plug and "MIDI GATE").

## release-2026-12-14 (second): ZoomTris 1.11.0

ZoomTris only (the other effects of the earlier releases are unchanged).
ZDL header: ZoomTris `1.11`, effect id SFX 528.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `ZoomTris.ZDL` | 21,406 B | 6 | 40 | `80d296458014eae19415f054808fe02b092a2df948877a3f11df5c7490429743` |

Tested on the B1Xon 1.30; untested on other pedals.

### ZoomTris 1.11.0

- New title picture (logo), and the blinking "PLAY <note> TO START" text
  sits 1 pixel higher.
- The drum fill in the middle of the tune (bar 4) is three snare hits in
  place of hat, snare, hat.

## release-2026-12-14: ZoomTris 1.10.0, SongBox 1.19.0, MelodyBox 1.12.0, SndBank2 1.0.1, DrumBox 1.17.1

New effect **SndBank2** (the 127-sound bank), updated SongBox and MelodyBox
(they pick sounds from the bigger list), DrumBox with a new logo text, and
ZoomTris 1.10.0 (the other effects of the earlier releases are unchanged).
ZDL headers: ZoomTris `1.10`, SongBox `1.19`, MelodyBox `1.12`, SndBank2
`1.01`, DrumBox `1.17` (unchanged); effect ids as before, SndBank2 is SFX 532.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `ZoomTris.ZDL` | 21,542 B | 6 | 40 | `c64fc94e116e545245ef7597a913ae7824a26936781a443e4206d44f4bd19210` |
| `SongBox.ZDL` | 32,334 B | 8 | 52 | `f096d5995a96da16e40cf717436fb6b6bc5f06185fa727803777204ca763d988` |
| `MeloBox.ZDL` | 32,582 B | 8 | 25 | `0c86f543ce1818deb8b50fc42ae4d42f99554cbf48914d0bb2e26ee7674bf8e3` |
| `SndBank2.ZDL` | 31,387 B | 8 | 40 | `f157ab060a6ea3cc8ec006800ffbcd2e7ab0514569138f680be0685e5b9ee1c5` |
| `DrumBox.ZDL` | 32,511 B | 8 | 60 | `3695cacc5cc7bdda37d6a3cfc342105dc299ba2182b7c0cd8f52f0967b8166c2` |

Tested on the B1Xon 1.30; untested on other pedals (**Ctrl: Pedal in
ZoomTris is untested on the MS pedals**, and the new sound bank and the
changed SongBox / MelodyBox have not run on an MS pedal either).
Use **SndBank2 or SndBank** in a patch, not both. SongBox and MelodyBox
need 8 free flash blocks each and sit at the load limit, so keep a patch to
the combinations in [Using the effects together](docs/PATCH-CHAINS.md).

### SndBank2 1.0.1 (new)

- **127 sounds with 3-character names** (Pno, EP1, MgB, Vib, Tpt, ...) in
  groups of similar instruments: piano, organ, guitar, bass, plucked, tuned
  percussion, strings, ensembles, voices, brass, reeds, flutes, synth lead
  and pad, atmosphere. Most are General-MIDI programs, the rest own voices.
  Same 8 shared voices and MIDI channels 1-6 as SndBank; SongBox and
  MelodyBox show the names on their knobs. See the
  [README](src/sndbank2/README.md).
- **Own file `SndBank2.ZDL`**, SFX 532; `SndBank.ZDL` (9 sounds) stays as it
  is. The sound codes are not the same as SndBank's: a song or melody saved
  with one bank plays other sounds with the other.
- After a visit to another patch the sound tables are rebuilt when the patch
  comes back (the memory they sit in can be reused by the other patch).
  Before, a patch could play only the drums after you returned to it.

### SongBox 1.19.0

- **Bass and Keys pick a sound by name and have a separate volume.** The
  value is now the sound code (None, then the bank's sounds) and a volume
  step, no longer `sound * 20 + level`. **A song saved with 1.17 needs its
  Bass and Keys set again.** The two volume options (BVOL, KVOL) are on the
  MENU.
- Works with SndBank (9 sounds) and SndBank2 (127 sounds); the split of the
  stored value follows the bank's size.
- After a patch change SongBox waits about 0.15 s before it moves its knobs
  to the patch's values (the Bass / Keys split depends on the bank's size).
  The song starts about 0.1 s later after a patch change.
- New screen picture.

### MelodyBox 1.12.0

- **SOUND1, VOL1, SOUND2 and VOL2 in the MENU:** a sound by name (or None)
  and volume steps per track (8 with SndBank, 4 stored with SndBank2);
  reads the longer list of SndBank2 (up to 127 sounds). Works with SndBank and SndBank2. **Check the sounds of a
  melody saved with 1.1.0**: the stored value is read in a new way.
- Safer patch switching: the patch is loaded only after its values have
  held still for about 0.2 s, and the MENU option is taken from the patch
  (a quick switch between two patches could write the other patch's sound
  into it).
- Declared DSP cost 25 (measured).

### DrumBox 1.17.1

- New logo text ("DRUM MACHINE", no version number) and a plain mix loop
  for voices at a steady gain. No other change.

### Known issues

- A patch can show EDITED for about a second when you switch patches
  quickly back and forth, while it loads; it goes away by itself.

### ZoomTris 1.10.0

- **Play with the pedal's buttons.** New first knob **Ctrl**: Notes (default,
  the guitar plays as before) or Pedal. With Pedal the arrow buttons play:
  LEFT, RIGHT, DOWN and UP (= turn, and start / restart). The pitch tracker is
  off, the OS ignores the arrows while the game is on screen, HOME and MENU
  still leave. The title reads "PRESS UP TO START". The buttons go back to
  the OS when the effect is off, not on screen, or replaced. The switch is
  built in for the G1on family and, from the firmware images only, for the
  MS-70CDR, MS-50G and MS-60B.
- **The knobs changed order:** Ctrl, Left, Right, Down, Turn, Level, Input
  (1.0.0: Left, Down, Right, Turn, Level, Input). A patch saved with 1.0.0
  needs the knobs set again.
- Lighter on the DSP: after the music has ended (about 12 s into a game) the
  sound code no longer runs while nothing sounds, the pitch tracker reads a
  held note every second call, and the screen state is looked up every 4th
  call. In the emulator bench the mean load of a call fell from 22.6 % to
  17.0 % (worst call about 50 %); the picture is unchanged.
- Uses the extended [gamepad](src/common/gamepad/README.md) library
  (`gp_keys.h`: the pedal's buttons as game buttons).

## release-2026-12-13: ZoomTris 1.0.0

New effect, nothing else changes (the other effects of the earlier
releases are unchanged). ZDL header: ZoomTris `1.00`, effect id SFX 528.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `ZoomTris.ZDL` | 20,054 B | 5 | 40 | `a2111f1b41d8ce290f0e208928b91ee136512dbecd8eaee47cd69773414dad57` |

Tested on the B1Xon 1.30; untested on other pedals.

### ZoomTris 1.0.0

- **A falling-block game on the pedal's screen, played with the guitar.**
  Four notes (default E2, G2, A2, E4) move left, move right, drop and turn
  the piece; a note can be learnt by turning its knob and playing it.
- Own look: well with hollow landed cells, SCORE / LINES / NEXT / LEVEL boxes,
  animations for cleared rows, landing and GAME OVER.
- Sounds for moves, turns, landings, cleared rows and GAME OVER, plus music
  while a game runs: Korobeiniki (traditional) as a pulse-wave melody over a
  triangle bass with a bass fill, and a one-at-a-time chiptune drum track.
- Knobs: Left, Down, Right, Turn, Level, Input (Mute or Play the guitar).
- Uses the new [gamepad](src/common/gamepad/README.md) library (pitch tracker,
  note-to-button map, live screen).

## release-2026-12-04: MelodyBox 1.1.0, SndBank 1.1.0

Both together (MelodyBox's second-instance channels 5 and 6 need the new
SndBank; the other effects of release-2026-12-03 are unchanged). ZDL
headers: MelodyBox `1.10`, SndBank `1.10`.

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `MeloBox.ZDL` | 31,926 B | 8 | - | `9319983181d6a536e06154f6942d7b3948ec2f82a3cc21e59fe4a5b805209376` |
| `SndBank.ZDL` | 12,859 B | 4 | - | `ca9afa39545e79a9c3bf7c7fdd7bd55285d218e6331a668d9fb800229890fbbb` |

Tested on the B1Xon 1.30; untested on the MS pedals.

### MelodyBox 1.1.0

- **Two MelodyBoxes in one patch play together** (four tracks, e.g.
  `MelodyBox | SndBank | MelodyBox | Floppy | DrumBox`). The first one in
  the chain leads: the second plays the same step with its tempo and
  starts and stops with it; its own footswitch only mutes it. Only the
  first one drives DrumBox. With a SongBox that has a song, both follow
  SongBox as before.
- The second MelodyBox plays on MIDI channels 5 and 6 (the first keeps 1
  and 2, SongBox 3 and 4); a third one plays on its own voices.
- Smaller file (31,926 B, was 32,659 B) through the linker's size options.

### SndBank 1.1.0

- **MIDI channels 1-6** (were 1-4), for the second MelodyBox.

## release-2026-12-03: SongBox 1.17.0, MelodyBox 1.0.0, SndBank 1.0.0, DrumBox 1.17.0, Floppy 1.1.0, AutoKnob 1.11.0, AutoKnob 2 1.11.0

SongBox, MelodyBox, SndBank and DrumBox must be released together (older
versions don't sync with MelodyBox or play through SndBank). ZDL headers:
SongBox `1.17`, MelodyBox `1.00`, SndBank `1.00`, DrumBox `1.17`, Floppy
`1.10`, AutoKnob `1.11`, AutoKnob 2 `1.11`.

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 32,319 B | 8 | - | `f5e3ba8ee72af744e022f3916ba3eed96b45ca6ed48b8ac52425a0ce8b6c920f` |
| `SongBox.ZDL` | 32,310 B | 8 | - | `5e9665b8a0888356459efd384bb60569a1ac36b01e2d4f08dc267a969fcf7580` |
| `MeloBox.ZDL` | 32,659 B | 8 | - | `73582bae7c6cbab00cc90c450d83d39848cc70596f6e317f523f518ba6c9edf4` |
| `SndBank.ZDL` | 12,827 B | 4 | - | `2237c2e68aa39076310c647bbba7af3398106023750cd80384c12a8033b3eda5` |
| `Floppy.ZDL` | 4,075 B | 1 | 1 | `e4d1dddc5185c893a030533d098df1edbd4baf56c2b3aa019ebbf5f6391c591b` |
| `AutoKnb1.ZDL` | 12,210 B | 3 | 6 | `39978e233a7317bda9528ca44841c27afe431c5d27382a237b6a889c4fcdfc63` |
| `AutoKnb2.ZDL` | 15,750 B | 4 | 10 | `1d40c70a958015bddd554d041b662aa083bd5e330652a4e7476f82ece20b2a61` |

Tested on the B1Xon 1.30. On the MS pedals only DrumBox has run (MS-70CDR,
by a user); everything else should work there, but is untested.

### AutoKnob 1.11.0 and AutoKnob 2 1.11.0

- **Floppy and SndBank are never a target** (Slot shows "---" for them),
  with the rest of the storage group SFX 530-539.
- **Fix: AutoKnob could write into the slot of the effect that replaced
  it.** Swapping AutoKnob for another effect in the same slot (e.g.
  MeloBox) left AutoKnob's values in the new effect. Both AutoKnobs now
  write nothing once their own place in the patch holds another effect.
- **An effect without any knob** (some stock effects) shows "---" in Slot
  and no longer breaks the Knob picture (a rectangle).
- AutoKnob 2: the saved-values knobs 7 to 9 are named "Data" (as in
  SongBox, MelodyBox and SndBank).
- ZDL headers show `1.11`; the effect ids are 518 and 519 as in 1.10.0 /
  1.0.0.

### SndBank (new)

- **One sound source for the whole patch:** SndBank plays the notes of
  MelodyBox (MIDI channels 1, 2) and SongBox (channels 3, 4) over the MIDI
  bus, with 8 voices shared by all of them and a sound and level per
  channel. A patch needs only one SndBank (a second one cost so much DSP
  time that a 5-effect patch crackled), e.g. `SongBox | Floppy |
  MelodyBox | SndBank | DrumBox`.

### SongBox

- **Bass and chords through SndBank** on MIDI channels 3 and 4 (was its own
  instruments); without a SndBank a simple saw of its own.
- **Less DSP time per call:** knob limits checked every 8th call, the other
  effects' info looked at one slot per call.

### SongBox

- **Leads MelodyBox:** with a song and a MelodyBox in the patch, MelodyBox
  plays on SongBox's clock: the same tempo and swing, starting and stopping
  with the song. The melody starts again at the song's bar 1 each time the
  song loops (a melody shorter than the song repeats inside it). SongBox
  still drives DrumBox.
- **MENU: PLAY removed.** The song always loops while the footswitch is on;
  footswitch off stops it. This made room for the MelodyBox sync with all
  149 rhythms.
- **MENU: LENGTH renamed CH/BAR** ("Chords per bar:" 1 / 2 / 4, were BAR /
  HALF / BEAT): "LENGTH" read like the song's length. Saved songs keep
  their setting.

### DrumBox

- **Less DSP time:** the drum players work voice by voice (24 % -> 17 % of
  a call in a 5-effect patch), the kit check reads fewer samples per call.
- **Fix: the pedal could freeze after an effect was deleted or a patch
  loaded.** When DrumBox landed in a slot whose memory still held another
  effect's data, part of its state started from those leftovers. DrumBox
  now clears its whole state when it starts.
- **Synced to MelodyBox:** with MelodyBox in the patch, DrumBox plays its own
  song at MelodyBox's tempo, starts and stops with it and stays in time
  (lined up at every quarter note). DrumBox alone and with SongBox play as
  before.

### MelodyBox

- **Follows SongBox:** with a SongBox that has a song in the patch,
  MelodyBox plays at the song's position, tempo and swing; its own TEMPO
  setting isn't used and its footswitch only mutes it. Added while the song
  plays, it comes in at once at the right place. With an empty song,
  MelodyBox leads as before.
- **DrumBox follows:** same tempo, starts together at step 1 / beat 1 (after
  a patch change once DrumBox's kit is ready), stops together.

## SongBox 1.14.1 (unreleased)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 31,663 B | 8 | 60 | `27bdfe1fcc277328854f040ae9ed46892accb869ee193f549d31a6757ed06cc0` (1.10.1, unchanged) |
| `SongBox.ZDL` | 32,230 B | 8 | 52 | `e409b834a6ac7a84cd6cdf7593e056d4705ef6652e1aa6576e29ec48f9305a67` |
| `Floppy.ZDL` | 3,499 B | 1 | 1 | `83bf4f0bb2b06ce1e8a53f0475ee62a6e1b4a69c307979af52760a338ba8f66f` (1.0.1, unchanged) |
| `AutoKnb1.ZDL` | 12,146 B | 3 | 6 | `b880b5e5beb07f203f94cdff2e1f5f4c9506da1196158052be57bf314620e463` (1.10.0, unchanged) |
| `AutoKnb2.ZDL` | 15,726 B | 4 | 10 | `e8ae0e2845f279d9c8cdda043bca310315a60a1817b70e616bf64f88d74adb2c` (1.0.0, unchanged) |

The ZDL header still shows `1.14`.

### SongBox

- **Fix: switching patches could erase a Floppy in the next patch.** For a
  moment after a patch change SongBox still runs while the pedal already
  holds the next patch's effects. If that patch had Floppies that belong to
  another effect, SongBox could take them for its own and overwrite them.
  SongBox now leaves every Floppy alone once its own place in the patch
  holds another effect.

## AutoKnob 1.10.0, AutoKnob 2 1.0.0 (2026-11-22)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 31,663 B | 8 | 60 | `27bdfe1fcc277328854f040ae9ed46892accb869ee193f549d31a6757ed06cc0` (1.10.1, unchanged) |
| `SongBox.ZDL` | 32,166 B | 8 | 52 | `aa8ef53dd7b5fa664d018043ad4d42fe117b9706feb8e0796d5630f8aed8508c` (1.14.0, unchanged) |
| `Floppy.ZDL` | 3,499 B | 1 | 1 | `83bf4f0bb2b06ce1e8a53f0475ee62a6e1b4a69c307979af52760a338ba8f66f` (1.0.1, unchanged) |
| `AutoKnb1.ZDL` | 12,146 B | 3 | 6 | `b880b5e5beb07f203f94cdff2e1f5f4c9506da1196158052be57bf314620e463` |
| `AutoKnb2.ZDL` | 15,726 B | 4 | 10 | `e8ae0e2845f279d9c8cdda043bca310315a60a1817b70e616bf64f88d74adb2c` |

The ZDL headers show `1.10` (AutoKnob) and `1.00` (AutoKnob 2).

### AutoKnob 2 (new)

- **Two LFOs, each moving a knob of another effect** in the same patch,
  stock effects too. Per LFO: Slot and Knob (the target), Shape (Sine,
  Tri, Saw, Ramp, Sqr, S&H), Rate (0.05 to 10 Hz), Low and High (the sweep
  range), Phase (0 to 345 degrees) and Show.
- The knobs are a small menu: knob 1 / 4 picks a row (TARGET, WAVE, RANGE,
  OTHER) of LFO 1 / 2, the two knobs next to it set that row's values.
  Page 3 holds the menu's saved values and can't be turned.
- With the same Rate the two LFOs run locked together; Phase sets the
  offset between them.
- Both LFOs start Off (Slot Off), Show Off.
- A separate effect (SFX 519): it can sit next to AutoKnob in the same
  patch. Floppy, AutoKnob and another AutoKnob 2 are never a target.

### AutoKnob 1.10.0

- **Renamed to AutoKnb1** (file `AutoKnb1.ZDL`), next to AutoKnb2. **New
  effect id (SFX 518, was 523)**: patches saved with the old AutoKnob lose
  it, add AutoKnb1 to them again. Delete the old `AutoKnob.ZDL` from the
  pedal when you install the new file.
- Slot goes up to the pedal's last chain position and Knob up to the
  target's last knob; past the end Slot shows "---".
- New default: Slot 0 (the first effect). Show stays Off by default.
- AutoKnob 2 is never a target.
- Version jumps from 1.0.0 to 1.10.0: the ZDL header shows major.minor
  ("1.10"), as for DrumBox and SongBox.

Tested on the B1Xon 1.30; the other G1on family pedals and the MS pedals
are untested.

## AutoKnob 1.0.0 (2026-11-20)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 31,663 B | 8 | 60 | `27bdfe1fcc277328854f040ae9ed46892accb869ee193f549d31a6757ed06cc0` (1.10.1, unchanged) |
| `SongBox.ZDL` | 32,166 B | 8 | 52 | `aa8ef53dd7b5fa664d018043ad4d42fe117b9706feb8e0796d5630f8aed8508c` (1.14.0, unchanged) |
| `Floppy.ZDL` | 3,499 B | 1 | 1 | `83bf4f0bb2b06ce1e8a53f0475ee62a6e1b4a69c307979af52760a338ba8f66f` (1.0.1, unchanged) |
| `AutoKnob.ZDL` | 11,930 B | 3 | 6 | `4b31f629d196317280794d1daddc49d6941b6596813e16c4b2dcd5d469ff25aa` |

The ZDL header shows `1.00`.

### AutoKnob (new)

- **An LFO for another effect's knob.** AutoKnob makes no sound: it moves
  one knob of another effect in the same patch, stock effects too (a
  filter sweep on an auto-wah, a tremolo from a level knob, a wobbling
  drive).
- Knobs: Slot and Knob pick the target (shown by the effect's and the
  knob's names), Wave (Sine, Tri, Saw, Ramp, Sqr, S&H), Rate (0.05 to
  10 Hz), Low and High (the sweep range; High below Low sweeps upside
  down), Show (the target's knob page follows the LFO).
- Footswitch off or another target: the knob goes back to its own
  setting. With Show off, saving the patch keeps the knob's own setting.
- Floppy and another AutoKnob are never a target (Slot shows "--"):
  Floppy's knobs hold its stored data, such as SongBox's song.

Tested on the B1Xon 1.30 (stock auto-wah, stock bass amp); the other G1on
family pedals and the MS pedals are untested.

## SongBox 1.14.0 (2026-11-18)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 31,663 B | 8 | 60 | `27bdfe1fcc277328854f040ae9ed46892accb869ee193f549d31a6757ed06cc0` (1.10.1, unchanged) |
| `SongBox.ZDL` | 32,166 B | 8 | 52 | `aa8ef53dd7b5fa664d018043ad4d42fe117b9706feb8e0796d5630f8aed8508c` |
| `Floppy.ZDL` | 3,499 B | 1 | 1 | `83bf4f0bb2b06ce1e8a53f0475ee62a6e1b4a69c307979af52760a338ba8f66f` (1.0.1, unchanged) |

The ZDL header shows `1.14`.

### SongBox

- **Bass and chords on their own knobs.** Volume and Instr are replaced
  by **Bass** and **Chords**: each picks a sound and its level, shown as
  "PB:70" or "Or1:55". The level goes from 00 (off) to 95 in steps of 5,
  50 = unchanged, as the old Volume. Any chords sound goes with any bass
  sound. Defaults PB:70 and Or1:70, as loud as before.
- Bass names: PB (precision bass, was BG), O1, O2, Sy (the organs' and
  the synth's basses, were B1, B2, BS), Tr (triangle, was BT).
- The Instr kits are gone, with the chords-only kits, the bass-alone kits
  and Mute: set a level to 0 instead. Or1, Or2 and Syn with their own bass
  are Or1 + O1, Or2 + O2 and Syn + Sy.
- Saved patches: both knobs read the old Volume / Instr values as new
  ones, so set them again.

Tested on the B1Xon 1.30; the MS pedals are untested.

## SongBox 1.10.2 (2026-11-17)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 31,663 B | 8 | 60 | `27bdfe1fcc277328854f040ae9ed46892accb869ee193f549d31a6757ed06cc0` (1.10.1, unchanged) |
| `SongBox.ZDL` | 32,294 B | 8 | 52 | `38d3eea55dc65683362f9096c114fe8e49c68a848f011a381045cb0419e50f24` |
| `Floppy.ZDL` | 3,499 B | 1 | 1 | `83bf4f0bb2b06ce1e8a53f0475ee62a6e1b4a69c307979af52760a338ba8f66f` (1.0.1, unchanged) |

The ZDL header still shows `1.10`. Saved patches stay as they are.

### SongBox

Fixes for switching between patches that hold SongBox and DrumBox. The
pedal loads the new patch's knob values a moment after the effects start
running, and SongBox read them too early:

- The drums no longer go out of sync after a patch change. DrumBox could
  still be counting in (at the Tempo saved on DrumBox) when SongBox's
  first bar started.
- The new patch's song plays from the start, instead of the previous
  patch's rhythm for a moment.
- Switching between song patches no longer asks to save a patch you didn't
  change.

Tested on the B1Xon 1.30; the MS pedals are untested.

## DrumBox 1.10.1, SongBox 1.10.1 (2026-11-17)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 31,663 B | 8 | 60 | `27bdfe1fcc277328854f040ae9ed46892accb869ee193f549d31a6757ed06cc0` |
| `SongBox.ZDL` | 32,294 B | 8 | 52 | `3fc8da493b6de3e738bbf06184ce3b407c74cff5cffde22441007cff31253452` |
| `Floppy.ZDL` | 3,499 B | 1 | 1 | `83bf4f0bb2b06ce1e8a53f0475ee62a6e1b4a69c307979af52760a338ba8f66f` (1.0.1, unchanged) |

The ZDL header still shows `1.10`. Saved patches stay as they are.

### DrumBox and SongBox

- The Tempo knob is a plain knob again: no own tap button on the MS pedals.
  With the tempo-knob flag of 1.10.0, an MS-70CDR offered a delay-style
  tap mode on the effect, which worked but differed from the pedal's TEMPO
  screen (there you can tap the footswitch or the knob). Tap the tempo on
  the pedal's TEMPO screen; at Pedal (the default) the effect follows it.
  Tested on the B1Xon; the MS pedals should behave as described (untested
  with 1.10.1).

## DrumBox 1.10.0, SongBox 1.10.0 (2026-11-17)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 31,663 B | 8 | 60 | `922cc79c9b49591840f79b5aca928587f239cdfbdd0ed2756a68a84319a89e51` |
| `SongBox.ZDL` | 32,294 B | 8 | 52 | `016bea7d65e901b6b2bc2b97c5a2a830f076d5f4ab68c730cb2facbb76099701` |
| `Floppy.ZDL` | 3,499 B | 1 | 1 | `83bf4f0bb2b06ce1e8a53f0475ee62a6e1b4a69c307979af52760a338ba8f66f` (1.0.1, unchanged) |

All three work on the B1Xon 1.30; the MS pedals are untested.

Version numbers jump to 1.10.0 so they match the ZDL header's version
field, which holds 4 characters: the header shows major.minor (`1.10`), and
bug-fix releases (1.10.1) keep it. Floppy keeps its own numbering.

### DrumBox

- **Pedal Tempo (the new default):** the first Tempo value, before 40 BPM,
  follows the pedal's tempo (G1on family: the BPM of the settings menu and
  the rhythm / looper; MS pedals: tap tempo / TEMPO; MIDISTOMP: the MIDI
  clock's tempo, in whole BPM). The BPM values moved up one knob step, so
  patches saved with an older DrumBox play 1 BPM slower (re-set Tempo once).
  The Tempo knob carries the tempo-knob flag of Zoom's own delays, which
  should let the MS pedals offer tap tempo for it (untested on MS pedals).
  Tested on the B1Xon.
- Updated logo.

### SongBox

- **Pedal Tempo (the new default):** as DrumBox's, the first Tempo value
  follows the pedal's tempo, and a DrumBox it drives follows it too. The BPM
  values moved up one knob step: patches saved with an older SongBox play
  1 BPM slower (re-set Tempo once). Use it with this DrumBox (older DrumBox
  versions play 1 BPM faster when driven). The Tempo knob carries the
  tempo-knob flag of Zoom's own delays, which should let the MS pedals offer
  tap tempo for it (untested on MS pedals). Tested on the B1Xon.

## DrumBox 1.1.2, SongBox 1.0.1, Floppy 1.0.1 (2026-11-13)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | DSP cost | sha256 |
|---|---|---|---|---|
| `DrumBox.ZDL` | 31,511 B | 8 | 60 | `92b254f092d6cb3df7422f46fddc64d877660d6deab7673af1e16932c8f82287` |
| `SongBox.ZDL` | 32,094 B | 8 | 52 | `8baf7f1653438f4a5040cc14ee9bd2400237553ed15bdb66e00ca90f7358b2e9` |
| `Floppy.ZDL` | 3,499 B | 1 | 1 | `83bf4f0bb2b06ce1e8a53f0475ee62a6e1b4a69c307979af52760a338ba8f66f` |

All three work on the B1Xon 1.30; the MS pedals are untested.

### All effects

- **No code from Zoom's effects in the ZDLs any more.** Own OnOff and knob
  handlers (`build/own_handlers.asm`, with TI's call stub) and Leemuzhko's
  40-byte `Dll_` replace the stock LineSel handlers and the NoiseGate
  `Dll_`. The stock blobs are gone from the repository. Checked on the
  B1Xon 1.30: load, knobs, footswitch, and knob values after save, patch
  switch and power cycle.

### DrumBox 1.1.2

- **Kit knob:** a kit renders only once the Kit knob has rested ~145 ms,
  so turning through kits costs no render time.
- A drum lane's first sample is started in its own call (no spike when a
  drum starts).
- The 9 knob handlers are 16-byte stubs into one shared body (as SongBox
  and Floppy): 31,511 B (was 32,666), alloc 28,740 (was 29,540), still 8
  flash blocks.

### SongBox 1.0.1

- **Less CPU:** about 16 % of the DSP time per call on average (1.0.0
  ~21 %), and lower peaks:
  - the next step's notes are worked out mid-step (look-ahead), so the
    call where they start does only a copy (note start ~10 % → ~1 %);
  - faded voices run on silently, so their tables and code stay in the
    cache (the worst call ~60 % → ~45 %);
  - levels and LFOs once per 8-sample block, and a note starts at the
    start of a call (at most 7 samples early);
  - wavetables of 512 instead of 2,048 points, built 4x faster after
    loading or a patch change (sounds the same);
  - song checksums only after a patch change, a lighter packer and edit
    path: fewer clicks while turning Chord.
- **Instr knob:** the kit changes once the knob has rested ~145 ms, so
  turning through the kits doesn't click.
- Same sound as 1.0.0 (A/B tested on the pedal with the electric piano).
- **Declared DSP cost 52** (1.0.0 declared 45, too low: a patch could be
  accepted and then crackle). Measured in heavy patches: SongBox with
  stock effects that leave it less room crackled sometimes, so the pedal
  now refuses those patches.
- Smaller (32,094 B, alloc 29,852 of the ~30,104 that load): the song
  packer's small helpers are called instead of inlined, and the DrumBox
  beat per rhythm is stored as a small code.
- All 149 rhythms are still there.
- Updating from 1.0.0: songs saved in Floppy load as before. A song that
  was only in memory (not saved in a Floppy) is lost.

### Floppy 1.0.1

- Declared DSP cost 1 (was 2): Floppy does no audio work.
- 3,499 B (was 3,691), still 1 flash block.
- Songs saved with Floppy 1.0.0 load.

### Tools

- `tools/g1on_sysex.py` (renamed from `zoom1_files.py`) can also read the
  current patch (`patch`), set a knob live (`knob`) and switch patches
  (`program`); `tools/g1on_keepalive.py` (renamed from
  `zoom1_keepalive.py`). New `tools/README.md`.
- `build/linker.py`: the own handlers and the 40-byte `Dll_` are the only
  path; the LineSel / divf / knob3 / attributes options are gone. It
  refuses an object that needs the float-divide, push / pop or call-stub
  helpers.
- Docs: firmware math functions and why they aren't used yet
  (`docs/HARDWARE-NOTES.md`), cache misses on rarely-run work and the
  look-ahead (`docs/ZDL-CPU-TIPS.md`), new size tips.

## SongBox 1.0.0, Floppy 1.0.0, DrumBox 1.1.1 (2026-11-09)

Files in `dist/` and on the Releases page:

| File | Size | Flash blocks | sha256 |
|---|---|---|---|
| `SongBox.ZDL` | 32,326 B | 8 | `ef9239112477ede388b3abe0ca178bcd15ef6b1280cf92f6616d544ac4296790` |
| `Floppy.ZDL` | 3,691 B | 1 | `e25b75a41ecf67b85a990426155fe0dfde051a686033aaede7a3c6307f971dc4` |
| `DrumBox.ZDL` | 32,666 B | 8 | `7789e38c411ea85f66d2a688a97d59a163ddba5135bee74166bf4c1324fa3726` |

All three work on the B1Xon 1.30; the MS pedals are untested.

### SongBox 1.0.0 (new)

Chord song sequencer. Songs of up to 128 bars (chord + one of 3 rhythms
each, 149 patterns: nearly one per DrumBox style beat plus variations and
arpeggios) written on the pedal, played by Organ1 (jazz), Organ2 (rock),
electric piano, marimba, kalimba, synth (saw) or pluck chords with a bass
guitar (precision bass), Organ1's, Organ2's, the synth's or a triangle
bass (Instr knob: 48 kits: every chords and bass pairing, each chords part
alone, each bass alone, Mute; names like "Or1+BG", "EPCh", "B2"), with
MENU settings (play once / loop, chord octave, chord every bar / half /
beat). Saved in the patch through Floppy. Drives DrumBox in the same patch.

Since the 0.7 beta in the repository:

- A song written without Floppy is kept when an empty Floppy is added to
  the same patch, and saved into it (Full if it doesn't fit).
- Knob names are rewritten only when their text changes.
- Defaults: rhythms Rock / Rk16b / Randm, Volume 70.
- New screen picture; Rock plays only chord tones.
- A SongBox being replaced by a Floppy in its own slot never reads that
  slot as a Floppy.
- Size: all instruments run on one engine (an instrument is data),
  rarely-run code is called instead of inlined, rhythms are stored sparse,
  all tables sit in one struct, texts in one string pool copied by one
  routine, bar lists copied by one routine. Alloc 30,104 B, the largest
  known to load on the G1on family.

### Floppy 1.0.0 (new)

Silent storage effect that saves SongBox's song in the patch (106 bits per
copy, up to 4 copies).

### DrumBox 1.1.1

1.1.0 was not released on its own; its changes are in 1.1.1.

- **Follow mode:** with SongBox in the same patch, DrumBox plays the song's
  beats, fills and tempo bar by bar and starts and stops with it. Knows the
  G1on family, MS-70CDR 2.10, MS-50G 3.10 and MS-60B 2.10 (the MS pedals
  untested). DrumBox's footswitch off mutes the drums but keeps the song's
  place.
- Tempo now goes up to 250 BPM (was 240).
- Count-in is always 2 bars, and only when the song starts while the kit is
  still rendering. A Kit change no longer stops the song: the beat goes on
  and the new drums come in as they are ready.
- Beats and fills are kept in `src/drumbox/patterns/patterns.json` (data
  for a future editor) instead of Python code.
- Smaller knob setup code at load (-288 B), still 8 flash blocks.
- Moved to `src/drumbox/`.

### Tools and libraries

- `build/linker.py`: new options `rela_const_base` (the `.const`
  relocations share one dynamic symbol, offsets as addends, as Zoom's own
  effects do), `drop_attributes` and `anon_edit_syms` (knob handler symbols
  without names); `compact_edit_stubs` now also takes a knob over 150 (the
  shared handler gets the 200-step law); calls from the audio function into
  `.text` are fixed.
- **zmenu** (`src/common/zmenu/`): C library for knob menus and data saved
  through Floppy, used by SongBox.
- `build/zdl_build.py`: shared build helpers for SongBox and Floppy.
- `python -B build.py` without `--out` now builds SongBox and Floppy into
  `dist/`, as DrumBox already did.

## 1.0.1 (2026-10-26)

- Fixed: replacing DrumBox with a delay played about 1 s of loud noise.
  The kit cache stays in the slot's memory, and the delay played it as
  audio. Samples are now stored in a form that reads as silence.
- Fixed: after DrumBox had been used, every later change from one delay to
  another clicked until the pedal was restarted. DrumBox's own variables
  now sit at the end of its memory, which a delay overwrites first.
- Same size as 1.0.0 (8 flash blocks).
- Documentation: the main README holds only what all effects share (with
  a small screen picture, a demo video link and a download link per
  effect); DrumBox's features, install size and controls moved to
  `drumbox/README.md`. Its Controls table lists each knob's values.
  `docs/HARDWARE-NOTES.md` explains how a following effect gets the
  slot's memory.
- Linker: an `.obj` may declare `extern unsigned int _<audio>_Info[]`,
  resolved to the effect's `effectTypeImageInfo` (as in themanro's
  linker). No change to DrumBox's build.

## 1.0.0 (2026-10-24)

First release (`dist/DrumBox.ZDL`, 32,714 B, sha256
`98968175517719d139289d69008fee0012bda59fc366b51d8b69e8ff2d3644db`).

- In the SFX category.
- 8 lanes, 150 beats and 150 fills (including Random), 22 kits,
  two-section song with Skip and middle fills, Tempo 40-240 BPM.
- Saved knob values load with patches (G1Xon).
- Kits rendered once into a cache: ~15 % DSP while playing; the cache is
  checked and re-rendered after patch switches.
- Count-in while a kit renders: the closed hi-hat renders first and counts
  quarter notes; the song starts at beat 1 on the bar after the kit is
  ready, after 1 count bar or an even number.
- No crash fill on the song's first downbeat after a kit change or patch
  switch.
