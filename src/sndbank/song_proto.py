"""Instrument previews: bass + keys playing a chord song.

Each instrument pair (sets.py KITS: a keys and a bass instrument from
instruments/) rendered over the same song excerpt with three of SongBox's
rhythm patterns (its patterns.json).

    python -B song_proto.py            -> preview/songbox_<kit>.wav
    python -B song_proto.py --set VxO+FgB   (a sets.py KITS name: chords + "+" + bass)
"""
from __future__ import annotations

import struct
import sys
import wave
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / "songbox" / "patterns"))    # song_patterns.py, patterns.json
from inst_lib import SR, Voice  # noqa: E402
from sets import KITS, load_set  # noqa: E402
from song_patterns import BASS_APPROACH, BASS_OFS, KEY_CHORDS, KEY_OFS, KEY_ROOTED, PATTERNS  # noqa: E402

BPM = 100
STEP = int(SR * 60 / BPM / 4 + 0.5)            # samples per 16th

NAMES = ("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")


def chords(spec: str, rhythm: int) -> list:
    out = []
    for s in spec.split():
        m = s.endswith("m")
        out.append((NAMES.index(s[:-1] if m else s), int(m), rhythm))
    return out


# an example song, shortened: part A on rhythm 1, part B on 2,
# a turnaround on 3, the last bar Am
SONG = (chords("Am Am F G Am Am F G", 0) + chords("Am Am F F Dm Dm G G", 1)
        + chords("Am F Dm G", 2) + chords("Am", 0))

FREQ = [440.0 * 2.0 ** ((m - 69) / 12.0) for m in range(128)]   # a C table


def voicing(root: int, minor: int, code: int = 0) -> list:
    """Keys code's three MIDI notes (KEY_OFS) folded into 55..66 (G3..F#4),
    sorted; codes from KEY_ROOTED: above the root at 48 + root, not folded."""
    if code >= KEY_ROOTED:
        return [48 + root + o for o in KEY_OFS[code][minor]]
    out = []
    for o in KEY_OFS[code][minor]:
        n = 48 + (root + o) % 12
        if n < 55:
            n += 12
        out.append(n)
    return sorted(out)


def bass_note(root: int, minor: int, code: int, next_root: int) -> int:
    """Bass code's MIDI note (BASS_OFS; the approach note from next_root)."""
    r = next_root if code == BASS_APPROACH else root
    return 28 + (r - 4) % 12 + BASS_OFS[code][minor]   # root E1..D#2


# ------------------------------------------------------------------ renderer

def render(name: str) -> list:
    ik, ib = load_set(name)
    return render_with(ik, ib, SONG)


def render_with(ik, ib, song: list, keys_on: bool = True, tail: bool = True) -> list:
    """song (bars) played by keys ik + bass ib (render + LEVEL each);
    keys_on False: bass alone; tail: 1 s ring-out at the end."""
    keys = [Voice() for _ in range(3)]
    bass = Voice()
    out = []
    for bi, bar in enumerate(song):
        root, minor, rh = bar
        pat = PATTERNS[rh]
        next_root = song[(bi + 1) % len(song)][0]
        bev = {s: (ln, d) for s, ln, d in pat["bass"]}
        kev = {s: (ln, m) for s, ln, m in pat["keys"] if keys_on}
        for step in range(16):
            if step in bev:
                ln, d = bev[step]
                bass.trigger(FREQ[bass_note(root, minor, d, next_root)], ln * STEP - STEP // 4)
            if step in kev:
                ln, m = kev[step]
                notes = voicing(root, minor, m)
                if m in KEY_CHORDS:                # chord: all three voices
                    for i, v in enumerate(keys):
                        v.trigger(FREQ[notes[i]], ln * STEP - STEP // 4)
                else:                              # arpeggio: one tone, voices in turn
                    for v in keys:
                        v.gate = 0
                    keys[(step >> 1) % 3].trigger(FREQ[notes[m - 1 if m < 4 else 0]], ln * STEP)
            for _ in range(STEP):
                s = ib.render(bass) * ib.LEVEL
                bass.gate -= 1
                k = 0.0
                for v in keys:
                    k += ik.render(v)
                    v.gate -= 1
                s += k * ik.LEVEL
                s = s if -1.0 < s < 1.0 else (0.99 if s > 0 else -0.99)
                out.append(s)
    for _ in range(SR if tail else 0):             # tail
        s = ib.render(bass) * ib.LEVEL
        for v in keys:
            s += ik.render(v) * ik.LEVEL
        out.append(max(-0.99, min(0.99, s)))
    return out


def write_wav(path: Path, samples: list) -> None:
    peak = max(abs(x) for x in samples)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(x * 32767)) for x in samples))
    print(f"  {path.name}: {len(samples) / SR:.1f} s, peak {peak:.2f}")


def main() -> None:
    names = [sys.argv[sys.argv.index("--set") + 1]] if "--set" in sys.argv else list(KITS)
    out = HERE / "preview"
    out.mkdir(parents=True, exist_ok=True)
    print(f"{len(SONG)} bars at {BPM} BPM: {', '.join(p['name'] for p in PATTERNS)} patterns")
    for n in names:
        write_wav(out / f"songbox_{n.replace('+', '_')}.wav", render(n))


if __name__ == "__main__":
    main()
