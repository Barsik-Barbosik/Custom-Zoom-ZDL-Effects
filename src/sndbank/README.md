# SndBank — sound source for MelodyBox and SongBox

<img src="../../docs/images/sndbank.png" width="538" height="358" alt="SndBank screen image">

SndBank (`SndBank`, SFX 531) plays the notes MelodyBox and SongBox send to
it. Put one SndBank anywhere in the same patch; it finds its notes by
itself. On its own it is silent and passes the audio through.

The notes come over the [MIDI bus](../common/midibus/README.md). SndBank
works like a multi-channel MIDI synth: it plays channels 1-6 from every
sender, and each sending effect keeps to its own channels (MelodyBox 1
and 2, SongBox 3 and 4, a second MelodyBox 5 and 6). One SndBank serves all of them, e.g.
`SongBox | Floppy | MelodyBox | SndBank | DrumBox`: every effect in a
chain costs the pedal some DSP time of its own, and a second SndBank made
that patch crackle. Its 8 voices are shared: a repeated note goes back to
the voice that played it last, any other takes a free voice, else the oldest
one. A sender gone from the chain ends its notes.

- **28 sounds:** two engines (a wavetable engine, `instruments/`, and a string model,
  `strvoice.h`), 8 voices shared by the channels
  (MelodyBox's tracks play one note at a time each, SongBox's bass one and
  its chords three). The sender sets each channel's sound with Program
  Change (sound 0 … 27 in the order below, grouped by kind) and its volume with CC 7; the
  sender keeps these settings itself. Until they arrive a channel plays JzO
  at normal volume. A new volume plays at once, a new sound from the next
  note. Voices that are silent are not computed (less DSP load).
- **Volumes are matched:** at the same volume setting the sounds are about
  equally loud.

| No. | Sound | What |
|---|---|---|
| 0 | JzO | jazz organ |
| 1 | ThO | theatre organ, round pipes, deep tremulant |
| 2 | VxO | 60s combo organ |
| 3 | RkO | rock organ |
| 4 | WhO | ballad organ: the lowest drawbar and a whistle on top, slow rotary |
| 5 | Wur | Wurlitzer electric piano |
| 6 | Tin | bright tine electric piano |
| 7 | Clv | clavinet, round and woody (string model) |
| 8 | Cl2 | clavinet, bright: the other pickup (string model) |
| 9 | Hps | harpsichord (string model) |
| 10 | Gtr | steel-string acoustic guitar (string model) |
| 11 | ClG | clean electric guitar (string model) |
| 12 | NyG | nylon guitar (string model) |
| 13 | OvD | overdriven guitar (string model; one amp for all its notes) |
| 14 | Hrp | harp (string model) |
| 15 | FgB | finger bass |
| 16 | WmB | warm bass |
| 17 | RdB | round bass, long sustain |
| 18 | Tri | triangle bass |
| 19 | SyB | synth bass |
| 20 | Mar | marimba |
| 21 | Kal | kalimba |
| 22 | Syn | synth, two detuned saws |
| 23 | SqL | square lead with vibrato |
| 24 | Chp | chiptune pulse |
| 25 | Fth | lead with a fifth on top |
| 26 | Acd | acid |
| 27 | Plk | pluck |

A chord's notes start one audio call (0.18 ms) after the other, so their
set-up does not add up in one call.

- **No knobs to play with.** All 9 knobs are storage for the sender's song
  or melody (like a Floppy) and are locked: a turn springs back. Each is named `Data` and shows
  `Data`.
- **Sound list:** SndBank publishes its sounds' names and its channels as
  an [info block](../common/fxinfo/README.md); MelodyBox and SongBox show
  these names and play their own voice when no SndBank plays their
  channels.
- **Footswitch off:** silent.

**The sound numbers changed in 1.11.0** (before: 9 sounds in another order).
A song or melody stores the number, so one saved with an older SndBank plays
other sounds: pick them again and save the patch. It needs SongBox 1.19.0 and
MelodyBox 1.12.0 or newer.

Version 1.11.0. Status: the sounds and their volumes work on the B1Xon 1.30
(G1on family), with the notes over the MIDI bus from MelodyBox and SongBox.
A heavy patch can still crackle now and then: 1.11.0 needs less DSP time than
the test builds before it, but not every patch was tried. Untested on the MS
pedals.

## Files

| File | Purpose |
|---|---|
| `sndbank.c` | Audio function `Fx_SFX_SndBank`: MIDI in (channels 1-6, every sender), 8 shared voices, knob lock |
| `instruments/` | The wavetable engine: `engine.c` (a wavetable voice driven by a record, `SsInst` in `engine.h`) and its Python mirror `engine.py`; one file per sound, named as on the knob (`JzO.py`, `Wur.py`, `FgB.py`, …), with its record and wavetable harmonics (`Kal` plays on `Mar`'s table, `Plk` on `Syn`'s); `pbass_model.py` = the string model of the basses `FgB`, `WmB` and `RdB`; `inst_lib.h` C helper |
| `sets.py` | Which instruments are built in (`"record:table"` pairs one file's record with another's wavetable) → `sndbank_instr.h` |
| `inst_lib.py` | Helpers shared by the instrument models (sine, decay coefficients, voice) |
| `strvoice.h` | The string engine (guitars, clavinets, harpsichord, harp, overdrive) |
| `string_proto.py`, `string_vars.py`, `string_more.py` | Its Python prototypes, render WAV previews (also a piano, not ported) |
| `synth_proto.py`, `organ_proto.py` | Synth and organ candidates on the wavetable engine, render WAV previews |
| `song_proto.py`, `pbass_proto.py`, `ep2_proto.py` | Render instruments over a short SongBox song (keys + bass pairs, bass variants, electric pianos) as WAVs |
| `build.py` | Generates `sndbank_instr.h`, builds `SndBank.ZDL` (`--out P`; `--cpuprobe` / `--cpuparts` / `--chain`: load meters, test builds only) |

Shared code: `src/common/midibus/midibus.h` (MIDI in),
`src/common/fxinfo/fxinfo.h` (the sound list),
`src/common/zmenu/zmenu.h` (firmware table).

Generated (edit `sets.py` and `instruments/`, not it): `sndbank_instr.h`.
