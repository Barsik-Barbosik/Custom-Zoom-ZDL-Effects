"""The wavetable instrument engine: a wavetable voice driven by a record
(instruments/<id>.py: ROLE, LEVEL, LOW, HIGH, REC). Mirror of engine.c (keep
in sync, line by line where it can be).

Wavetable: one cycle, WT_N + 1 uint32 words per instrument, built in ctx[3].
Word i: low half = sum of the LOW terms (signed int16), high half = sum of
the HIGH terms + WT_OFS (so the word reads as a tiny float). A term (h, amp,
"sin" | "cos") = amp x sin / cos of harmonic h at phase i / WT_N, from the
parabolic sine psin (the table's harmonic 1 is the note). The build scales
LOW to a peak of TSO_PEAK and HIGH to TSC_PEAK (table units).

Levels step once per block of BLK samples (C: one block per audio call;
here a new note starts a block), as BLK samples of these recurrences:
  lp2 *= dec;  env = env (rel + k (1 - att - rel)) + k att lp2   (k = gate open
                                              at the block's start)
  bp *= bdec;  menv = menv ma + bp mb
  s0 = env (g0 + g1 menv) vd (vd: the drive, 1 or by velocity), s1 = s0 (r2 + q2 menv + b2 bp), s2 = s0 b3 bp
  (block_steps(): the powers and sums that do BLK steps at once). At the
  block's start: tf = |ip3 / 2 - 2^30| (triangle 0..2^30), ip3 += BLK rot;
  the phase steps inc (pa + pb tf), inc (pc + pb tf).
One sample (C: two loops over the block, see engine.c):
  ip, ip2 += their steps; s0, s1, s2 one BLK-th of the way from the
  block's start to its end values (the last sample: the end values)
  x = s0 low(ip) + s1 high(ip2) + s2 high(ip << sh)
      (low, high(ip2): linear between words; high(ip << sh): nearest word)
  c = 2 clamp1(x);  y = 0.75 c + c^2 (e - 0.0625 c)   soft clip (+ even part)
  out = (y - lp) p3;  lp = lp la + y dc               DC blocker (la = 0: off)
  p3 = (t0 + ts sin(ip3) + tt tri(ip3)) post x level  (C: once per block)
A new note: lp2 = 1, bp = bp0 vs (vs: the strike, 1 or by velocity), menv = menv mk + m0, ip2 = ip2 r0 + ip m2.

REC fields are in signal units: g0, g1 per unit of LOW's sum, r2 / q2 / b2 /
b3 per unit of HIGH's sum relative to LOW's; record() folds the table
scales in.

C only (SndBank): a note on a voice that still rings ramps from its old
levels (they are worked out before the new note's lp2 / bp / menv) and keeps
ip2 (reset only below env 0.001); render() steps there. A fresh voice is the same.

Model-only extensions (EXTRA; not in the C record yet, so the generated
headers and every existing instrument are unchanged; all default to off):
  pe      pitch envelope: both phase steps x (1 + pe bp); bp decays by bdec
          from bp0 (pe > 0 glides down onto the note, pe < 0 scoops up)
  mx      how HIGH meets LOW. 0 = added (above). 1 = phase modulation (FM):
          LOW is read at ip + high(ip2) s1 (s1 = env (r2 + q2 menv + b2 bp) in
          cycles of phase, peak of HIGH = 1; index in radians = 2 pi s1).
          2 = multiply (ring mod / AM): x = s0 low(ip) (rc + s1 high(ip2)),
          s1 = r2 + q2 menv + b2 bp (no env: s0 has it)
  rc      the ring mod's constant: 0 = pure ring, 1 = no change
  n0, n1  noise level: sn = env (n0 + n1 bp); x += sn noise. White noise,
          then the one-pole low-pass nl += nk (noise - nl); the noise read
          is na noise + nb nl (low-pass: na 0, nb 1; high-pass: na 1, nb -1;
          white: na 1, nb 0). The noise needs no table: g0 = 0 and an empty
          LOW give a pure noise voice (hats, wind).
  nm      noise shaped by the tone: the noise read x (1 + nm x_tone), x_tone =
          the tone's sample before the noise (nm ~ depth / the tone's peak): the
          noise follows the tone's harmonics (a breath fused with the pitch) and
          sounds less like hiss
  vb, vl  velocity (Voice.vel 0..1, 1 = full): the HIGH / mid / FM index gain
          x ((1 - vb) + vb vel), the level (tone, noise, transient) x
          ((1 - vl) + vl vel)
  kd      key-follow: decay / brightness decay rates x dk = (note Hz / 220)^kd
          (1 - dk (1 - dec8): the block step's first-order power)
  c0, c1, bd2, bq0   a mid band (the model's MID terms, a third table; x s0
          (c0 + c1 bq)): bq = bq0 at a note, bq *= bd2 per sample (its own
          decay, between LOW's sustain and HIGH's fast decay)
  ksf     register split in Hz (0 = none): notes from ksf on play the tab's
          LOW2 / HIGH2 / MID2 tables (fewer, softer partials up there)
  tr, tg, tw   a transient one-shot (src/sndbank2/instruments/transients.py id, gain,
          rate in table samples per sample): x += tg vsl one-shot[tp]
"""

from __future__ import annotations

from inst_lib import SR, WT_BITS, WT_N, WT_OFS, coef, psin, rise

TWO32 = 4294967296.0
BLK = 8                     # samples per block (C SS_BLK = one audio call)
MASK = 0xFFFFFFFF
TSO_PEAK = 30000.0          # LOW's peak in table units (int16)
TSC_PEAK = 6400.0           # HIGH's peak (+ WT_OFS 6464: 64..12864, a tiny float)

# C struct SsInst field order (engine.c); the last four are uint32
FLOATS = ("pa", "pb", "pc", "att", "dec", "rel", "bdec", "ma", "mb", "g0", "g1",
          "r2", "q2", "b2", "b3", "e", "la", "dc", "t0", "ts", "tt", "post",
          "bp0", "mk", "m0")
INTS = ("rot", "sh", "r0", "m2")
EXTRA = dict(pe=0.0, mx=0, rc=1.0, n0=0.0, n1=0.0, nk=0.0, na=0.0, nb=0.0,
             nm=0.0, vb=0.0, vl=0.0, kd=0.0, c0=0.0, c1=0.0, bd2=1.0, bq0=0.0, ksf=0.0, tr=0, tg=0.0, tw=0.25)

# a plain instrument: note at ip, no second / third read, no LFO, no clip
# colour, no DC blocker; organ-like envelope
DEFAULTS = dict(pa=TWO32, pb=0.0, pc=TWO32, att=rise(4), dec=1.0, rel=coef(60),
                bdec=1.0, ma=1.0, mb=0.0, g0=1.0, g1=0.0, r2=0.0, q2=0.0, b2=0.0,
                b3=0.0, e=0.0, la=0.0, dc=0.0, t0=1.0, ts=0.0, tt=0.0, post=1.0,
                bp0=0.0, mk=0.0, m0=0.0, rot=0, sh=0, r0=0, m2=1)


def term_word(h: int, amp: int, cos: bool) -> int:
    """C ss_wt_terms word: amp (int16) << 16 | cos << 10 | h."""
    assert 1 <= h < 1024 and -32768 <= amp < 32768
    return (amp & 0xFFFF) << 16 | int(cos) << 10 | h


def term_val(i: int, w: int) -> float:
    """One term of row i (C ss_wt_term)."""
    h = w & 0x3FF
    ph = (h * i + ((w >> 10) & 1) * (WT_N // 4)) & (WT_N - 1)
    amp = (w >> 16) - (0x10000 if w & 0x80000000 else 0)
    return amp * psin(ph * (1.0 / WT_N))


def _peak(terms) -> float:
    if not terms:
        return 0.0
    words = [term_word(h, 1, kind == "cos") for h, _a, kind in terms]
    amps = [a for _h, a, _k in terms]
    return max(abs(sum(a * term_val(i, w) for a, w in zip(amps, words))) for i in range(WT_N))


def scaled_terms(terms, peak_units: float) -> tuple:
    """(term words, scale): amplitudes x scale as int16, sum peak = peak_units."""
    pk = _peak(terms)
    sc = peak_units / pk if pk else 1.0
    return [term_word(h, int(round(a * sc)), kind == "cos") for h, a, kind in terms], sc


def table(lw: list, hw: list) -> list:
    """WT_N + 1 table words from the scaled terms (C ss_wt_build)."""
    out = []
    for i in range(WT_N + 1):
        a = 0.0
        for w in lw:
            a += term_val(i, w)
        b = 0.0
        for w in hw:
            b += term_val(i, w)
        out.append(((int(a + 32768.5) - 32768) & 0xFFFF) | int(b + (WT_OFS + 0.5)) << 16)
    return out


def block_steps(r: dict) -> dict:
    """C SsBlk (ss_wt_build): BLK samples of the level recurrences at once."""
    l = p = ma = rl = at = q = 1.0
    se = sm = 0.0
    for _ in range(BLK):
        l *= r["dec"]
        p *= r["bdec"]
        q *= r["bd2"]
        se = se * (1.0 - r["att"]) + l
        sm = sm * r["ma"] + p
        ma *= r["ma"]
        rl *= r["rel"]
        at *= 1.0 - r["att"]
    return dict(dec8=l, bdec8=p, bd28=q, ma8=ma, rel8=rl, at8=at, se=se * r["att"], sm=sm * r["mb"])


class Instrument:
    """A record (mod's REC) + a table (tab's LOW / HIGH; tab None = mod's own),
    ready for render() and the C header. A record on another file's table
    is per unit of that table's peak (one record serves several tables)."""

    def __init__(self, mod, tab=None):
        rec = dict(DEFAULTS)
        rec.update(EXTRA)
        for k in mod.REC:
            if k not in rec:
                raise ValueError(f"{mod.__name__}: REC field {k!r} unknown")
        rec.update(mod.REC)
        own = tab is None or tab is mod
        tab = mod if own else tab
        self.low, tso = scaled_terms(tab.LOW, TSO_PEAK)
        self.high, tsc = scaled_terms(getattr(tab, "HIGH", []), TSC_PEAK)
        self.mid = scaled_terms(getattr(tab, "MID", []), TSC_PEAK)[0]
        self.reg2 = hasattr(tab, "LOW2")                    # a second table set for the upper register
        if self.reg2:
            self.low2 = scaled_terms(tab.LOW2, TSO_PEAK)[0]
            self.high2 = scaled_terms(getattr(tab, "HIGH2", []), TSC_PEAK)[0]
            self.mid2 = scaled_terms(getattr(tab, "MID2", []), TSC_PEAK)[0]
        self.tlib = None
        if rec["tr"]:                   # SndBank2 only: its instruments/ is on the path then
            from transients import LIB as TRANS
            self.tlib = TRANS[int(rec["tr"])][1]
        if not own:
            tso, tsc = TSO_PEAK, TSC_PEAK
        rec["g0"] /= tso
        rec["g1"] /= tso
        for k in ("r2", "q2", "b2", "b3", "c0", "c1"):
            rec[k] *= tso / tsc
        if rec["mx"]:                   # HIGH is a modulator: s1 is in cycles / ring depth
            for k in ("r2", "q2", "b2"):
                rec[k] *= tsc / tso / tsc
        for k in INTS:
            rec[k] = int(rec[k]) & MASK
        self.rec = rec
        self.blk = block_steps(rec)
        self._t = self._tm = self._t2 = self._tm2 = None

    def t(self) -> list:
        if self._t is None:
            self._t = table(self.low, self.high)
        return self._t

    def tabs(self, reg: int) -> tuple:
        """(low|high table, mid table) of a register (0 / 1)."""
        if reg and self.reg2:
            if self._t2 is None:
                self._t2, self._tm2 = table(self.low2, self.high2), table(self.mid2, [])
            return self._t2, self._tm2
        if self._tm is None:
            self._tm = table(self.mid, [])
        return self.t(), self._tm

    def levels(self, v) -> tuple:
        """The read levels s0 (low), s1 (high), s2 (third), sn (noise), s3 (mid) of voice v now."""
        r = self.rec
        s0 = v.env * (r["g0"] + r["g1"] * v.menv) * v.vsl * v.vd
        sn = v.env * (r["n0"] + r["n1"] * v.bp) * v.vsl
        h = (r["r2"] + r["q2"] * v.menv + r["b2"] * v.bp) * v.vsb
        if r["mx"]:
            return s0, (v.env * h if r["mx"] == 1 else h), 0.0, sn, 0.0
        return s0, s0 * h, s0 * r["b3"] * v.bp, sn, s0 * (r["c0"] + r["c1"] * v.bq) * v.vsb

    def render(self, v) -> float:
        """One sample of voice v (inst_lib.Voice; v.att < 1: a new note)."""
        r, bk = self.rec, self.blk
        if v.att < 1.0:
            hz = v.f * SR
            v.vsl = (1.0 - r["vl"]) + r["vl"] * v.vel
            v.vsb = (1.0 - r["vb"]) + r["vb"] * v.vel
            v.dk = (hz / 220.0) ** r["kd"] if r["kd"] else 1.0
            v.reg = 1 if (r["ksf"] and hz >= r["ksf"]) else 0
            v.bq = r["bq0"]
            v.tp = 0.0
            v.att = 1.0
            v.lp2 = 1.0
            v.bp = r["bp0"] * v.vs
            v.menv = v.menv * r["mk"] + r["m0"]
            v.ip2 = (v.ip2 * r["r0"] + v.ip * r["m2"]) & MASK
            v.bk = 0
        if v.bk == 0:                   # a block's start (C ss_run)
            tf = float(abs((v.ip3 >> 1) - 0x40000000))
            v.ip3 = (v.ip3 + BLK * r["rot"]) & MASK
            g = v.f * (1.0 + r["pe"] * v.bp)
            v.d1 = int(g * (r["pa"] + r["pb"] * tf))
            v.d2 = int(g * (r["pc"] + r["pb"] * tf))
            a = self.levels(v)
            k = 1.0 if v.gate > 0 else 0.0
            v.env = v.env * (bk["rel8"] + k * (bk["at8"] - bk["rel8"])) + k * bk["se"] * v.lp2
            if r["kd"]:                 # key-follow: the decay rates x dk (first-order power)
                v.lp2 *= 1.0 - v.dk * (1.0 - bk["dec8"])
                v.menv = v.menv * bk["ma8"] + bk["sm"] * v.bp
                v.bp *= 1.0 - v.dk * (1.0 - bk["bdec8"])
                v.bq *= 1.0 - v.dk * (1.0 - bk["bd28"])
            else:
                v.lp2 *= bk["dec8"]
                v.menv = v.menv * bk["ma8"] + bk["sm"] * v.bp
                v.bp *= bk["bdec8"]
                v.bq *= bk["bd28"]
            v.lv = list(a)
            v.dl = [(z - y) * (1.0 / BLK) for y, z in zip(a, self.levels(v))]
        v.bk = (v.bk + 1) % BLK
        v.ip = (v.ip + v.d1) & MASK
        v.ip2 = (v.ip2 + v.d2) & MASK
        v.lv = [y + d for y, d in zip(v.lv, v.dl)]
        s0, s1, s2, sn, s3 = v.lv
        t, tm = self.tabs(v.reg)
        sh = 32 - WT_BITS
        fm = (1 << sh) - 1
        j, f = v.ip >> sh, (v.ip & fm) * (1.0 / (1 << sh))
        oa = (t[j] & 0xFFFF) - (0x10000 if t[j] & 0x8000 else 0)
        ob = (t[j + 1] & 0xFFFF) - (0x10000 if t[j + 1] & 0x8000 else 0)
        j2, f2 = v.ip2 >> sh, (v.ip2 & fm) * (1.0 / (1 << sh))
        ca, cb = t[j2] >> 16, t[j2 + 1] >> 16
        j3 = ((v.ip << r["sh"]) & MASK) >> sh
        hv = ca + (cb - ca) * f2 - WT_OFS
        if r["mx"] == 1:                # FM: LOW read at the phase + the modulator
            m = s1 * hv
            fr = m - float(int(m))
            ipm = (v.ip + ((int(fr * 2147483648.0) << 1) & MASK)) & MASK
            j, f = ipm >> sh, (ipm & fm) * (1.0 / (1 << sh))
            oa = (t[j] & 0xFFFF) - (0x10000 if t[j] & 0x8000 else 0)
            ob = (t[j + 1] & 0xFFFF) - (0x10000 if t[j + 1] & 0x8000 else 0)
            x = s0 * (oa + (ob - oa) * f)
        elif r["mx"] == 2:              # ring mod / AM
            x = s0 * (oa + (ob - oa) * f) * (r["rc"] + s1 * hv)
        else:
            x = s0 * (oa + (ob - oa) * f) + s1 * hv + s2 * ((t[j3] >> 16) - WT_OFS)
            if s3:                      # the mid band: a third table at ip
                ma = (tm[j] & 0xFFFF) - (0x10000 if tm[j] & 0x8000 else 0)
                mb = (tm[j + 1] & 0xFFFF) - (0x10000 if tm[j + 1] & 0x8000 else 0)
                x += s3 * (ma + (mb - ma) * f)
        if sn:
            v.nz = (v.nz * 1664525 + 1013904223) & MASK
            n = (v.nz - (1 << 32 if v.nz & 0x80000000 else 0)) * (1.0 / 2147483648.0)
            v.nl += r["nk"] * (n - v.nl)
            x += sn * (r["na"] * n + r["nb"] * v.nl) * (1.0 + r["nm"] * x)
        if self.tlib and v.tp < len(self.tlib) - 1:     # the transient one-shot
            i = int(v.tp)
            a = self.tlib[i]
            x += r["tg"] * v.vsl * (a + (self.tlib[i + 1] - a) * (v.tp - i))
            v.tp += r["tw"]
        c = abs(x + 1.0) - abs(x - 1.0)
        y = 0.75 * c + c * c * (r["e"] - 0.0625 * c)
        u = v.ip3
        p3 = (r["t0"] + r["ts"] * psin((u >> 8) * (1.0 / 16777216.0))
              + r["tt"] * abs((u >> 1) - 0x40000000) * (1.0 / 1073741824.0)) * r["post"]
        o = (y - v.lp) * p3
        v.lp = v.lp * r["la"] + y * r["dc"]
        return o
