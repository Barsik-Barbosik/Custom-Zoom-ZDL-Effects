# MelodyBox — note sequencer / player

<img src="../../docs/images/melodybox.png" width="538" height="358" alt="MelodyBox screen image">

MelodyBox (`MeloBox`) plays two tracks of notes (for example a melody
and a bass line) through SndBank (`src/sndbank/`), the sound source, on MIDI
channels 5 and 6 (one SndBank in the patch plays every sender).
Without SndBank, MelodyBox plays both tracks itself with a simple
built-in voice each (a soft sawtooth synth, about as loud as SndBank's FgB);
SOUND1 / SOUND2 then show `Saw` (sound) and VOL1 / VOL2 set only its volume (the chosen
SndBank sound is kept for when SndBank is back). The guitar signal passes
through.

The pedal's three knobs show only a small part of the whole editor:

<img src="../../docs/images/melodybox-editor.png" width="800" alt="MelodyBox editor: MENU, TRK1, TRK2 and INFO rows, and what the pedal screen shows of each">

- **Knob 1** picks the mode: MENU (settings, the first value), TRK1 or
  TRK2 (edit that track's steps), then INFO.
- **TRK1 / TRK2: up to 128 steps** per track, shown three at a time on knobs 1-3. A knob's
  name is its step number (two digits; after 99 it counts 00, 01, ...
  again) plus the step's value: `01___` rest, `01Hld` hold (the note
  before goes on), `01_C2` a note, `01C#2` a sharp note. Notes go from C2
  to C5. The list starts with an empty item and ends with `END`.
- **INFO:** choose the last value on knob 1. While playing, its first name
  shows the playing step (`S:001`, `S:002`, `S:003`,
  ...); when stopped it reads `INFO`. The value under knob 2 alternates
  between `Free:` and `Used:` while the value under knob 3 shows the
  corresponding bit count, about every 1.5 seconds, like SongBox. `Used`
  includes the key and sound settings; if the melody needs more space than
  is available, `Free` shows the shortfall with a minus sign (`-27`) and
  `Used` the bits it needs. While playing, the names of knobs 2 and 3 show
  the note sounding on TRK1 and TRK2: a note symbol for its length (16th,
  8th, quarter, half; a dot after the name = dotted) and its name (`C#3`);
  a rest stays blank.
- **Knob 3 ("SCRLL")** moves the view: turned right, the knobs show steps
  01-02-03, then 02-03-04, and so on, ending with `END`. Both tracks keep
  the same view, so switching tracks shows the same steps.
- **Knob 2** sets the value of the step it shows (rest, C2 … C5, hold: hold
  is the last value). After a scroll it jumps to the new step's value.
  While knob 2 shows step 01, 05, 09, 13, ... the value text of knob 1
  (`TRK1` / `TRK2`) ends with a small mark, to count the beats.
- **MENU:** knob 2 picks the setting, the knob names ask its question and
  knob 3 gives the answer:

  | Setting | Question | Values |
  |---|---|---|
  | TEMPO | Song tempo is: | Pedal (default: the pedal's tempo), 40 … 250 BPM (not used while SongBox leads) |
  | SOUND1 | Trk1 sound is: | `None` (silent), then SndBank's sounds by name (the names come from SndBank's [sound list](../common/fxinfo/README.md); `Saw` = the built-in voice, when there is no list); default: the first sound |
  | VOL1 | Trk1 level is: | 8 volume steps: 13, 25, 38, 50, 63 (default), 75, 88, 100 |
  | SOUND2 | Trk2 sound is: | the same (default: the third sound) |
  | VOL2 | Trk2 level is: | the same as VOL1 |
  | LENGTH | Steps in song: | 16 (default), 32, 64, 128 (both tracks) |
  | GRID | Step grid is: | 1/16 (default), 1/8 (both tracks) |
  | CLEAR | Clear the song? | NO (default), YES: counts down `YES 5` … `YES 1`, then both tracks are empty and the knob shows `DONE`; NO or leaving the option stops the countdown |

- **Footswitch on plays** both tracks in a loop at the TEMPO setting; a rest
  is silent, holds make the note before longer. Footswitch off stops
  (while SongBox leads, it only mutes).
- **Drums:** a [DrumBox](../drumbox/README.md#synced-to-melodybox) in the
  same patch plays its own beats and fills along: at MelodyBox's TEMPO,
  starting at beat 1 with step 1 and stopping with it, kept in time at
  every quarter note. After a patch change MelodyBox waits until DrumBox's
  kit is ready, then both start. With a SongBox that has a song, SongBox
  drives DrumBox instead.
- **Follows [SongBox](../songbox/README.md):** with a SongBox in the same
  patch that has a song, SongBox is the clock: MelodyBox plays at the
  song's position (counted from its bar 1), tempo and swing, and starts
  and stops with it. The melody starts again at step 1 each time the song
  loops (a melody shorter than the song repeats inside it). Added while
  the song plays, MelodyBox comes in at once at the right place. With an
  empty song MelodyBox leads, as without SongBox.
- **Two MelodyBoxes in one patch play together** (four tracks, e.g.
  `MelodyBox | SndBank | MelodyBox | Floppy | DrumBox`): the first one in
  the chain leads and the second plays the same step with the first's
  tempo, starting and stopping with it (its own footswitch only mutes it).
  The second one plays on MIDI channels 7 and 8 of SndBank, a third one
  uses its own voices. (Before 1.13: channels 1 and 2,
  and 5 and 6; if you record them in a DAW through MidiGate, change the
  track channels. The second one needs SndBank 1.13 or SndBank2 1.02.) Only the first drives DrumBox. With a SongBox that
  has a song, both follow SongBox.
- **Knobs 4-9 hold stored data** (the start of the saved melody) and
  are locked: a turn springs back. Each is named `Data` and shows
  `Data`.

Version 1.13.0. Status: the step editor, both tracks, the settings, playback over SndBank
and the own voices, saving / loading with the patch, DrumBox following
and following SongBox work on the B1Xon 1.30 (G1on family). Untested on the MS pedals.

## Saving with the patch

The melody is saved after each change (about half a second after the last
turn, like SongBox); store the patch as usual to keep it.

- **Where:** MelodyBox's own knobs 4-9 first, then SndBank and Floppy
  effects placed after MelodyBox (up to the next effect that saves its own
  data in Floppies). TEMPO, LENGTH and GRID are saved with the melody (a
  TEMPO other than Pedal takes a little room). SndBank also keeps SOUND1 and
  SOUND2 (sound and volume); without SndBank they are not saved.
- **Too big:** edits are kept in RAM even when the melody no longer fits.
  The knob names blink `Can't save: FULL!` while it is unsaved; you can keep
  editing, or add a Floppy after MelodyBox to make room. It is not stored in
  the patch until the melody fits and saves successfully.
- **Adding or removing** SndBank or a Floppy: the melody you have stays and
  is saved into the new set if it fits. If not, it stays editable in RAM and
  the warning blinks until it fits again.
- **With SongBox in the same patch:** each saves into the storage effects
  after it, up to the other one (see
  [Using the effects together](../../docs/PATCH-CHAINS.md)).
- LENGTH keeps only the steps up to it: steps after a shorter LENGTH are
  not saved.

- **Up to 128 steps.** Melody length 16, 32, 64 or 128 steps; step
  length 1/16 or 1/8 (8 bars of quarters and eighths fit in 64 steps of
  1/8).
- **Both tracks in one chain** of storage effects: track 2 follows track 1,
  so a short bass line takes only the space it needs; an empty track 2
  takes none.
- **Each step:** rest, hold (the note before goes on) or a note in a
  3-octave range. A pause before a note is just a rest step; a dotted note
  is a note with holds.
- **Saved in MelodyBox's own knobs 4-9, then SndBank and Floppy
  effects** placed after MelodyBox, packed: lengths and
  holds cost almost nothing, small steps between notes are cheap (both
  tracks share one key), and
  repeated rhythms or bars (also moved up or down the scale) are stored
  as short references. A typical melody fits MelodyBox + SndBank, some
  need one Floppy more; a melody with a bass line usually needs 1 Floppy
  (sometimes none, sometimes 2).

## Files

| File | Purpose |
|---|---|
| `melodybox.c` | Audio function `Fx_SFX_MeloBox`: step lists (2 tracks), knob names, step editing, MENU, playback |
| `build.py` | Runs `cl6x` and the linker → `MeloBox.ZDL` (SFX, gid 7, fxid 522); test builds: `--cpuprobe` (load meter), `--cpuparts` (the audio call's parts) |
| `packer/melopack.py` | Model of the storage format (the spec): packer, unpacker, size table and tests |
| `packer/melopack.h` | The format in C (decoder + packer), checked against the model on the pedal (`build.py --selftest decode` / `pack`) |
| `packer/melopack_vectors.txt` | Test vectors written by `melopack.py`, for checking the C version |
