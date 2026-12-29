# MidiGate

<img src="../../docs/images/midigate.png" width="538" height="358" alt="MidiGate screen image">

**MidiGate works in both directions over the pedal's USB port:**

- **It receives:** notes and other MIDI events from external devices (a MIDI keyboard, a DAW, a phone app) play the effects in the pedal.
- **It sends:** notes and other MIDI events from the effects in the pedal (MelodyBox, SongBox) go out to external devices, so a DAW can record them or another synth can play them.

The pedal is a USB device, so a computer or phone has to be the USB host in between: it connects the keyboard or synth with the pedal's MIDI port.

## Smallest chains

| To | Effects in the patch | Status |
|---|---|---|
| Play the pedal from a MIDI keyboard or DAW (MIDI in) | MidiGate + [SndBank](../sndbank/README.md) | Works on a B1Xon |
| Send the pedal's notes to a DAW or synth (MIDI out) | [MelodyBox](../melodybox/README.md) or [SongBox](../songbox/README.md) + MidiGate | Notes out work on a B1Xon |

For MIDI in, set In to On and play on channel 1; Ch1 selects the sound and Vol1 its volume (version 1.15). For MIDI out, set Out to On. Both directions can be on at the same time.

## Details

**For the G1on family (G1on, G1Xon, B1on, B1Xon); tested on a B1Xon 1.30** with MIDI-OX and with an Android phone as the USB host: notes in and out work. **MS pedals:** version 1.14 also supports the MS-70CDR 2.10, MS-50G 3.10 and MS-60B 2.10. All its functions are there on these three too. Notes in and out, the PC knob and (version 1.15) the Ch1 and Vol1 knobs passed in an emulator running their firmware, but nothing was tested on a real MS pedal. The older 0.11 does nothing on an MS pedal.

**Works on the stock Zoom firmware.** No custom firmware is needed: MIDISTOMP, which adds MIDI features to the MS pedals, has no build for the G1on family.

> **Warning: MidiGate and MIDISTOMP together are untested.** I don't know how MIDISTOMP handles MIDI internally, or whether its MIDI routing can conflict with MidiGate (for example lost or doubled notes, or unexpected patch changes). If you try MidiGate on a pedal with MIDISTOMP, do it at your own risk and save your patches first.

MidiGate connects the pedal's USB MIDI port with the [MIDI bus](../common/midibus/README.md) between our effects:

- **USB MIDI in -> bus:** notes, controllers and clock sent from a computer go onto the bus, channels unchanged. [SndBank](../sndbank/README.md) then plays them (since SndBank 1.12.0 with the key velocity), so the pedal works as a USB MIDI sound module. SndBank plays channels 1-8 (since 1.13; before: 1-6). A keyboard on channel 1, the usual default, has that channel for itself: SongBox plays on 3 and 4, MelodyBox on 5 and 6 (a second one on 7 and 8).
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
| Ch1 | the sound's name (JzO, ReP, ...) | The instrument of MIDI channel 1, from the list of the SndBank (or SndBank2) in the patch. `---`: no SndBank in the patch |
| Vol1 | 0 - 100 | The volume of MIDI channel 1: 50 is about the normal volume, 0 is silent |

PC Block stays in force until PC is set to Pass (or the effect is switched off), also after another patch is selected; a restart of the pedal clears it. While it is in force, patch switching over USB does nothing, and the pedal's own buttons still work.

**Ch1 and Vol1** set what a USB keyboard on channel 1 plays. Key velocity works as before, on top of Vol1. The last change wins: a program button or volume control on the keyboard (channel 1, PC on Block) takes over until the knob is turned or the patch is loaded again; the knobs do not follow it. Without a SndBank in the patch the two knobs do nothing and keep their values. Use one SndBank per patch: with two, both play every note, and Ch1 shows the first one's names.

Update SndBank and MelodyBox together with MidiGate 1.15: a MelodyBox older than 1.13 still plays on channel 1 and keeps setting its own sound there. A patch saved with an older MidiGate may load with Vol1 at 0 (silent): set it and save the patch once.

In / Out Off, or the effect switched off, stops new notes only. Note Off messages still pass, so no note hangs. When an effect that sent notes leaves the chain, MidiGate sends All Notes Off (CC 123) to the computer on the channels it played on.

## Effect

Category SFX (gid 7), effect id 529, version 1.15. The title picture is `screen.png` (128x64, edited by hand). File name on the pedal: `MIDIGATE.ZDL`.

The release build (`MidiGate.ZDL`, version 1.15, from the [Releases](../../../../releases) page or `../../dist/`) needs 4 free flash blocks (16,331 B). Install it as described in the [main README](../../README.md#install).

It declares a DSP cost of 8 of the patch's 210. Measured in an emulator: about 3.6 % of an audio call on average with three sending effects in the patch, idle or playing; single calls reach about 13-17 % when notes go out to USB, and about 30 % when some 30 notes arrive at once. Version 1.15 adds about 0.15 % on average. Not measured on the pedal.

## Pedals

| Firmware | Status |
|---|---|
| G1on / G1Xon 1.21, B1on / B1Xon 1.30 | Works on a B1Xon 1.30 |
| MS-70CDR 2.10 | Since 1.14; notes in / out, PC, Ch1 and Vol1 work in an emulator, untested on a pedal |
| MS-50G 3.10 | Since 1.14; notes in / out, PC, Ch1 and Vol1 work in an emulator, untested on a pedal |
| MS-60B 2.10 | Since 1.14; notes in / out, PC, Ch1 and Vol1 work in an emulator, untested on a pedal |

MidiGate checks the firmware code it relies on and does nothing on any other pedal or firmware version. The addresses for each firmware are one row of the table `mg_fws` in `midigate.c`.

MidiGate works closely with the pedal's own firmware: it uses its USB hardware and, with PC on Block, changes one instruction of the firmware in memory. Nothing of this is written to the flash; a restart of the pedal undoes it.

MidiGate does not change the sound. Only one program on the computer can open the pedal's MIDI port at a time.

## Build

```
python -B src/midigate/build.py --out P            # SFX 529
python -B src/midigate/build.py --probe --out P    # + test counters through Floppy
```

The probe build writes its counters into the Floppy record row of the patch it runs in: use a patch whose Floppy holds nothing you want to keep. The knob values: 1 descriptors sent, 2 always 0, 3 reclaims, 4 messages to USB, 5 / 6 OS transmit / receive records in use (binary), 7 sends without records, 8 state of the send conditions at the last stall (one digit per condition), 9 queue state.
