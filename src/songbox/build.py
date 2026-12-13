#!/usr/bin/env python3
"""Build SONGBOX.ZDL: chord song sequencer, bass and chords over the MIDI bus (SFX + 521).

  python -B build.py                # release build -> ../../dist/SongBox.ZDL
  python -B build.py --out P        # SongBox.ZDL to P
  python -B build.py --probe --out P   # load probe: STATUS shows CPU % (SS_PROBE)
  python -B build.py --x2 --out P      # cost probe: pass-through, all code kept (SS_X2)
  python -B build.py --x3 --out P      # cost probe: all but the player (SS_X3)
  python -B build.py --w1 --out P      # headroom probe: pass-through + Keys % busy wait (SS_W1)
  python -B build.py --cpuprobe --out P   # load meter in Floppy knob 1 (cpuprobe.h)
  python -B build.py --cpuparts --out P   # the call's 8 parts in the next slot's knobs 1-8 (SS_PART)
  python -B build.py --chain --out P      # chain meter stamp (chainmeter.h; DrumBox --chain ends it)
  python -B build.py --rhythms N --out P   # test build: only the first N rhythms
  python -B build.py --cost C --out P      # test build: declared DSP cost C (heavy patch tests)
  python -B build.py --tests        # only regenerate songbox_tests.h (no TI)

Before compiling it regenerates songbox_sound.h (proto.py), songbox_instr.h
(sets.py + instruments/: the instrument engine's tables, used by SndBank
since SongBox's own engines went there), songbox_drums.h (DrumBox's
patterns) and songbox_tests.h (packer test vectors from packer/songpack.py;
songbox.c doesn't include it). Sounds: a SndBank after SongBox (src/sndbank/)
plays its notes; saving songs needs storage after it (SndBank or Floppy).
"""

from __future__ import annotations

import random
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent                            # Custom-Zoom-ZDL/
ZMENU = HERE.parent / "common" / "zmenu"               # zmenu.h
SONG = HERE / "packer"
sys.path.insert(0, str(PROJECT / "build"))
sys.path.insert(0, str(SONG))
sys.path.insert(0, str(HERE / "patterns"))          # song_patterns.py, patterns.json
sys.path.insert(0, str(ZMENU))                      # zmenu_gen (field widths)

from screen_image import Canvas  # noqa: E402
from zdl_build import compile_c, encode_rle, link_common  # noqa: E402
import songpack as sp  # noqa: E402
import songseq as ref  # noqa: E402
from zmenu_gen import FLOPPY_MAXES  # noqa: E402

GID = 7
SPACE = 3                                               # --opt_for_space (DrumBox: 3, works)
FXID = 521                                              # SFX + 521 (PigDrive is Drive + 521)

from song_patterns import DEFAULTS, DRUM_STYLES, PATTERNS  # noqa: E402  (patterns.json)
if "--rhythms" in sys.argv:                              # test builds: only the first N rhythms
    _n = int(sys.argv[sys.argv.index("--rhythms") + 1])
    del PATTERNS[_n:]                                   # in place: proto.py shares the list
    assert PATTERNS and max(DEFAULTS.values()) <= _n, "--rhythms: a default rhythm cut"
import proto  # noqa: E402  (patterns + note increments)
import sets  # noqa: E402  (instrument sets, instruments/)

NSND = 25                       # Bass / Keys: sounds of a 4 B sound list (songbox.c SS_NSND)
# Bass / Keys value (9 bits): code 0 None, 1.. the list's sounds; up to 63 sounds: code 6 bits | volume << 6
# (3 bits, 8 steps), more: code 7 bits | volume << 7 (2 bits). The default keeps bit 6 clear and bit 8 set: the
# same sound in both splits, volume step 4 (63 %) or 5 (75 %)
SMAX = 100                      # the Rhythm knob's descriptor max (the run-time max follows the sound list)
# defaults in SndBank's sound order (0 PB, 1 Tr, 2 OJ, 3 OR, 4 EP, 5 Mr, 6 Kl, 7 Sy, 8 Pk): PB, OJ
BASS_DEFAULT = (0 + 1) | 4 << 6
KEYS_DEFAULT = (2 + 1) | 4 << 6

KNOBS = [  # name, max, default (knobs 4-9: the settings, stored in Data knobs; max = the MENU value's)
    ("Bar", 129, 1),  # 129: STATUS after 128 bars
    ("Chord", 26, 0), ("Rhthm", SMAX, 0),  # Chord: END, 24 chords, Drums, Rest; Rhthm: run-time max
                                                        # (2 on bars, a setting's on MENU); a store knob, so
                                                        # no range law limits it
    ("Rhy1", len(PATTERNS), DEFAULTS["Rhy1"]), ("Rhy2", len(PATTERNS), DEFAULTS["Rhy2"]),
    ("Rhy3", len(PATTERNS), DEFAULTS["Rhy3"]),           # 0 Randm, 1.. patterns (patterns.json)
    ("Tempo", 211, 0),  # 0 Pedal (default), 1..211 = 40..250 BPM (max 211: APanDLY law, unclamped)
    ("Bass", 511, BASS_DEFAULT),  # sound code | volume (the MENU value: the sound code; the run-time
    ("Keys", 511, KEYS_DEFAULT),  # max follows the sound list)
]


KNOB_SLOTS = [(1, 0), (126, 0), (127, 0)]                # blank 1x1 knobs, outside the frame


SCREEN = HERE / "screen.png"                              # 128x64, pixels darker than mid-grey = dark


def make_screen() -> bytes:
    from PIL import Image
    img = Image.open(SCREEN).convert("L")
    assert img.size == (128, 64), f"{SCREEN.name} is {img.size}, need 128x64"
    c = Canvas()
    for y in range(64):
        for x in range(128):
            c.px(x, y, 1 if img.getpixel((x, y)) <= 127 else 0)
    for x, y in KNOB_SLOTS:
        assert not any(c.pixels[y + z][x] for z in range(8)), f"knob slot {x},{y} not light"
    return encode_rle(c)


DRUMBOX = HERE.parent / "drumbox"
# Per pattern (DRUM_STYLES, from patterns.json): DrumBox beat, middle fill,
# end fill, bar2 fill (optional), by DrumBox screen name
# (../drumbox/patterns/). Middle and bar2 fills: no crash. The swing is the
# beat's.


def drumbox_patterns():
    sys.path.insert(0, str(DRUMBOX / "patterns"))
    import patterns as pt                               # DrumBox's
    return pt


def swing_codes() -> list:
    """Per pattern: its DrumBox beat's swing code (0 straight .. 3 tri8)."""
    pt = drumbox_patterns()
    return [pt.BEATS[pt.beat_index(DRUM_STYLES[p["short"]][0])][2].swing for p in PATTERNS]


def bar2_codes() -> tuple:
    """Per pattern: its bar2 fill as a code 0 (none) / 1..15 into
    ss_bar2[] (stored in the bass offset's bits 12-15, proto.c_header),
    and ss_bar2[] = 0 + the distinct bar2 fills (DrumBox knob values)."""
    pt = drumbox_patterns()
    fills = [0]
    codes = []
    for p in PATTERNS:
        bar2 = DRUM_STYLES[p["short"]][3]
        f = pt.fill_index(bar2) if bar2 else 0
        if f not in fills:
            fills.append(f)
        codes.append(fills.index(f))
    assert len(fills) <= 16, "more than 15 distinct bar2 fills"
    return codes, fills


def beat_codes() -> tuple:
    """Per pattern: its DrumBox beat as a code 0..15 into ss_bdelta[] (beat
    = pattern + ss_bdelta[code]; stored in the keys offset's bits 12-13 and
    the name word's bits 30-31, proto.c_header), and ss_bdelta[]."""
    pt = drumbox_patterns()
    deltas, codes = [], []
    for p, pat in enumerate(PATTERNS):
        d = pt.beat_index(DRUM_STYLES[pat["short"]][0]) - p
        if d not in deltas:
            deltas.append(d)
        codes.append(deltas.index(d))
    assert len(deltas) <= 16 and all(-128 <= d < 128 for d in deltas), "beat deltas: more than 16 or too far"
    return codes, deltas


def write_drums(out_h: Path) -> None:
    """ss_db_style[]: DrumBox knob values per style (beat, middle and end
    fill; the bar2 fill via bar2_codes), ss_bar2[] and the swing amounts,
    from drumbox/patterns.py (regenerate after DrumBox's beat or fill lists
    change)."""
    pt = drumbox_patterns()
    rows = []
    for p in PATTERNS:
        beat, mid, end, bar2 = DRUM_STYLES[p["short"]]
        assert not pt.FILLS[pt.fill_index(mid)][5], f"middle fill {mid} crashes"
        assert not bar2 or not pt.FILLS[pt.fill_index(bar2)][5], f"bar2 fill {bar2} crashes"
        rows.append((p["short"], pt.beat_index(beat), pt.fill_index(mid), pt.fill_index(end),
                     pt.fill_index(bar2) if bar2 else 0, beat, mid, end, bar2 or "-"))
    # swing code -> amount, step bit: DrumBox's DB_SWING_AMT / DB_SWING_MASK (same float32)
    sw = sorted(pt.SWINGS.values())
    assert [c for c, _s, _b in sw] == [0, 1, 2, 3]
    mask = "1u"
    for code, _s, bit in sw:
        if bit != 1:
            mask = f"((c) == {code} ? {bit}u : {mask})"
    L = ["/* Generated by build.py from drumbox/patterns.py -- do not edit. */",
         "#ifndef SONGBOX_DRUMS_H", "#define SONGBOX_DRUMS_H",
         "/* per style: DrumBox middle FillA, end FillA (knob values); BeatA = style +",
         " * ss_bdelta[beat code] (ss_beat); the bar2 fill:",
         " * ss_bar2[ss_pat[4 * p + 2] >> 12] */"]
    L += sets.c_init("SS_DB_STYLE_INIT", "ss_db_style[SS_NPAT * 2u]",
                [f"{m}u, {e}u,    /* {name}: {bn} = {b}, {mn}, {en}, {b2n} */"
                 for name, b, m, e, b2, bn, mn, en, b2n in rows])
    deltas = beat_codes()[1]
    L.append("#define SS_BDELTA_INIT { " + ", ".join(f"{d}" for d in deltas + [0] * (16 - len(deltas)))
             + " }   /* ss_bdelta[16]: DrumBox BeatA - pattern, per beat code */")
    fills = bar2_codes()[1]
    L.append(f"#define SS_NBAR2 {len(fills)}u")
    L.append("#define SS_BAR2_INIT { " + ", ".join(f"{f}u" for f in fills)
             + " }   /* ss_bar2[SS_NBAR2]: 0 none, the bar2 fills (FillA knob values) */")
    L.append("#define SS_SWING_INIT { " + ", ".join(f"{s:.6f}f" for _c, s, _b in sw)
             + " }   /* ss_swing_amt[4], DrumBox's DB_SWING_AMT */")
    L.append(f"#define SS_SWING_MASK(c) {mask}   /* DrumBox's DB_SWING_MASK */")
    L += ["#endif", ""]
    out_h.write_bytes("\r\n".join(L).encode("ascii"))
    print(f"[songbox] DrumBox styles -> {out_h.name}: "
          + ", ".join(f"{r[0]} {r[5]}/{r[6]}/{r[7]}/{r[8]}" for r in rows))


def write_tests(out_h: Path) -> None:
    """Pack vectors (bars, Floppies -> bits, key, words hash; bits 0xFFFF =
    doesn't fit) and unpack vectors (any words, junk and markers too,
    Floppies -> bars, how the stream ended), all from songpack.py."""
    pk = sp.Packer()
    rng = random.Random(11)
    songs = [(s, 1) for s in sp.named_songs().values()]
    songs += [(ref.random_song(rng), 1) for _ in range(3)]
    full = None
    while full is None:                                 # one song that doesn't fit one Floppy, fits two
        bars = [(rng.randrange(12), rng.randrange(2), rng.randrange(3)) for _ in range(rng.randrange(20, 31))]
        if not pk.run([sp.to_byte(b) for b in bars]).fits and pk.run([sp.to_byte(b) for b in bars], 2).fits:
            full = bars
    songs.append((full, 1))
    songs.append((full, 2))
    for k in (3, 4):                                    # one song each, longer than k - 1 Floppies:
        bars = []                                       # in-key chords, any rhythm, until k - 1 overflow
        while pk.run([sp.to_byte(b) for b in bars], k - 1).fits:
            assert len(bars) < 120
            c = ref.chords("C Dm Em F G Am A#", rng.randrange(3))[rng.randrange(7)]
            bars += [c] * rng.randrange(1, 3)
        assert pk.run([sp.to_byte(b) for b in bars], k).fits
        songs.append((bars, k))

    blob: list[int] = []
    wblob: list[int] = []
    packs, unpacks = [], []
    for s, k in songs:
        bars = [sp.to_byte(b) for b in s]
        pk.run(bars, k)
        off = len(blob)
        blob += bars
        if pk.fits:
            packs.append((off, len(bars), k, pk.bits, pk.bkey, sp.words_hash(pk.words, k)))
        else:
            packs.append((off, len(bars), k, 0xFFFF, 0, 0))
        if k > 1:                                       # its stream read with one Floppy fewer:
            unpacks.append((list(pk.words[:4 * (k - 1)]), k - 1, off))  # a prefix of these bars

    values = [0, (13 | 1 << 4 | 5 << 7)]                # empty; junk key 13 + bars
    while len(values) < 10:
        v = rng.getrandbits(sp.KEY_BITS)
        for t in range(sp.NTOK):
            v |= (0 if rng.random() < 0.5 else rng.randrange(8)) << (sp.KEY_BITS + 3 * t)
        if len(sp.unpack(sp.to_words(v))) <= 40:
            values.append(v)
    unpacks = [(sp.to_words(v), 1, None) for v in values] + unpacks
    for k in (2, 3, 4):                                 # junk over k Floppies, with markers
        while True:
            w = [rng.getrandbits(32) for _ in range(4 * k)]
            for q in range(k):
                w[4 * q + 3] &= (1 << 10) - 1
                if q:
                    w[4 * q] = w[4 * q] & ~15 | (11 + q)
            if len(sp.unpack(w, k)) <= 40:
                break
        unpacks.append((w, k, None))
    ut = []
    for w, k, off in unpacks:
        bars, how = sp.unpack_end(w, k)
        with ref.parts(k):
            assert bars == [sp.to_byte(b) for b in ref.unpack(sp.to_value(w, k))]
        if off is None:
            off = len(blob)
            blob += bars
        assert blob[off:off + len(bars)] == bars
        ut.append((off, len(bars), k, len(wblob), how))
        wblob += w
    assert len(wblob) < 1 << 16 and len(blob) < 1 << 16

    L = ["/* Generated by build.py from songpack.py -- do not edit. */",
         "#ifndef SONGBOX_TESTS_H", "#define SONGBOX_TESTS_H",
         "typedef struct { uint16_t off; uint8_t n, parts; uint16_t bits; uint8_t key, pad; uint32_t h; } SsPackTest;",
         "typedef struct { uint16_t off; uint8_t n, parts; uint16_t woff; uint8_t how, pad; } SsUnpackTest;",
         f"#define SS_NPT {len(packs)}u",
         f"#define SS_NUT {len(ut)}u",
         "#define SS_NTEST (SS_NPT + SS_NUT)",
         f"static const uint8_t ss_t_bars[{max(1, len(blob))}] = {{"]
    for i in range(0, len(blob), 24):
        L.append("    " + ", ".join(f"{b}u" for b in blob[i:i + 24]) + ",")
    L.append("};")
    L.append(f"static const uint32_t ss_t_words[{len(wblob)}] = {{")
    for i in range(0, len(wblob), 6):
        L.append("    " + ", ".join(f"0x{x:08X}u" for x in wblob[i:i + 6]) + ",")
    L.append("};")
    L.append("static const SsPackTest ss_pt[SS_NPT] = {")
    for off, n, k, bits, key, h in packs:
        L.append(f"    {{ {off}u, {n}u, {k}u, {bits}u, {key}u, 0u, 0x{h:08X}u }},")
    L.append("};")
    L.append("static const SsUnpackTest ss_ut[SS_NUT] = {")
    for off, n, k, woff, how in ut:
        L.append(f"    {{ {off}u, {n}u, {k}u, {woff}u, {how}u, 0u }},")
    L += ["};", "#endif", ""]
    out_h.write_bytes("\r\n".join(L).encode("ascii"))
    print(f"[songbox] self-test: {len(packs)} pack + {len(ut)} unpack vectors, "
          f"{len(blob)} bar bytes, {len(wblob)} words -> {out_h.name}")


def main() -> None:
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="replace")
    if "--tests" in sys.argv:                           # only songbox_tests.h (no TI)
        write_tests(HERE / "songbox_tests.h")
        return
    if "--out" in sys.argv:
        out_zdl = Path(sys.argv[sys.argv.index("--out") + 1]).resolve()
    elif any(a in sys.argv for a in ("--probe", "--rhythms", "--cost", "--x2", "--x3", "--w1", "--cpuprobe", "--cpuparts", "--chain")):
        sys.exit("[songbox] --probe / --rhythms / --cost / --x2 / --x3 / --w1 / --cpuprobe need --out P (test builds never go to dist/)")
    else:
        out_zdl = PROJECT / "dist" / "SongBox.ZDL"
    out_zdl.parent.mkdir(parents=True, exist_ok=True)
    from linker import LinkerConfig, link, params_from_manifest  # noqa: E402

    write_tests(HERE / "songbox_tests.h")
    proto.c_header(HERE / "songbox_sound.h", swing_codes(), bar2_codes()[0], beat_codes()[0])   # patterns, note increments
    sets.c_header(HERE / "songbox_instr.h")              # all instruments, the parts of Chords / Bass
    write_drums(HERE / "songbox_drums.h")                # DrumBox control
    obj = HERE / "songbox.obj"
    defines = ["SS_PROBE=1"] if "--probe" in sys.argv else []   # never for dist/: needs --out
    # settings defaults (a fresh state; Rhy2 / Rhy3 also the value of a rhythm no bar uses)
    defines += [f"SS_RHY{i}_DEF={DEFAULTS[f'Rhy{i}']}u" for i in (1, 2, 3)]
    defines += [f"SS_BASS_DEF={BASS_DEFAULT}u", f"SS_KEYS_DEF={KEYS_DEFAULT}u"]
    if "--x2" in sys.argv:
        defines.append("SS_X2=1")
    if "--x3" in sys.argv:
        defines.append("SS_X3=1")
    if "--w1" in sys.argv:
        defines.append("SS_W1=1")
    if "--cpuprobe" in sys.argv:                          # load meter in Floppy knob 1 (cpuprobe.h); needs --out
        defines.append("CP_FIELD=1")
    if "--cpuparts" in sys.argv:                          # the call's parts in the next slot's knobs 1-8; needs --out
        defines += ["CP_FIELD=1", "SS_PARTS=1"]
    if "--chain" in sys.argv:                             # chain meter stamp (chainmeter.h); needs --out
        defines.append("CH_STAMP=1")
    compile_c(HERE / "songbox.c", obj, include=[ZMENU, SONG, PROJECT / "src" / "common" / "cpuprobe",
                                               PROJECT / "src" / "common" / "midibus",
                                               PROJECT / "src" / "common" / "fxinfo"],
              defines=defines, space=SPACE)
    params = [dict(name=n, type="knob", max=mx, default=d, scale="enum", audio_min=0.0,
                   audio_max=float(mx), audio_default=float(d), getstr=f"GetString_Ss{i + 1}",
                   store=i == 2)        # Rhthm: songbox.c reads its patch column (any max)
              for i, (n, mx, d) in enumerate(KNOBS[:3])]
    # knobs 4-9: locked storage at the patch field widths (8, 8, 8, 8, 27, 8): Rhy1,
    # Rhy2 / song, Rhy3 / song, Tempo, Bass | Keys << 9 | flag | song, song (songbox.c
    # SS_OWN_U; defaults: the settings' defaults, an empty song); names and texts
    # "Data" (one shared getstr)
    data_def = [DEFAULTS["Rhy1"], 0, 0, 0, BASS_DEFAULT | KEYS_DEFAULT << 9, 0]
    params += [{"name": "Data", "type": "knob", "max": (1 << w) - 1, "default": d,
                "store": True, "scale": "enum", "audio_min": 0.0, "audio_max": 100.0, "audio_default": 0.0,
                "edit": "Ss_LockEdit", "getstr": "GetString_SsData"}
               for w, d in zip(FLOPPY_MAXES[3:], data_def)]
    link(LinkerConfig(
        effect_name="SongBox",
        audio_func_name="Fx_SFX_SongBox",
        gid=GID,
        fxid=FXID,
        params=params_from_manifest(params),
        obj_path=obj,
        output_path=out_zdl,
        fxid_version=b"1.19",
        flags_byte=1,
        screen_image=make_screen(),
        # ~16 % mean per call (probe), peaks ~45 %; chain budget 210 ~ the whole DSP; --cost N: heavy patch tests
        dsp_cost=float(sys.argv[sys.argv.index("--cost") + 1]) if "--cost" in sys.argv else 52.0,
        # no firmware knobs on the picture: own blank 1x1 knob graphic (11 frames)
        knob_positions=[(i + 2, x, y) for i, (x, y) in enumerate(KNOB_SLOTS)],
        knob_bitmap=(1, 1, 11, bytes(11)),
        init_call_loop=True,            # one loop calls the knob entry stubs
        drop_ti_abs_symbols=True,       # as Floppy
        dynamic_entries=17,             # as Floppy
        rela_const_base=True,           # .const MVKL/MVKH relocations: one dynsym + addends
        anon_edit_syms=True,            # knob handler dynsyms without names
        rela_text_base=True,            # getstr targets: one dynsym + addends (untested)
        drop_empty_shdrs=True,          # no .rela.plt / .audio section headers (untested)
        anon_abi_syms=True,             # ABI dynsyms without names (untested)
        overlap_zero_tail=True,         # Coe + blank knob bitmap in imageInfo's zero tail (untested)
        # (9 knob handlers = 16-byte stubs into the shared body of
        # build/own_handlers.asm; knobs 1-2 <= 150, Rhthm and 4-9 store
        # knobs: the 150 law for every knob)
        **link_common(),
    ))
    print(f"\n[songbox] done -> {out_zdl}")


if __name__ == "__main__":
    main()
