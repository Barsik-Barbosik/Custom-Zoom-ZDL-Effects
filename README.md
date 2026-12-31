# Custom Zoom ZDL effects

Custom effects (ZDL) for Zoom pedals of the MultiStomp / G1on / B1on family.

| Effect | Screen | Category | What it is                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | Demo                                                                                                                                                                                                                                 | Download |
|---|---|---|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|---|
| [AutoKnob](src/autoknob/README.md) | <a href="src/autoknob/README.md"><img src="src/autoknob/screen.png" width="192" height="128" alt="AutoKnob on the pedal's screen"></a> | SFX | LFO that moves a knob of another effect in the patch, stock effects too: six waves, Rate, Low / High range, optional knob page that follows                                                                                                                                                                                                                                                                                                                                                                                    | —                                                                                                                                                                                                                                    | [Releases](../../releases) |
| [AutoKnob 2](src/autoknob2/README.md) | <a href="src/autoknob2/README.md"><img src="src/autoknob2/screen.png" width="192" height="128" alt="AutoKnob 2 on the pedal's screen"></a> | SFX | Two LFOs, each moving a knob of another effect: AutoKnob's waves, Rate and range per LFO, plus Phase; with equal Rates they run locked together                                                                                                                                                                                                                                                                                                                                                                                | —                                                                                                                                                                                                                                    | [Releases](../../releases) |
| [DrumBox](src/drumbox/README.md) | <a href="src/drumbox/README.md"><img src="src/drumbox/screen.png" width="192" height="128" alt="DrumBox on the pedal's screen"></a> | SFX | Drum machine: 150 beats, 150 fills, 22 kits, songs of two sections                                                                                                                                                                                                                                                                                                                                                                                                                                                             | [Video](https://www.youtube.com/watch?v=9CBZu1qY9KA "DrumBox: a custom drum machine effect for Zoom pedals that load ZDL effects")                                                                                                   | [Releases](../../releases) |
| [SongBox](src/songbox/README.md) | <a href="src/songbox/README.md"><img src="src/songbox/screen.png" width="192" height="128" alt="SongBox on the pedal's screen"></a> | SFX | Chord song sequencer: songs of up to 128 bars written on the pedal, two organs, electric piano, marimba, kalimba, synth and pluck chords with five basses, each part with its own level, drives DrumBox. Needs Floppy                                                                                                                                                                                                                                                                                                          | [Video](https://www.youtube.com/watch?v=gUxR2dt5vnY "SongBox + MelodyBox + DrumBox playing together on one pedal")                                                                                                                   | [Releases](../../releases) |
| [MelodyBox](src/melodybox/README.md) | <a href="src/melodybox/README.md"><img src="src/melodybox/screen.png" width="192" height="128" alt="MelodyBox on the pedal's screen"></a> | SFX | Note sequencer: two tracks of up to 128 steps written on the pedal, played through SndBank (or a simple built-in voice without it); follows SongBox's clock; two MelodyBoxes in one patch play in sync (4 tracks)                                                                                                                                                                                                                                                                                                              | [Video](https://www.youtube.com/watch?v=gUxR2dt5vnY "SongBox + MelodyBox + DrumBox playing together on one pedal")<br>[Video2](https://www.youtube.com/watch?v=wytX672rLx0 "Demo: MelodyBox + MelodyBox") | [Releases](../../releases) |
| [MidiGate](src/midigate/README.md) | <a href="src/midigate/README.md"><img src="src/midigate/screen.png" width="192" height="128" alt="MidiGate on the pedal's screen"></a> | SFX | USB MIDI gateway for the G1on family and, from version 1.14, the MS pedals (untested on a real one), on the stock Zoom firmware (no MIDISTOMP needed). Works both ways: it receives notes and events from external devices (a keyboard or DAW, through a computer or phone, plays SndBank with key velocity; MidiGate + SndBank is the smallest chain) and sends the notes and events of MelodyBox and SongBox out to external devices. By default the pedal ignores Program Change messages from USB while it is on (PC knob) | — | [Releases](../../releases) |
| [Floppy](src/floppy/README.md) | <a href="src/floppy/README.md"><img src="src/floppy/screen.png" width="192" height="128" alt="Floppy on the pedal's screen"></a> | SFX | Silent storage effect: saves SongBox's song in the patch                                                                                                                                                                                                                                                                                                                                                                                                                                                                       | —                                                                                                                                                                                                                                    | [Releases](../../releases) |
| [SndBank](src/sndbank/README.md) | <a href="src/sndbank/README.md"><img src="src/sndbank/screen.png" width="192" height="128" alt="SndBank on the pedal's screen"></a> | SFX | Main sound source for MelodyBox and SongBox: fewer sounds than SndBank2, but they sound better. 34 sounds (organs, electric pianos, clavinets, guitars, harp, basses, mallets, synths), 8 shared voices, notes arrive over the MIDI bus; silent on its own. Also holds song and melody data, like a Floppy                                                                                                                                                                                                                     | —                                                                                                                                                                                                                                    | [Releases](../../releases) |
| [SndBank2](src/sndbank2/README.md) | <a href="src/sndbank2/README.md"><img src="src/sndbank2/screen.png" width="192" height="128" alt="SndBank2 on the pedal's screen"></a> | SFX | Sound source with more sounds (127), but SndBank sounds better: many sounds here (basses especially) still do not sound good and may be improved or replaced in later versions. 8 shared voices, notes arrive over the MIDI bus; silent on its own. Also holds song and melody data, like a Floppy. Use it instead of SndBank, not together                                                                                                                                                                                    | — | [Releases](../../releases) |
| [ZoomTris](src/zoomtris/README.md) | <a href="src/zoomtris/README.md"><img src="src/zoomtris/screen.png" width="192" height="128" alt="ZoomTris on the pedal's screen"></a> | SFX | Falling-block game on the pedal's screen, played with the guitar: four notes (or the pedal's arrow buttons) move and turn the pieces; chiptune tune, bass and drums                                                                                                                                                                                                                                                                                                                                                            | — | [Releases](../../releases) |
| [ZoomCraft](src/zoomcraft/README.md) | <a href="src/zoomcraft/README.md"><img src="src/zoomcraft/screen.png" width="192" height="128" alt="ZoomCraft on the pedal's screen"></a> | SFX | **Beta, not final.** 3D block world on the pedal's screen, played with the pedal's own buttons: walk, dig blocks and build; hills, caves, lakes and trees, a new world each time or one of 99 fixed ones. **Made for the G1on family**; experimental on MS pedals (works in an emulator, never tried on a real one)                                                                                                                                                                                                                                                   | — | [Releases](../../releases) |

How to combine SongBox, MelodyBox, DrumBox, SndBank and Floppy in one
patch, with examples: [Using the effects together](docs/PATCH-CHAINS.md).
More effects will follow.

## Pedals

These pedals use the ZDL effect format (`.ZDL` files):

| Pedal | Zoom G1Xon | Zoom G1on | Zoom B1on | Zoom B1Xon | Zoom MS-70CDR | Zoom MS-50G | Zoom MS-60B |
|---|---|---|---|---|---|---|---|
| Firmware | 1.21 | 1.21 | 1.30 | 1.30 | 2.10 | 3.10 | 2.10 |
| AutoKnob | Untested | Untested | Untested | **Works** | Untested | Untested | Untested |
| AutoKnob 2 | Untested | Untested | Untested | **Works** | Untested | Untested | Untested |
| DrumBox | **Works** | Untested | Untested | **Works** | **Works** | Untested | Untested |
| SongBox + Floppy | **Works** | Untested | Untested | **Works** | Untested | Untested | Untested |
| MeloBox + SndBank | Untested | Untested | Untested | **Works** | Untested | Untested | Untested |
| MidiGate | Untested | Untested | Untested | **Works** | Untested (from 1.14) | Untested (from 1.14) | Untested (from 1.14) |
| ZoomTris | Untested | Untested | Untested | **Works** | Untested | Untested | Untested |
| ZoomCraft (beta) | Untested | Untested | Untested | **Works** | Emulator only (from 0.10) | Emulator only (from 0.10) | Emulator only (from 0.10) |

Emulator only: works in an [emulator](https://github.com/Senty3kat/zoom-ms-emulator) with
that pedal's stock firmware, never tried on a real pedal.

Not supported: the newer pedals that use `.ZD2` effects instead of ZDL
(MS-50G+, MS-60B+, MS-70CDR+, G1Four / G1XFour, B1Four / B1XFour,
A1Four / A1XFour, G3n / G3Xn, G5n, B3n, ...).

Reports for other pedals are welcome. Please open an issue with the
pedal, firmware and what happened.

> **Use at your own risk.** Custom effects run code on the pedal's DSP. A
> bad effect can freeze the pedal when it is selected; power-cycle it and
> delete the effect. Keep a backup of your pedal's effects before
> installing anything.
> This project is not affiliated with or endorsed by Zoom.

## Install

Download an effect's `.ZDL` from the [Releases](../../releases) page
(also in `dist/`). Each effect's README gives its category, how many free
flash blocks it needs and its DSP cost (the pedal refuses a patch whose
effects' costs add up to more than its budget, 210 on the G1on family).

Install it like any other effect with
[Zoom Effect Manager 2](https://zoomeffectmanager.com/en/): add the
ZDL to its custom folder and write it to the pedal. Or try my new
[Stomp Commander](https://barsik-barbosik.github.io/Stomp-Commander/)
([source](https://github.com/Barsik-Barbosik/Stomp-Commander)): a browser
app (Chrome or Edge) that copies ZDLs straight from a PC folder to the
pedal over USB, nothing to install. Or you can still use my old Zoom
Firmware Editor: add the ZDL to the pedal's firmware updater file and run
the updater.

## Building

You only need this to change an effect.

- **TI C6000 Code Generation Tools:** the standalone 8.3.15
  ([ti.com/tool/C6000-CGT](https://www.ti.com/tool/C6000-CGT)) or 8.5.0.LTS
  from Code Composer Studio 20.x. `build.py` looks at `TI_CGT_ROOT`, then at
  `C:/ti/...`.
- **Python 3.8+** with Pillow; numpy only for fitting new drum samples.

```
pip install -r requirements.txt
```

Each effect has its own `build.py`; see its README for the commands.

| Path | What |
|---|---|
| `src/drumbox/` | DrumBox: DSP (`drumbox.c`), beats and fills (`patterns/patterns.json`), kits (`kits.py`), drums (`drums/`), build and preview scripts |
| `src/drumbox2/` | DrumBox 2: DrumBox with its drums in a file (`drumbox2.c`), file loader (`drumfile.h`), drum file packer (`drumset.py`), build script |
| `src/songbox/` | SongBox: DSP (`songbox.c`), patterns (`patterns/patterns.json`), song packer (`packer/`) |
| `src/floppy/` | Floppy: the storage effect that saves zmenu effects' data in the patch |
| `src/autoknob/` | AutoKnob: DSP and knob driver (`autoknob.c`), build script |
| `src/autoknob2/` | AutoKnob 2: two LFOs, knob menu and knob driver (`autoknob.c`), build script |
| `src/melodybox/` | MelodyBox: DSP and note sequencer (`melodybox.c`), melody packer (`packer/`), build script |
| `src/sndbank/` | SndBank: the sound source for MelodyBox and SongBox (`sndbank.c`), its instruments (`instruments/`, `sets.py`), build script |
| `src/sndbank2/` | SndBank2: the 127-sound bank (`sndbank2.c`, sound scripts in `instruments/`), build script; described in its [README](src/sndbank2/README.md) |
| `src/midigate/` | MidiGate: USB MIDI <-> midibus gateway (`midigate.c`), build script |
| `src/zoomtris/` | ZoomTris: the falling-block game (`zoomtris.c`), build script |
| `src/zoomcraft/` | ZoomCraft: the 3D block world (`zoomcraft.c`), its pictures (`textures.png`, `screen.png`) with their generators, build script |
| `src/shooter/` | Shooter (in development): shooter and treasure hunt in ZoomCraft's block world (`shooter.c`), its pictures (`textures.png`, `sprites.png`, `screen.png`) with their generators, build script; described in its [README](src/shooter/README.md) |
| `src/vampire/` | Vampire (in development): NAM captures and cabinet IRs from files on the pedal (`vampire.c`), sound file converter (`vampire_files.py`), build script; described in its [README](src/vampire/README.md) |
| `src/common/gamepad/` | gamepad: the guitar as a game controller (pitch tracker, note-to-button map) and the live screen (`gamepad.h`), described in its [README](src/common/gamepad/README.md); tested on the B1Xon only |
| `src/common/zmenu/` | zmenu: C library for knob menus and data saved through Floppy (`zmenu.h`), layout generator (`zmenu_gen.py`) |
| `src/common/midibus/` | midibus: C library for MIDI messages between ZDL effects in one chain (`midibus.h`), port layout, rules and cost in its [README](src/common/midibus/README.md); tested on the B1Xon only |
| `src/common/fxinfo/` | fxinfo: an info block an effect publishes for the other effects in the chain (SndBank's sound names for MelodyBox; `fxinfo.h`), layout and rules in its [README](src/common/fxinfo/README.md); tested on the B1Xon only |
| `src/common/notebus/` | notebus: SndBank's voice settings, set by MelodyBox (`notebus.h`; its note events were replaced by midibus), described in its [README](src/common/notebus/README.md) |
| `src/common/cpuprobe/` | cpuprobe: load meter for test builds (`cpuprobe.h`; `--cpuprobe` in the build scripts): peak / mean % of an audio call into a Floppy knob, read over USB; see its [README](src/common/cpuprobe/README.md) |
| `src/common/zfile/` | zfile: reads a file from the pedal's flash with the firmware's own functions and lists the files by name (`zfile.h`); G1on family (tested on the B1Xon), MS pedals in an emulator only |
| `build/` | The linker that turns the TI object file into a ZDL, based on repeat98's, with additions (see its header); shared build helpers (`zdl_build.py`) |
| `tools/` | Experimental G1on-family USB SysEx tools (full backup, effect files, patch read, live knob set, patch switch), used during development; see [tools/README.md](tools/README.md) |
| `docs/HARDWARE-NOTES.md` | What was learned on the hardware: load limit, `_init`, knob ranges, DSP load, ... |
| `docs/CROSS-PEDAL-ZDL-SUMMARY.md` | What one ZDL needs to run on both the MS pedals and the G1on family |
| `docs/ZDL-SIZE-TIPS.md` | What made our ZDLs smaller (flash and load limit), with measured savings |
| `docs/ZDL-CPU-TIPS.md` | What made our effects cheaper to run (load probes, pipelined loops, work spread over calls), measured |
| `dist/` | The current builds of the effects |

## Inspiration and documentation

These effects stand on the work of these projects:

- [repeat98/ZoomMultistompZDL](https://github.com/repeat98/ZoomMultistompZDL):
  a ZDL toolchain (TI compiler + reverse-engineered Python linker) with ABI
  documentation and Airwindows ports for the MS-70CDR.
- [themanro/ZoomMultistompZDL](https://github.com/themanro/ZoomMultistompZDL):
  a fork of repeat98's toolchain with many custom effects and a browser
  patch editor that also installs effects over USB.
- [ELynx/zoom-fx-modding](https://github.com/ELynx/zoom-fx-modding): early
  ZDL reverse engineering (format, screen images, DSP loop) and the first
  hand-written custom effects.
- [ELynx/zoom-fx-compressed](https://github.com/ELynx/zoom-fx-compressed):
  Zoom's stock effects with debug info stripped, so they take less flash.
- [matujuice/zoom-ms-zdl-effects-pack](https://github.com/matujuice/zoom-ms-zdl-effects-pack):
  custom effects for synthesizer use on MS pedals.
- [matujuice/zoom-ms-midistomp](https://github.com/matujuice/zoom-ms-midistomp):
  custom firmware for MS pedals that adds MIDI control and MIDI clock.
- [Leemuzhko/HYBRID-IR](https://github.com/Leemuzhko/HYBRID-IR): a desktop
  app that makes cabinet IR effects from WAV impulse responses without the
  TI compiler.
- [Leemuzhko/Zoom-ZDL-FX](https://github.com/Leemuzhko/Zoom-ZDL-FX):
  ready-made ZDL effects (IR cabinets, IR loaders, amps, a synth).
- [zisonzishen0415-stack/b1on-firmware-reverse](https://github.com/zisonzishen0415-stack/b1on-firmware-reverse):
  B1on / G1on firmware reverse engineering, with a Ghidra module for the
  C6000 DSP.
- [shooking/ZoomPedalFun](https://github.com/shooking/ZoomPedalFun): tips,
  SysEx scripts and tools for many Zoom pedals.
- [mungewell/zoom-zt2](https://github.com/mungewell/zoom-zt2): effect list
  editing and file transfer for the newer (ZD2) Zoom pedals.
- [thammer/stomphacks](https://github.com/thammer/stomphacks): a C-to-ZD2
  pipeline for custom effects on the MS Plus pedals.
- [Ziddle](https://berbasoft.com/ziddle/): an emulator that runs ZDL and ZD2
  effects, with readers for Zoom's file formats and firmware images.
- [Senty3kat/zoom-ms-emulator](https://github.com/Senty3kat/zoom-ms-emulator):
  an emulator of the MS pedals (DSP, screen, buttons, audio, USB) that runs
  Zoom's own firmware; used here to test effects without an MS pedal.

## Licence

MIT, see [LICENSE](LICENSE). Third-party code is listed in
[THIRD_PARTY.md](THIRD_PARTY.md).
