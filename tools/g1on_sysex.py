"""USB MIDI SysEx tool for Zoom G1on/G1Xon-family pedals ("ZOOM 1 Series" MIDI ports):
files, flash read, the current patch (read) and its knobs (live set).

Normal mode (no firmware update). The device byte is auto-detected
(G1Xon fw 1.21 = 0x64, B1Xon fw 1.30 = 0x66). How to use: tools/README.md.
Every SysEx is sent from a worker thread with a timeout: on Windows a send to a pedal that has stopped reading blocks in the driver until
the pedal is replugged, so we report it instead of hanging.

    python -B tools/g1on_sysex.py backup [-o DIR]                 # everything: 100 patches, all files, raw image; read-only
    python -B tools/g1on_sysex.py list
    python -B tools/g1on_sysex.py usage
    python -B tools/g1on_sysex.py delete NAME.ZDL --yes
    python -B tools/g1on_sysex.py upload path/NAME.ZDL --yes
    python -B tools/g1on_sysex.py update path/NAME.ZDL --yes      # delete the old copy + upload, one PC mode session
    python -B tools/g1on_sysex.py flashread 0xA5000 3231744 -o fs.bin   # raw flash
    python -B tools/g1on_sysex.py download NAME.ZDL [-o DIR]      # does not work on G1Xon
    python -B tools/g1on_sysex.py patch [-o patch.syx]            # current patch rows (50 + 29), keeps unsaved edits
    python -B tools/g1on_sysex.py getpatch N [-o saved.syx]       # saved patch N (50 + 09), no switch, keeps unsaved edits
    python -B tools/g1on_sysex.py getpatches [-o DIR]             # all 100 saved patches (50 + 09 each), keeps unsaved edits
    python -B tools/g1on_sysex.py knob SLOT PARAM VALUE           # set a knob live (50 + 31), not saved
    python -B tools/g1on_sysex.py program N [--fast]              # switch to patch N (51 + MIDI Program Change), drops unsaved edits
    python -B tools/g1on_sysex.py current                         # current patch number (50 + 33)
    python -B tools/g1on_sysex.py settings                        # global settings: tempo, tuner, ... (50 + 2B)
    python -B tools/g1on_sysex.py patchinfo                       # patch count and size (07)
    python -B tools/g1on_sysex.py status                          # status value (50 + 16)
    python -B tools/g1on_sysex.py tuner on|off                    # tuner on / off (MIDI CC 74)
    python -B tools/g1on_sysex.py sendpatch FILE.syx --yes        # whole patch to the edit buffer (28); CAN OVERWRITE the stored patch
    python -B tools/g1on_sysex.py name "MYPATCH"                  # rename the current patch (50 + 31 05), not saved
    python -B tools/g1on_sysex.py level N                         # patch level 0..120 (50 + 31 06 00), not saved

STATUS (G1Xon fw 1.21, B1Xon fw 1.30): list, usage, delete, upload, flashread,
patch, getpatch, knob, program, current, settings, patchinfo, status, sendpatch,
name, level and tuner work. A MIDI Program Change makes the pedal save an edited patch (knob, sendpatch,
edits by hand) under its old number, even with auto save off; `program` sends 51
first to drop the edits (both tested on the B1Xon 1.30, 2026-12-30).
`program N --fast` is the pedal's default way to change patches over MIDI (Program
Change only, about 1 s faster): it saves edited changes to the old patch.
`download` does NOT work: the pedal acks the read command but never sends data
(use flashread).

PC mode on (52) and off (53) each make the pedal load the current patch again, and a
patch with several big effects can crash it there (the MIDI task's stack). So list,
usage, flashread and download run without PC mode (--pcmode = with it, also used when
the pedal doesn't answer without), and `update` does delete + upload in one session.
Writing runs end with 53 unless --stay-pcmode is given.

Every exchange is logged as hex to tools/probe_logs/.
"""
from __future__ import annotations

import argparse
import binascii
import os
import re
import sys
import threading
import time
from datetime import datetime
from pathlib import Path

try:
    import mido
except ImportError:
    sys.exit("mido not installed: pip install mido python-rtmidi")

HERE = Path(__file__).resolve().parent
LOG_DIR = HERE / "probe_logs"
DEFAULT_OUT = HERE.parent / "pedal_backup"
# File system in the SPI flash: 4,096-byte blocks, file table copies at blocks 3, 5, 7, 9, data from block 10.
FS_BASE, FS_BLOCK, FS_FIRST_DATA, FS_MAGIC = 0xA5000, 4096, 10, b"\x55\xAA\x00\x01"
ZOOM = 0x52


class SendBlocked(RuntimeError):
    pass


class Pedal:
    def __init__(self, port_substr: str, log_path: Path, timeout: float = 1.0):
        ins = [p for p in mido.get_input_names() if port_substr.lower() in p.lower()]
        outs = [p for p in mido.get_output_names() if port_substr.lower() in p.lower()]
        if not ins or not outs:
            sys.exit(f"No MIDI in/out port containing '{port_substr}'")
        self.inport = mido.open_input(ins[0])
        self.outport = mido.open_output(outs[0])
        self.timeout = timeout
        self.log = open(log_path, "w")
        self.log.write(f"in={ins[0]} out={outs[0]}\n")
        self.dev = None
        self.verbose = False

    def close(self):
        self.log.close()
        self.inport.close()
        self.outport.close()

    def _log(self, tag: str, data) -> None:
        line = f"{tag} F0 {bytes(data).hex(' ').upper()} F7"
        self.log.write(line + "\n")
        self.log.flush()
        if self.verbose:
            print("   " + line[:120])

    def xfer(self, data, quiet: float = 0.05, others: list | None = None, until=None) -> list:
        """Send one SysEx, return every SysEx reply (stops `quiet` s after the last one).

        Other replies (e.g. Program Change) go to `others` when it is given.
        `until(reply)`: stop at once after the first reply it accepts.
        """
        for m in self.inport.iter_pending():
            if m.type == "sysex":
                self._log("<< (stray)", m.data)
        self._log(">>", data)
        done = threading.Event()

        def tx():
            self.outport.send(mido.Message("sysex", data=list(data)))
            done.set()

        threading.Thread(target=tx, daemon=True).start()
        if not done.wait(3.0):
            self.log.write("!! send blocked >3s\n")
            raise SendBlocked("SysEx send blocked in the MIDI driver -- replug the pedal")

        replies = []
        deadline = time.monotonic() + self.timeout
        while time.monotonic() < deadline:
            got = False
            for m in self.inport.iter_pending():
                if m.type == "sysex":
                    self._log("<<", m.data)
                    replies.append(list(m.data))
                    if until and until(replies[-1]):
                        return replies
                    got = True
                elif others is not None:
                    self.log.write(f"<< {m.hex()}\n")
                    others.append(m)
                    got = True
            if got:
                deadline = min(deadline, time.monotonic() + quiet)
            time.sleep(0.003)
        if not replies:
            self.log.write("   (no reply)\n")
        return replies

    def cmd(self, *body, name: str | None = None, until=None) -> list:
        data = [ZOOM, 0x00, self.dev, *body]
        if name is not None:
            data += [ord(c) for c in name] + [0x00]
        return [r for r in self.xfer(data, until=until) if r[:3] == [ZOOM, 0x00, self.dev]]

    # --- session -----------------------------------------------------------

    def identify(self, tries: int = 1) -> int:
        # Send once and wait long. When the pedal is not reading SysEx, every extra
        # message queues in the Windows driver, and the second send blocks until a
        # USB replug, so retries make things worse.
        time.sleep(0.5)
        saved, self.timeout = self.timeout, max(self.timeout, 3.0)
        try:
            return self._identify(tries)
        finally:
            self.timeout = saved

    def _identify(self, tries: int) -> int:
        for attempt in range(tries):
            for r in self.xfer([0x7E, 0x7F, 0x06, 0x01]):
                if r[:4] == [0x7E, r[1], 0x06, 0x02] and len(r) > 5 and r[4] == ZOOM:
                    self.dev = r[5]
                    ver = bytes(r[9:13]).decode("ascii", "replace")
                    print(f"Zoom device 0x{self.dev:02X}, firmware {ver}"
                          + (f" (attempt {attempt + 1})" if attempt else ""))
                    return self.dev
        raise RuntimeError("no Zoom identity reply (try replugging the pedal)")

    def pcmode(self, on: bool) -> None:
        if not on:
            time.sleep(0.05)    # a pedal hung on a 53 sent right after a reply (once; cause not proven)
        self.cmd(0x52 if on else 0x53)   # not acked on G1Xon fw 1.21; 52 with PC mode on does nothing

    # --- file protocol (zoomzt2.py) -----------------------------------------

    def find(self, first: bool, pattern: str = "*"):
        # One reply per request: go on as soon as it is in.
        def match(r):
            return len(r) >= 34 and r[3] == 0x60 and r[4] == 0x04

        for r in self.cmd(0x60, 0x25 if first else 0x26, 0x00, 0x00, name=pattern, until=match):
            if match(r):
                # 8.3: a 12-character name has no 00 after it, but leftover bytes
                name = bytes(r[14:26]).split(b"\0")[0].decode("ascii", "replace")
                size = sum(r[29 + i] << (7 * i) for i in range(5))
                return name, size
        return None

    def find_close(self) -> None:
        self.cmd(0x60, 0x27)

    def listing(self):
        out = []
        hit = self.find(True)
        while hit and len(out) < 1000:
            out.append(hit)
            hit = self.find(False)
        self.find_close()
        return out

    def file_close(self) -> None:
        # two close messages (zoomzt2.py sends one byte fewer in each)
        self.cmd(0x60, 0x21, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00)
        self.cmd(0x60, 0x09, 0x00)

    def disk_usage(self):
        """(max_bytes, available_bytes) or None."""
        for r in self.cmd(0x60, 0x29):
            if len(r) >= 20 and r[4] == 0x04:
                def u35(b):
                    return sum(int(x) << (7 * i) for i, x in enumerate(b))
                return u35(r[10:15]), u35(r[15:20])
        return None

    def flash_read(self, addr: int, length: int) -> bytes:
        """Raw SPI-flash read, G1on OS sub-command 0x30 (handler 0xC0090328 -> FAST_READ 0x0B).

        Read-only: verified in the OS disassembly (no write-enable/program/erase on that
        path). Reply: 60 04 30 <seq 2B> <len 2B, 14-bit> <7-bit packed data> <CRC32 5B>.
        """
        if not 0 < length <= 0x1000 or addr + length > 0x400000:
            raise ValueError("length 1..4096 within the 4 MiB flash")
        # One reply per request: go on as soon as it is in.
        def match(r):
            return len(r) > 15 and r[3] == 0x60 and r[4] == 0x04 and r[5] == 0x30

        for r in self.cmd(0x60, 0x30, *self._u35(addr), *self._u35(length), until=match):
            if match(r):
                n = r[8] | (r[9] << 7)
                block = self._unpack(r[10:-5])[:n]
                crc = r[-5] | (r[-4] << 7) | (r[-3] << 14) | (r[-2] << 21) | ((r[-1] & 0x0F) << 28)
                if (crc ^ 0xFFFFFFFF) != binascii.crc32(bytes(block)):
                    raise IOError(f"flash read @{addr:#x}: CRC mismatch")
                if n != length:
                    raise IOError(f"flash read @{addr:#x}: got {n} bytes, asked {length}")
                return bytes(block)
        raise IOError(f"flash read @{addr:#x}: no data reply")

    CHECK_OK = [0x60, 0x03, 0, 0, 0, 0, 0]   # status / delete OK reply

    def upload(self, name: str, data: bytes, progress=None) -> None:
        """Write a file. Raises IOError (after cleanup) on any bad reply."""
        self.cmd(0x60, 0x27)                                          # file mode (ends a search)
        op = self.cmd(0x60, 0x20, 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, name=name)   # open for write
        if not op or op[0][4] != 0x04:
            raise IOError(f"open for write refused: {[bytes(r).hex(' ') for r in op]}")
        try:
            for off in range(0, len(data), 512):
                chunk = data[off:off + 512]
                # One reply per request: go on as soon as the good one is in.
                chk = self.cmd(0x60, 0x05, 0x00, until=lambda r: r[3:] == self.CHECK_OK)
                if not any(r[3:] == self.CHECK_OK for r in chk):
                    raise IOError(f"status check before offset {off} failed: {[bytes(r).hex(' ') for r in chk]}")
                crc = binascii.crc32(chunk) ^ 0xFFFFFFFF
                body = ([0x60, 0x23, 0x40, 0, 0, 0, 0] + self._u35(len(chunk))
                        + list(self._pack(chunk)) + self._u35(crc) + [0x00])
                rep = self.cmd(*body, until=lambda r: len(r) > 4 and r[3] == 0x60 and r[4] == 0x04)
                if not rep or rep[0][4] != 0x04:
                    raise IOError(f"write at offset {off} refused: {[bytes(r).hex(' ') for r in rep]}")
                if progress:
                    progress(off + len(chunk), len(data))
        except Exception:
            self.file_close()
            time.sleep(0.2)
            self.delete(name)   # remove the partial file
            raise
        self.file_close()

    @staticmethod
    def _u35(v: int) -> list:
        return [(v >> s) & 0x7F for s in (0, 7, 14, 21)] + [(v >> 28) & 0x0F]

    @staticmethod
    def _pack(data: bytes) -> bytearray:
        # 7-bit groups, header byte holds the MSBs, bit 6 = first data byte (as zoomzt2)
        out = bytearray()
        for g in range(0, len(data), 7):
            grp = data[g:g + 7]
            out.append(sum(((b >> 7) & 1) << (6 - i) for i, b in enumerate(grp)))
            out += bytes(b & 0x7F for b in grp)
        return out

    def delete(self, name: str) -> bool:
        """Delete a file: one message, success = the delete OK reply."""
        replies = self.cmd(0x60, 0x24, name=name)
        return any(r[3:] == [0x60, 0x03, 0, 0, 0, 0, 0] for r in replies)

    # --- pedal state (editor mode 50, no PC mode: 51 / 53 reload the patch) ---

    def current_patch(self) -> int | None:
        """Current patch number: 33 is answered with Bank Select (CC 0 = n / 100,
        CC 32 = 0) and a Program Change (n % 100), plain MIDI, editor mode only."""
        self.cmd(0x50)
        others: list = []
        self.xfer([ZOOM, 0x00, self.dev, 0x33], others=others)
        bank = next((m.value for m in others if m.type == "control_change" and m.control == 0), 0)
        pc = [m.program for m in others if m.type == "program_change"]
        return bank * 100 + pc[-1] if pc else None

    def global_settings(self) -> list | None:
        """Global settings: 2B is answered with 2A + 16 packed bytes (editor mode only)."""
        self.cmd(0x50)
        for r in self.cmd(0x2B):
            if len(r) > 5 and r[3] == 0x2A:
                return unpack_globals(bytes(self._unpack(r[4:]))[:16])
        return None

    def saved_patch(self, number: int) -> list:
        """The 08 reply (without F0 / F7) with saved patch `number`, checked.

        Editor mode (50) must be on. Returns as soon as the reply is in, without
        the usual wait for more. A damaged reply is asked for once more; no reply
        is not (sends to a deaf pedal pile up in the driver).
        """
        def match(r):
            return len(r) > 6 and r[3] == 0x08 and r[6] == number

        for _ in range(2):
            hits = [r for r in self.cmd(0x09, 0x00, 0x00, number, until=match) if match(r)]
            if not hits:
                raise IOError(f"no reply for patch {number}")
            if saved_patch_ok(hits[0]):
                return hits[0]
        raise IOError(f"patch {number}: damaged reply (length or check bytes)")

    def patch_format(self) -> tuple | None:
        """(number of patches, bytes per patch): 07 is answered with 06 + two 14-bit values."""
        for r in self.cmd(0x07):
            if len(r) >= 8 and r[3] == 0x06:
                return r[4] | r[5] << 7, r[6] | r[7] << 7
        return None

    def status(self) -> int | None:
        """16 is answered with 17 + a 35-bit value (editor mode only). Seen: 5;
        the OS adds 0x2000 in PC mode. Meaning otherwise unknown."""
        self.cmd(0x50)
        for r in self.cmd(0x16):
            if len(r) >= 9 and r[3] == 0x17:
                return sum(b << (7 * i) for i, b in enumerate(r[4:9]))
        return None

    @staticmethod
    def _data_block(r):
        """Return the payload length if r looks like a data reply, else None.

        Status 04, 7-bit length at [8..9], packed data from [10], 5-byte CRC at the end.
        A short ack such as `60 04 22 00 00 04 00 ...` has the same header, so the
        message length must match the declared payload exactly.
        """
        if len(r) < 16 or r[4] != 0x04:
            return None
        length = r[9] * 128 + r[8]
        packed = length + (length + 6) // 7
        return length if length and len(r) == 10 + packed + 5 else None

    # zoomzt2.py's read command for the G1Four; bytes 2..5 look like a per-open
    # handle (G1Xon returns its own in the open reply at [11:15]).
    G1FOUR_READ_HANDLE = [0x14, 0x2F, 0x60, 0x00]

    def download(self, name: str, handle_from_open: bool = True) -> bytes:
        hit = self.find(True, name)
        self.find_close()
        if not hit:
            raise FileNotFoundError(name)
        expect = hit[1]

        op = self.cmd(0x60, 0x20, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, name=name)   # open for read
        if handle_from_open and op and len(op[0]) >= 15:
            handle = op[0][11:15]
        else:
            handle = self.G1FOUR_READ_HANDLE
        data = bytearray()
        blocks = 0
        try:
            while True:
                self.cmd(0x60, 0x05, 0x00)
                replies = self.cmd(0x60, 0x22, *handle, 0x0C, 0x00, 0x04, 0x00, 0x00, 0x00)
                replies += self.cmd(0x60, 0x05, 0x00)
                blk = next((r for r in replies if self._data_block(r)), None)
                if blk is None:
                    break
                length = self._data_block(blk)
                block = self._unpack(blk[10:-5])[:length]
                crc = blk[-5] | (blk[-4] << 7) | (blk[-3] << 14) | (blk[-2] << 21) | ((blk[-1] & 0x0F) << 28)
                if (crc ^ 0xFFFFFFFF) != binascii.crc32(bytes(block)):
                    raise IOError(f"{name}: CRC mismatch in block {blocks}")
                data += block
                blocks += 1
                if len(data) >= expect:
                    break
        finally:
            self.file_close()
        if len(data) != expect:
            raise IOError(f"{name}: got {len(data)} bytes, listing says {expect}")
        return bytes(data)

    @staticmethod
    def _unpack(packet) -> bytearray:
        # 7-bit groups: header byte holds the MSBs, bit 6 = first data byte
        out = bytearray()
        loop = -1
        hibits = 0
        for b in packet:
            if loop != -1:
                out.append(b | 0x80 if hibits & (1 << loop) else b)
                loop -= 1
            else:
                hibits = b
                loop = 6
        return out


# Global settings in the 2A reply: 18 fields, packed from bit 0 of the 16 bytes,
# low bits first (width, name, how to show the raw value). Checked on a B1Xon 1.30.
GLOBAL_FIELDS = [
    (1, "unknown 0", str),
    (1, "auto save", lambda v: "on" if v else "off"),
    (1, "battery", lambda v: "Ni-MH" if v else "alkaline"),
    (2, "LCD backlight", lambda v: {0: "off", 1: "on"}.get(v, str(v))),
    (4, "LCD contrast", str),
    (1, "ECO", lambda v: "on" if v else "off"),
    (1, "preselect", lambda v: "on" if v else "off"),
    (1, "tuner output", lambda v: "mute" if v else "bypass"),
    (4, "tuner calibration", lambda v: f"{435 + v} Hz"),
    (4, "tuner type", lambda v: {0: "chromatic", 1: "bass"}.get(v, str(v))),
    (4, "tuner flat", str),
    (7, "rhythm pattern", lambda v: str(v + 1)),
    (7, "rhythm level", str),
    (7, "looper time", lambda v: f"setting {v}"),
    (7, "looper level", str),
    (8, "tempo", lambda v: f"{v} BPM"),
    (7, "master level", str),
    (32, "unknown 17", str),
]


def unpack_globals(u: bytes) -> list:
    """The 18 raw field values of the global settings block."""
    v, pos, out = int.from_bytes(u, "little"), 0, []
    for width, _, _ in GLOBAL_FIELDS:
        out.append(v >> pos & ((1 << width) - 1))
        pos += width
    return out


def bits(u: bytes, pos: int, width: int) -> int:
    return int.from_bytes(u, "little") >> pos & ((1 << width) - 1)


def pedal_target(dst: int) -> str:
    """Expression pedal destination byte: low nibble = target, high nibble = parameter."""
    target, param = dst & 0x0F, dst >> 4
    if target == 2:
        return "input volume"
    if target == 8:
        return "output volume"
    if 3 <= target <= 7:
        return f"slot {target - 3} " + (f"knob {param - 1}" if param >= 2 else "none")
    return f"raw {dst:#04x}"


def describe_patch(u: bytes) -> list:
    """Lines describing a 112-byte patch (the 29 / 08 payload, unpacked).

    5 slots x 18 bytes (bit 0 = on, bits 1..29 = effect id = gid << 24 | fxid),
    byte 90 bits 5..7 = slots used, bit offsets 728 level, 735 pedal
    destination, 743 / 771 pedal range min / max, bytes 101..110 name.
    """
    name = bytes(b if 0x20 <= b < 0x7F else 0x20 for b in u[101:111]).decode()
    lines = [f"name '{name}', level {bits(u, 728, 7)}, slots used {u[90] >> 5}"]
    for s in range(5):
        row = int.from_bytes(u[s * 18:s * 18 + 18], "little")
        fx = row >> 1 & ((1 << 29) - 1)
        if fx:
            lines.append(f"slot {s}: gid {fx >> 24} fxid {fx & 0xFFFFFF}, {'on' if row & 1 else 'off'}")
    lines.append(f"pedal: {pedal_target(bits(u, 735, 8))}, range {bits(u, 743, 13)}..{bits(u, 771, 13)}")
    return lines


def fs_length(head: bytes) -> int:
    """Bytes of the file system, from its first 16 bytes (block count at offset 8)."""
    if head[:4] != FS_MAGIC:
        raise IOError(f"no Zoom file system at {FS_BASE:#x} in the flash")
    return int.from_bytes(head[8:10], "little") * FS_BLOCK


def fs_table(image: bytes) -> list:
    """[(name, first block, size)] from the main file table of a file system image."""
    copies = [p for p in (FS_BLOCK * (3 + 2 * i) for i in range(4)) if image[p + 1] == 0xA5 and image[p + 5] == 0xFF]
    pos = next((p for p in copies if image[p + 4] == 0xFF), copies[0] if copies else None)
    if pos is None:
        raise IOError("file table not found in the flash image")
    out = []
    for o in range(pos + 8, pos + 2 * FS_BLOCK - 31, 32):
        if image[o:o + 8] == b"\xFF" * 8 or image[o + 3] == 0:     # unused, or a deleted file (FF -> 00)
            continue
        name = image[o + 8:o + 20].split(b"\0")[0].decode("latin-1")
        if name:
            out.append((name, int.from_bytes(image[o:o + 2], "little"), int.from_bytes(image[o + 4:o + 8], "little")))
    return out


def fs_file(image: bytes, block: int, size: int) -> bytes:
    """One file: blocks of 6 bytes (previous, next, bytes used) + data. Raises IOError on a broken chain."""
    out, prev = bytearray(), 0xFFFF
    while block != 0xFFFF:
        at = FS_BLOCK * (FS_FIRST_DATA + block)
        if at + FS_BLOCK > len(image):
            raise IOError(f"block {block} outside the file system")
        back, following, used = (int.from_bytes(image[at + i:at + i + 2], "little") for i in (0, 2, 4))
        if used > FS_BLOCK - 6 or len(out) + used > size or not used or (out and back != prev):
            raise IOError(f"broken block chain at block {block}")
        out += image[at + 6:at + 6 + used]
        prev, block = block, following
    if len(out) != size:
        raise IOError(f"chain ends after {len(out)} of {size} bytes")
    return bytes(out)


def saved_patch_ok(r: list) -> bool:
    """Check an 08 reply: 52 00 dev 08 00 00 N 70 00 <128 packed> <5 check bytes>."""
    if len(r) != 142 or r[7:9] != [0x70, 0x00]:
        return False
    u = bytes(Pedal._unpack(r[9:137]))
    return len(u) == 112 and Pedal._u35(binascii.crc32(u) ^ 0xFFFFFFFF) == r[137:142]


def load_patch_file(path: Path) -> list:
    """The 128 packed patch bytes from a file: a `patch -o` dump (F0 52 00 dev 28
    <128> F7), a `getpatch -o` dump (F0 52 00 dev 08 00 00 N 70 00 <128> <5 check> F7)
    or the 128 bytes alone. Returns a list of 7-bit values."""
    data = path.read_bytes()
    msgs = []
    pos = 0
    while True:
        a = data.find(b"\xF0", pos)
        if a < 0:
            break
        b = data.find(b"\xF7", a)
        if b < 0:
            break
        msgs.append(data[a + 1:b])
        pos = b + 1
    packed = None
    if not msgs and len(data) == 128:
        packed = data
    for m in msgs:
        if len(m) >= 4 + 128 and m[0] == ZOOM and m[3] == 0x28:
            packed = m[4:4 + 128]
            break
        if len(m) >= 9 + 128 and m[0] == ZOOM and m[3] == 0x08:
            packed = m[9:9 + 128]
            break
    if packed is None:
        sys.exit(f"sendpatch: no 28 / 08 patch message (or 128 raw bytes) in {path}")
    if any(b > 0x7F for b in packed):
        sys.exit(f"sendpatch: {path} has bytes > 0x7F in the patch data (not 7-bit packed)")
    return list(packed)


def read_patches(pedal: Pedal) -> list:
    """All 100 saved patches as SysEx messages (F0 .. F7); prints their names. Editor mode (50) must be on."""
    msgs = []
    for n in range(100):
        r = pedal.saved_patch(n)
        msgs.append(b"\xF0" + bytes(r) + b"\xF7")
        u = bytes(pedal._unpack(r[9:137]))
        print(f"{n:3d}  " + bytes(b if 0x20 <= b < 0x7F else 0x20 for b in u[101:111]).decode())
    return msgs


def write_patches(outdir: Path, msgs: list) -> None:
    outdir.mkdir(parents=True, exist_ok=True)
    for n, m in enumerate(msgs):
        (outdir / f"{n:02d}.syx").write_bytes(m)
    (outdir / "ALL.syx").write_bytes(b"".join(msgs))


def note_current(current: int | None) -> None:
    if current is not None:
        print(f"Note: patch {current} is the current one; with unsaved edits "
              "the pedal may have sent the edited version")


def backup(pedal: Pedal, outdir: Path) -> int:
    """Read all patches, the file list and the whole file system, then write
    patches/, files/, fs.bin and list.txt. Returns the exit code."""
    t0 = time.monotonic()
    try:
        current = pedal.current_patch()     # also turns editor mode (50) on
        msgs = read_patches(pedal)
        listed = dict(pedal.listing())
        length = fs_length(pedal.flash_read(FS_BASE, 16))
        image = bytearray()
        while len(image) < length:
            image += pedal.flash_read(FS_BASE + len(image), min(768, length - len(image)))
            print(f"\r   {len(image)}/{length}", end="", flush=True)
        print()
        image = bytes(image)
        table = fs_table(image)
    except IOError as e:
        print(f"\nFAIL {e}; nothing written")
        return 1
    write_patches(outdir / "patches", msgs)
    (outdir / "fs.bin").write_bytes(image)
    (outdir / "list.txt").write_text("".join(f"{size:8d}  {name}\n" for name, size in listed.items()), encoding="utf-8")
    files = outdir / "files"
    files.mkdir()
    good, bad = set(), 0
    for name, block, size in table:
        try:
            if re.search(r'[\\/:*?"<>|\x00-\x1f]', name) or name.strip(". ") != name:
                raise IOError("not a name for a PC file")
            if listed.get(name) != size:
                raise IOError(f"{size} bytes in the flash, the list says {listed.get(name, 'no such file')}")
            data = fs_file(image, block, size)
        except IOError as e:
            print(f"FAIL {name}: {e}")
            bad += 1
            continue
        (files / name).write_bytes(data)
        good.add(name)
    for name in listed:
        if name not in {t[0] for t in table}:
            print(f"FAIL {name}: listed, but not in the flash file table")
            bad += 1
    print(f"{'FAIL' if bad else 'OK  '} {len(msgs)} patches, {len(good)} of {len(listed)} files, "
          f"{len(image)} bytes of flash in {time.monotonic() - t0:.0f}s -> {outdir}")
    note_current(current)
    return 1 if bad else 0


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", default="ZOOM 1 Series")
    ap.add_argument("--timeout", type=float, default=1.0)
    ap.add_argument("-v", "--verbose", action="store_true", help="echo SysEx traffic")
    ap.add_argument("--stay-pcmode", action="store_true",
                    help="do not send PC mode off (53) at the end")
    ap.add_argument("--pcmode", action="store_true",
                    help="PC mode also for list, usage, flashread and download (loads the patch again, twice)")
    sub = ap.add_subparsers(dest="action", required=True)
    sub.add_parser("list")
    sub.add_parser("usage")
    rm = sub.add_parser("delete", help="delete files on the pedal (destructive)")
    rm.add_argument("names", nargs="+")
    rm.add_argument("--yes", action="store_true", help="required: confirms the pedal content is backed up")
    up = sub.add_parser("upload", help="write files to the pedal (normal mode)")
    up.add_argument("files", nargs="+", type=Path)
    up.add_argument("--yes", action="store_true", help="required: confirms the pedal content is backed up")
    ud = sub.add_parser("update", help="as upload, but a file already on the pedal is deleted first")
    ud.add_argument("files", nargs="+", type=Path)
    ud.add_argument("--yes", action="store_true", help="required: confirms the pedal content is backed up")
    fr = sub.add_parser("flashread", help="read raw SPI flash (read-only, sub-command 0x30)")
    fr.add_argument("addr", type=lambda s: int(s, 0))
    fr.add_argument("length", type=lambda s: int(s, 0))
    fr.add_argument("-o", "--out", type=Path, required=True)
    # A 4 KB read (~4.7 KB reply) never arrived through the Windows MIDI input
    # (likely RtMidi's 1 KB SysEx buffer), and the pedal was deaf afterwards until a
    # replug (likely its stuck USB transmit). 768 B -> ~890 B replies.
    fr.add_argument("--chunk", type=lambda s: int(s, 0), default=768)
    pt = sub.add_parser("patch", help="read the current (edit) patch, read-only (request 29)")
    pt.add_argument("-o", "--out", type=Path, help="save every reply as raw SysEx (F0 .. F7)")
    st = sub.add_parser("getpatch", help="read saved patch N 0..99 without switching to it, read-only (request 09)")
    st.add_argument("number", type=int)
    st.add_argument("-o", "--out", type=Path, help="save the reply as raw SysEx (F0 .. F7)")
    fb = sub.add_parser("backup", help="full backup into a new folder: all patches, all files, raw image, file list; read-only")
    fb.add_argument("-o", "--outdir", type=Path,
                    help="new or empty folder (default: pedal_backup/backup_DATE_TIME)")
    bk = sub.add_parser("getpatches", help="read all 100 saved patches into a new folder, read-only (request 09)")
    bk.add_argument("-o", "--outdir", type=Path,
                    help="new or empty folder (default: pedal_backup/patches_DATE_TIME)")
    kb = sub.add_parser("knob", help="set one parameter of the current patch live, not saved (31)")
    kb.add_argument("slot", type=int, help="effect slot 0..4")
    kb.add_argument("param", type=int, help="0 = on/off, 2..10 = knobs 1..9 (1 = effect type: refused)")
    kb.add_argument("value", type=int)
    pg = sub.add_parser("program", help="switch to patch N 0..99 (51 + MIDI Program Change; unsaved edits are lost)")
    pg.add_argument("number", type=int)
    pg.add_argument("--fast", action="store_true",
                    help="the pedal's default way to change patches over MIDI (Program Change "
                         "only, about 1 s faster): it SAVES edited changes to the old patch")
    sub.add_parser("current", help="number of the current patch, read-only (request 33)")
    sub.add_parser("settings", help="global settings (tempo, tuner, rhythm, ...), read-only (request 2B)")
    sub.add_parser("patchinfo", help="number of patches and patch size, read-only (request 07)")
    sub.add_parser("status", help="status value, read-only (request 16)")
    tn = sub.add_parser("tuner", help="tuner on / off (MIDI CC 74)")
    tn.add_argument("state", choices=("on", "off"))
    nm = sub.add_parser("name", help="rename the current patch, not saved (31 05)")
    nm.add_argument("text", help="up to 10 characters (A-Z a-z 0-9 space), padded with spaces")
    lv = sub.add_parser("level", help="patch level of the current patch, not saved (31 06 00)")
    lv.add_argument("value", type=int, help="0..120 (the pedal caps it at 120)")
    sp = sub.add_parser("sendpatch", help="send a whole patch to the edit buffer (28); a MIDI patch switch "
                                          "from another program can store it over the current patch")
    sp.add_argument("file", type=Path, help="a `patch -o` / `getpatch -o` dump or 128 packed bytes")
    sp.add_argument("--yes", action="store_true",
                    help="required: replaces the current patch (unsaved edits lost, "
                         "the stored patch can be overwritten)")
    dl = sub.add_parser("download")
    dl.add_argument("names", nargs="+")
    dl.add_argument("-o", "--outdir", type=Path, default=DEFAULT_OUT)
    args = ap.parse_args()
    if args.action in ("backup", "getpatches"):
        kind = "backup" if args.action == "backup" else "patches"
        args.outdir = args.outdir or DEFAULT_OUT / f"{kind}_{datetime.now():%Y%m%d_%H%M%S}"
        if args.outdir.exists() and (not args.outdir.is_dir() or any(args.outdir.iterdir())):
            sys.exit(f"{args.action}: {args.outdir} is not an empty folder")

    LOG_DIR.mkdir(exist_ok=True)
    log_path = LOG_DIR / f"{args.action}_{datetime.now():%Y%m%d_%H%M%S}.log"
    pedal = Pedal(args.port, log_path, args.timeout)
    pedal.verbose = args.verbose
    rc = 0
    try:
        pedal.identify()
        if args.action in ("patch", "getpatch", "getpatches", "knob", "program", "current", "settings", "patchinfo", "status",
                           "tuner", "sendpatch", "name", "level"):
            args.stay_pcmode = True     # 53 would reload the patch (see `patch`)
        elif args.action in ("backup", "list", "usage", "flashread", "download") and not args.pcmode and pedal.disk_usage():
            args.stay_pcmode = True     # the 60 commands answer without PC mode: no patch reload
        else:
            pedal.pcmode(True)
        try:
            if args.action == "list":
                files = pedal.listing()
                for name, size in files:
                    print(f"{size:8d}  {name}")
                print(f"{len(files)} files, {sum(s for _, s in files)} bytes")
            elif args.action in ("upload", "update"):
                if not args.yes:
                    sys.exit(f"{args.action} writes flash: re-run with --yes once the pedal is backed up")
                for path in args.files:
                    data = path.read_bytes()
                    name = path.name.upper() if path.suffix.upper() == ".ZDL" else path.name
                    old = pedal.find(True, name)
                    pedal.find_close()
                    if old and args.action == "upload":
                        print(f"SKIP {name}: already on pedal (use update, or delete it first)")
                        rc = 1
                        continue
                    du = pedal.disk_usage()
                    need = -(-len(data) // 4090) * 4090
                    room = du[1] + (-(-old[1] // 4090) * 4090 if old else 0) if du else None
                    if room is not None and room < need:
                        print(f"SKIP {name}: needs {need} bytes, {room} available"
                              + (" with the old copy deleted; nothing changed" if old else ""))
                        rc = 1
                        continue
                    if old:
                        acked = pedal.delete(old[0])
                        left = pedal.find(True, name)
                        pedal.find_close()
                        if left or not acked:
                            print(f"FAIL {name}: old copy not deleted (ack={'good' if acked else 'unexpected'}, "
                                  f"{'still there' if left else 'gone'}); not uploaded")
                            rc = 1
                            continue
                        print(f"     {name}: old copy deleted ({old[1]} bytes)")
                    t0 = time.monotonic()
                    try:
                        pedal.upload(name, data, progress=lambda d, t: print(f"\r   {d}/{t}", end="", flush=True))
                        print()
                    except IOError as e:
                        print(f"\nFAIL {name}: {e} (partial file deleted)")
                        rc = 1
                        continue
                    hit = pedal.find(True, name)
                    pedal.find_close()
                    after = pedal.disk_usage()
                    ok = bool(hit) and hit[1] == len(data)
                    print(f"{'OK  ' if ok else 'FAIL'} {name}: wrote {len(data)} bytes in {time.monotonic() - t0:.1f}s, "
                          f"listing says {hit[1] if hit else 'missing'}, available now {after[1] if after else '?'}")
                    if not ok:
                        rc = 1
                pedal.identify(tries=1)
            elif args.action == "flashread":
                out = bytearray()
                t0 = time.monotonic()
                for a in range(args.addr, args.addr + args.length, args.chunk):
                    n = min(args.chunk, args.addr + args.length - a)
                    out += pedal.flash_read(a, n)
                    print(f"\r   {len(out)}/{args.length}", end="", flush=True)
                args.out.parent.mkdir(parents=True, exist_ok=True)
                args.out.write_bytes(out)
                print(f"\nOK   {len(out)} bytes from {args.addr:#x} in {time.monotonic() - t0:.1f}s -> {args.out}")
            elif args.action == "patch":
                # OS 1.21 / 1.30: 29 is answered (28 + 112 packed bytes) only while
                # editor mode (50, B14[21]) is on; 52/53 don't set it. 51 (editor
                # off) and 53 (PC mode off) both reload the current patch from flash
                # (0xC0083E58(1)) and drop unsaved edits, so this sends neither and
                # leaves editor mode on (main skips 52/53 for `patch`).
                pedal.cmd(0x50)
                replies = [r for r in pedal.cmd(0x29) if len(r) > 4 and r[3] == 0x28]
                for r in replies:
                    print(f"{len(r) + 2:5d} B  F0 {bytes(r).hex(' ').upper()} F7")
                    for line in describe_patch(bytes(pedal._unpack(r[4:]))[:112]):
                        print("   " + line)
                if not replies:
                    print("FAIL no patch reply")
                    rc = 1
                elif args.out:
                    args.out.parent.mkdir(parents=True, exist_ok=True)
                    args.out.write_bytes(b"".join(b"\xF0" + bytes(r) + b"\xF7" for r in replies))
                    print(f"OK   {len(replies)} reply(s) -> {args.out}")
            elif args.action == "getpatch":
                # 09 00 00 N -> 08 xx xx N xx xx <patch, packed as the 29 reply>
                # (Ziddle's protocol table: classic-read-stored, no switch, no
                # flash write). Editor mode (50) as for `patch`; 52/53 skipped so
                # unsaved edits of the current patch stay.
                if not 0 <= args.number <= 99:
                    sys.exit("getpatch: patch 0..99")
                pedal.cmd(0x50)
                replies = [r for r in pedal.cmd(0x09, 0x00, 0x00, args.number)
                           if len(r) > 6 and r[3] == 0x08]
                for r in replies:
                    print(f"{len(r) + 2:5d} B  F0 {bytes(r).hex(' ').upper()} F7")
                good = [r for r in replies if r[6] == args.number]
                for r in good[:1]:
                    # 08 00 00 N 70 00 (112) + 128 packed bytes + 5 check bytes
                    for line in describe_patch(bytes(pedal._unpack(r[9:137]))[:112]):
                        print("   " + line)
                if not good:
                    print(f"FAIL no saved-patch reply for {args.number}")
                    rc = 1
                elif args.out:
                    args.out.parent.mkdir(parents=True, exist_ok=True)
                    args.out.write_bytes(b"".join(b"\xF0" + bytes(r) + b"\xF7" for r in good))
                    print(f"OK   patch {args.number} -> {args.out}")
            elif args.action == "getpatches":
                # As `getpatch` for 0..99. Files are written only when all are read.
                current = pedal.current_patch()     # also turns editor mode (50) on
                t0 = time.monotonic()
                try:
                    msgs = read_patches(pedal)
                except IOError as e:
                    print(f"FAIL {e}; nothing written")
                    rc = 1
                else:
                    took = time.monotonic() - t0
                    write_patches(args.outdir, msgs)
                    print(f"OK   {len(msgs)} patches in {took:.1f}s -> {args.outdir}")
                    note_current(current)
            elif args.action == "backup":
                rc = backup(pedal, args.outdir)
            elif args.action == "knob":
                # OS 1.21: 31 slot param lo hi (0xC00830F4 stores slot B14[164],
                # param B14[165], value lo + hi << 7 B14[83]) raises event 18,
                # handled only while editor mode (50, B14[21]) or B14[22] is on:
                # slots 0..4 -> 0xC0098B94(slot, param, value), the OS's own
                # parameter set (param 0 on/off, 1 type, 2.. knobs = the patch
                # record columns). No reply; read back with `patch`.
                if not (0 <= args.slot <= 4 and (args.param == 0 or 2 <= args.param <= 10)
                        and 0 <= args.value < 1 << 14):
                    sys.exit("knob: slot 0..4, param 0 or 2..10, value 0..16383")
                pedal.cmd(0x50)
                pedal.cmd(0x31, args.slot, args.param, args.value & 0x7F, args.value >> 7)
                print(f"OK   slot {args.slot} param {args.param} = {args.value} (sent)")
            elif args.action == "program":
                # OS 1.21 MIDI parser 0xC00846D0: status Cn (any channel 0..15) with
                # one data byte -> 0xC0083840(1, ch, prog): prog < 100 -> B14[55] =
                # prog, 0xC00970A4(prog) = the OS's own patch request (8 callers,
                # e.g. the footswitches). No editor mode needed, no reply; read back
                # with `patch`. Outside PC mode (B14[22]) it passes the old number to
                # the load 0x11815650 -> 0x11815444, which SAVES an edited patch there
                # (0xC00AC738) without checking auto save. So 51 first: it reloads the
                # patch from flash (0xC0083E58), nothing is edited any more. 51 has no
                # reply; wait at least 1 s for the reload. Tested on the B1Xon 1.30.
                if not 0 <= args.number <= 99:
                    sys.exit("program: patch 0..99")
                if not args.fast:
                    t0 = time.monotonic()
                    pedal.cmd(0x51)
                    time.sleep(max(0.0, 1.0 - (time.monotonic() - t0)))
                pedal.outport.send(mido.Message("program_change", channel=0, program=args.number))
                pedal._log(">> PC", [0xC0, args.number])
                print(f"OK   program change {args.number} (sent)"
                      + ("; the pedal saves edited changes to the old patch" if args.fast else ""))
            elif args.action == "tuner":
                # Tested on the B1Xon 1.30 (2026-12-30). From SysExTones/g1on (original G1on 0x63,
                # fw 1.21): CC 74 on channel 1, 64 = on, 0 = off, with an identity
                # request before "on" and after "off" ("needed for some reason").
                # Ziddle's capture decoder also reads CC 74 >= 64 as tuner on. The
                # identity before "on" is the one main() just sent. OS 1.21 handler
                # 0xC0083840: a value of 64 or more opens the tuner screen, below 64
                # closes it (Ziddle lists 0x41 for on: the same).
                value = 0x40 if args.state == "on" else 0x00
                pedal.outport.send(mido.Message("control_change", channel=0, control=74, value=value))
                pedal._log(">> CC", [0xB0, 74, value])
                if args.state == "off":
                    pedal.identify(tries=1)
                print(f"OK   tuner {args.state} (CC 74 = {value}, sent)")
            elif args.action == "name":
                # Ziddle protocol.txt classic-name-g1; OS 1.21 0xC00AF8E8 (RAM only).
                # Tested on the B1Xon 1.30, also 0.1 s apart (no reply to wait for):
                # 31 05 {position 0..9} {character u7} 00, one frame per character,
                # editor mode first (50), like `knob`. No reply; read back with `patch`.
                text = args.text
                if len(text) > 10 or not all(c.isascii() and (c.isalnum() or c == " ") for c in text):
                    sys.exit("name: up to 10 characters, A-Z a-z 0-9 or space")
                pedal.cmd(0x50)
                pedal.timeout = 0.1
                for pos, ch in enumerate(text.ljust(10)):
                    pedal.cmd(0x31, 0x05, pos, ord(ch), 0x00)
                print(f"OK   name {text.ljust(10)!r} (sent, not saved)")
            elif args.action == "level":
                # Ziddle protocol.txt classic-level-g1; OS 1.21 0xC008B048, capped at 120.
                # Tested on the B1Xon 1.30:
                # 31 06 00 {level u7le 2}. Editor mode first (50). No reply.
                if not 0 <= args.value <= 120:
                    sys.exit("level: 0..120")
                pedal.cmd(0x50)
                pedal.cmd(0x31, 0x06, 0x00, args.value & 0x7F, args.value >> 7)
                print(f"OK   level {args.value} (sent, not saved)")
            elif args.action == "sendpatch":
                # Works on the B1Xon 1.30. From SysExTones/g1on send.patch.py (original
                # G1on 0x63, fw 1.21): 28 + the 128 packed patch bytes, the same
                # format as the 29 reply. G1Xon OS 1.21: data bytes -> 0xC0083224,
                # unpacked into 0xC0073490; at 112 bytes event 15 (no editor-mode
                # check, no CRC) -> 0xC00C8540 = 0x11815444(buffer, current patch),
                # the same apply as Program Change, then reply 00 00 (0xC0082F60).
                # No flash write here: the 08 store's 0xC00AC728 is not called. But a
                # MIDI Program Change afterwards stores the sent patch in the current
                # number (seen twice, B1Xon 1.30, auto save off; see `program`). The saved
                # reference copy (0x1181B268) is not updated either, so the pedal
                # likely sees the patch as edited: refuse while auto save is on.
                # Read back with 50 + 29 (built from the rows 0x1181B160) and compare.
                if not args.yes:
                    sys.exit("sendpatch replaces the current patch, and a MIDI patch switch from another "
                             "program can store it over the saved one: switch to a patch you don't need, keep a "
                             "copy (getpatch N -o FILE), then re-run with --yes")
                packed = load_patch_file(args.file)
                glob = pedal.global_settings()
                if glob is None:
                    sys.exit("sendpatch: no 2A reply, can't check auto save; nothing sent")
                if glob[0]:
                    sys.exit("sendpatch: auto save is on (the pedal could store the sent patch); "
                             "turn it off on the pedal first; nothing sent")
                sent = bytes(pedal._unpack(packed))[:112]
                print(f"   sending {args.file}:")
                for line in describe_patch(sent):
                    print("   " + line)
                for r in pedal.cmd(0x28, *packed):
                    print(f"   reply {len(r) + 2:5d} B  F0 {bytes(r).hex(' ').upper()} F7")
                pedal.cmd(0x50)
                back = [r for r in pedal.cmd(0x29) if len(r) > 4 and r[3] == 0x28]
                if not back:
                    print("FAIL no patch reply on read-back (29)")
                    rc = 1
                elif bytes(pedal._unpack(back[0][4:]))[:112] == sent:
                    print("OK   read-back (29) matches the sent patch")
                    print("   WARNING: a MIDI patch switch from another program can store it over the current patch")
                else:
                    print("FAIL read-back (29) differs from the sent patch:")
                    for line in describe_patch(bytes(pedal._unpack(back[0][4:]))[:112]):
                        print("   " + line)
                    rc = 1
            elif args.action == "current":
                n = pedal.current_patch()
                print(f"OK   current patch {n}" if n is not None else "FAIL no Program Change reply")
                rc = 0 if n is not None else 1
            elif args.action == "settings":
                values = pedal.global_settings()
                if values is None:
                    print("FAIL no 2A reply")
                    rc = 1
                else:
                    for (_, name, show), v in zip(GLOBAL_FIELDS, values):
                        print(f"   {name:18s} {show(v)}")
            elif args.action == "patchinfo":
                fmt = pedal.patch_format()
                print(f"OK   {fmt[0]} patches x {fmt[1]} bytes" if fmt else "FAIL no 06 reply")
                rc = 0 if fmt else 1
            elif args.action == "status":
                v = pedal.status()
                print(f"OK   status {v} ({v:#x})" if v is not None else "FAIL no 17 reply")
                rc = 0 if v is not None else 1
            elif args.action == "usage":
                print("disk (max, available):", pedal.disk_usage())
            elif args.action == "delete":
                if not args.yes:
                    sys.exit("delete is destructive: re-run with --yes once the pedal is backed up")
                for name in args.names:
                    hit = pedal.find(True, name)
                    pedal.find_close()
                    if not hit:
                        print(f"SKIP {name}: not on pedal")
                        continue
                    before = pedal.disk_usage()
                    ok = pedal.delete(name)
                    gone = pedal.find(True, name) is None
                    pedal.find_close()
                    after = pedal.disk_usage()
                    print(f"{'OK  ' if ok and gone else 'FAIL'} {name} ({hit[1]} bytes): "
                          f"ack={'good' if ok else 'unexpected'}, gone={gone}, "
                          f"available {before[1] if before else '?'} -> {after[1] if after else '?'}")
                    if not (ok and gone):
                        rc = 1
                pedal.identify(tries=1)   # still talking to us?
            else:
                args.outdir.mkdir(parents=True, exist_ok=True)
                for name in args.names:
                    t0 = time.monotonic()
                    try:
                        data = pedal.download(name)
                    except (IOError, FileNotFoundError) as e:
                        print(f"FAIL {name}: {e}")
                        rc = 1
                        continue
                    path = args.outdir / name
                    path.write_bytes(data)
                    print(f"OK   {name}: {len(data)} bytes, CRC ok, {time.monotonic() - t0:.1f}s -> {path}")
        finally:
            # Leave PC mode so the pedal returns to its normal screen. (53 was once
            # suspected of making the pedal deaf, but deaf spells also happened
            # without it.) G1Xon fw 1.21 does not ack 52/53.
            if not args.stay_pcmode:
                pedal.pcmode(False)
    except SendBlocked as e:
        print(f"ERROR: {e}\nLog: {log_path}")
        os._exit(2)   # a blocked driver thread would keep the process alive
    except BaseException as e:
        # Any other failure (no identity reply, Ctrl+C, ...): release the MIDI
        # ports before exiting instead of leaving it to process teardown.
        pedal.close()
        if isinstance(e, RuntimeError):
            print(f"ERROR: {e}\nLog: {log_path}")
            sys.exit(1)
        raise
    pedal.close()
    print(f"Log: {log_path}")
    sys.exit(rc)


if __name__ == "__main__":
    main()
