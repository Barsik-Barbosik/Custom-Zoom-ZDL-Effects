# One ZDL for both pedal types (original MS and G1on family)

Both families run the same effect interface. A ZDL that stays inside that interface runs on both unchanged: DrumBox was built for the MS-70CDR and runs as-is on the G1Xon. Where the two differ, follow the stricter pedal.

G1on-family findings were tested on a B1Xon pedal with both G1Xon firmware 1.21 and B1Xon firmware 1.30. The G1on, G1Xon, B1on and B1Xon share one OS image (G1on / G1Xon 1.21 = B1on / B1Xon 1.30), so the addresses below hold for all four. themanro's Skull, ported with the rules below, runs on both firmwares with a live picture. So do his other live-picture effects (Ring, Scope, Spectrum, Loop) with the table-driven firmware check described below (2026-10-29).

## Always required (no firmware check)

| Rule | Why |
|---|---|
| `--mem_model:data=far`, `.fardata` ~0, no `.bss`, no libm / `double` / integer `/` `%` | Same firmware loader on both families |
| `static const` tables need `.rela.dyn` entries (our linker adds them) | Without them, table addresses point to the wrong place |
| `_init` calls `ctx[34](params, zeros, n)` before the knob handlers | Every stock `_init` makes this call on both families. DrumBox (9 knobs) froze or had dead knobs on G1Xon 1.21 without it; Skull (4 knobs) works without it on B1Xon 1.30. When it is needed is not known yet, so make the call |
| Declared DSP cost (descriptor +0x28) honest and within the G1on budget of **210** | MS-70CDR is ~228, MS-60B 225. Stock effects' declared costs don't match their real load: try the cost in heavy patches on the pedal |
| Allocated size (`.text` + `.const` + `.fardata`) **≤ 30,104 B** | The G1on family freezes on select above this (30,104 B loaded, 30,136 B froze); the MS limit is unknown. If the effect never divides floats, leave out the 640-byte `__c6xabi_divf` routine repeat98's linker always adds (this repository's linker never adds it): that alone brought Skull with both firmwares back under the limit |
| Effect name ≤ 8 characters, fxid ≤ 1023, gid matches the SONAME prefix | Patch format on the MS pedals |
| A non-empty SONAME (`ZDL_<group>_<Name>.out`) | The G1on family takes the group from it: with an empty SONAME the effect list shows a duplicate of the neighbouring effect instead of yours (see `HARDWARE-NOTES.md`, "Effect list") |
| Expect fewer instances per patch: G1on 5, MS-70CDR / MS-50G 6, MS-60B 4 | Slots per patch |
| On MS pedals, redraw only when the picture changes, or about 5 times a second | Constant redrawing (~35 fps) locked the MS-70CDR's buttons and footswitch in an emulator; the B1Xon copes. See "Live pictures on the MS pedals" |
| Large state goes in `ctx[3]`. Audio data stored there must be harmless if played as float, other data at the arena's end. Checksum anything you need to trust. | The next effect gets the memory as it is; patch switches lend it out |
| Hide the firmware knobs with your own blank 1x1 knob bitmap (`knob_bitmap`) | Uses only the standard picture format, works on both. Changing the knob records while running (themanro's Skull) also works on the G1on family |

## Works on both without a firmware check

If the effect doesn't need to force redraws, leave out the whole firmware-specific part:

* the firmware check (code-word compares)
* the address tables
* the redraw posting and the "on screen" logic

That saves a few hundred bytes, more if you would otherwise carry two firmware tables. The file then runs on every ZDL pedal and firmware version, not only the ones it has addresses for.

Without the check you still get:

* Audio processing, knobs, knob ranges and display laws
* `getstr` knob text (up to 5 characters on the G1on)
* A static picture
* A picture that changes: point imageInfo word 5 at your own image (double-buffered). The new image shows up only when the firmware redraws on its own. That happens on page changes and knob events on both pedals, and on knob turns on the G1on. This is enough for a picture that changes when a knob moves.

Never keep the address calls and drop only the check. That is the one combination that can crash an unknown pedal.

## Needs a firmware check

You need a check only when the effect reads or calls fixed firmware addresses:

| Feature | Needs |
|---|---|
| Forcing a redraw (a picture that moves with the audio, ~30 fps on the G1on family; slower on MS pedals, see below) | `Event_post` + the screen task's event object |
| Knowing whether your effect is on screen (to post redraws only when it is) | Selected-effect byte, slot records; MS: page variables, G1on: count `getstr` calls |
| Reading slot state (On/Off, which slot holds you) | Slot record address |
| Using the footswitch as a button (G1on) | On/Off words at 0x1181B160 / 0x1181B370 |
| Reading the eight control buttons, stopping their stock action | Button word, handler table (arrows) and four code words (MENU, RHYTHM+LOOPER, HOME, ENTER; G1on family only), OS code writable + cache flush; see below |
| Reading USB MIDI input (G1on family tested) | The OS's receive ring, its write index; OS-specific addresses, see below |
| Sending USB MIDI from an effect (G1on family tested) | CPPI queues 28 / 22, the DMA scheduler words, the OS's endpoint records; OS-specific addresses, see below |
| Reading the MS pedals' knob pushes and footswitch | 1 ms scan word, handler table entries, one code word; emulator only, see below |
| Loading a file from the pedal's flash (G1on family tested, MS pedals in an emulator only) | OS functions, called from a knob handler or `_init`, never from the audio function; see `HARDWARE-NOTES.md`, "Reading a file from an effect" |
| Making the OS ignore a Program Change from USB | The MIDI parser's Program Change branch word + cache flush; see below |

How the check works:
1. At start-up, read a few code words spread over the code you depend on, and compare them with the known values for each supported firmware (MS-70CDR 2.10, MS-50G 3.10, MS-60B 2.10, G1on family: G1on / G1Xon 1.21, B1on / B1Xon 1.30).
2. If one matches, use that firmware's address table. If none matches, do nothing beyond the standard interface (a static picture, plain audio).
3. Check again before every firmware call. On a wrong guess the effect calls into random code.

Each firmware needs its own address table. One file covers only the firmware versions it has tables for.

Keeping the check small (themanro's `zvis.h`, table version, tested on B1Xon 1.30 and G1Xon 1.21):

* Put each firmware in a `.const` table entry: fingerprint words as (address, value) pairs, then its addresses (~120 B per firmware). One shared loop checks the fingerprints and one shared function tests "on screen", so another firmware costs a table entry, not code. Two firmwares written as inline compares cost ~1.3 KB of code; as a table, ~400 B plus the entries.
* Make `Event_post` the first fingerprint address and call that address, so the function called is always code that was just checked.
* At start-up copy the matching entry into your state in `ctx[3]`, so the table is addressed once (each use of a `.const` table costs an address pair and two `.rela.dyn` entries). Patch switches lend that memory out, so check the copy's fingerprint again every callback before using any of it, and skip any fingerprint address outside RAM or not word-aligned without reading it.
* Ask which firmware, not only whether one is known. Anything that is mapped on one firmware only must test for that firmware: themanro's Loop used "firmware known" to mean "MS-70CDR" for its extra RAM regions, and would have used those MS-70CDR addresses on the G1on.

## Live pictures on the MS pedals

From runs in an [emulator](https://github.com/Senty3kat/zoom-ms-emulator) with the stock MS-70CDR 2.10 firmware; not checked on a real pedal.

| Effect | Redraws | OS buttons |
|---|---|---|
| ZoomTris | up to ~30 fps, only when something changed | work |
| ZoomCraft | all the time, ~35 fps by the display traffic | locked, the footswitch too |
| ZoomCraft slowed down | ~5 fps | work |

* The drawing task has a higher priority than the button task on both families. Why the B1Xon copes is not known; one redraw probably costs less there.
* The button words still follow the buttons, so the effect can read them itself. ZoomCraft (from 0.10) reads the footswitch word and stops drawing for about a second when it is pressed; the OS then turns the effect off as usual. It worked in runs of a few seconds on all three MS firmwares.
* Rates between 5 fps and constant redrawing were not tried.

## Taking over buttons and ignoring MIDI input

Both are small writes into OS RAM or SDRAM code, so they need the firmware check above and must restore the stock word when the effect stops.

* **Buttons.** The debounced button word is active low (0 = held). The arrows (and the footswitch entries) are dispatched through a table of handler addresses: writing the loop's "event not for me" address into the entries makes the OS ignore them. MENU, RHYTHM+LOOPER, HOME and ENTER are direct branches in the UI loop (G1on family): rewrite the 16-bit branch words, then flush L1D and L1P. Details and rules: `HARDWARE-NOTES.md`.
* **Knob pushes and footswitch (MS pedals, emulator only).** Knobs 2 and 3 go through the same handler table: the three entries before the arrows' (events 65..67: knob 2 release, knob 3 press / release; event 64, knob 2 press, is ignored by the loop itself). Knob 1's press is compared in code, so one 16-bit word is rewritten. Read the footswitch, but leave it to the OS: it is the way out of the effect.
* **USB Program Change.** The parser's "status = 0xC0" branch is rewritten to jump to the parser's skip step. The structure is the same in all four OS images.
* **Rules:** overwrite only the known stock word or your own; one write per change; restore on Pass, bypass or stop; the OS never tells an effect that it was removed, so a leftover word stays until another effect restores it or the pedal restarts.
* **Tested:** G1on family on a B1Xon 1.30 (arrows, MENU / RHYTHM+LOOPER / HOME / ENTER, USB Program Change). MS pedals: emulator only, with the stock firmware of all three (arrows, knob pushes, footswitch reading, USB Program Change). Nothing on a real MS pedal.

## USB MIDI in and out from an effect

Details and the steps in `HARDWARE-NOTES.md` ("USB MIDI from an effect"). Reading is read-only (the effect keeps its own read index into the OS's 4096-byte receive ring); sending pushes a descriptor to the same queue the OS uses and kicks the DMA scheduler. The G1on family was tried on a B1Xon 1.30. For the MS pedals the USB driver is the same compiled code shifted to other addresses (byte match with the constants masked); the rows below come from the images. MidiGate (from 1.14) uses them, and sending and receiving worked in an emulator with all three stock MS firmwares; the emulator needed the DMA scheduler registers added. Nothing of it ran on a real MS pedal. Fixed on all four: scheduler table `0x01E02800`, control `0x01E02000`, four channels, endpoint 4 uses queue 22, free descriptors come from queue 28, descriptor pool `0xC87D4000`. Use a firmware check for every row, as above; MIDISTOMP's custom firmware may move code.

## Addresses

| What | MS-70CDR 2.10 | MS-50G 3.10 | MS-60B 2.10 | G1on family (G1on / G1Xon 1.21, B1on / B1Xon 1.30) |
|---|---|---|---|---|
| `Event_post(evt, mask)` | 0xC00CBF40 | 0xC00CC680 | 0xC00BC500 | 0xC00B05C0 |
| Screen task event object | `*(0xC00EF9D8)` | `*(0xC00EFF64)` | `*(0xC00DFF88)` | `*(0xC00DEBCC)` |
| Redraw bit | 0x01 | 0x01 | 0x01 | 0x01 (never post 0x40: it loops the boot animation) |
| Data page B14 | 0xC00EF748 | 0xC00EFCC0 | 0xC00DFCF0 | 0xC00DEA00 |
| Selected effect (byte, 0-based) | 0xC009C064 | 0xC009C064 | 0xC008C754 | 0xC0078CB4 (equals `ctx[0]` when your effect is selected) |
| Slot records, 44-byte rows | 0xC009BF58 | 0xC009BF58 | 0xC008C6A0 | 0x1181B160 (live patch: word +0 On/Off, word +4 = gid << 24 \| fxid) |
| `state[31]` slot table (col 0 = On/Off copy) | 0xC009C1A0 | 0xC009C1A0 | 0xC008C838 | 0x1181B370 |
| Slots per patch | 6 | 6 | 4 | 5 |
| Current patch number | 0xC00EF88C | 0xC00EFE0C | 0xC00DFE3C | 0xC00DEADC |
| Tempo, int BPM 40..250 (MS: the patch TEMPO, which tap tempo and MIDISTOMP's MIDI clock write; G1on: one global BPM of the settings menu, rhythm and looper, not saved per patch) | 0xC009C06C | 0xC009C06C | 0xC008C75C | 0x1181BB2C (tested on the B1Xon 1.30) |
| Saved patch copy (EDITED = differs from live; same 44-byte slot rows, right after the live patch) | 0xC009C07C | 0xC009C07C | 0xC008C76C | 0x1181B268 (tested on the B1Xon 1.30) |
| Logo page vs knob page | 0xC009D398 and others | 0xC009D398 and others | 0xC008D230 and others | no variable; count `getstr` calls |
| Selected knob (1-based) | — | — | — | 0xC0078CAC |
| `Event_pend` / `Semaphore_pend` | 0xC00BE680 / 0xC00C7EE0 | 0xC00BE7E0 / 0xC00C7C60 | 0xC00AE7C0 / 0xC00B8520 | 0xC009F700 / 0xC00AB540 |
| LCD send | 0xC00B57C8 | 0xC00B5A80 | 0xC00A5B88 | 0xC0093CE4 |
| Debounced button word (active low) | 0xC009DF90 | 0xC009DF90 | 0xC008DE78 | 0x1181BC40 (bits 0..7: MENU, RHYTHM+LOOPER, HOME, ENTER, DOWN, UP, LEFT, RIGHT) |
| Button handler table (events 65..75; UP / DOWN / LEFT / RIGHT = 68..75; G1on: entries 5..12 of the table at 0xC00DDD30) | 0xC00EEFE4 | 0xC00EF344 | 0xC00DF38C | 0xC00DDD30 |
| Handler-table "ignore" target | 0xC00AD210 | 0xC00AD330 | 0xC009D0D4 | 0xC008BE00 |
| MENU / RHYTHM+LOOPER / HOME / ENTER branch words | not done | not done | not done | 0xC008BC28 / BC2E / BC36 / BC42 |
| USB Program Change branch (stock -> ignore) | 0xC00AED24 (0x40B8A120 -> 0x40E0A120) | 0xC00AEF38 (0x40C6A120 -> 0x40ECA120) | 0xC009EBC4 (0x40B8A120 -> 0x40E0A120) | 0xC0084744 (0x40B8A120 -> 0x40DCA120) |
| L1D write-back / L1P invalidate (store 1, poll until 0) | 0x01845040 / 0x01845028 | same | same | same |
| USB MIDI receive ring (4096 B) | 0xC0096B90 | 0xC0096B90 | 0xC0086CA0 | 0xC0072490 |
| OS read index / write index of that ring (read only; keep your own index) | 0xC00EF820 / 0xC00EF824 | 0xC00EFDA0 / 0xC00EFDA4 | 0xC00DFDD0 / 0xC00DFDD4 | 0xC00DEA90 / 0xC00DEA94 |
| MIDI task (parser) | 0xC00AECB0 | 0xC00AEE98 | 0xC009EB50 | 0xC00846D8 |
| USB DMA scheduler rebuild routine | 0xC00A212C | 0xC00A212C | 0xC009200C | 0xC007DF8C |
| USB endpoint records (TX channel 0; RX = +0xAA0; stride 680) | 0xC0095604 | 0xC0095604 | 0xC0085714 | 0xC0070F00 |
| Knob push / footswitch word, 1 ms scan (active low: bit 0 footswitch, bit 1 knob 1) | 0xC009DF7C | 0xC009DF7C | 0xC008DE64 | — |
| Knob 1 press compare in the UI loop (16-bit, stock 0x4033 -> ignore 0xE033) | 0xC00ACE70 | 0xC00ACF94 | 0xC009CD34 | — |
| File lookup `(name, int *size)` | 0xC00D9620 | 0xC00D9BC0 | 0xC00C9DC0 | 0xC00BF320 |
| File open / read / close (arguments in `src/common/zfile/zfile.h`) | 0xC00C85CC / 0xC00C83F0 / 0xC00C86AC | 0xC00C834C / 0xC00C8170 / 0xC00C842C | 0xC00B8C0C / 0xC00B8A30 / 0xC00B8CEC | 0xC00AB418 / 0xC00AB230 / 0xC00AB4F8 |
| Load whole file `(name, buffer, int *size)` | not looked for | not looked for | not looked for | 0xC00B75E0 |
| File list in RAM (layout in `HARDWARE-NOTES.md`) | 0xC0089AA2 | 0xC0089AA2 | 0xC0079BB2 | 0xC00642A2 |
| Fingerprint words | `Event_post` starts `27773577 85778677` (LM_DINO checks 18 more words) | — | — | `0xC00B05C0..D0` = `27773577 85778677 B64631F7 02C53A2B 01C50628`; `0xC009B278` = `0200736D`, `0xC009B280` = `10089013`, `0xC008B318` = `02C65A28`, `0xC008B320` = `02104CA0` |

The MS-50G and MS-60B columns were found in the official updaters by matching the code that uses each MS-70CDR address; they are not tested on those pedals.

The button, Program Change and USB MIDI rows are tested on the B1Xon 1.30 for the G1on column only. The MS columns come from the images; the addresses that ZoomCraft (buttons, knob pushes, footswitch) and MidiGate (Program Change, USB MIDI) use also worked in an emulator with each stock firmware, not on a pedal. The file functions and the file list are tested on the B1Xon 1.30; their MS columns worked in an emulator only (Vampire).

The G1on column is hardware-tested (G1Xon 1.21; `Event_post`, event object, redraw bit, selected effect and fingerprint also on B1Xon 1.30) except `Event_pend` / `Semaphore_pend` and LCD send (static analysis). The MS-70CDR column comes from LM_DINO's table and matches the 2.10 updater, but was not tested on hardware here.
