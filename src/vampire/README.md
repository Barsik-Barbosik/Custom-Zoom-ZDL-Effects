# VAmpIRe — amp captures and cabinets from files

**In development, version 0.04. No download yet.**

![Vampire's screen](../../docs/images/vampire.png)

VAmpIRe plays a NAM capture (Neural Amp Modeler: a recording-based model of an
amp or pedal) and a cabinet impulse response (IR). The sounds are not inside
the effect: each one is a file of its own on the pedal, and two knobs pick
them. One effect can switch between up to 31 captures and 31 cabinets.

The name holds both parts: V-**AMP**-**IR**-E.

## Signal

(L + R) / 2 x Gain -> capture -> cabinet -> Reso, Mid, Pres -> x Level -> both sides

- The effect is mono: both outputs get the same sound.
- A part that is off or has no file is skipped.
- With both parts off the sound stays dry: the other knobs do nothing.

## Knobs

| Page | Knob | Values | What |
|---|---|---|---|
| 1 | Amp | Off, file names | The capture: every `.AMP` file on the pedal |
| 1 | Cab | Off, file names | The cabinet: every `.WAV` file on the pedal |
| 1 | Gain | 0..100 | Level into the capture, 50 = unchanged, 100 = +6 dB: higher drives it harder |
| 2 | Reso | -12..+12 | Bass around 80 Hz, in dB |
| 2 | Mid | -12..+12 | Middle around 400 Hz, in dB |
| 2 | Pres | -12..+12 | Treble, a shelf around 3 kHz, in dB |
| 3 | Qual | 22k, 33k, 44k, 48k | Sound quality of the capture, see below |
| 3 | IRLen | 512, 1024, 1920, 3968 | How much of the cabinet file (IR) may play, in samples, see below |
| 3 | Level | 0..150 | Level after everything, 100 = the files' level |

Gain is not the gain knob of the real amp: a capture holds one setting of it. Reso, Mid
and Pres change nothing at 0. They come after the capture, so they don't change its
distortion.

Amp and Cab go through the files in alphabetical order and show the first 6
characters of the name (5 on MS pedals). The last file is at full turn, however
many there are. Turning very fast can skip clicks.

When a file doesn't play, its knob shows why:

| Text | Meaning |
|---|---|
| `Turn` | MS pedals, not loaded yet after power-on: turn the knob one step, the saved file comes back |
| `None` | The patch's file is not on the pedal any more, or there are no files |
| `Bad` | The file is damaged or of a kind Vampire can't play |
| `OS?` | Unknown pedal firmware: files can't be read |

- **Adding or deleting files:** a patch remembers its files by a short code made
  from the name, so it finds them again when the order changes. The knob then
  moves to the file's new place, and the pedal may mark the patch as edited. A
  renamed file counts as a new one. In rare cases (about 1 in 200) two names have
  the same code, and a patch whose file is gone or has moved may load the other one.
- **Changing Amp or Qual:** the sound is dry for about 0.2 s, then the capture
  fades in.
- **After power-on:** on the G1on family the files load by themselves. On MS pedals
  Vampire doesn't load in the first 14 seconds, so a patch that is open at power-on
  shows `Turn`. This is on purpose until somebody has tried it there: if loading
  hung, the pedal would hang again at every start.
- **Capture with a cabinet:** many captures already contain one. Leave Cab off
  for them.

### Qual

Qual is the sound quality of the capture. A higher value is closer to the real amp
but needs more of the processor: if the sound crackles, turn it down.

The values are sample rates. Captures are made for 48 kHz, the pedal runs at
44.1 kHz, and Qual sets how fast the capture's network runs:

| Qual | How | Clean amp | High-gain amp |
|---|---|---|---|
| 22k | 44.1 -> 22.05 -> 44.1 kHz | -33 dB | -16 to -20 dB |
| 33k | 44.1 -> 33.1 -> 44.1 kHz | -32 dB | -20 to -22 dB |
| 44k | No resampling | -39 dB | -23 to -27 dB |
| 48k | 44.1 -> 48 -> 44.1 kHz | -72 dB | -43 to -52 dB |

- The last two columns are the difference from the capture at 48 kHz, calculated
  for four captures: a lower number is closer.
- The network is the same at every rate, no layers are left out. Its delays are
  shortened to fit the rate, so the tone stays close.
- Only the capture is resampled. Everything else always runs at 44.1 kHz.
- 44k is the default.
- The capture's sound comes 16 samples (0.4 ms) late, too little to notice.

### IRLen

IRLen is the most the cabinet may play. Longer gives fuller bass, shorter leaves more of
the processor for other effects in the patch.

| IRLen | Time | For |
|---|---|---|
| 512 | 12 ms | Patches with more effects, such as a compressor or delay |
| 1024 | 23 ms | Normal use, the default |
| 1920 | 44 ms | Vampire alone in the patch |
| 3968 | 90 ms | Long cabinet IRs; with a capture on the G1on family only at a low Qual |

- A cabinet never plays longer than its own sound: with a 16 ms IR, 1024, 1920 and
  3968 sound the same and need the same processor time.
- Turning IRLen doesn't load the file again.
- A lower IRLen lowers the real load (fewer crackles). The pedal's limit for the effects in a
  patch counts a fixed DSP cost, whatever IRLen is.

## Processor load

Average load. The G1on family column was measured on a B1Xon, the MS column is
calculated in an emulator; a real MS pedal probably needs more.

The rows with Cab are for IRLen 512. On the G1on family they were measured before Reso,
Mid and Pres were added: these need about 2 % more (emulator). The MS rows with Cab are
from an older, slower version.

| Playing | G1on family | MS pedals |
|---|---|---|
| Amp, 22k | 46 % | 24 % |
| Amp, 33k | 60 % | 29 % |
| Amp, 44k | 71 % | 33 % |
| Amp, 48k | 75 % | 36 % |
| Amp + Cab, 22k | 50 % | 31 % |
| Amp + Cab, 44k | 74 % | 41 % |
| Amp + Cab, 48k | 79 % | 43 % |

A longer IRLen needs more. Amp + Cab on the B1Xon:

| IRLen | 33k | 44k |
|---|---|---|
| 512 | not measured | 74 % |
| 1024 | 69 % | 80 % |
| 1920 | not measured | 90 % |
| 3968 | not measured | 108 %: too much |

Single moments need more than the average: on the B1Xon Amp + Cab goes over 100 %
at 44k and may crackle.

Nothing switches the capture off when the pedal is overloaded: it crackles. Then
choose a lower Qual or turn Cab off.

## Sound files

Captures must be converted. A cabinet `.wav` can be copied to the pedal as it is,
only with a name of at most 8 characters before `.WAV`; converting it saves space.

`vampire_files.py` converts on the PC (Python 3.8 or newer, nothing else to
install). The last word is the file's name on the pedal:

```
python -B vampire_files.py amp "My Amp.nam" TWIN      # makes TWIN.AMP
python -B vampire_files.py cab "My Cab.wav" MESA      # makes MESA.WAV
python -B vampire_files.py check TWIN.AMP MESA.WAV
```

| Option | What |
|---|---|
| `--out DIR` | Where to write the file |
| `--name TEXT` | Title stored inside the file (up to 15 characters); the pedal doesn't show it |

| File | Made from | Size | Flash blocks |
|---|---|---|---|
| `.AMP` | A `.nam` that contains the A2 Lite model | 7,532 B | 2 |
| `.WAV`, converted | A cabinet IR `.wav` | 340 to 8,020 B | 1 up to 44 ms, else 2 |
| `.WAV`, original | - | As it is | Size / 4,090 B, rounded up |

- **Captures:** only NAM's small A2 Lite model (3 channels, 1,871 weights) can
  run on these pedals. A `.nam` with several models is fine if A2 Lite is one of
  them; any other model is refused.
- **Cabinets, formats:** 44.1 or 48 kHz; 16, 24 or 32 bit or 32-bit float; mono,
  or the first channel of more. Others show `Bad`.
- **Cabinets, sound:** silence at the start and the end is removed and the level
  evened out; at most 3,968 samples (90 ms) are used. For an original `.wav` the
  effect does this itself while loading. The pedal reads only the first 40 KB of a
  longer file.
- **Why not longer:** every sample of the cabinet costs processor time. Most of a
  cabinet's sound is in the first 23 ms; a shorter IRLen loses mainly some low bass.
- **Cabinets converted with an older version** still work, but end at 23 ms:
  convert long ones again.
- **Converted cabinets** are normal `.wav` files, other programs can open them.
  Beside the sound they hold a checksum and the exact level.
- **Acoustic guitar IRs** (they make a pickup sound like an acoustic body) should work
  too: Amp Off, IRLen 1920. Not tried on a pedal yet.
- **Reverb IRs** are far too long: only their first 90 ms would play.
- Captures and IRs belong to their authors: check their terms before sharing
  converted files.

## On the pedal

| File | Flash blocks |
|---|---|
| `VAMPIRE.ZDL` | 7 |
| Each capture | 2 |
| Each cabinet | 1 or 2 (an original `.wav` can need more) |

1. Switch the pedal to a patch with stock effects only (see below), then copy
   `VAMPIRE.ZDL` and the sound files to the pedal.
   [Stomp Commander](https://barsik-barbosik.github.io/Stomp-Commander/) should
   do it (not tried with `.AMP` and `.WAV` yet).
2. Names: at most 8 characters and the extension; upper or lower case doesn't
   matter. Start them differently: the knob shows only the first 5 or 6 characters.
3. Add Vampire to a patch and turn Amp or Cab to the file.

**Loading over USB:** when a computer makes the pedal load a patch (copying files, a
Program Change), the pedal has little working memory for it, and reading Vampire's files
needs some of that. On the B1Xon 15 switches in a row worked, but a rare freeze can't be
ruled out; unplugging the pedal ends it. So copy files while a stock patch is open.

Category **SFX** (gid 7, fxid 517 = 0x205), DSP cost 150. The pedal refuses a
patch whose costs add up to more than its budget (210 on the G1on family), so
Vampire leaves room for light effects only.

## Status

| Pedal | State |
|---|---|
| B1Xon 1.30 | The newest version (new knob order, Reso / Mid / Pres) is not tested yet. The one before works: file names on the knobs, all four rates, saved patches find their files (also after adding or deleting files), files load at power-on. With a cabinet 33k is clean, 44k clicks sometimes. Original and converted cabinets sound the same. No gap heard when changing the cabinet |
| G1on, G1Xon 1.21, B1on 1.30 | Untested; should behave like the B1Xon |
| MS-70CDR 2.10, MS-50G 3.10, MS-60B 2.10 | Emulator only: file names, captures and cabinets work |

## Files

| File | Purpose |
|---|---|
| `vampire.c` | The effect: file loading, capture, cabinet, knobs |
| `vampire_files.py` | Makes and checks the sound files; the format is described at its top |
| `a2net.h` | The NAM network, written for this effect; its top explains how it saves time |
| `screen.png` | The effect's picture, 128x64 |
| `build.py` | Builds the effect |

File reading comes from `../common/zfile/zfile.h`. The first builds used the network
code of [themanro/ZoomMultistompZDL](https://github.com/themanro/ZoomMultistompZDL),
which showed that A2 Lite can run on these pedals.

## Build

```
python -B build.py --out DIR/VAMPIRE.ZDL
```
