# Hardware notes

Things learned while bringing DrumBox up on a **Zoom G1Xon (firmware 1.21)**.
DrumBox is built for the MS-70CDR (firmware 2.10) toolchain, and the same
ZDL runs on the G1Xon unchanged. Every finding here was tested on the G1Xon
unless it says otherwise. For the ZDL format, the `ctx` map and the general
DSP rules, see repeat98's `build/ABI.md` and `docs/SAFE-DSP-RULES.md`.

## Load limit: code + tables

The G1Xon freezes when the effect is selected if its allocated sections
are too big. What counts is the **sum** of `.text` + `.const` + `.fardata`
(the two `total` lines of the linker log). Neither the file size nor either
section on its own decides it.

| Allocated sum | Result |
|---|---|
| 30,104 B | loads (largest known to work, SongBox 1.0.0) |
| 30,096 B | loads |
| 29,968 B | loads |
| 30,136 B | freezes on select (a patch holding it hangs the boot logo; only All INITIALIZE helped) |
| 30,216 B | freezes on select |
| 30,360 B | freezes on select |

SongBox 1.14.0 allocates 29,920 B, DrumBox 1.10.1 28,888 B. Check this
number before every upload.
Things that saved space, in the linker (`build/linker.py`):

- Own knob handlers (`build/own_handlers.asm`): one shared knob body plus
  a 16-byte entry stub per knob, instead of copies of a stock handler
  (DrumBox −800 B of load against its LineSel-based 1.1.1).
- The 40-byte `Dll_` (Leemuzhko's `dll.asm`) instead of a 200-byte copy
  of a stock one (−160 B).
- No float-divide helper (the effects use reciprocals).

In the DSP code:

- `--opt_for_space=3 --disable_push_pop` (about 8 KB less than no `-ms`).
  Without `--disable_push_pop`, `-ms` calls `__c6xabi_push_rts` /
  `pop_rts`, which the pedal does not provide. `-ms2` and `-ms3` both load
  and play.
- Data in `static const` tables (next section) instead of immediate stores:
  a table word costs 1–4 B, an immediate store about 11 B of code.
- Palettes: a table of distinct words plus one index byte per entry.
- Formulas instead of long compare chains: a 14-way chain of macros cost
  96 B.

## `static const` tables need load-time relocations

Every stock ZDL loads `.const` addresses with MVKL/MVKH pairs that have
`.rela.dyn` `R_C6000_ABS_L16` / `ABS_H16` entries. The firmware places
`.const` at load time and patches those pairs. A linker that patches the
pairs only at link time leaves the address wrong on the pedal. This
repository's linker gives every `.obj` MVKL/MVKH of a `.const` address a
`.rela.dyn` entry, and the tables then work. The linker log must say
`Applied N .obj relocations (N absolute, each with a .rela.dyn entry)`, with
both numbers equal. Reading the tables is not slower than reading `ctx[3]`.

## Saved knob values: `_init` with the `ctx[34]` call

Without an `_init`, a patch's saved knob values do not reach `params[]`
until each knob is touched. themanro's materializing `_init` calls every
knob's edit handler once. On the MS-70CDR that is enough. On the G1Xon
it froze the pedal (9 calls) or left the page-1 knobs dead (1 call),
until the `_init` first made the call that every stock `_init` makes:

```
ctx[34](ctx[1], zeros, 4 * (5 + knobs))
```

(LineSel's passes 28 zero bytes.) With it, saved values load on add, on
patch load, on patch switch and at power-up. Source:
`build/init_param_setup.asm`, linker option `init_param_setup`.

## Knob values

- **Raw value = knob value / 100, whatever the knob's max.** Knob 6 of a
  max-6 knob arrives as 0.06. An enum knob with fewer than 100 steps
  therefore gets one exact step per entry. Read it as
  `int(raw * 100 + 0.5)`.
- The knob handler converts the value with the firmware's
  `state[21](top, 0, steps, 0, v)`. The law `(1.5f, 151)` (as stock
  LineSel) stops at 150; knob maxes up to 150 work with it, including
  101..150.
- **Max 200** works with the law `(2.0f, 201)` (as stock APanDLY; raw up
  to 2.0). The linker picks it for the shared knob body when a knob's max
  is 200, 210 or 211 (the law doesn't clamp past 200: a max-211 Tempo knob,
  0 = Pedal and 1..211 = 40..250 BPM, reaches 250 BPM). Other maxes above
  150 need their own entry (`_OWN_RANGE_LAW`).
- Descriptor flags 0x28 (`+0x2C`) mark a tempo knob, as on the Time /
  Sync knobs of Zoom's own delays; on the MS pedals it should offer tap
  tempo for the effect (seen in themanro's probes, untested with our
  effects). On the B1Xon 1.30 such a knob works as any other. On an
  MS-70CDR, DrumBox's Tempo knob with 0x28 got the delay-style tap mode;
  DrumBox and SongBox now use flags 0, and Pedal follows the pedal's TEMPO.
- 9 parameters (3 pages of 3 knobs) work.
- **A knob can hold data:** a `store` knob with max 2^27 - 1 keeps a 27-bit
  value through save, patch switch and power cycle (B1Xon 1.30). A patch
  load zeroes a value above the max in force, so a knob that holds data
  can't take a smaller max at run time.
- **A knob can be locked:** its own C edit handler (linker `Param.edit`) is
  called on every turn and on a SysEx knob set, and can write the old value
  back into the knob's table and patch-record rows. AutoKnob 2's storage
  knobs work this way (B1Xon 1.30).
- **Knob names and maxes can change at run time** (descriptor rewritten from
  the effect): AutoKnob's Slot / Knob maxes, AutoKnob 2's menu rows (B1Xon
  1.30).
- **A menu row in a knob's top bits:** a selector knob that also holds
  hidden bits keeps the row in its top bits (value = row << shift |
  hidden), so the knob graphic points into the row's quarter. One turn =
  one row; an absolute set (SysEx, an editor) moves the row only one step
  towards it.
- A `getstr` callback (descriptor `+0x24`) shows text for a knob value
  (names, BPM). Keep these callbacks free of loops, calls and division.

## Hiding the firmware's knobs

The firmware draws a knob graphic at each of the 3 knob slots in
`effectTypeImageInfo`, on top of the picture. The 24-byte knob info is
`{w, h, frames, 0, style, ptr}`:

- style 2, 3, 5, ... = a built-in graphic (ptr 0);
- style 255 or 12 = the effect's own bitmap at ptr: `frames x w x
  ceil(h/8)` uncompressed column bytes;
- frames = pointer positions of one knob (11 = 0 %..100 % in 10 % steps).

DrumBox uses its own 1x1 knob with 11 blank frames (linker `knob_bitmap`)
and puts the slots in a black corner of the picture. That hides the knobs
completely, so the picture can draw its own.

## Screen image

128x64, 1 bit per pixel, RLE-compressed (detail costs flash). The pedal's
pixels are about **1.33 times taller than wide**: draw circles 1.33x wider
than tall, and scale previews 3:4.

## Effect memory (`ctx[3]`) and patch switches

- Each effect slot gets a large per-instance arena at `ctx[3]`: **704 KB**
  on the G1Xon.
- **Don't trust its contents across patch switches.** The pedal lends the
  slot's memory to the other patch's effects and gives it back with the
  state header (magic + version) intact but the rest overwritten. DrumBox
  checksums its kit cache in the background and renders it again on a
  mismatch.
- A patch switch can be detected as a gap between audio calls: calls come
  every ~33,000 TSCL cycles, and a gap of more than ~9,000,000 (~50 ms)
  means the slot ran something else.
- **The knob values arrive late.** After a patch switch the effects run
  a few audio calls before the pedal has filled the slot table
  (`state[31]`) with the new patch's knob values (seen on the B1Xon 1.30).
  An effect that reads or writes other slots' values (SongBox: Floppy's
  song, DrumBox's knobs) must keep checking for a while, not only on the
  first call: SongBox 1.10.1 checked once, kept the old song for a moment
  and left DrumBox on its own Tempo. 1.10.2 checks every call until its
  count-in ends.
- **The next effect gets your leftovers.** No code runs when an effect is
  replaced, and the next effect in the slot gets the arena as it is. A
  stock delay uses the whole arena as a float delay line: it writes from
  the end downwards and, for its first delay time, reads from the start,
  which it only overwrites after a full pass (~4 s). Data left at the
  start plays through the delay: int16 samples gave ~1 s of loud noise,
  scattered variables gave a click on every later delay change until a
  restart. DrumBox stores its cache so that any 32-bit word reads as a
  float below -150 dB, and keeps its variables at the arena's end.

- **Big tables in `ctx[3]` need their own check.** The magic can survive while
  the tables next to it are overwritten: SndBank2 was silent after leaving a
  patch and coming back, because another patch's effect had used the memory
  of its 300 KB of wavetables. It now rebuilds them after every gap between
  audio calls (see above).
- **A patch that shows EDITED right after it is opened** (B1Xon 1.30): the OS
  compares the live patch with a copy it takes just after loading it. An
  effect that writes knobs during the load, with state left from the patch
  before, can end up in that copy; the patch then shows EDITED although the
  final values equal the stored ones. An effect that moves knobs must wait
  until its state belongs to the new patch.

## Firmware math functions

The firmware puts some of its own math routines in the `ctx` table the
audio function receives. They are ordinary C functions (TI EABI: float
arguments in A4 / B4, result in A4), called through the word in the slot:

```c
typedef float (*ZdlF1)(float);
float s = ((ZdlF1)(uintptr_t)ctx[49])(x);     /* sine, x in radians */
```

| Slot | Function |
|---|---|
| `ctx[39]` | divide(a, b) = a / b |
| `ctx[40]` | exp(x) |
| `ctx[45]` | log10(x) |
| `ctx[46]` | power(base, exponent) |
| `ctx[49]` | sine(x), x in radians |
| `ctx[51]` | int-to-float(i) |

Tested on the B1Xon (firmware 1.30) with a probe effect: every one gave
the right values, sine once per sample (8 calls per call of the effect)
without crackles. The slot list comes from
[Ziddle](https://berbasoft.com/ziddle/)'s firmware model, which also names
cosine (38), reciprocal (47), 1/sqrt (48) and sqrt (50); those are
untested. Each use is a function call, so the CPU cost per call is still
to be measured. Not checked on the MS pedals.

**Not used in the released effects:** the probe that worked was compiled
without `--opt_for_space`. With it (`-ms`, as our effects are built),
cl6x makes these calls through `__c6xabi_call_stub`, and three SongBox
builds made that way froze the pedal as soon as the effect was selected
(before its picture showed; once only an All INITIALIZE brought the pedal
back). The same builds without the firmware calls loaded. The cause is not
found yet.

## DSP load

- The C674x runs at about **180 MHz**, measured with `TSCL`, which is
  readable from effect code.
- Each effect declares a DSP cost (a float at the name entry's `+0x28`,
  linker `dsp_cost`). The firmware sums it over the patch and refuses
  chains above its budget: **210 on the G1on/G1Xon OS** (~228 on the
  MS-70CDR). repeat98's placeholder of 20 lets the pedal build chains it
  can't run, which then crackle. Declare an honest cost.
- The 210 is a float constant in the firmware's chain check: the
  [Ziddle](https://berbasoft.com/ziddle/) emulator's firmware reader finds
  210.0 in G1on-family 1.21 (and 225.0 in MS-60B 2.10). Its validator also
  rejects a cost of 0: no stock effect declares one.
- DrumBox's first engine synthesized every hit live and used up to ~85 %
  of a call's time. Rendering each kit once into a cache in `ctx[3]` and
  playing the cache brought playback to ~15 % (~35 % while a kit renders).
  DrumBox declares 60, SongBox 52, Floppy 1.
- **Stock effects' declared costs don't match their real load.** A test
  effect that busy-waits a set share of each call, in the slot of SongBox,
  found how much time five heavy patches really left: 13 %, 20 %, 18 %,
  43 % and 52 % of a call, while the other effects' declared costs left
  49.6, 52.2, 53.9, 57.2 and 59.5 of the 210. A compressor declared at
  ~31 took far more, a reverb at ~27 far less. So a cost for a new effect
  has to be tried in heavy patches on the pedal. SongBox declares 52: that
  keeps out a patch where it crackled (room 49.6) and lets in one where it
  played clean (room 52.2).
- Loops that store into state can be unrolled by `cl6x` into long DINT/RINT
  (uninterruptible) blocks. Check that `dis6x` output has no `DINT` / `RINT`.

## Flash

- The G1Xon file system holds files in 4,090-byte blocks (4,096-byte
  flash blocks with a 6-byte header: previous block, next block, size).
- **At most 200 files.** Uploading a 201st file over USB is refused when
  the pedal creates it, even with free blocks left: the upload fails before
  any data is sent, and nothing is written.
  Every file counts, not just effects: `FLST_SEQ.ZDT` and sample files
  too. With 200 effects and no `FLST_SEQ.ZDT`, the pedal starts and shows
  all 200. A full pedal needs a file deleted before another can be added.
  (The file table itself has room for 255 entries, per Ziddle's reader;
  whether the pedal would show more than 200 files written some other way
  is untested.)
- Bytes +6..7 of the file system header read `C8 00` = 200, in the G1Xon
  1.21 and MS-70CDR 2.10 updater images and in this pedal's flash (the
  next two bytes are the total block count). It is likely the stored file
  limit; not tested by changing it.
- Stripping debug sections gains nothing for this linker's output (it
  writes none), and the stock effects on the G1Xon are already stripped.

## Effect list (`FLST_SEQ.ZDT`)

- The effect menu comes from `FLST_SEQ.ZDT` when that file exists. A newly
  uploaded effect that isn't listed in it does not show up. Deleting the
  file and restarting the pedal makes it scan the `.ZDL` files and list the
  new effect. Back the file up first.
- The pedal writes a new `FLST_SEQ.ZDT` by itself, at a restart or with
  the next upload. The list written during an upload holds that effect
  but not later ones. So upload all new effects first, delete the list
  last, then restart. The new list is a file too, and counts toward the
  200.
- Format (from Ziddle's reader): exactly 316 records of 13 bytes (a name of
  up to 12 characters plus a NUL), 4,108 bytes. Each category is a group:
  `>>>` + NUL + group id, the effect file names, all-zero blank records,
  then `<<<` + NUL + group id.
- **The effect needs a SONAME** (tested on the B1Xon 1.30). The G1on
  family takes the effect's group from the ELF `DT_SONAME` prefix
  (`ZDL_SFX_DrumBox.out`: `ZDL_SFX_` = SFX). A ZDL with an empty SONAME
  still gets a place in the effect list, but that place shows the name of
  the neighbouring effect (a second "Delay", for example), and the effect
  itself never appears. Changing the fxid doesn't help; adding the SONAME
  does, with the code and data unchanged. Some third-party ZDLs ship
  without one. The prefix must match the header gid: 1 `ZDL_DYN_`,
  2 `ZDL_FLT_`, 3 `ZDL_DRV_`, 6 `ZDL_MOD_`, 7 `ZDL_SFX_`, 8 `ZDL_DLY_`,
  9 `ZDL_REV_`. This repository's linker always writes it.
- An fxid above 1023 doesn't stop an effect from being listed or running
  on the G1on family (B1Xon 1.30). Patches on the original MS pedals keep
  only 10 bits of it, so stay at 1023 or below for an effect meant for both.

## Reading a file from an effect

Tested on a B1Xon 1.30 with DrumBox 2 (`src/drumbox2/drumfile.h`); G1on, G1Xon and B1on should behave the same (shared OS image), untested. MS pedals: see the table at the end of this section.

- **Two OS functions are enough** (fixed addresses; compare their first code words before calling):

  | Address | Call | Result |
  |---|---|---|
  | `0xC00BF320` | `(name, int *size)` | 0 = found, `*size` = bytes; negative = missing |
  | `0xC00B75E0` | `(name, buffer, int *size)` | 1 = ok, the whole file is in the buffer |

  The name has at most 12 characters with its extension.
- **The load function ignores the buffer size** you pass and reads the whole file: look the size up first.
- **Never call them from the audio function**: they take an OS lock. A knob's edit handler works, also when `_init` calls it, so a file can load when a patch opens. By then the OS has closed the effect's own file, and it calls a dummy instead of the effect's audio function until `_init` is done.
- **Time:** 8 KB took under 1 ms from a knob handler (the longest pause between two audio calls was 0.3-0.4 ms instead of ~0.2) and 4 ms in `_init`. The reason for the difference isn't known.
- **Guard the power-on:** a load that hangs in `_init` would hang the pedal at every start. DrumBox 2 doesn't load there while the CPU's time counter is below 2^32 cycles (TSCH = 0, ~24 s at 180 MHz).
- The file's data lives in the effect's `ctx[3]` memory, so it doesn't count towards the load limit. It takes flash blocks and one of the 200 file slots like an effect.
- A call through a function pointer compiled with `--opt_for_space=3` goes through `__c6xabi_call_stub`, which the pedal's runtime doesn't have: compile that function with `--opt_for_space=1` (`FUNCTION_OPTIONS`).

The MS pedals have lookup, open, read and close with the same arguments at other addresses. `src/common/zfile/zfile.h` picks them by firmware. The MS columns are tested in an emulator only, not on a real MS pedal:

| | G1on family 1.21 | MS-70CDR 2.10 | MS-50G 3.10 | MS-60B 2.10 |
|---|---|---|---|---|
| lookup (size) | `0xC00BF320` | `0xC00D9620` | `0xC00D9BC0` | `0xC00C9DC0` |
| open | `0xC00AB418` | `0xC00C85CC` | `0xC00C834C` | `0xC00B8C0C` |
| read | `0xC00AB230` | `0xC00C83F0` | `0xC00C8170` | `0xC00B8A30` |
| close | `0xC00AB4F8` | `0xC00C86AC` | `0xC00C842C` | `0xC00B8CEC` |
| file list | `0xC00642A2` | `0xC0089AA2` | `0xC0089AA2` | `0xC0079BB2` |

- **Keep the stack flat:** a patch loaded over USB (PC mode on / off, editor mode off, a Program Change) runs `_init` and the edit handlers in the OS's MIDI task, which has only 2,048 bytes of stack. On the B1Xon the pedal's own patch loads left about 240 of them. The first Vampire opened its files ~210 bytes further down its own calls, and the pedal went dead at such a load (screen stuck, no SysEx, only a replug helped); an overflow is the likely cause, it can't be read afterwards. Now the edit handler calls `zf_load` directly, with everything in one struct: ~160 bytes less, about 100 left, and 15 switches in a row worked. A rare interrupt at the deepest moment could still be too much. Test such an effect with patch loads over USB, not only with the footswitch.
- **A long file can be read in part:** `read` with fewer bytes than the file has, then `close`.
- **The file list is in RAM** (`zf_find` in `zfile.h`; the B1Xon on hardware, MS in an emulator): a u16 with the number of slots (200, free ones included), 0x16 bytes behind it the entries of 32 bytes: +10 = 1 and +11 not 0 for a used one, +12 size (u32), +16 name (12 characters, zero filled). The OS compares names byte by byte, so `cab.wav` and `CAB.WAV` are two files.
- **Loading at power-on works on the B1Xon:** `_init` of a patch that is open at start can read files (Vampire, one capture and one cabinet). Not tried on an MS pedal.
- **A knob that shows file names** (Vampire): value = place in the list << 8 | an 8-bit code of the name, in one of the first three knobs (13 bits). The edit handler takes a small change as one step and writes the new file's value back into the OS's knob table and patch record. A run-time maximum below a saved value isn't safe: the patch load turns such a value into 0.

## Buttons: reading them and stopping their stock action

Tested on a B1Xon (B1Xon 1.30); the G1on family shares one OS image, so the same addresses should hold on the G1on, G1Xon and B1on.

- **Reading:** a 16 ms scan task keeps the eight control buttons in a debounced word at `0x1181BC40` (raw copy at `0x1181BC3C`). Bit 0 MENU, 1 RHYTHM+LOOPER, 2 HOME, 3 ENTER, 4 DOWN, 5 UP, 6 LEFT, 7 RIGHT. **A held button is a 0 bit**: at rest the word reads 511 (bits 0..8 set), holding LEFT reads 447. The scan runs before the OS posts its event, so an effect can read a button the OS no longer acts on.
- **Stopping the stock action, arrows:** the UI loop dispatches key events through a table of handler addresses in RAM (entries 5..12 of the table at `0xC00DDD30` = UP, DOWN, LEFT, RIGHT press and release). Writing the loop's own "event not for me" address (`0xC008BE00`) into those entries makes the OS do nothing: no effect change, no cursor move. Plain data writes; the pedal stayed alive.
- **Stopping the stock action, MENU / RHYTHM+LOOPER / HOME / ENTER:** these are direct branches in the loop, not table entries. The 16-bit branch words at `0xC008BC28`, `0xC008BC2E`, `0xC008BC36` and `0xC008BC42` (stock `0xE87A`, `0xE67A`, `0xE4FA`, `0xDEFA`) are rewritten to `0xE93A`, `0xE73A`, `0xE5BA`, `0xE03A`, which skip the handler call. **OS code in SDRAM is writable from an effect.** After the write, store 1 to L1DWB (`0x01845040`, wait until it reads 0), then 1 to L1PINV (`0x01845028`, wait until it reads 0); that flush was enough here.
- **Rules that came out of it:**
  - Read the word first and overwrite only the known stock word or your own value; if it is neither, do nothing.
  - Change it once per change of what you want, never in a retry loop (a retry loop with long polls starved the audio call).
  - Give the buttons back whenever the effect is off, not on screen, or being replaced. The arrows also move the selection, so a take-over that outlives the screen locks the player in.
  - Leave HOME and MENU to the OS unless the effect has its own way out.
  - The words live in RAM only, and **nothing calls the effect when it is removed**: deleting or uploading over USB, or a patch switch that drops the effect, leaves a taken word taken until another effect restores it or the pedal restarts.
- **MS pedals (not tested on hardware):** the same scheme was found by static reading in the MS-70CDR 2.10, MS-50G 3.10 and MS-60B 2.10 images (active-low debounced word, events 68..75 for UP / DOWN / LEFT / RIGHT through a table, the loop's ignore path as target; addresses in the cross-pedal summary). In the Senty3kat emulator (MS-70CDR 2.10) a test effect made the four arrow buttons do nothing and still counted their presses. MENU / RHYTHM+LOOPER / HOME / ENTER were only done on the G1on family.
- **MS knob pushes and footswitch (emulator only):** ZoomCraft 0.10 plays with the arrows and the three knob pushes on the stock MS-70CDR 2.10, MS-50G 3.10 and MS-60B 2.10 firmware. All words were back at their stock values after the effect was turned off with the footswitch.
- **MS pedals and constant redrawing (emulator only):** an effect that redraws its picture all the time keeps the OS from handling the buttons and the footswitch. Redraw only on a change, or about 5 times a second. Details in the cross-pedal summary, "Live pictures on the MS pedals".

## Ignoring a Program Change from USB

The OS's MIDI task treats a Program Change on **any channel** as a patch change: it calls the same routine as the pedal's own patch switch, with no editor mode and no flash write. It runs before any effect sees the message.

The parser picks that path with one predicated branch ("status byte is 0xC0"). Rewriting that one branch word so it jumps to the parser's own "skip this byte" step makes the OS ignore the message; the byte still passes through the receive ring, so an effect can read it. Same method as the buttons above (read the word, overwrite only the stock or own value, flush L1D and L1P).

| | Branch word at | Stock | Patched |
|---|---|---|---|
| G1on family (G1on / G1Xon 1.21, B1on / B1Xon 1.30) | `0xC0084744` | `0x40B8A120` | `0x40DCA120` |
| MS-70CDR 2.10 | `0xC00AED24` | `0x40B8A120` | `0x40E0A120` |
| MS-50G 3.10 | `0xC00AEF38` | `0x40C6A120` | `0x40ECA120` |
| MS-60B 2.10 | `0xC009EBC4` | `0x40B8A120` | `0x40E0A120` |

Tested on a B1Xon 1.30 (MidiGate's PC knob): with the word patched, a Program Change from the computer left the patch alone; with the stock word back, the same message switched the patch. The MS rows come from the firmware images; ignoring the message also worked in an emulator with each of them, not on a real pedal. While the word is patched, switching patches over USB does nothing (the pedal's own buttons still work), and it stays patched after the effect leaves until it is written back or the pedal restarts.

## USB MIDI from an effect (G1on family)

An effect can read the MIDI bytes that arrive over USB and can send USB MIDI of its own, without any help from the OS. Both were tried on a B1Xon (B1Xon 1.30) with MidiGate (notes from a computer played SndBank, and a MeloBox melody arrived in a MIDI monitor in real time). The MS pedals use the same USB driver code at other addresses (tables in the cross-pedal summary); both directions worked in an emulator with the three stock MS firmwares, untested on a real MS pedal.

**Reading (USB in).**
- The OS's USB driver decodes every USB-MIDI packet of cable 0 (other cables are dropped; there is no code-index filter) into raw MIDI bytes, and a writer task copies them into a **4096-byte receive ring** in OS RAM. The OS's MIDI task parses that ring.
- An effect reads the ring **read-only with its own read index**: follow the write index (`0xC00DEA94`) from the ring base `0xC0072490`, `index & 4095`, and start at the present when the effect starts. Never touch the OS's read index.
- The OS throws away note messages and real-time bytes, but they pass through the ring unchanged, so an effect sees Note On / Off, clock and the rest exactly as the computer sent them. Parse running status, skip SysEx (editors and file-transfer tools use it on the same port), and take only a limited number of bytes per audio call.
- Program Change is the exception: the OS acts on it (see "Ignoring a Program Change from USB").

**Sending (USB out).** There is no API; the effect does what the OS does when it sends a reply:
1. Pop a free descriptor from CPPI queue 28 (register `0x01E061CC`). Accept it only if it lies in the OS's descriptor pool (`0xC87D4000`, 4096 x 32 bytes).
2. Fill it as a host packet for port 4 (bulk IN, endpoint 4) with up to 16 USB-MIDI packets (64 bytes), the packets in memory that is written back from the cache first (block write-back registers `0x01844000` / `0x01844004`, wait for the word count to read 0).
3. Push it to queue 22 (`0x01E0616C`) and kick the DMA scheduler: write the table word (`0x01E02800`), then the control word (`0x01E02000`), both built from the OS's endpoint records the way the OS's own rebuild does (the table register cannot be read back).
4. When queue 22 has been empty for a few calls, write the idle words back, unless the OS rebuilt the scheduler meanwhile.
- One descriptor in flight at a time. **Never wait inside the audio call**: if the OS is sending itself or the scheduler is not at its idle value, skip and retry on the next call.
- **Empty endpoint records don't prove that no host is there.** After an Android app closed and reopened its MIDI ports, the OS's records stayed empty although the phone was reading again, and an effect that took this as "no host" stayed silent until the patch was reloaded. MidiGate now sends anyway, with a scheduler entry for endpoint 4 only.
- **Take back a descriptor nobody collects.** One pushed while the host isn't reading stays in queue 22 and blocks everything after it. After ~2 s MidiGate pops it, returns it to queue 28, restores the scheduler words and sends the data once more, so no Note Off is lost; if that one gets stuck too, it drops its queue. Tested on the B1Xon 1.30 with an Android phone.
- The G1on family and the MS pedals use the same USB-MIDI packet format and queue numbers, so only the addresses differ per firmware (cross-pedal summary). Check the fingerprint words of every OS routine the code relies on, and do nothing on any other firmware.

**What it taught us.**
- Effects that share a MIDI bus repeat program, bank and volume many times a second. Forwarded as they are, the computer receives that flood. Send sound select to USB only when a value changes.
- A computer sending Program Change to the pedal switches the patch (see the section above). A keyboard's program button or an editor's instrument list is enough.
- Note Off must always get through, or a muted direction leaves hanging notes: switching a direction off stops Note On only. When a sender leaves the bus, send All Notes Off (CC 123) for the channels it used.
- The pedal can stop answering SysEx after 2 to 4 minutes without SysEx traffic, on patches with stock effects only too, so a long test needs a keepalive; and a program that holds the MIDI port (a monitor) blocks other tools from using it.
- MidiGate sends one Active Sensing byte (`FE`) after every ~30 s of silence. With that and a computer listening, the pedal still answered after 200 s; longer runs were not tried. With no host reading it doesn't help.

## USB file transfer (G1Xon)

`tools/g1on_sysex.py` (experimental, development use; see
`tools/README.md`) lists, deletes and
uploads single files over USB MIDI SysEx, without a firmware update and
without Zoom Effect Manager 2. Effect names on the pedal are upper case. Updating an effect means delete + upload
(`update` does both). `backup` reads all patches and files.
It also reads the current patch (`patch`: editor mode `50`, then request
`29`) and sets one parameter live (`knob`: `31` slot, param, value low and
high 7 bits; param 0 on/off, 2..10 knobs 1..9). Both keep unsaved edits;
`51` (editor mode off), `52` and `53` (PC mode on / off) reload the patch and drop them.
Listing and flash reads work without PC mode, so they need no reload; only writing files does.
With several big effects in the patch such a reload sometimes crashed the B1Xon: write files on a patch with a few small ones.
`program N` switches to patch N (0..99) with `51`, which drops unsaved edits, and a
MIDI Program Change (any channel). A Program Change alone makes the pedal save an edited patch under
its old number, even with auto save off (B1Xon 1.30). It doesn't work while an effect has made the OS ignore Program Change, see above. Switch to a patch without custom effects before a replug,
so the pedal can't boot into an effect that fails to load.
`tools/g1on_keepalive.py` pings the pedal in the background.

**`sendpatch` can overwrite a stored patch.** It is meant to change only the
edit buffer, but on the B1Xon 1.30 (auto save off) a sent patch followed by a
Program Change ended up stored in the patch number that was current: the
Program Change saves it like any other edit. Use it only on a patch you don't need.

- After a few minutes idle, or after a 4 KB SysEx reply, the pedal can stop
  answering SysEx. Only a **physical replug** wakes it; a Windows device
  restart does not.
- Send the identity request once. Further sends to a deaf pedal jam the
  Windows MIDI driver until a replug.
- Raw flash reads in 768-byte chunks work. Larger replies get dropped.
