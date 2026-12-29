# SndBank2 — the 127-sound bank for MelodyBox and SongBox

<img src="../../docs/images/sndbank2.png" width="538" height="358" alt="SndBank2 screen image">

SndBank2 (`SndBank2`, SFX 532) is [SndBank](../sndbank/README.md) with a much
bigger sound list: 127 sounds instead of 34. Put one SndBank2 anywhere in the
same patch as MelodyBox and / or SongBox; it finds its notes by itself. On
its own it is silent and passes the audio through. Use SndBank2 **or**
SndBank in a patch, not both.

How it works with the senders is the same as SndBank: the notes come over
the [MIDI bus](../common/midibus/README.md) on channels 1-8 (a USB
keyboard through MidiGate 1, SongBox 3 and 4, MelodyBox 5 and 6, a second
MelodyBox 7 and 8), the 8 voices are shared
(a note takes a free voice, else the oldest one), the sender sets each
channel's sound with Program Change and its volume with CC 7, and the
sound list (names and channels) is published as an
[info block](../common/fxinfo/README.md), so MelodyBox and SongBox show the
names on their knobs.

- **Sounds:** 127, in groups of similar instruments (in this order):
  Piano, Organ, Guitar, Bass, Plucked, Tuned percussion, Solo strings,
  Ensembles, Voices, Brass, Reeds, Flutes, Synth lead, Synth pad,
  Atmosphere. Most are General-MIDI programs, the rest are own voices (e.g.
  Toy Piano, Moog / Reese / Sub / Acid / Wobble basses, Steel Pan, Hoover,
  glass and pulse pads). Each has a 3-character name shown on the sender's
  knob, such as `Pno`, `EP1`, `MgB`, `Vib`, and `Tpt`.
- **Many sounds are not good yet.** Several of them (basses especially) do
  not sound as they should; they may be improved or replaced in later
  versions. A later version can change what a sound code sounds like, so
  check the sounds of songs and melodies you keep after an update.
- **Sound codes differ from SndBank.** The sound list is not the same as
  SndBank's 34 sounds, so a song or melody saved with SndBank plays other
  sounds with SndBank2 (and the other way round). Pick the sounds again
  after changing the bank.
- **Volumes are saved coarsely.** SongBox and MelodyBox store each
  instrument's volume in the patch with only 2 bits with SndBank2 (3 bits
  with SndBank) to leave room for the 7-bit sound code: of the 8 volume
  steps on the menu SndBank2 remembers 4 (steps 1, 3, 5 and 7), SndBank all
  8. A volume on another step comes back as the next remembered one after
  a save and load (steps 0 and 1 as 1, 2 and 3 as 3, 4 and 5 as 5, 6 and 7
  as 7).
- **No knobs to play with.** All 9 knobs are storage for the sender's song
  or melody (like a Floppy) and are locked: a turn springs back. Each shows
  `Data`.
- **Footswitch off:** silent.

Version 1.0.2. Status: works on the B1Xon
1.30 (G1on family) together with SongBox, MelodyBox and DrumBox. Untested
on the MS pedals. The file is about 31 KB (8 flash blocks).

## How the bank came about

The idea was to create a General-MIDI bank. The sounds are built from
scripts for a small synth engine, and many of them did not sound like the
instrument they are named after, others were out of tune or silent. Those
were replaced with own voices. Then the set was reordered: instead of GM
order, the 127 sounds are grouped by kind of instrument (Piano, Organ,
Guitar, Bass, ...), so a sound is easier to find on a knob. So the bank
follows GM only in part and has no fixed program numbers.

## Files

| File | Purpose |
|---|---|
| `sndbank2.c` | Audio function `Fx_SFX_SndBank2`: MIDI in, 8 shared voices, knob lock, the sound list |
| `engine2.c`, `engine2.h` | The sound engine: wavetable voice with pitch envelope, FM / ring modulation, noise (SongBox's engine, extended) |
| `order.py` | The 127 sounds: order, groups and 3-character names |
| `instruments/` | Sound scripts (General-MIDI programs, own voices, synths, transients) |
| `gen.py` | Generates `sndbank2_instr.h` (sound tables) from the scripts |
| `levels.json` | Level of each sound |
| `build.py` | Builds `SndBank2.ZDL` (`--out` required until a release) |
| `screen.png` | The effect's screen picture (128 x 64) |

Shared code: `src/common/midibus/midibus.h` (MIDI in),
`src/common/fxinfo/fxinfo.h` (the sound list),
`src/common/zmenu/zmenu.h` (firmware table).
