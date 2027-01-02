#!/usr/bin/env python3
"""Make Vampire's sound files from a NAM capture (.nam) or a cabinet IR (.wav).

  python -B vampire_files.py amp IN.nam NAME [--name TEXT] [--out DIR]    # NAME.AMP
  python -B vampire_files.py cab IN.wav NAME [--name TEXT] [--out DIR]    # NAME.WAV
  python -B vampire_files.py check FILE ...

NAME = the file's name on the pedal, 1..8 letters, digits, - or _. The Amp / Cab
knob shows its first 6 characters (5 on MS pedals).

amp: the A2 Lite model of the capture (WaveNet, 3 channels, 1,871 weights),
     also from a file that holds several models. Anything else is refused.
cab: first channel, 44.1 kHz (48 kHz is resampled), silence at both ends removed,
     average gain 200 Hz .. 3 kHz = 0 dB, 16 bit. As long as the sound in the
     file, at most 3,968 samples (90 ms; then with a fade-out): longer is a
     reverb. Up to 1,920 samples (44 ms) need 1 flash block, more need 2.
     The result is a normal .wav. The effect also plays an original .wav (same
     work on the pedal), this one only takes less flash.

NAME.AMP (little endian, 32-bit words):
   0  "ACF1"      4  type, 1 = amp              8  file size
  12  sum A      16  sum B (running sums of the words from 20 on)
  20  number of weights              24  1.0 (float)
  28  sample rate of the capture                32  name, 16 bytes, zero filled
  48  weights, float32, in the network code's order (per layer: tap, out, in)

NAME.WAV: mono, 16 bit, 44.1 kHz, 128 x 1 .. 31 samples, with the chunk "zcab"
before the samples; other programs skip it:
  36  "zcab"   40  32   44  sum A   48  sum B (of the words from 52 on)
  52  scale (float): sample = value * scale     56  sample rate of the IR
  60  name, 16 bytes                            76  "data"  80  bytes  84  samples
"""

from __future__ import annotations

import argparse
import json
import math
import re
import struct
import sys
from pathlib import Path

MAGIC, HEAD = b"ACF1", 48
AMP = 1
CAB_HEAD = 84
SEC, MAX = 128, 31 * 128                # cabinet samples: whole sections, at most
WEIGHTS, FS = 1871, 44100
KERNELS = [6] * 14 + [15, 15] + [6] * 7
DILATIONS = [1, 3, 7, 17, 41, 101, 239] * 2 + [1, 13] + [1, 3, 7, 17, 41, 101, 239]


class FileError(ValueError):
    pass


def need(ok, text: str) -> None:
    if not ok:
        raise FileError(text)


# ---- file ----

def sums(raw: bytes) -> tuple[int, int]:
    a = b = 0
    for v, in struct.iter_unpack("<I", raw):
        a = (a + v) & 0xFFFFFFFF
        b = (b + a) & 0xFFFFFFFF
    return a, b


def title(name: str) -> bytes:
    text = re.sub(r"[^ -~]", "", name).strip()[:15]
    need(text, "the file needs a name (--name)")
    return text.encode("ascii")


def pack_amp(name: str, rate: int, data: bytes) -> bytes:
    body = struct.pack("<IfI16s", WEIGHTS, 1.0, rate, title(name)) + data
    out = struct.pack("<4s4I", MAGIC, AMP, 20 + len(body), *sums(body)) + body
    unpack(out)
    return out


def pack_cab(name: str, scale: float, rate: int, data: bytes) -> bytes:
    body = struct.pack("<fI16s4sI", scale, rate, title(name), b"data", len(data)) + data
    out = (struct.pack("<4sI4s4sIHHIIHH", b"RIFF", CAB_HEAD + len(data) - 8, b"WAVE", b"fmt ", 16, 1, 1, FS, 2 * FS, 2, 16)
           + struct.pack("<4s3I", b"zcab", 32, *sums(body)) + body)
    unpack(out)
    return out


def is_converted(raw: bytes) -> bool:
    return raw[:4] == b"RIFF" and raw[36:40] == b"zcab"


def unpack(raw: bytes) -> dict:
    if is_converted(raw):
        size = struct.unpack_from("<I", raw, 80)[0] if len(raw) >= CAB_HEAD else 0
        need(len(raw) == CAB_HEAD + size and 0 < size <= 2 * MAX and size % (2 * SEC) == 0,
             "wrong size: the file is cut or longer")
        a, b, scale, rate, name = struct.unpack_from("<IIfI16s", raw, 44)
        need((a, b) == sums(raw[52:]), "wrong checksum: the file is damaged")
        need(math.isfinite(scale), "numbers out of range")
        return dict(kind="cab", name=name.split(b"\0")[0].decode("ascii"), scale=scale, rate=rate,
                    data=struct.unpack(f"<{size // 2}h", raw[CAB_HEAD:]))
    need(len(raw) >= HEAD and len(raw) % 4 == 0 and raw[:4] == MAGIC, "not a Vampire file")
    kind, size, a, b, count, scale, rate, name = struct.unpack_from("<5IfI16s", raw, 4)
    need(size == len(raw), "wrong size: the file is cut or longer")
    need((a, b) == sums(raw[20:]), "wrong checksum: the file is damaged")
    need((kind, count) == (AMP, WEIGHTS), "unknown type or count")
    data = struct.unpack(f"<{WEIGHTS}f", raw[HEAD:])
    need(all(map(math.isfinite, data)), "numbers out of range")
    return dict(kind="amp", name=name.split(b"\0")[0].decode("ascii"), scale=scale, rate=rate, data=data)


# ---- NAM ----

def lite_model(root: dict) -> dict:
    """The A2 Lite model of a .nam (the file itself or one of its submodels)."""
    if root.get("architecture") == "SlimmableContainer":
        found = [s["model"] for s in root["config"]["submodels"] if is_lite(s["model"])]
        need(found, "no A2 Lite model (3 channels, 1,871 weights) in this capture")
        return found[0]
    need(is_lite(root), "not an A2 Lite capture (WaveNet, 3 channels, 1,871 weights)")
    return root


def is_lite(m: dict) -> bool:
    try:
        c = m["config"]
        x = c["layers"][0]
        return (m["architecture"] == "WaveNet" and len(c["layers"]) == 1 and c["head"] is None
                and [x["channels"], x["bottleneck"], x["input_size"], x["condition_size"]] == [3, 3, 1, 1]
                and x["kernel_sizes"] == KERNELS and x["dilations"] == DILATIONS
                and x["head"] == {"out_channels": 1, "kernel_size": 16, "bias": True}
                and x["layer1x1"]["active"] and x["layer1x1"]["groups"] == 1 and not x["head1x1"]["active"]
                and x["groups_input"] == x["groups_input_mixin"] == 1
                and x["gating_mode"] == ["none"] * 23
                and [(a["type"], a["negative_slope"]) for a in x["activation"]] == [("LeakyReLU", 0.01)] * 23
                and not any(isinstance(v, dict) and v.get("active") for k, v in x.items() if "film" in k)
                and len(m["weights"]) == WEIGHTS)
    except (KeyError, TypeError, IndexError):
        return False


def reorder(w: list) -> list:
    """NAM keeps a convolution as [out][in][tap], a2net.h reads [tap][out][in]."""
    out, at = list(w[:3]), 3
    for k in KERNELS:
        out += [w[at + (o * 3 + i) * k + t] for t in range(k) for o in range(3) for i in range(3)]
        at += 9 * k
        out += w[at:at + 18]
        at += 18
    out += w[at:]
    assert len(out) == WEIGHTS
    return out


def make_amp(path: Path, name: str | None) -> bytes:
    try:
        root = json.loads(path.read_text(encoding="utf-8"))
    except ValueError:
        raise FileError("not a .nam file (no JSON)")
    m = lite_model(root)
    rate = root.get("sample_rate") or m.get("sample_rate") or 48000
    w = [float(v) for v in m["weights"]]
    need(all(math.isfinite(v) and abs(v) < 1e30 for v in w), "weights out of range")
    label = name or (root.get("metadata") or {}).get("name") or path.stem
    return pack_amp(label, int(rate), struct.pack(f"<{WEIGHTS}f", *reorder(w)))


# ---- IR ----

def read_wav(raw: bytes) -> tuple[int, list[float]]:
    need(raw[:4] == b"RIFF" and raw[8:12] == b"WAVE", "not a .wav file")
    fmt = data = None
    at = 12
    while at + 8 <= len(raw):
        tag, size = raw[at:at + 4], struct.unpack_from("<I", raw, at + 4)[0]
        body = raw[at + 8:at + 8 + size]
        if tag == b"fmt ":
            fmt = body
        elif tag == b"data":
            data = body
        at += 8 + size + (size & 1)
    need(fmt and len(fmt) >= 16 and data is not None, "damaged .wav file")
    code, ch, rate, _, frame, bits = struct.unpack_from("<HHIIHH", fmt)
    if code == 0xFFFE and len(fmt) >= 26:
        code = struct.unpack_from("<H", fmt, 24)[0]
    need(ch >= 1 and frame == ch * bits // 8, "damaged .wav header")
    n = len(data) // frame
    if (code, bits) == (3, 32):
        x = [struct.unpack_from("<f", data, i * frame)[0] for i in range(n)]
    elif code == 1 and bits in (16, 24, 32):
        size = bits // 8
        x = [int.from_bytes(data[i * frame:i * frame + size], "little", signed=True) / (1 << (bits - 1))
             for i in range(n)]
    else:
        raise FileError(f"{bits}-bit .wav of type {code}: use 16 / 24 / 32-bit PCM or 32-bit float")
    return rate, x


def resample(x: list[float], rate: int, count: int) -> list[float]:
    """The first count samples at 44.1 kHz (windowed sinc, 32 zero crossings each side)."""
    step, cut, half = rate / FS, min(1.0, FS / rate), 32
    width = half / cut
    out = []
    for n in range(count):
        t, s = n * step, 0.0
        for i in range(max(0, math.ceil(t - width)), min(len(x), math.floor(t + width) + 1)):
            d = t - i
            p = math.pi * cut * d
            s += x[i] * (cut if d == 0 else cut * math.sin(p) / p) * (0.5 + 0.5 * math.cos(math.pi * d / width))
        out.append(s * step)            # an IR's gain follows its sample rate
    return out


def gain_db(h, freqs) -> list[float]:
    out = []
    for f in freqs:
        w = 2 * math.pi * f / FS
        re_ = sum(v * math.cos(w * i) for i, v in enumerate(h))
        im = sum(v * math.sin(w * i) for i, v in enumerate(h))
        out.append(10 * math.log10(re_ * re_ + im * im + 1e-30))
    return out


def make_cab(path: Path, name: str | None) -> bytes:
    raw = path.read_bytes()
    need(not is_converted(raw), "this file is converted already")
    rate, x = read_wav(raw)
    need(rate in (44100, 48000), f"{rate} Hz: use a 44.1 or 48 kHz .wav")
    top = max(map(abs, x), default=0.0)
    need(math.isfinite(sum(x)) and top > 1e-6, "the IR is silent or damaged")
    first = next(i for i, v in enumerate(x) if abs(v) > top * 1e-3)
    last = next(i for i in range(len(x) - 1, -1, -1) if abs(x[i]) > top * 3e-4)        # -70 dB
    x = x[first:last + 1]
    n = len(x) if rate == FS else int(len(x) * FS / rate) + 1
    more = n > MAX
    if more:
        print(f"{1000 * n / FS:.0f} ms long: only the first {1000 * MAX / FS:.0f} ms are used"
              + (", looks like a reverb" if n > FS else ""))
    n = MAX if more else -(-n // SEC) * SEC
    h = resample(x[:2 * MAX], rate, n) if rate != FS else (x + [0.0] * n)[:n]
    if more:
        for i in range(SEC):
            q = (SEC - 1 - i) / SEC
            h[n - SEC + i] *= q * q * (3 - 2 * q)
    power = [10 ** (g / 10) for g in gain_db(h, range(200, 3001, 20))]
    level = math.sqrt(sum(power) / len(power))
    h = [v / level for v in h]
    scale = max(map(abs, h)) / 32767
    data = struct.pack(f"<{n}h", *(round(v / scale) for v in h))
    return pack_cab(name or path.stem, scale, rate, data)


def main() -> None:
    for s in (sys.stdout, sys.stderr):
        s.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser(description="Vampire sound files")
    sub = ap.add_subparsers(dest="cmd", required=True)
    for cmd in ("amp", "cab"):
        p = sub.add_parser(cmd)
        p.add_argument("input", type=Path)
        p.add_argument("file", metavar="NAME")
        p.add_argument("--name")
        p.add_argument("--out", type=Path, default=Path("."))
    sub.add_parser("check").add_argument("files", type=Path, nargs="+")
    a = ap.parse_args()
    try:
        if a.cmd == "check":
            for f in a.files:
                raw = f.read_bytes()
                if raw[:4] == b"RIFF" and not is_converted(raw):
                    rate, x = read_wav(raw)
                    need(rate in (44100, 48000), f"{rate} Hz: use a 44.1 or 48 kHz .wav")
                    print(f"{f.name}: original .wav, {rate} Hz, {1000 * len(x) / rate:.0f} ms, ok")
                    continue
                d = unpack(raw)
                size = f", {1000 * len(d['data']) / FS:.0f} ms" if d["kind"] == "cab" else ""
                print(f"{f.name}: {d['kind']} '{d['name']}', {d['rate']} Hz{size}, ok")
            return
        need(re.fullmatch(r"[A-Za-z0-9_-]{1,8}", a.file), "NAME: 1 to 8 letters, digits, - or _")
        raw = (make_amp if a.cmd == "amp" else make_cab)(a.input, a.name)
        a.out.mkdir(parents=True, exist_ok=True)
        f = a.out / f"{a.file.upper()}.{'AMP' if a.cmd == 'amp' else 'WAV'}"
        need(not (f.exists() and f.samefile(a.input)), "this would overwrite the original: use --out DIR")
        f.write_bytes(raw)
        print(f"{f}: '{unpack(raw)['name']}', {len(raw)} bytes, {-(-len(raw) // 4090)} flash block(s)")
    except (FileError, OSError) as e:
        sys.exit(f"{getattr(a, 'input', '')}: {e}")


if __name__ == "__main__":
    main()
