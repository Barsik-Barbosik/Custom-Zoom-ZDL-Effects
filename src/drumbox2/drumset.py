#!/usr/bin/env python3
"""DrumBox 2 drum set file: all drum data of DrumBox in one file.

DrumBox keeps its drum data in the ZDL (struct DBEng in drumbox_kits.h, plus
the kit names). DrumBox 2 loads the same tables from a file on the pedal into
its ctx[3] arena and plays from there. This script packs the tables, reads a
file back and compares it with a built DrumBox.ZDL.

The tables come from src/drumbox/kits.py (its generated header, written to a
temporary folder), so both effects share one source of drums.

File format 1 (little endian, every section starts on a 4-byte boundary):

  0   4 B   magic "DBX2"
  4   u16   format (1)
  6   u16   header size = offset of the first section
  8   u32   file size
  12  u32   check A: sum of the 32-bit words from byte 20 to the end
  16  u32   check B: sum of the running values of A
  20  u8    kits, drums, samples, lanes
  24  u8    noise bands, envelope segments, synth params per drum, sections
  28  u16   drum set version, u16 reserved (0)
  32  u32   offset of each section from the file start, in SECTIONS order

Sections hold the tables as the DSP reads them: nothing to unpack, the
loader only adds the file's address to the offsets. kit_names: 5 bytes per
kit, zero padded. Synth drums name their code by number (ALGOS): never
renumber, only append.

Usage:
  python -B drumset.py --out P          # write the drum set file
  python -B drumset.py --check P ZDL    # file P against the tables in a DrumBox ZDL
  python -B drumset.py --report         # sizes per section and per drum
"""

from __future__ import annotations

import re
import struct
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
DRUMBOX = HERE.parent / "drumbox"
sys.path.insert(0, str(DRUMBOX))

import kits  # noqa: E402

MAGIC = b"DBX2"
FORMAT = 1
SET_VERSION = 1
HEAD = "<4sHHIII8BHH"
CHECK_FROM = 20
NAME_BYTES = 5
ALGOS = ["synth_cymbal", "synth_drum"]    # kind 1, 2, ...

# name, struct code; the order of DBEng, then the kit names
SECTIONS = [("grid", "i"), ("grid_inv", "f"), ("frac12", "f"), ("band_coef", "f"),
            ("drum_scale", "f"), ("part_f", "f"), ("syn_pal", "f"), ("syn_idx", "B"),
            ("drum_hdr", "H"), ("kit_drums", "B"), ("dt", "b"), ("env", "B"),
            ("smp_f", "f"), ("smp_hdr", "H"), ("drum_smp", "B"), ("smp_data", "B"),
            ("kit_names", "B")]
C_TYPES = {"int32_t": "i", "float": "f", "uint8_t": "B", "uint16_t": "H", "int8_t": "b"}
FLASH_BLOCK = 4090


def read_tables() -> tuple[dict[str, bytes], dict[str, int]]:
    """The tables as bytes and the header's #define numbers."""
    with tempfile.TemporaryDirectory() as tmp:
        hdr = Path(tmp) / "drumbox_kits.h"
        kits.write_header(hdr)
        text = hdr.read_text()
    defs = {k: int(v) for k, v in re.findall(r"^#define (DB_\w+) (\d+)\b", text, re.M)}
    decl = text[text.index("typedef struct DBEng {"):text.index("} DBEng;")]
    fields = [(C_TYPES[t], n, int(c)) for t, n, c in
              re.findall(r"^    (\w+) (\w+)\[(\d+)\];", decl, re.M)]
    if [(n, t) for t, n, _c in fields] != SECTIONS[:-1]:
        raise ValueError("DBEng in kits.py no longer matches SECTIONS")
    body = text[text.index("static const DBEng db_eng = {"):]
    tables = {}
    for t, name, count in fields:
        m = re.search(r"/\* %s \*/ \{(.*?)\}" % name, body, re.S)
        vals = [v.strip() for v in m.group(1).split(",") if v.strip()]
        if len(vals) != count:
            raise ValueError(f"{name}: {len(vals)} values, declared {count}")
        nums = [float(v.rstrip("f")) if t == "f" else int(v) for v in vals]
        tables[name] = struct.pack(f"<{count}{t}", *nums)
    tables["kit_names"] = b"".join(k[1].encode("ascii").ljust(NAME_BYTES, b"\0")
                                   for k in kits.KIT_DEFS)
    return tables, defs


def check_words(data: bytes) -> tuple[int, int]:
    a = b = 0
    for (w,) in struct.iter_unpack("<I", data[CHECK_FROM:]):
        a = (a + w) & 0xFFFFFFFF
        b = (b + a) & 0xFFFFFFFF
    return a, b


def pack() -> bytes:
    if kits.used_algos() != ALGOS:
        raise ValueError(f"synth algorithms {kits.used_algos()} are not {ALGOS}")
    tables, defs = read_tables()
    head_size = struct.calcsize(HEAD) + 4 * len(SECTIONS)
    offsets, body = [], b""
    for name, _t in SECTIONS:
        offsets.append(head_size + len(body))
        body += tables[name] + bytes(-len(tables[name]) % 4)
    counts = (defs["DB_NUM_KITS"], defs["DB_NUM_DRUMS"], defs["DB_NUM_SMP"], defs["DB_NUM_LANES"],
              defs["DB_NUM_BANDS"], defs["DB_NUM_SEG"], defs["DB_SYN_NP"], len(SECTIONS))

    def head(a: int, b: int) -> bytes:
        return (struct.pack(HEAD, MAGIC, FORMAT, head_size, head_size + len(body), a, b,
                            *counts, SET_VERSION, 0)
                + struct.pack(f"<{len(offsets)}I", *offsets))

    return head(*check_words(head(0, 0) + body)) + body


def unpack(data: bytes) -> tuple[dict[str, bytes], dict[str, int]]:
    """Read a file the way the effect will: refuse anything not exactly right."""
    base = struct.calcsize(HEAD)
    if len(data) < base or len(data) % 4:
        raise ValueError("too short or not a multiple of 4 bytes")
    magic, fmt, head_size, size, a, b, n_kit, n_drum, n_smp, lanes, bands, segs, syn_np, n_sec, \
        version, _res = struct.unpack_from(HEAD, data)
    if magic != MAGIC or fmt != FORMAT or n_sec != len(SECTIONS):
        raise ValueError("not a DrumBox 2 drum set of format 1")
    if size != len(data) or head_size != base + 4 * n_sec:
        raise ValueError("wrong size")
    if (a, b) != check_words(data):
        raise ValueError("wrong checksum")
    offs = list(struct.unpack_from(f"<{n_sec}I", data, base)) + [size]
    if offs[0] != head_size or any(o % 4 or o > e for o, e in zip(offs, offs[1:])):
        raise ValueError("bad section offsets")
    secs = {name: data[o:e] for (name, _t), o, e in zip(SECTIONS, offs, offs[1:])}
    return secs, dict(kits=n_kit, drums=n_drum, samples=n_smp, lanes=lanes, bands=bands,
                      segs=segs, syn_np=syn_np, version=version)


def eng_struct(secs: dict[str, bytes], tables: dict[str, bytes]) -> bytes:
    """The file's sections laid out as the C struct DBEng (lengths from tables)."""
    out = b""
    for name, t in SECTIONS[:-1]:
        out += bytes(-len(out) % struct.calcsize(t))
        out += secs[name][:len(tables[name])]
    return out + bytes(-len(out) % 4)


def check(path: Path, zdl: Path) -> None:
    secs, info = unpack(path.read_bytes())
    tables, _defs = read_tables()
    image = zdl.read_bytes()
    eng = eng_struct(secs, tables)
    names = secs["kit_names"][:info["kits"] * NAME_BYTES]
    for what, blob in (("drum tables", eng), ("kit names", names)):
        found = image.count(blob)
        print(f"{what}: {len(blob)} B, found {found}x in {zdl.name}")
        if found != 1:
            sys.exit(f"[drumset] {what} differ from {zdl}")
    print("identical")


def report() -> None:
    data = pack()
    tables, _defs = read_tables()
    blocks = -(-len(data) // FLASH_BLOCK)
    print(f"file {len(data)} B, {blocks} flash blocks, {blocks * FLASH_BLOCK - len(data)} B free in them")
    print(f"  {'header':<10} {struct.calcsize(HEAD) + 4 * len(SECTIONS):5}")
    for name, _t in SECTIONS:
        print(f"  {name:<10} {len(tables[name]):5}")
    rows = []
    for d in kits.used_drums():
        m = kits.DRUMS[d]
        n = 14 + 8 + 1                  # drum_hdr, drum_scale, drum_smp
        if m["engine"] == "synth":
            rows.append((n + len(m["code"].PARAMS), "synth", d))    # + new syn_pal values
            continue
        n += sum(len(r) for r in m["enc_band"] + m["enc_part"]) + 12 * len(m["partials"])
        if m.get("smp"):
            rows.append((n + 8 + 32 + len(m["smp"]["data"]), "sampled start", d))
        else:
            rows.append((n, "resynth", d))
    for kind in ("synth", "resynth", "sampled start"):
        got = [r for r in rows if r[1] == kind]
        if got:
            print(f"{kind}: {len(got)} drums, {min(got)[0]}..{max(got)[0]} B each, "
                  f"average {sum(r[0] for r in got) / len(got):.0f}")
    print("  " + ", ".join(f"{d} {n}" for n, _k, d in sorted(rows, reverse=True)[:16]))


def main() -> None:
    args = sys.argv[1:]
    if len(args) == 2 and args[0] == "--out":
        data = pack()
        unpack(data)
        Path(args[1]).write_bytes(data)
        print(f"[drumset] {len(data)} B -> {args[1]}")
    elif len(args) == 3 and args[0] == "--check":
        check(Path(args[1]), Path(args[2]))
    elif args == ["--report"]:
        report()
    else:
        sys.exit("[drumset] usage: --out P | --check P ZDL | --report")


if __name__ == "__main__":
    main()
