# MidiGate

<img src="../../docs/images/midigate.png" width="538" height="358" alt="MidiGate screen image">

**For the G1on family (G1on, G1Xon, B1on, B1Xon); tested on a B1Xon 1.30** with MIDI-OX and with an Android phone as the USB host: notes in and out work. **MS pedals:** version 1.14 also supports the MS-70CDR 2.10, MS-50G 3.10 and MS-60B 2.10. It passed in an emulator running their firmware (notes in and out, PC knob) but is untested on a real MS pedal. The older 0.11 does nothing on an MS pedal.

**Works on the stock Zoom firmware.** No custom firmware is needed: MIDISTOMP, which adds MIDI features to the MS pedals, has no build for the G1on family.

MidiGate connects the pedal's USB MIDI port with the [MIDI bus](../common/midibus/README.md) between our effects:

- **USB MIDI in -> bus:** notes, controllers and clock sent from a computer go onto the bus, channels unchanged. [SndBank](../sndbank/README.md) then plays them (since SndBank 1.12.0 with the key velocity), so the pedal works as a USB MIDI sound module. SndBank plays channels 1-6; MelodyBox and SongBox in the same chain use some of these (see the bus's channel table).
- **Bus -> USB MIDI out:** everything the other effects send on the bus (MelodyBox, SongBox, ...) goes to the computer, channels unchanged, so a DAW can record each part.

What arrives from USB is not sent back to USB, and MidiGate does not pass the other effects' bus messages on to its own port.

Sound select (program change, bank select, volume) goes to USB only when a value changes: the effects on the bus repeat it all the time, and without this the computer would get it about five times a second.

**Program Change from the computer.** The pedal's own firmware treats a Program Change on any MIDI channel as a patch change, before any effect sees it, so a program button or instrument selector on a keyboard or in a MIDI program would switch the pedal's patch. The PC knob (default Block) makes the pedal ignore Program Change from USB while MidiGate is on. Tried on a B1Xon only.

**Host that closes and reopens its USB connection.** An app on a phone or computer that closes its MIDI ports and opens them again (switching source / target) leaves the pedal's USB code without its endpoint records; they come back only with a patch reload. MidiGate therefore sends even when it sees no host, and takes back a packet that nobody collects within about 2 seconds: it sends the packets once more, and drops them if the second try fails too (a host that is gone for a long time does not get a burst of old notes later). Tried on a B1Xon with an Android phone; untested with other hosts.

**Idle heartbeat.** When MidiGate has sent nothing for about 30 seconds (and the Out knob is on), it sends one Active Sensing byte (FE). Without a program on the computer sending System Exclusive requests every few minutes, the pedal stopped answering them on the B1Xon; with this byte it still answered after 200 seconds in one test. Playing, clock or any other message postpones the next FE. Programs that show every message (MIDI monitors) will list it. Not tested for longer than 200 seconds, and not sent while no host is reading.

## Knobs

| Knob | Values | What |
|---|---|---|
| In | Off / On | USB MIDI in -> bus |
| Out | Off / On | bus -> USB MIDI out |
| PC | Pass / Block | Block: the pedal ignores a Program Change from USB. Pass: it switches the patch as usual |

PC Block stays in force until PC is set to Pass (or the effect is switched off), also after another patch is selected; a restart of the pedal clears it. While it is in force, patch switching over USB does nothing, and the pedal's own buttons still work.

In / Out Off, or the effect switched off, stops new notes only. Note Off messages still pass, so no note hangs. When an effect that sent notes leaves the chain, MidiGate sends All Notes Off (CC 123) to the computer on the channels it played on.

## Effect

Category SFX (gid 7), effect id 529, version 1.14. The title picture is `screen.png` (128x64, edited by hand). File name on the pedal: `MIDIGATE.ZDL`.

The release build (`MidiGate.ZDL`, still version 0.11 for the G1on family only, from the [Releases](../../../../releases) page or `../../dist/`) needs 3 free flash blocks (11,535 B; version 1.14: 12,079 B, also 3 blocks). Install it as described in the [main README](../../README.md#install).

It declares a DSP cost of 8 of the patch's 210. Measured in an emulator: about 3.6 % of an audio call on average with three sending effects in the patch, idle or playing; single calls reach about 13-17 % when notes go out to USB, and about 30 % when some 30 notes arrive at once. Not measured on the pedal.

## Pedals

| Firmware | Status |
|---|---|
| G1on / G1Xon 1.21, B1on / B1Xon 1.30 | Works on a B1Xon 1.30 |
| MS-70CDR 2.10 | Since 1.14; works in an emulator, untested on a pedal |
| MS-50G 3.10 | Since 1.14; works in an emulator, untested on a pedal |
| MS-60B 2.10 | Since 1.14; works in an emulator, untested on a pedal |

MidiGate checks the firmware code it relies on and does nothing on any other pedal or firmware version. The addresses for each firmware are one row of the table `mg_fws` in `midigate.c`.

MidiGate works closely with the pedal's own firmware: it uses its USB hardware and, with PC on Block, changes one instruction of the firmware in memory. Nothing of this is written to the flash; a restart of the pedal undoes it.

MidiGate does not change the sound. Only one program on the computer can open the pedal's MIDI port at a time.

## Build

```
python -B src/midigate/build.py --out P            # SFX 529
python -B src/midigate/build.py --probe --out P    # + test counters through Floppy
```

The probe build writes its counters into the Floppy record row of the patch it runs in: use a patch whose Floppy holds nothing you want to keep. The knob values: 1 descriptors sent, 2 always 0, 3 reclaims, 4 messages to USB, 5 / 6 OS transmit / receive records in use (binary), 7 sends without records, 8 state of the send conditions at the last stall (one digit per condition), 9 queue state.
