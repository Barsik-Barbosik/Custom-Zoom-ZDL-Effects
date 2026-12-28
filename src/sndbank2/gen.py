"""Writes sndbank2_instr.h: the tables of SndBank 2 (sounds from
src/sndbank2/instruments/gm.py, run on the model src/sndbank/instruments/engine.py incl. its EXTRA
fields) as C initializers of sndbank2.c's SsConst, like SndBank's sets.py
c_header() but for up to ~100 sounds: 64-bit record masks, one record /
table / level per sound.

    python -B gen.py            the 127 sounds of order.py (GM programs and own.py's voices), in its order

Per sound: a record (SsInst words from a pool of distinct words: a default
record + the differing words' pool indexes, mask bits), a wavetable (tables
shared between sounds with the same terms), a level (uint16 / SS_LVL_DIV)
and a 3-character name. Levels come from the model (the RMS of one note,
cached in levels.json; the own voices' entries are dropped when own.py changes).
"""

from __future__ import annotations

import hashlib
import json
import math
import struct
import sys
import types
from pathlib import Path

HERE = Path(__file__).resolve().parent
SNDBANK = HERE.parent / "sndbank"
INSTR = HERE / "instruments"
for _d in (HERE, INSTR, SNDBANK, SNDBANK / "instruments"):
    if str(_d) not in sys.path:
        sys.path.insert(0, str(_d))

import engine  # noqa: E402
from engine import Instrument  # noqa: E402
from gm import GM, gm_mod  # noqa: E402
from inst_lib import SR, WT_BITS, WT_N, WT_OFS, Voice  # noqa: E402
from order import GROUPS, ORDER  # noqa: E402
from own import OWN  # noqa: E402

if len(GM) == 112:
    GM.extend(OWN)              # the own voices are programs 113.. (also in the worker processes: they import this module)
OWN_PROG = {o[1]: 113 + i for i, o in enumerate(OWN)}
PROGRAMS = [s if isinstance(s, int) else OWN_PROG[s] for s, _ in ORDER]   # sound i = program PROGRAMS[i] (order.py)
NAMES = [n for _, n in ORDER]                                              # its 3-character name

FLOATS = list(engine.FLOATS) + ["pe", "rc", "n0", "n1", "nk", "na", "nb", "vb", "vl", "kst", "k0",
                                "c0", "c1", "bd2", "bq0", "ksf", "tg", "tw", "nm"]
INTS = list(engine.INTS) + ["mx", "tr"]            # engine2.h SsInst order
NW = len(FLOATS) + len(INTS)
LVL_DIV = 4096
TARGET_RMS = 0.006          # the output RMS of one note per sound (SongBox's levels give 0.003 .. 0.010)
BASS_LONG = (3.0, 2.5)      # the bass group's level decay: x3 its time, at least 2.5 s to -60 dB (gm.py's 0.35-1.1 s
                            # died within a quarter note under SongBox); sounds without a decay stay
BASS_PROGS = {PROGRAMS[i] for i, e in enumerate(ORDER) for g, items in GROUPS if g == "Bass" and e in items}


def instrument(n: int) -> Instrument:
    it = Instrument(gm_mod(n))
    d = it.rec["dec"]
    if n in BASS_PROGS and d < 1.0:                 # a longer decay (BASS_LONG)
        t60 = math.log(1e-3) / math.log(d) / SR
        it.rec["dec"] = d ** (1.0 / max(BASS_LONG[0], BASS_LONG[1] / t60))
        it.blk = engine.block_steps(it.rec)
    return it


def words(rec: dict, tr_ix: dict) -> list:
    """A record's C words: the model's record + kst / k0 (key-follow: dk = k0 kst^note from kd), ksf as
    a phase step, tr as 1 + the one-shot's place in the library."""
    r = dict(rec)
    kst = 2.0 ** (rec["kd"] / 12.0) if rec["kd"] else 1.0
    r.update(kst=kst, k0=kst ** -57 if rec["kd"] else 1.0, ksf=rec["ksf"] / SR,
             tr=tr_ix[rec["tr"]] + 1 if rec["tr"] else 0)
    return ([struct.unpack("<I", struct.pack("<f", r[k]))[0] for k in FLOATS]
            + [int(r[k]) & 0xFFFFFFFF for k in INTS])


def note_rms(n: int) -> float:
    inst = Instrument(gm_mod(n))        # (the bass group: from its original decay, so a note starts as loud as before BASS_LONG)
    v = Voice()
    v.trigger(220.0, int(0.6 * SR))
    s, tot = 0.0, int(1.0 * SR)
    for _ in range(tot):
        o = inst.render(v)
        v.gate -= 1
        s += o * o
    return math.sqrt(s / tot)


def levels(progs: list) -> list:
    sig = hashlib.sha1()
    for p in (INSTR / "gm.py", SNDBANK / "instruments" / "engine.py", INSTR / "newvoices.py",
              INSTR / "archetypes.py", INSTR / "transients.py"):
        sig.update(p.read_bytes())
    own_sig = hashlib.sha1((INSTR / "own.py").read_bytes()).hexdigest()   # the own voices (programs 113..)
    cache = HERE / "levels.json"
    have = {}
    if cache.exists():
        c = json.loads(cache.read_text())
        if c.get("sig") == sig.hexdigest():
            have = c["rms"]
            if c.get("own_sig") != own_sig:
                have = {k: v for k, v in have.items() if int(k) <= 112}
    todo = [n for n in progs if str(n) not in have]
    if todo:
        from multiprocessing import Pool
        with Pool() as pool:
            for n, r in zip(todo, pool.map(note_rms, todo)):
                have[str(n)] = r
        cache.write_text(json.dumps({"sig": sig.hexdigest(), "own_sig": own_sig, "rms": have}))
    return [have[str(n)] for n in progs]


def c_init(name: str, what: str, rows: list) -> list:
    return [f"#define {name} {{   /* {what} */ \\"] + [f"    {r} \\" for r in rows] + ["}"]


def hexrows(ws: list, per: int = 6, suffix: str = "u") -> list:
    return [", ".join(f"0x{w:08X}{suffix}" for w in ws[i:i + per]) + "," for i in range(0, len(ws), per)]


def tr_lib_lines(used: list, lib: dict, length: int) -> list:
    """#define SS_TR_LIB_INIT { ... }: the used one-shots' signed bytes, 20 a row."""
    vals = [v for t in used for v in lib[t][1]] or [0]
    rows = [", ".join(str(v) for v in vals[k:k + 20]) for k in range(0, len(vals), 20)]
    out = ["/* the transient one-shots used (transients.py ids " + ", ".join(str(t) for t in used) + "), signed bytes */",
           "#define SS_TR_LIB_INIT { " + chr(92)]
    out += ["    " + r + (", " + chr(92) if n < len(rows) - 1 else " }") for n, r in enumerate(rows)]
    return out


def main() -> None:
    progs = PROGRAMS
    count = len(progs)
    insts = [instrument(n) for n in progs]
    nm = NAMES
    rms = levels(progs)
    from transients import LIB as TRLIB, LEN as TRLEN
    used = sorted({it.rec["tr"] for it in insts if it.rec["tr"]})
    tr_ix = {t: k for k, t in enumerate(used)}      # one-shot id -> place in the library
    recs, rec_of = [], []
    tabs = [((), ())]                                # table 0: silent (no mid band / no upper register)

    def tab(lo, hi):
        key = (tuple(lo), tuple(hi))
        if key not in tabs:
            tabs.append(key)
        return tabs.index(key)
    sa, sm, s2, sm2 = [], [], [], []
    for it in insts:
        w = tuple(words(it.rec, tr_ix))
        if w not in recs:
            recs.append(w)
        rec_of.append(recs.index(w))
        sa.append(tab(it.low, it.high))
        sm.append(tab(it.mid, ()) if it.mid else 0)
        s2.append(tab(it.low2, it.high2) if it.reg2 else sa[-1])
        sm2.append(tab(it.mid2, ()) if it.reg2 and it.mid2 else 0)
    tab_of = sa
    terms, ends = [], []
    for lo, hi in tabs:
        terms += lo
        ends.append(len(terms))
        terms += hi
        ends.append(len(terms))
    step = max(1, min(32, 2000 // (4 * len(terms) + 25 * len(ends))))
    pool = sorted({w for r in recs for w in r})
    idx_t = "uint8_t" if len(pool) <= 256 else "uint16_t"      # record word indexes
    ixs = [[pool.index(w) for w in r] for r in recs]
    dflt = [max(sorted({r[j] for r in ixs}), key=lambda x: sum(r[j] == x for r in ixs)) for j in range(NW)]
    masks = [sum(1 << j for j in range(NW) if r[j] != dflt[j]) for r in ixs]
    nb = NW + sum(bin(m).count("1") for m in masks)
    rows = ["/* default */ " + ", ".join(f"{x}u" for x in dflt) + ","]
    for i, r in enumerate(ixs):
        rows.append(f"/* {i} */ " + "".join(f"{x}u, " for j, x in enumerate(r) if masks[i] >> j & 1))
    lvl = [round(TARGET_RMS / r * LVL_DIV) for r in rms]
    assert all(0 < q < 65536 for q in lvl)
    lines = ["/* Generated by src/sndbank2/gen.py from src/sndbank2/instruments/gm.py -- do not edit.",
             " * Included by sndbank2.c before SsConst (tables as its initializers). */",
             "#ifndef SNDBANK2_INSTR_H", "#define SNDBANK2_INSTR_H",
             '#include "engine2.h"',
             f"#define SS_WT_BITS {WT_BITS}u",
             f"#define SS_WT_N {WT_N}u            /* wavetable words per cycle (+ 1 guard word) */",
             f"#define SS_WT_OFS {WT_OFS:.1f}f       /* a word's high half offset (reads as a tiny float) */",
             "#define SS_WT_ROWS (SS_WT_N + 1u)    /* words per wavetable */",
             f"#define SS_NSND {count}u    /* sounds */",
             f"#define SS_NREC {len(recs)}u    /* distinct instrument records (SbState.inst) */",
             f"#define SS_NTAB {len(tabs)}u    /* distinct wavetables */",
             "#define SS_WT_WORDS (SS_NTAB * SS_WT_ROWS)   /* all wavetables */",
             f"#define SS_WT_STEP {step}u    /* rows built per call (a whole-bank build) */",
             f"#define SS_IDX_T {idx_t}",
             f"#define SS_TR_LEN {TRLEN}u    /* samples per transient one-shot */",
             f"#define SS_TR_N {max(1, len(used))}u    /* one-shots used */",
             f"#define SS_WT_NTERMS {len(terms)}u",
             f"#define SS_WT_NEND {len(ends)}u"]
    lines += c_init("SS_WT_TERMS_INIT", "ss_wt_terms[SS_WT_NTERMS]", hexrows(terms))
    lines += ["#define SS_WT_END_INIT { " + ", ".join(f"{x}u" for x in ends) + " }   /* ss_wt_end[SS_WT_NEND] */"]
    lines += [f"#define SS_INST_WORDS {NW}u    /* words per record (sizeof(SsInst) / 4) */",
              f"#define SS_NPOOL {len(pool)}u    /* distinct record words */"]
    lines += c_init("SS_INST_POOL_INIT", "ss_inst_pool[SS_NPOOL]", hexrows(pool))
    lines += [f"#define SS_NINSTB {nb}u    /* default record + differing words */"]
    lines += c_init("SS_INST_IDX_INIT", "ss_inst_idx[SS_NINSTB]", rows)
    lines += ["#define SS_INST_MASK_INIT { " + ", ".join(f"0x{m & 0xFFFFFFFF:08X}u, 0x{m >> 32:08X}u" for m in masks)
              + " }   /* ss_inst_mask[2 * SS_NREC]: words differing from the default (low, high) */"]
    lines += ["", f"#define SS_LVL_DIV {LVL_DIV}.0f",
              "/* per sound: record, wavetable, level x SS_LVL_DIV */",
              "#define SS_SND_REC_INIT { " + ", ".join(f"{x}u" for x in rec_of) + " }",
              "#define SS_SND_TAB_INIT { " + ", ".join(f"{x}u" for x in tab_of) + " }",
              "#define SS_SND_TABM_INIT { " + ", ".join(f"{x}u" for x in sm) + " }",
              "#define SS_SND_TAB2_INIT { " + ", ".join(f"{x}u" for x in s2) + " }",
              "#define SS_SND_TABM2_INIT { " + ", ".join(f"{x}u" for x in sm2) + " }",
              "/* the transient one-shots used (transients.py ids " + ", ".join(str(t) for t in used) + "), signed bytes */",
              *tr_lib_lines(used, TRLIB, TRLEN),
              "#define SS_SND_LVL_INIT { " + ", ".join(f"{q}u" for q in lvl) + " }",
              "/* the sounds' names for the info block: 3-byte entries (3 characters, NUL padded), packed little-endian, 4 bytes a word */",
              "#define SS_SND_INFO_INIT \\"]
    stream = b"".join(n.encode("ascii").ljust(3, b"\0") for n in nm)
    stream = stream.ljust((len(stream) + 3) // 4 * 4, b"\0")
    iw = [struct.unpack_from("<I", stream, i)[0] for i in range(0, len(stream), 4)]
    lines += ["    0x%08Xu," % w + (" \\" if i < len(iw) - 1 else "") for i, w in enumerate(iw)]
    lines += ["", "#endif", ""]
    (HERE / "sndbank2_instr.h").write_bytes("\r\n".join(lines).encode("ascii"))
    print(f"sounds {count}: records {len(recs)}, tables {len(tabs)}, terms {len(terms)} ({len(terms) * 4} B), "
          f"pool {len(pool)} words ({len(pool) * 4} B), idx {nb} B, masks {len(masks) * 8} B, "
          f"per-sound {count * (1 + 1 + 2)} B, names via info")
    print(f"wavetable RAM {len(tabs) * (WT_N + 1) * 4} B, records RAM {len(recs) * NW * 4} B, "
          f"table-build rows/call {step}")


if __name__ == "__main__":
    main()
