# SongBox — chord song sequencer ZDL for Zoom pedals

<img src="../../docs/images/songbox.png" width="538" height="358" alt="SongBox screen image">

SongBox plays a chord song with bass and chords along with your guitar;
the sounds come from [SndBank](../sndbank/README.md) in the same patch
(organs, electric piano, marimba, kalimba, synth, pluck, bass guitar,
triangle bass). You write the song on the pedal, bar by bar, and it can drive
DrumBox in the same patch, so the drums follow the song, and lead
MelodyBox, so a melody plays along in time.

The pedal's three knobs show only one bar of the whole song:

<img src="../../docs/images/songbox-editor.png" width="600" alt="SongBox editor: MENU, the bars, END and INFO, and what the pedal screen shows of each">

- **Songs of up to 128 bars,** each with a chord and one of 3 rhythms.
- **Chords:** the 24 major and minor chords (sharp names), Drums (only the
  drums play the bar's rhythm), Rest (silent bar) and END (marks the
  song's end).
- **3 rhythms per song** ("Rhy1" to "Rhy3"), each set to one of 149 patterns
  (bass line + chord rhythm + the DrumBox beat and fills that go with it)
  or to Randm (a random pattern for each run of bars with that rhythm,
  picked again every time the song comes to it). Bass and chords swing with the pattern's
  DrumBox beat.
- **Saved in the patch:** the song starts in SongBox's own knobs 4-9
  (32 bits while only Rhy1 is used, 16 once a bar uses Rhy2 or Rhy3: a
  short song such as 8 bars, one chord each, needs no storage)
  and goes on in the storage effects after SongBox: its
  [SndBank](../sndbank/README.md) and any [Floppy](../floppy/README.md)
  up to the next effect that stores data (e.g. MelodyBox), 102 bits each
  (repeated bars and sections cost little), up to 4. An edit that doesn't
  fit still plays and can be edited on, but isn't saved: the knob names
  warn (see Messages) until the song fits again, or add storage after
  SongBox (same patch) and the song is saved into it. An effect added later in a
  slot before SongBox moves SongBox one slot; storage added later goes
  after SongBox.
- **Drives DrumBox:** with [DrumBox](../drumbox/README.md) in the same
  patch, SongBox sets its beat, fills and tempo for each bar and starts and
  stops it with the song (MS pedals untested). After a patch change both
  start with 2 count-in bars while DrumBox loads its sounds.
- **Leads MelodyBox:** with [MelodyBox](../melodybox/README.md) in the
  same patch and a song, MelodyBox plays on SongBox's clock: the same
  tempo and swing, starting and stopping with the song, and its melody
  starts again at the song's bar 1 each time the song loops (MS pedals
  untested).
- **Tempo: Pedal or 40–250 BPM:** Pedal follows the pedal's own tempo (see
  MENU → TEMPO).
- **Sounds:** SongBox sends the bass (MIDI channel 3) and the chords
  (channel 4) over the [MIDI bus](../common/midibus/README.md) to a
  SndBank in the patch, which plays them: any of its sounds for either part.
  Bass and chords each have one knob for the sound and its level (00–95,
  50 = as designed): either can be turned off, or both (DrumBox keeps
  following). Without a SndBank SongBox plays a simple saw of its own
  ("Sw"; only the level is used).
- **Settings** (MENU): the three rhythms' patterns, tempo, bass and
  chords sounds, chords an octave up or down, a chord every bar, half bar
  or beat.
- **Footswitch on:** the song plays from bar 1, in a loop. **Off:** it stops.
- The guitar passes through at full level, mixed with the sounds.

Version 1.17.0. Status: works on the G1Xon 1.21 and B1Xon 1.30 (G1on family). Untested on the MS pedals
(MS-70CDR 2.10, MS-50G 3.10, MS-60B 2.10; their addresses are read from
the firmware, not tried): saving and DrumBox control assume the same patch
layout as on the G1on. The MS-60B has 4 slots per patch.

## Install

`SongBox.ZDL` (32,166 B, from the [Releases](../../../../releases) page or
`../../dist/`) needs 8 free flash blocks; `SndBank.ZDL` 4 more.
It is in the **SFX** category (gid 7, fxid 521) and declares a DSP cost
of 52 (Floppy 1, DrumBox 60) of the patch's 210. Install them as described
in the [main README](../../README.md#install), then put SongBox, SndBank
right after it and (optionally) DrumBox into one patch.

(In development, not in a release yet: the sounds through SndBank and
saving into SndBank. The sizes above are release 1.14.1's.)

## Controls

| Page | Knob | Values | Meaning |
|---|---|---|---|
| 1 | Bar | MENU, 1–128, INFO | Bar to edit; MENU and INFO see below |
| 1 | Chord | END, C–B, Cm–Bm, Drums, Rest | The bar's chord |
| 1 | Rhthm | Rhy1, Rhy2, Rhy3 | The bar's rhythm |
| 2–3 | Data | Data | Stored settings (set on MENU); locked: a turn springs back |

### Writing a song

1. Turn "Bar" to 1 and pick its "Chord" and "Rhthm" (rhythm).
2. Turn "Bar" one step further: the bar after the song's end shows END.
   - Turn "Chord" there: a new bar with that chord is added.
   - Turn "Rhthm" there: the last bar is copied with that rhythm.
3. Repeat. Bars are added one at a time; "Bar" can't go past INFO.
4. To end the song early, set a bar's chord to END. Bars after it stay in
   memory until MENU → TRIM removes them, but only the bars before it play
   and are saved.

### MENU (Bar = MENU)

"Chord" picks the option; the knob names spell its question and "Rhthm"
gives the answer. OCTAVE and CH/BAR are saved with the song; on a patch
change they go back to the saved values. TEMPO … RHY3 are kept in SongBox's
own knobs 4-9 (Data) and saved with the patch.

| Option | Question | Values |
|---|---|---|
| TEMPO | Song tempo is: | Pedal (default), 40–250: tempo in BPM, 1 BPM steps; Pedal = the pedal's tempo: G1on / G1Xon / B1on / B1Xon the BPM of the settings menu and the rhythm / looper; MS pedals the tap tempo / TEMPO setting (untested); MIDISTOMP the MIDI clock's tempo while it runs. A driven DrumBox follows it |
| BASS | Bass sound is: | PB:00 – Pk:95: bass sound and level (default PB:70): the SndBank's sounds (PB = bass guitar, Tr = triangle bass, OJ = jazz organ, OR = rock organ, EP = electric piano, Mr = marimba, Kl = kalimba, Sy = synth, Pk = plucked synth). Level 00 (off) to 95 in steps of 5, 50 = unchanged. Turning goes through the levels of one sound (PB:00 … PB:95), then the next sound (Tr:00). A new sound plays from the next note. Without a SndBank: Sw:00 – Sw:95 (the own saw) |
| KEYS | Keys sound is: | PB:00 – Pk:95: chords sound and level (default OJ:70), as BASS |
| RHY1 | Rhy1 plays beat: | Randm, 149 patterns ([Patterns](#patterns)): the pattern played by rhythm 1 |
| RHY2 | Rhy2 plays beat: | as RHY1, for rhythm 2 |
| RHY3 | Rhy3 plays beat: | as RHY1, for rhythm 3 |
| OCTAVE | Shift keys by: | -1, 0 (default), +1: the chords one octave down / up (the bass stays) |
| CH/BAR | Chord per bar: | 1 (default), 2, 4: a song bar plays a whole bar, a half or a beat, for songs that change chords within a bar (still 4/4, not a time signature). Rhythms and DrumBox still run in whole bars: each drum bar plays the rhythm of its first song bar (a Rest there silences the drums for the whole bar; use Drums to keep them); a song that ends inside one rests up to its end |
| TRIM | Trim after END? | NO, YES: after a 5 s countdown ("YES 5" … "YES 1") removes the first END and every bar after it, then shows DONE |
| CLEAR | Clear the song? | NO, YES: after a 5 s countdown empties the song, then shows DONE |

### INFO (the position after the last bar)

Read only. The knob names show the playing bar ("B:12"), the playing chord
after 2 spaces ("  A#m") and, after an arrow, the next one ("→ G"). The first value is "INFO";
the other two take turns, about 1.5 s each: the space left in the storage in
bits ("Free:" "51") and the song's size ("Used:" "55"); both show "Pack"
while saving. SongBox's own knobs hold 16 or 32 bits of it (4 of them the
song's key), each storage effect 102, so Used tells how many the song
needs. While the song doesn't fit (it is not saved), Free shows
the shortfall with a minus ("-12") and Used the bits the song needs.

### Messages

While the song in memory isn't saved, the three knob names on page 1
(and MENU) take turns, about 1.5 s each, with a warning; the song plays
and can be edited on, and the warning goes once an edit is saved again.
A patch change or switching off loses the unsaved edits.

- **Can't save: FULL!** the song doesn't fit into SongBox's knobs and the
  storage present. Shorten it (or change a bar back), or add a Floppy
  after SongBox's SndBank.
- **Can't save: Flop?** the song needs a storage effect that is missing
  (its saved stream goes on there); put it back, or CLEAR the song.
- **Can't save: Err** the packed song failed to decode back to the edit
  three times (please report it).

## Patterns

Each pattern is named after the DrumBox beat it plays (one for nearly
every DrumBox style beat); a few variations play an existing beat with their own bass
and chords (RkArp, Bald2, Funk3, Disc2, Bssa2, Blue2, and the arpeggios
Arp8, Arp16, ArpSw). Defaults:
Rhy1 Rock, Rhy2 Rk16b, Rhy3 Randm. Randm (value 0) picks any pattern. Notes are relative to each bar's chord: besides the
triad, the bass can play the 3rd, 6th, 2nd and an approach note into the
next chord, the keys sus4 / sus2 and the 9th, each only where it fits the
song's key; the keys also play chords in root position, 1st or 2nd
inversion or wide (root, 5th, 10th), and arpeggios of root, fifth, octave
and 10th over 1.3 octaves (letters in `patterns/song_patterns.py`). Swing comes from the
DrumBox beat: `sw16` = light 16th swing, `tri8` = 8th-note shuffle; bass
and chords swing with it.

| Knob | Screen | Pattern | Swing |
|---|---|---|---|
| 0 | Randm | Random (a pattern for each run of bars with this rhythm, picked again every time the song comes to it) |  |
| 1 | Rock | Rock |  |
| 2 | Rock2 | Rock 2 |  |
| 3 | Rock3 | Rock 3 |  |
| 4 | Rock4 | Rock 4 |  |
| 5 | RkArp | Rock Arpeggio |  |
| 6 | Arp8 | Arpeggio 8ths |  |
| 7 | Arp16 | Arpeggio 16ths |  |
| 8 | Rk16 | Rock 16ths |  |
| 9 | Rk16b | Rock 16ths 2 |  |
| 10 | SyncR | Syncopated Rock |  |
| 11 | 4Flr | Four-Floor Rock |  |
| 12 | Drive | Driving 8ths |  |
| 13 | HRock | Hard Rock |  |
| 14 | HRk2 | Hard Rock 2 |  |
| 15 | RRock | Ride Rock |  |
| 16 | RdFlr | Ride Floor |  |
| 17 | OHRk | Open-Hat Rock |  |
| 18 | Balld | Ballad |  |
| 19 | Bald2 | Ballad 2 |  |
| 20 | SlowR | Slow Rock |  |
| 21 | RdBal | Ride Ballad |  |
| 22 | PwrBd | Power Ballad |  |
| 23 | Pop2 | Pop 2 |  |
| 24 | Pop3 | Pop 3 |  |
| 25 | PopRk | Pop Rock |  |
| 26 | PopR2 | Pop Rock 2 |  |
| 27 | PwrPp | Power Pop |  |
| 28 | PBald | Pop Ballad |  |
| 29 | Pop16 | Pop 16ths |  |
| 30 | PSw16 | Pop 16ths Swing | sw16 |
| 31 | PShuf | Pop Shuffle | tri8 |
| 32 | DncPp | Dance Pop |  |
| 33 | Motwn | Motown |  |
| 34 | SoftR | Soft Rock |  |
| 35 | FolkR | Folk Rock |  |
| 36 | FStmp | Folk Stomp |  |
| 37 | ClRk | Classic Rock |  |
| 38 | 80sRk | 80s Rock |  |
| 39 | South | Southern Rock |  |
| 40 | Indie | Indie Rock |  |
| 41 | AltRk | Alt Rock |  |
| 42 | Garag | Garage Rock |  |
| 43 | Glam | Glam Stomp |  |
| 44 | Stomp | Stadium Stomp |  |
| 45 | HTRk | Half-Time Rock |  |
| 46 | HTShf | Half-Time Shuffle | tri8 |
| 47 | FastR | Fast Rock |  |
| 48 | Prog | Prog Rock |  |
| 49 | Punk | Punk |  |
| 50 | DBeat | D-Beat |  |
| 51 | PopPk | Pop Punk |  |
| 52 | HCore | Hardcore |  |
| 53 | PostP | Post-Punk |  |
| 54 | NWave | New Wave |  |
| 55 | Grung | Grunge |  |
| 56 | Shufl | Shuffle | tri8 |
| 57 | Boogi | Boogie | tri8 |
| 58 | Rkbly | Rockabilly | tri8 |
| 59 | Surf | Surf Toms |  |
| 60 | BoDid | Bo Diddley |  |
| 61 | TomGr | Tom Groove |  |
| 62 | FlTom | Floor Tom Rock |  |
| 63 | FlHat | Floor Tom + Hats |  |
| 64 | Train | Train Beat |  |
| 65 | TrSwg | Train Swing | sw16 |
| 66 | Motor | Motorik |  |
| 67 | Metal | Metal |  |
| 68 | Thrsh | Thrash |  |
| 69 | Blast | Blast Beat |  |
| 70 | Galop | Gallop |  |
| 71 | Djent | Djent |  |
| 72 | HTMtl | Half-Time Metal |  |
| 73 | Brkdn | Breakdown |  |
| 74 | Funk | Funk |  |
| 75 | SwFnk | Swung Funk | sw16 |
| 76 | Funk2 | Funk 2 |  |
| 77 | Funk3 | Funk 3 |  |
| 78 | FDrum | Funky Drummer |  |
| 79 | Strut | Strut |  |
| 80 | GoGo | Go-Go |  |
| 81 | NOLA | New Orleans |  |
| 82 | Purdy | Purdie Shuffle | tri8 |
| 83 | LinFk | Linear Funk |  |
| 84 | Disco | Disco |  |
| 85 | Disc2 | Disco 2 |  |
| 86 | DeepH | Deep House |  |
| 87 | SwHse | Swing House | sw16 |
| 88 | Minml | Minimal |  |
| 89 | Techn | Techno |  |
| 90 | Break | Breakbeat |  |
| 91 | Amen | Amen |  |
| 92 | Think | Think Break |  |
| 93 | Apach | Apache |  |
| 94 | Impch | Impeach |  |
| 95 | Levee | Levee Break |  |
| 96 | CSwet | Cold Sweat |  |
| 97 | RollB | Rolling Break |  |
| 98 | BrkB2 | Breakbeat 2 |  |
| 99 | HHBrk | Hip-Hop Break |  |
| 100 | BrkRd | Breakbeat Ride |  |
| 101 | NuSkl | Nu Skool Breaks |  |
| 102 | HTBrk | Half-Time Break |  |
| 103 | BigB1 | Big Beat |  |
| 104 | BigB2 | Big Beat 2 |  |
| 105 | BBShf | Big Beat Shuffle | sw16h |
| 106 | BBTom | Big Beat Toms |  |
| 107 | DnB | Drum and Bass |  |
| 108 | Jungl | Jungle |  |
| 109 | Dubst | Dubstep |  |
| 110 | 2Step | 2-Step Garage |  |
| 111 | BBap | Boom Bap |  |
| 112 | BBap2 | Boom Bap 2 |  |
| 113 | BBpSw | Boom Bap Swing | sw16 |
| 114 | LoFi | Lo-Fi |  |
| 115 | LoFiS | Lo-Fi Swing | sw16 |
| 116 | Half | Half Time |  |
| 117 | Drill | Drill |  |
| 118 | Trap | Trap |  |
| 119 | NJack | New Jack Swing |  |
| 120 | NeoSl | Neo Soul |  |
| 121 | Dilla | Dilla | sw16h |
| 122 | Songo | Songo |  |
| 123 | Bolro | Bolero |  |
| 124 | Cumbi | Cumbia |  |
| 125 | Rgtn | Reggaeton |  |
| 126 | Baiao | Baiao |  |
| 127 | Tango | Tango |  |
| 128 | Calyp | Calypso |  |
| 129 | Samba | Samba |  |
| 130 | Bossa | Bossa Nova |  |
| 131 | Bssa2 | Bossa Nova 2 |  |
| 132 | 1Drop | One Drop |  |
| 133 | Rckrs | Rockers |  |
| 134 | Stepr | Steppers |  |
| 135 | Ska | Ska |  |
| 136 | Dub | Dub |  |
| 137 | Swing | Swing | tri8 |
| 138 | Bebop | Bebop | tri8 |
| 139 | Jazz4 | Jazz 4 | tri8 |
| 140 | Texas | Texas Shuffle | tri8 |
| 141 | Blues | Blues | tri8 |
| 142 | Blue2 | Blues 2 | tri8 |
| 143 | ArpSw | Arpeggio Swing | tri8 |
| 144 | Cntry | Country |  |
| 145 | CnShf | Country Shuffle | tri8 |
| 146 | March | March |  |
| 147 | Afro | Afrobeat |  |
| 148 | Bhang | Bhangra |  |
| 149 | Maqsm | Maqsum |  |

## How it works

- **Storage:** the song is packed into a bit stream (key + 3-bit tokens:
  OCTAVE and CH/BAR, 3 bits (6 for -1 or +1 with 4 chords per bar), then chord
  degrees, rhythm changes, repeats, section copies). SongBox's knobs 4-9
  hold Rhy1, Rhy2, Rhy3, Tempo (8 bits each), Bass and Keys (9 bits each)
  and the song's start: 16 bits in knobs 8 and 9, and 16 more in knobs 5
  and 6 while no bar uses Rhy2 or Rhy3 (their patterns are then kept in
  memory only). The rest
  goes to the storage effects' knob fields through
  [zmenu](../common/zmenu/README.md) stream mode. SongBox finds the storage and the other storage users by
  their [info blocks](../common/fxinfo/README.md) (data / user items) and
  publishes its own (user). The packer runs a few steps per audio call and
  checks that the stream decodes back to the song before writing it.
- **Sound:** bass notes on MIDI channel 3, chords (three notes) on
  channel 4, sent over the [MIDI bus](../common/midibus/README.md); the
  BASS / KEYS settings go as Program Change (sound) and CC 7 (level). SongBox
  sends a part only while a live sound source's info block lists its
  channel (a SndBank plays every sender), else the part plays on SongBox's
  own saw voice.
- **DrumBox:** SongBox writes DrumBox's knob values for each bar; DrumBox
  (follow mode) copies them every call. With shorter song bars (MENU
  CH/BAR) a DrumBox bar takes the beat of its first chord bar.
- **MelodyBox:** SongBox writes its clock (has a song, playing, the
  position from the song's bar 1) into the bits above its own Tempo value
  in the patch's knob table; MelodyBox reads it every call. A saved patch
  keeps only the Tempo value.
- **State** lives in the effect's `ctx[3]` memory.

## Files

| File | Purpose |
|---|---|
| `songbox.c` | Audio function `Fx_SFX_SongBox`: editor, packer, player, DrumBox control |
| `build.py` | Generates the headers, runs `cl6x`, then the linker |
| `instruments/` | Played by SndBank (since SongBox sends its notes there): `engine.c` (the one instrument engine: a wavetable voice driven by a record, `SsInst` in `engine.h`) and its Python mirror `engine.py`; one `<id>.py` per instrument with its record and wavetable harmonics: `epiano`, `organ1` (jazz organ), `organ2` (rock organ), `pbass` (precision bass; `pbass_model.py` = the string model and its variants); `tri` (triangle synth; the triangle bass), `saw` (two detuned saws), `pluck` (pluck record, played on the saw's table), `marimba`, `kalimba` (record on the marimba's table); `inst_lib.h` C helper |
| `inst_lib.py` | Helpers shared by the instrument models (sine, decay coefficients, voice) |
| `sets.py` | The Keys and Bass knobs' instruments (`"record:table"` to pair one file's record with another's wavetable) → `songbox_instr.h` |
| `proto.py` | Patterns and note increments → `songbox_sound.h`; renders WAV prototypes of each set |
| `pbass_proto.py` | Renders the precision bass variants of `instruments/pbass_model.py` as WAVs (bass alone, then with electric piano) |
| `patterns/patterns.json` | The 149 patterns: bass, chords and DrumBox beat / fills (format in `song_patterns.py`) |
| `patterns/song_patterns.py` | Reads and checks `patterns.json` |
| `packer/songseq.py` | Reference model of the song stream format (packer + unpacker) |
| `packer/songpack.py` | The same, written the way the C does it (fixed arrays, integers, steps) |
| `packer/songpack.h` | Line-by-line C copy of `songpack.py`, included by `songbox.c` |
| `packer/songpack_vectors.txt` | Test vectors for the packer |
| `screen.png` | The 128x64 screen image |

Generated (edit their sources, not them): `songbox_sound.h` (`proto.py`),
`songbox_instr.h` (`sets.py` + `instruments/`),
`songbox_drums.h` (DrumBox's `patterns.py` + `patterns.json`),
`songbox_tests.h` (`songpack.py`, not used by the current build).

## Build

Needs the TI C6000 Code Generation Tools (see the
[DrumBox README](../drumbox/README.md#build)), `../common/zmenu/` and
`../drumbox/patterns/`.

```
python -B build.py                     # release build -> ../../dist/SongBox.ZDL
python -B build.py --out PATH          # SongBox.ZDL to PATH
python -B build.py --probe --out PATH  # with the CPU load meter in INFO (development)
python -B build.py --cpuprobe --rhythms 132 --out PATH   # load meter into Floppy knob 1 (src/common/cpuprobe)
python -B build.py --rhythms N --out PATH   # test build with only the first N rhythms
python -B build.py --cost C --out PATH # test build declaring DSP cost C (heavy patch tests)
python -B build.py --x2 | --x3 | --w1 --out PATH   # CPU test builds: pass-through / no player / busy wait of Keys %
python -B build.py --tests             # only regenerate songbox_tests.h (no TI needed)
python -B proto.py [--set EP+PB]       # chords + bass prototypes -> preview/*.wav
python -B pbass_proto.py               # precision bass variants -> preview/pbass_*.wav
```

After building check: `.fardata: 4 bytes`, the `.obj` relocations each
with a `.rela.dyn` entry, and the allocated size at most 30,104 B (the largest known to load on the
G1on family; 30,136 B froze).

## Known limitations

- **MS pedals untested** (MS-70CDR 2.10, MS-50G 3.10, MS-60B 2.10): song
  storage and DrumBox control assume the G1on patch layout.
- **Mono sounds.**
- **Bass / Keys: at most 10 sounds** of a sound list (the knob range).
- **Heavy patches:** SongBox declares a DSP cost of 52. Some stock effects
  use more DSP time than they declare, so a patch the pedal accepts can
  still crackle; move an effect out or pick a lighter one.
- **One SongBox per patch:** a second copy stays silent (the first in the
  chain plays).
