# Using the effects together in a patch

SongBox, MelodyBox, DrumBox, SndBank and Floppy are made to work
together. Put them into one patch and they find each other: no cables,
no settings to connect them. This page shows which ones to combine and
in which order, with examples.

Tested on the B1Xon and G1Xon (G1on family). On the MS pedals this should
work the same way, but it is untested.

## What each effect does

| Effect | Makes sound? | What it does in the patch |
|---|---|---|
| [SongBox](../src/songbox/README.md) | Yes | Plays your chord song: bass and chords. Leads the others |
| [MelodyBox](../src/melodybox/README.md) | Yes | Plays your melody (two tracks, e.g. a melody and a bass line) |
| [DrumBox](../src/drumbox/README.md) | Yes | Plays the drums |
| [SndBank](../src/sndbank/README.md) | Yes | The instrument: plays the notes of SongBox and MelodyBox with nicer sounds (34: organs, electric pianos, guitars, basses, marimba, synths, ...). Also stores data |
| [SndBank2](../src/sndbank2/README.md) | Yes | The same instrument with 127 sounds instead of 34, but SndBank's sounds are better: start with SndBank. Also stores data. Use it **instead of** SndBank, never both |
| [Floppy](../src/floppy/README.md) | No | Silent. Gives SongBox or MelodyBox more room to save the song |
| [MidiGate](../src/midigate/README.md) | No | Silent. Connects the patch with USB MIDI: a keyboard on a computer or phone plays SndBank, and the notes of SongBox and MelodyBox go to the computer. G1on family; MS pedals from version 1.14 (untested) |

Think of it as a small band:

- **SongBox and MelodyBox** are the players who know the song.
- **SndBank** is their instrument. Without it they still play, but with a
  plain built-in sound ("Sw" on the sound setting).
- **DrumBox** is the drummer. It follows SongBox, or MelodyBox if there
  is no song.
- **Floppy** is a notebook: more room to save a long song.

## Four simple rules

1. **One SndBank (or SndBank2) per patch is enough.** It plays for everybody (SongBox
   and MelodyBox at the same time). It can be in any slot. Songs and melodies
   store their sounds as numbers of the bank, so after changing from SndBank
   to SndBank2 (or back) pick the sounds again.
2. **Saving goes to the right.** SongBox and MelodyBox save the song
   first in their own knobs, then in the SndBank and Floppies **after
   them** in the chain, up to the next SongBox or MelodyBox. So put a
   Floppy right after the effect that should use it.
3. **Who leads:** SongBox with a song sets the tempo and starts and stops
   everything. Without SongBox (or with an empty song), MelodyBox leads.
   DrumBox follows whoever leads; alone it plays on its own.
4. **The footswitch of the leader** starts and stops the music. The
   footswitch of DrumBox only mutes the drums: they stay in time.

## Examples

The chains read from left to right, as on the pedal's screen.

### 1. Drums only

```
[ DrumBox ]
```

- A drum machine to play guitar along with. Pick a beat, fill and kit
  on DrumBox's knobs.
- The other slots are free for guitar effects.

### 2. A song with bass, chords and drums

```
[ SongBox ] → [ SndBank ] → [ DrumBox ]
```

- Write the chords on SongBox, bar by bar (see the
  [SongBox README](../src/songbox/README.md#writing-a-song)).
- SndBank plays the bass and chords. Choose their sounds in SongBox's
  MENU (BASS and KEYS).
- DrumBox plays the beat that goes with each bar's rhythm, with fills,
  at the song's tempo. Its knobs show "Song" while SongBox drives them;
  only Level and Kit are yours.
- The song is saved in SongBox's knobs and in SndBank (it is right after
  SongBox).
- Footswitch SongBox on: the song plays from bar 1 in a loop.
- How the SongBox editor is laid out (MENU, the bars, END, INFO, and the part
  the pedal screen shows): [picture](images/songbox-editor.png).

### 3. A longer song

```
[ SongBox ] → [ SndBank ] → [ Floppy ] → [ DrumBox ]
```

- Same as example 2, with a Floppy for more room.
- When SongBox's knob names blink **Can't save: FULL!**, the song is too
  long to save. Add a Floppy after SongBox (or after its SndBank) and it
  is saved there.
- How much room is left: turn SongBox's "Bar" knob to INFO, it shows
  **Free** and **Used**.

### 4. A melody with drums

```
[ MelodyBox ] → [ SndBank ] → [ DrumBox ]
```

- Write the notes on MelodyBox (TRK1 and TRK2) and choose their sounds in
  its MENU (SOUND1, SOUND2).
- MelodyBox sets the tempo (MENU → TEMPO). DrumBox plays the beat and
  fills you set on its own knobs, in time with the melody. All DrumBox
  knobs stay yours.
- After a patch change MelodyBox waits until DrumBox has loaded its kit,
  then both start together.
- Footswitch MelodyBox on: melody and drums start together.
- How the MelodyBox editor is laid out (MENU, TRK1, TRK2, INFO, and the part
  the pedal screen shows): [picture](images/melodybox-editor.png).

### 5. A long melody, no drums

```
[ MelodyBox ] → [ SndBank ] → [ Floppy ]
```

- The Floppy gives the melody more room (see the FULL message in
  example 3; MelodyBox shows Free / Used on its INFO page).
- Two slots are left for guitar effects.

### 6. Everything together

```
[ SongBox ] → [ Floppy ] → [ MelodyBox ] → [ SndBank ] → [ DrumBox ]
```

- SongBox leads: MelodyBox and DrumBox play along with the song, at its
  tempo. The melody starts again at step 1 each time the song loops.
- One SndBank plays the bass and chords of SongBox and both tracks of
  MelodyBox.
- Saving: SongBox's song goes into the Floppy (right after SongBox),
  MelodyBox's melody into the SndBank (right after MelodyBox). Each
  effect keeps to its own part.
- This uses all 5 slots of a G1on / B1on pedal: no room for guitar
  effects.

## Guitar effects in the same patch

- The guitar passes through all of our effects.
- An effect placed **after** a sound-making effect also changes its sound:
  a distortion after DrumBox distorts the drums too. To keep the backing
  clean, put guitar effects in the first slots, before SongBox,
  MelodyBox, SndBank and DrumBox. A reverb at the end can be nice on
  everything.
- Slots per patch: 5 on the G1on / B1on family, 6 on the MS-50G and
  MS-70CDR, 4 on the MS-60B.

## Tips

- **Store the patch** after writing a song or melody, as with any knob
  change. Changing the patch before storing loses the changes.
- **Store before you add, move or delete effects** in a patch with a
  song. A new effect placed before SongBox moves it one slot and its
  unsaved changes are lost.
- **Don't turn the knobs** of Floppy, SndBank or the "Data" knobs of
  SongBox and MelodyBox: they hold your saved song. They are locked and
  spring back.
- **Crackles:** the patch is too heavy for the pedal. Take out one
  effect, for example a guitar effect.
- **Install all of them from the same release.** An older DrumBox doesn't
  follow MelodyBox, an older SongBox uses every Floppy in the patch.

## Known issues

- Deleting the Floppy that holds SongBox's song clears the song at once.
- Adding a Floppy after moving effects around once cleared MelodyBox's
  melody. Store the patch before changing the chain.
