# cpuprobe — load meter for test builds

`cpuprobe.h` measures how much of each audio call an effect uses. It is
for test builds only (never in a release): the effect times its call with
the C674x time-stamp counter (TSCL), keeps the peak and the mean over
8,192 calls (~1.5 s) and writes both, in % of the time between two calls,
into a knob field of the first Floppy in the patch. A USB patch read shows
them.

## Use

Build an effect with `--cpuprobe` (SongBox, DrumBox, MelodyBox, SndBank):

| Effect | Floppy knob field |
|---|---|
| SongBox | 1 |
| DrumBox | 2 |
| MelodyBox | 3 |
| SndBank | 8 |

Vampire has `--probe` instead: it writes into its own slot, not a Floppy,
field 7 = mean %, 8 = peak %, every 1,024 calls (~0.19 s).

Each field holds `peak % << 6 | mean %` (peak 0..127, mean 0..63). Field 9
gets the measured call period / 256, a rough check of the scale (127 at
180 MHz). Several probes can run in one patch, each in its field.

Options, defined before the include:

| Define | What |
|---|---|
| `CP_WIN`, `CP_WIN_SH` | Calls per report (a power of 2) and its log2; default 8,192 and 13 |
| `CP_SPLIT` | Mean % in field `CP_FIELD` - 1 and peak % in `CP_FIELD`, each up to 255, for loads over 63 % mean or 127 % peak |

MelodyBox also has `--cpuparts`: its audio call in 8 parts, fields 1..8
(entry, MIDI out + knob lock, storage, DrumBox + SongBox clock, knobs,
knob names, playback, its own voices). Fields 4..7 are 8 bits wide in the
patch: there only the mean is complete.

## Rules

- The meter writes the Floppy's record row (what a patch read and a save
  see), not the table row that effects storing data in the Floppy read.
  **Don't save the patch while a probe runs:** the saved Floppy would hold
  the meter values, and SongBox would load them as a song.
- Written only on the G1on family (B1Xon 1.30, the test pedal), only when
  a slot's record says Floppy (SFX 530) and the slots before it look like
  effect records.
- Peaks scatter: an OS interrupt takes ~12..15 % of a call now and then and
  lands in whichever call runs. Compare means and repeated reads.
- Probes add code: check the load limit (SongBox's probe fits only with
  fewer rhythms, `--rhythms 132`).

Findings it gave: `docs/ZDL-CPU-TIPS.md` (MelodyBox's knob names).
