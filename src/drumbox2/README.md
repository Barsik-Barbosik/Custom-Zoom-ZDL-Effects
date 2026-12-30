# DrumBox 2 — DrumBox with its drums in a file

<img src="../../docs/images/drumbox2.png" width="538" height="358" alt="DrumBox 2 screen image">

**In development, version 0.02. No download yet.**

DrumBox 2 is [DrumBox](../drumbox/README.md) with one difference: the drum
sounds and kits are not inside the effect. They are in a file of their own
on the pedal, `DRUMS2.BIN`, which the effect loads when the patch opens.
Beats, fills, songs, knobs and the 22 kits are the same as in DrumBox: see
its README for how to play it.

**Why a file:** the pedal limits how big an effect may be (about 30 KB
loaded), and DrumBox is at that limit. With the drums in a file about 8 KB
are free for new features, and the drum set can change without a new effect.

## Status

| What | State |
|---|---|
| Zoom B1Xon 1.30 | Works: kits load and play, also when a saved patch is opened again |
| G1on, G1Xon, B1on | Untested; should work, they share the B1Xon's firmware image |
| MS-70CDR, MS-50G, MS-60B | Not supported: the effect passes the guitar through, Kit shows `Err3` |
| SongBox, MelodyBox | Don't drive DrumBox 2 yet (they look for DrumBox's effect id) |

Category **SFX** (gid 7, fxid 523 = 0x20B), DSP cost 60. Files:

| File | Size | Flash blocks |
|---|---|---|
| `DRUMBOX2.ZDL` | 24,935 B | 7 |
| `DRUMS2.BIN` | 9,628 B | 3 |

DrumBox and DrumBox 2 have different ids and can be on the pedal together.
AutoKnob 1.0.0 and 1.10.0 used id 523 too (AutoKnob is 518 since the
2026-12-03 release): a patch saved with one of them shows DrumBox 2 in that
slot.

## The Kit knob

Kit shows the kit's name, or why there are no drums:

| Kit shows | Meaning |
|---|---|
| Ac1, Ac2, ... | The drum file is loaded |
| `Turn` | Not loaded yet: turn Kit, or open the patch again |
| `NoFile` | `DRUMS2.BIN` is not on the pedal |
| `Err3` | Unknown firmware, nothing was called |
| `Err5` | The file's size is wrong (over 16 KB, or damaged) |
| `Err6` | Reading the file failed |
| `Err7`, `Err8` | The file is damaged, or not a DrumBox 2 drum set |

Without the file the guitar passes through and the drums stay silent.

**After power-on the drums wait for you.** During the first ~24 seconds
DrumBox 2 doesn't load its file by itself, so a patch that is open at
power-on shows `Turn`. This is on purpose: if loading ever hung, the pedal
would otherwise hang again at every start.

## Known limitations

- Drums don't start by themselves after power-on (see above).
- Kits Syn1 and Syn2 are the longest: the last 0.08 s of their low tom's
  0.68 s is cut off, to make room for the file in memory. It should be too
  quiet to hear.
- In an emulator the other kits measured the same as DrumBox's; the two were
  not compared by ear on a pedal.

## The drum file

`drumset.py` packs DrumBox's drum tables and kit names (from
`../drumbox/kits.py`) into `DRUMS2.BIN`: a 100-byte header with format,
size, checksum and the place of each table, then the tables as the effect
reads them. The format is described at the top of the script.

| A new ... | takes about |
|---|---|
| kit made from existing drums | 13 B |
| synth drum | 40–60 B |
| resynthesized drum | 190 B |
| cymbal with a sampled start | 2,200 B |

The effect accepts files of up to 16 KB.

## Files

| File | Purpose |
|---|---|
| `drumbox2.c` | The effect: DrumBox's code, reading its drum tables from the loaded file |
| `drumfile.h` | Loads and checks `DRUMS2.BIN` (Kit knob handler) |
| `drumset.py` | Writes and checks the drum file, prints sizes |
| `build.py` | Builds the effect and the drum file |
| `screen.png` | The effect's screen picture (128 x 64) |

Patterns, kits, drums and the synth drums' code come from `../drumbox/`.

## Build

```
python -B build.py --out DIR            # DIR/DRUMBOX2.ZDL and DIR/DRUMS2.BIN
python -B build.py --bench --out DIR    # for an emulator: the drum file built in
python -B drumset.py --report           # size of each table and drum
python -B drumset.py --check DIR/DRUMS2.BIN ../../dist/DrumBox.ZDL
```

The sampled drums keep DrumBox's sample licence, also inside `DRUMS2.BIN`:
see [THIRD_PARTY.md](../../THIRD_PARTY.md).
