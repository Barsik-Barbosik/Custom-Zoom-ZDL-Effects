# ZDL CPU tips

What made DrumBox and SongBox cheaper to run. All numbers were measured on
a G1Xon 1.21 / B1Xon 1.30 with our own load probes (TI cl6x 8.3.15,
`--opt_for_space=3 --disable_push_pop`). Percentages are of the time
between two audio calls.

## 1. The budget

| Fact | Value |
|---|---|
| DSP clock | ~180 MHz (TSCL counter, readable from an effect) |
| One audio call | 8 samples per channel, ~181 µs, **~32,650 cycles** |
| Per sample | ~4,080 cycles for everything in the chain |
| Chain limit (G1on OS) | the declared costs of a patch's effects (name entry +0x28) must sum to ≤ 210 |

The pedal only checks the **declared** cost, not the real one. The
repeat98 linker declares a placeholder of 20 for every effect, so the
pedal allowed DrumBox chains it could not run: crackle and noise with
more effects in the patch. Set `dsp_cost` in `build/linker.py`
from a measurement. The released DrumBox declares 60 (no crackle in a
5-effect chain), SongBox 52. Lower values were tested on the pedal with
stock effects in the chain and crackled, so a cost has to be checked in a
heavy patch before it is lowered.

The stock effects' declared costs don't match their real load either. To
find the real room a patch leaves, put a test effect in your slot that
busy-waits a knob-set share of each call (SongBox `build.py --w1`) and
raise it until the patch crackles. Five heavy patches left 13 %, 20 %,
18 %, 43 % and 52 % of a call, for nearly the same declared room (~50 to
~60). An effect whose mean is ~16 % but whose single calls peak at ~45 %
crackles in the first one however it is optimized: there the declared
cost has to keep it out.

## 2. Measure, don't guess

- **A load probe build.** Read TSCL at the start and end of the audio
  call and keep the peak and a running mean per 4,096 calls. Show the
  numbers on the pedal: DrumBox's probe beeps them at Level 0 (peak,
  busiest mean, ctx[3] size, CPU MHz); SongBox's shows them as knob names
  ("A 19/6", "V 28/13", "N 12/1": peak / mean % for the call start, the
  voices and the knob names). Footswitch off resets them.
- Meter separate parts of the call, not only the whole: the cost was
  never where we expected it (SongBox's knob-name code had a 19 % peak;
  MelodyBox's knob names took 28 % of every call, ~80 % of its load).
- To read the numbers over USB instead, write them into a knob field of a
  data-holding effect in the same patch (our Floppy's record row, which a
  USB patch read returns): `src/common/cpuprobe/`. Several effects can
  meter at once, each in its own field; a whole chain's sum of means shows
  how close a patch is to crackling (ours: 82..87 % crackled, ~55 % with
  one effect less played clean).
- Build the probe as a separate variant (`build.py --probe`) so the real
  build stays byte-identical. A probe adds code: check the load limit.
- Peaks scatter: something outside the effect (an OS interrupt) takes
  ~12..15 % of a call now and then and lands in whichever part runs.
  Compare means and repeated runs, and for a peak, save the parts of the
  call with the highest whole (one call's breakdown, plus its song
  position): that is what showed SongBox's note-start peak below.
- At `--opt_for_space=3` cl6x writes how it scheduled each loop into the
  assembly listing (`cl6x ... -k --asm_directory=D`): look for "Loop
  source line", "Disqualified", "live too long", "Did not find schedule",
  "Dynlen" and the achieved ii (cycles per iteration).

## 3. Don't do the same work every call

| Trick | Effect | Status |
|---|---|---|
| **Pre-render instead of synthesizing live:** DrumBox renders each lane's drum once into ctx[3] (int16) and plays the cache × velocity | peak 85 % / mean 60 % → playback ~35 % / ~15 % | works |
| **Spread one-off work over calls with a cycle budget:** render until TSCL shows `DB_RENDER_CYC` (8,000 cycles, ~25 %) used, at most 32 samples | kit change: peak ~135 % (crackle) → ~90 %, no crackle | works |
| SongBox's song packer runs in steps (~1,000 cycles per call, counted from the packer's start, not the call's); its wavetables are built a few rows per call (~2,000 cycles) | no load spike on edits or at start | works |
| Work that only a patch change can make necessary (song checksums, slot scans) only after a patch change or a gap between calls, not every call. Slot scans then every call for a short window (SongBox: its hold and count-in, no bass / keys playing), since the pedal fills the new patch's knob values a few calls late | ~1,000 cycles per call for a 128-bar song | works |
| On an edit, only the steps it needs: the Floppy poll and slot scans only on the calls that load or verify the song, not on every packer step | fewer clicks while a knob turns | works |
| Cache what can't change while running: the firmware fingerprint check once (with an inverted copy to notice an overwritten state), slot marks read once per call | call start A 19/9 → 18/6 | works |
| **Wait for the knob to settle before the work:** DrumBox renders a kit only after the Kit knob has stayed put for 800 calls (~145 ms), so turning through kits costs no render time. SongBox switches its Bass and Chords sounds the same way | kit-turn render stops; no start spike; SongBox: no crackle while turning through sounds | works |
| **One start per call:** a lane's first sample is its own call, and the render loop stops after each lane's sample | no spike at the start of a drum | works (not measured) |
| Knob names: write one name per call, in turn, and only bytes that differ | names N peak 19 → 12 % | works |
| Rewrite knob names only when what they show changes (plus a slow refresh) | N mean 7 → 1 % | works |
| MelodyBox built its 3 knob names (8 characters each) and compared them with the descriptor on every call. Now: only when what they show changes, one knob per call, compared with a copy in the own state, one descriptor character checked every 8 calls (a descriptor reset still gets fixed) | names 28 → 0 % mean; MelodyBox 35 → 4 % mean; a crackling 5-effect patch plays clean | works |
| Knob maxes (descriptor +0x0C): keep the last written value in the state, write on change, check the descriptor in the same slow cycle | no descriptor read per call | works (MelodyBox) |
| Split a periodic poll in two calls (the other slots' info blocks one call, the data storage the next) and poll less often once loaded (every 1,024 calls, every 256 until loaded and settled) | MelodyBox storage peak 31..37 → 17..28 % | works |
| A check pass over a big cache in slices (`DB_CHECK_N` samples per call), fast only right after a patch switch | | works |
| Skip work that has no audible result: muted lanes, empty lanes, the bands a drum doesn't use | | works (but see section 7) |

A debug probe that scanned 256 RAM words plus a whole watch list in one
call (~33,000 cycles) crackled on its own: spread long loops over calls.

## 4. Fast inner loops at `--opt_for_space=3`

cl6x at `-ms3` overlaps loop iterations (software pipelining) **only
through SPLOOP**, and only when:

- the chain carried from one iteration to the next is short (~8 cycles
  worked, ~16 was refused: "loop carried dependency bound too large");
- one iteration's dynamic length is ≤ 48 cycles ("Dynlen of 53 > 48");
- no value lives longer than one iteration interval ("live too long").

Without pipelining a loop runs each sample end to end (the rock organ's
table loop: ~159 cycles per sample unpipelined, ~36 pipelined).
What made SongBox's instrument loops pipeline:

| Trick | Why |
|---|---|
| **Process a voice per run of samples** (`ss_run`: the 8-sample piece between two sequencer events), not one sample of every voice per loop | the per-sample work becomes a plain loop; voice fields stay in registers |
| Copy the voice into a local struct before the loop and back after | registers instead of a load and store of every field per sample |
| No `?:` / `if` in the loop: cl6x at -ms3 turned every `?:` into a branch | branch-free code pipelines |
| **Integer phases:** `uint32`, 2^32 = one cycle, wrap for free | no float compare-and-subtract in the carried chain |
| Envelopes as one multiply-add: `env = env * (rel + k * (1 - att - rel)) + k * att` (k = gate) | one short carried chain instead of an attack / release branch |
| **Split the sample into short loops** through a small scratch buffer: (a) carried state → phases and levels, (b) the table reads, (c) clip, DC blocker, gain | each loop short enough for SPLOOP (ii 9 / 11 / 9) |
| Work that changes slowly once per piece, not per sample (tremolo / LFO gain) | took the epiano loop under the 48-cycle limit |
| Cheap identities: clip `c = \|x+1\| − \|x−1\|`, DC blocker output `(y − lp_old) × gain`, levels pre-multiplied, a shallow sum tree | shorter chains, fewer operations |
| **Wavetables in ctx[3]** built at start from harmonic lists: one table read replaces a sum of sines | rock organ 213 → 159 cycles per sample (table alone) → ~36 with the loops above |

Measured (SongBox voices, peak / mean %):

| Step | Rock organ | Electric piano |
|---|---|---|
| Old player: one sample of every voice per loop, branches | 51 / 38 | 54 / 44 |
| Voice runs, local copy, branch-free | 39 / 25 | 31 / 18 |
| Wavetable + three short pipelined loops | 28 / 13 | 33 / 17 |
| Tremolo once per piece, cheaper clip | | 24 / 10 |

Rock organ per sample: ~213 cycles → ~36 cycles.

## 5. Things that cost size for speed

- Inlining three chord voices into one loop would have cut call overhead
  but cost +2.6 KB for one instrument: over the load limit. Size and
  speed pull against each other at the limits; measure both.
- Rarely-run code moved out of the audio function (to save size) costs
  only a call per use; keep anything per-sample inline.
- SongBox's song packer with its small helpers called instead of inlined:
  ~1,050 B less, but the longest packer step +4 % of a call on the
  worst-case song (128 bars of one chord): the helper in its copy loop
  became ~240 calls. That one stays inline (~770 B less in all).
- Two small caches cost ~150 B and were kept: the start of each run of
  bars with the same rhythm (the random-rhythm lookup walked back over
  the run on every event), and the last value written to each DrumBox
  knob (no rewrite of an unchanged one).

## 6. ctx[3] and patch switches

- ctx[3] (~704 KB per slot) is fast enough for caches and tables: the
  ZDL is copied to RAM at load and `.const` sits in the same memory.
  Only big tables read at random every sample would be slow, from either.
- The pedal lends ctx[3] to other patches' effects: check a cache before
  trusting it (checksum in slices; a TSCL gap > ~50 ms between calls
  means a patch switch) and rebuild it in budgeted steps.

## 7. Keep the cache warm for rare work

- SongBox skipped voices once they had faded out. While they were silent,
  the patch's other effects pushed their wavetable, records and code out
  of the cache, so the call where the next chord started read all of it
  from memory: **the voices cost 35..40 % in that one call (mean 5 %)**,
  and the whole call reached ~60 %.
- Fix: run a faded voice on silently (skip only a part that isn't in the
  kit). Worst call 64 % -> 45 %, the chords-only kit ~60 % -> ~38 %, the
  means unchanged, and 32 B less code.
- Touching a few lines of the tables per call (a manual prefetch) helped
  only half as much (worst call 54 %) and cost ~130 B of code: it can't
  keep the code or every line warm.
- So a skip saves mean CPU but can move the cost into a cold peak. Measure
  the peak call before and after.
- The same holds for code that runs rarely. SongBox's note-event function
  ran once per 16th and was cold every time: **5..7 % of a call at least
  (mean 9..11 %) for a few hundred cycles of work**, always in the call
  where the notes start.
- Fix: a look-ahead. Mid-step, in a call where nothing starts, the next
  step's notes are worked out into a small buffer with a key (bar, step,
  pass, song checksum). The note-start call checks the key and copies the
  buffer into the voices (a key mismatch works them out there, so a wrong
  guess costs time, not notes). Note start 9..11 % -> 1 %; the cold cost
  moved to the mid-step call. It cost ~450 B of code.
- Keep the note-start part small and out of line: inlined into the audio
  function the copy loop cost 384 B there, as a cold helper ~280 B.
- AutoKnob (moves another effect's knob by calling its knob handler) shows
  both sides. Checking the firmware, the target and the knobs on every
  call cost **6 % mean** with nothing to do. Doing that work once every 32
  calls (the handler call rate anyway) cut the mean to **~3 %**, but the
  tick call then read everything cold and its peak rose **34 -> 55 %** on
  a heavy patch. Splitting the tick in two, the checks and the LFO in one
  call and the handler call 16 calls later, brought the peak back to the
  no-work level (**19..37 %**, mean **2.3..2.6 %**). Keep the per-call part
  to the checks that must not wait (patch change, chain rebuild).
- AutoKnob 2 (two LFOs and a knob menu) spreads its cycle of 32 calls
  over five parts: LFO 1, menu, LFO 1's handler call, LFO 2, LFO 2's
  handler call. With the menu sync in LFO 1's call, peaks rose to
  **41..73 %** even with both LFOs off; in its own call (every other
  cycle) they fell to **28..45 %**. Measured per part, the menu still cost
  **24..30 %** with nothing changed (cold code and state). A fast path,
  return at once when every knob column is as last written, cut it to
  **12..17 %**; the overall peak is back to AutoKnob's range (**~23..31 %**,
  mean **2.5..4 %**).

## 8. Shorter chains when a loop doesn't pipeline

From matujuice's
[effects pack](https://github.com/matujuice/zoom-ms-zdl-effects-pack)
(Washout, DJFilter, Takeoff; commit `4f26394`). The numbers are theirs,
from the cl6x schedules, not measured by us. A loop that isn't software
pipelined (section 4) costs about its longest chain of dependent
operations per sample, so the same maths regrouped runs faster. Their
output stayed within −126 dB of the old code.

| Trick | Their result |
|---|---|
| **Work out the part that needs only the filter memories before the input arrives**, so the input reaches the output in one multiply-add: state-variable filter `k1 = a1·m1 − a2·m2`, `k2 = m2 + a2·m1 − a3·m2`, `out = (cb·k1 + cl·k2) + cG·x` with `cG = co + cb·a2 + cl·a3` once per block. A second filter in series no longer waits for the first one's whole sum | 62 → 44 cycles per sample |
| All-pass `d − g·(v + g·d)` written as `(1 − g²)·d − g·v` | one multiply fewer in the chain |
| Crossfade `d + e·(dg·d + wg·w − d)` as two gains that ramp: `d + (ga·d + gb·w)`, `ga += dga`, `gb += dgb` per sample. Still exactly dry when wet = dry | 46 → 37 cycles per sample |
| A filter update regrouped around a per-block constant (`c2 = 1 − f·(f + d)`): three multiplies side by side, not six in a row | 53 → 41 cycles per sample |
| Ring buffer reads: check once per call whether all 8 reads stay inside the ring, then read with a plain pointer; a wrapping loop only for the rare call at the end. Stores need no wrap when the write position and ring length are multiples of 8 | no wrap test per sample |
| Independent per-sample work (soft clips) in its own loop unrolled ×2; the sample-to-sample filters in another | two samples side by side |

Unrolling costs size: an unrolled 14-word loop grew their looper from
31,394 to 32,610 B, past what loads on the pedal, so it was rolled back
for that effect only. Measure both (section 5).

## 9. A chain of effects that play together

A five-effect patch (SongBox | SndBank | MelodyBox | SndBank | DrumBox:
two sequencers sending notes over our MIDI bus to two sound sources)
crackled although the sum of the effects' **means** had fallen well under
100 %. Crackle comes from single calls: what counts is how much of the
chain's work lands in the **same call**.

- **Meter the worst call, not only the mean.** Our sound source's probe
  keeps, per window of 8,192 calls, the peak and mean of the whole call
  and of each voice group, and the parts of the window's worst call
  (MIDI / voice 1 / voices 2-4 / the rest) plus how many notes started in
  it. That showed the worst call was a chord change (4 note-ons): reading
  the MIDI messages 13-18 % + the first voice, cold, 17-23 % + the chord
  voices 8 % = 42-51 % of a call in one effect.
- **Effects on one clock start their work in the same call.** Both
  sequencers send on the beat, both sound sources start their voices in
  the call the notes arrive in, and the drum machine starts its drums
  there too. A receiver now reads new MIDI messages 1 or 2 calls after
  they arrive (by its slot: slot 2 one call, slot 4 two), so its note
  starts leave the senders' beat call and the two sound sources never
  start in the same call (notes up to 0.36 ms late). Per-effect meters
  can't show this; it needs the ear or a whole-chain meter.
- **Keep voices warm** (section 7) held here too: running a faded voice
  on silently instead of skipping it cut the chord-change call from
  42-51 % to ~35 %, but the stopped cost rose from 5 % to 16 %. In this
  chain that was the wrong trade (see the chain meter below): it went
  back to skipping silent voices.
- **Split periodic work over calls:** the sound source's look every 64
  calls (publish its sound list, check its locked knobs) peaked at
  17-27 %. Sound list and lock on two calls 32 calls apart, and the
  firmware fingerprint check once per state (an inverted copy notices an
  overwritten state) instead of at every look: 1-7 %.
- **Scan one slot per call.** Looking at the other slots' memory (our MIDI
  bus receiver's port scan, the sequencers' walk over the other effects'
  info blocks) reads cold memory from five other areas; all in one call it
  showed up as a 16-23 % MIDI part with no notes at all. Now one slot per
  call (bus: a slot every 3 calls; info blocks: on the calls in a row
  before the poll), each slot's result updated in place.
- Cheap mean cuts: skip clearing and adding the output while no voice
  runs (~1 % per effect, stopped); polling the MIDI input every second
  call (~0.5-1 %) was dropped again for the fixed note-start delay above.

**A chain meter settled it.** Every effect writes the time-stamp counter
at the start of its call into a shared spot (spare words of the first
effect's MIDI bus port), the last effect writes its end, and one effect
with room to spare keeps the whole chain's time per call: mean, peak,
calls over 90 / 100 %, each slot's share, and the period between chain
starts (`src/common/cpuprobe/chainmeter.h`). The five-effect patch ran
**84 % of a call on average**, with 7-12 % of calls over 100 %; the
shortest period was exactly one call (32,653 cycles at 180 MHz) and the
longest ~1.75: calls started late and caught up. So the mean had to come
down, not only the peaks.

| Step | Chain mean | Calls >= 100 % (of 8,192) |
|---|---|---|
| Start (two sound sources, warm voices) | 84 % | 600-1,000 |
| Silent voices skipped again; drum players voice by voice (each voice's fields in registers over the 8 samples instead of loads and stores per sample: 24 -> 17 %) | 72-83 % | 300-750 |
| Knob maxes checked every 8th call; drum cache check 64 instead of 256 samples per call | 71-76 % | 149-232 |
| **One sound source for both sequencers** (a Floppy holds the song instead) | 51-55 % | 0 |
| Channels per sender + a shared voice pool (less code) | 47-50 % | 0 |

- **Every effect in a chain costs the OS ~3 % of a call** besides its own
  work (a sound source stopped: ~4 % in the chain, ~1 % by its own meter).
  One effect fewer often beats any optimization of the effects: one
  sound source playing several senders (by MIDI channel, like a
  multi-channel synth) cut the chain by ~20 %.
- An overloaded chain also starved the pedal's USB: the pedal stopped
  answering SysEx three times in an afternoon. End a measuring run on a
  patch with stock effects only.

## 10. A game with a live screen (ZoomTris)

Measured offline with the C674x emulator bench (`c6xzdl`, L1 emptied before every call), from
47.9 % of a call (worst call 244 %) to 18.7 % (worst 55 %):

- **The cost was in loops that cl6x could not pipeline** ("contains control code"): a 138-step pitch
  search that ran a reciprocal at every step (35 % of a call). Refining only at local minima, ending
  at the first match and skipping the search under the gate gave 9 %, same output.
- **Branch-free sound loop** (`x -= (float)(x >= 1.0f)`, blep terms picked by 0 / 1, one check pass for
  the clip): 6.3 -> 3.2 %, bit-identical. Branches cost their delay slots even when not taken.
- **Draw only what changed:** the frame keeps its pixels, so a screen of boxes, numbers and a board
  redraws one unit a call and only the units whose data changed; an unchanged frame is not drawn,
  encoded or published. The game's own clock replaces the frame loop. A fill that tests its mode per byte
  cost 78 % of a call for two panels, per band 45 %.
- Split any one-off draw (screen entry, title) into units of <= ~50 % of a call.
- Skip the tracker while the picture is hidden and nothing is learned (47 -> 8 %).
- A bench has no OS: anything the OS throttles (here the frame rate) has to be modelled, or the numbers
  are off by 5x. Per-call cycle logs (a TSCL difference written into spare output samples) show which
  call is the worst; means alone hid a 244 % call.

Second round (the whole ZoomTris state: guitar tracker, tune, drums, screen), 48 s emulator bench,
mean of a call 22.6 % -> 17.0 %, worst call unchanged at ~50 %, frames identical:

- **A branch-free loop costs the same silent or not.** The sound loop (8 samples, three voices) ran
  every call although the tune and bass play only once per game (about 12 s). A flag
  `nothing sounds = no blip, no tune or bass note, all drum levels 0` skips the loop and the clip pass
  (Input = Mute writes 16 zeros instead): -3.5 points. The worst call did not move (it is a drawing
  unit, not the sound), so the "skip moves the cost into a cold peak" warning of section 7 did not apply.
- **Search at half rate while a note is held.** The early-exit search cannot be pipelined, so it
  dominates the tracker. While a note is held and no new attack was seen it runs every 2nd call; an
  attack still switches it to every call, so a new pick is read as fast as before. Only a note change
  without an attack (a hammer-on) is read up to one call later.
- **Look up slow OS state every 4th call:** whether the effect is on screen reads ~10 words of the OS
  tables; 0.7 ms of lag in pause / resume is not audible.
- **Locals in a byte-store loop:** a store through a `uint8_t *` may alias any struct field, so an
  encoder that keeps its state in a struct reloads it every byte; copy the state into locals first.

## 11. String models (SndBank's guitars and clavinets)

Offline bench (`c6xzdl`, L1 emptied before every call), four held notes, output equal to the old
code within 3e-6:

| | Before | After |
|---|---|---|
| Clavinets, held | 20.9 % | 14.4 % |
| Other strings, held | 14.7-16.3 % | 12.2-12.9 % |
| Call in which a four-note chord starts, first chord | 62-68 % | 37-41 % |
| The same, next chords | 36-39 % | 18-20 % |

- **Group a filter so that the last output waits for one multiply and one add only.** All-pass
  `eta * (x - y1) + x1` as `(eta * x + x1) - eta * y1`: 13 -> 8 cycles per sample. Two-pole
  `(b0 * d - a2 * y2) - a1 * y1` instead of `b0 * d - a1 * y1 - a2 * y2`: 13 -> 9 with two
  resonances in one loop (half the loops).
- **A clip in the same loop as a filter stops the pipelining** (carried bound 62 cycles). Filter
  loop, clip loop, mix loop through 8 floats of scratch: 8 + 3 + 2 cycles per sample.
- **Delay line in one piece:** the ring's size a multiple of the block, its first block repeated
  behind its end. Every block is read and written with a plain pointer, in place: no wrap test, no
  copy to scratch and back.
- **One note start per call:** after a note on the receiver stops reading; the rest of a chord
  follows in the next calls (0.18 ms per note).
- A sine over less than half a cycle needs no `_fabsf`: that brought its loop under the 48-cycle limit.

## 12. A sound source under strummed chords (SndBank)

Same bench, a bass and a three-note chord struck again and again (5 strums, a gap between them):

| | Before | After |
|---|---|---|
| Mean, organs / e-pianos / synths | 12.4-15.9 % | 11.1-13.6 % |
| Mean, long-ringing mallets | 17.4-17.6 % | 13.4-13.7 % |
| Mean, string sounds | 13.5-17.0 % | 12.9-14.5 % |
| Calls in which notes start (not the very first), strings | 26-30 % | 22-24 % |

- **Measure the playing, not only a held chord.** Each strum took new voices while the last ones still
  rang: up to 8 voices for a 4-note part. A note now goes back to the voice that played it last.
- **A voice struck again while it rings must not jump.** Wavetable voice: work out the ramp's start
  levels before the new note resets the envelopes, and leave the second read's phase alone. String:
  keep the delay line and add the new pluck to it.
- Compiling for speed (`--opt_for_space=1`, was 3) gave ~1.2 points for ~400 B with identical output: an effect
  far below the load limit has no reason to be built for size. Check for `DINT` / `RINT` again after
  such a change: a small `while (note >= 12)` loop got them (now a multiply and a shift).
- Skip a sine for an LFO whose depth is 0.

## 13. A neural network (Vampire's NAM captures)

`src/vampire/a2net.h`: 23 layers, 1,871 weights, in cycles per 8-sample call from an emulator bench:

| Step | Cycles at 44.1 kHz |
|---|---|
| First kernel, usual flags | 48,100 |
| Same, with `--fp_mode=strict --fp_reassoc=off` | 22,400 |
| Own kernel, same flags | 17,970 |

- **Try `--fp_mode=strict --fp_reassoc=off` when a loop of float sums doesn't pipeline.** Without them the
  compiler reorders the sums, and the network's main loops didn't pipeline.
- **Starting a loop costs as much as several samples.** So a block is the samples of two calls, and each call
  runs half of the layers: longer loops, half as many starts, for a delay of 16 samples.
- Three filter taps per pass, weights in registers: 27 multiplications in 14 cycles, short enough for the loop
  buffer, so no `DINT` / `RINT`. All six taps in one loop found no schedule.
- A layer writes straight into the next one's ring, and the slots behind a ring's end repeat its start: no copy,
  no wrap test.
- **The place in memory counts.** With the weights in another place the same code took 85 % instead of 70 % on
  the B1Xon, probably the cache. Vampire now copies the active capture to one fixed place. Cycle counts alone
  don't tell why: look at the cache misses too (section 14).
- The gain in a full run (emulated MS-70CDR) was 14 %, not the bench's 21 %. Measure on the pedal.

## 14. A cabinet FIR in 16 bit, and the L2 cache (Vampire)

The cycles are from the emulator bench (`c6xzdl`, whole effect, per 8-sample call); pedal numbers are marked.

| FIR length | Float | 16 bit |
|---|---|---|
| 512 | 5,027 | 2,919 |
| 1,024 | 8,412 | 4,061 |
| 2,048 | 15,090 | 6,312 |
| 4,096 | 28,372 | 10,848 |

- **16-bit dot products for long FIRs.** `_ddotpl2` does four 16-bit multiplications, two of them fit in a cycle: 8
  instead of 2 with floats. The loop takes 5 cycles for 4 taps x 8 samples. No `DINT` / `RINT`.
- **Sections of 128 taps, each with its own scale.** The quiet end keeps its precision, and with the sum of a
  section's values limited, its 32-bit sums can't overflow. Error 77-80 dB below a loud signal.
- **16 bits are too coarse for quiet input.** With room up to 4.0 a step is -78 dBFS: quiet notes and the end of
  fading ones got a robotic noise, although loud test signals looked perfect. Fix: write the input twice, the
  second copy 64 times finer (it clips earlier), and let each section read the fine copy unless it clipped in its
  part. The filter still runs once (+80 cycles alone, +220 to +580 beside the capture); error at a -70 dBFS tone 83
  instead of 18 dB below it. Three copies cost more and sounded no better. Test with quiet and fading sounds too.
- **Double-word alignment is your job.** `_amem8` on a table at a wrong address gives no error, it reads
  shifted samples: two of each 128 were wrong. Check the places at compile time (`offsetof(...) & 7`).
- **Large tables can push each other out of the L2 cache.** An address fits only in a few places of it. Beside the
  capture (about 96 KB in use) the cabinet was slower than alone; only the distance between their tables mattered:

| Layout, capture + 1,024 taps | Cycles | L2 misses per call |
|---|---|---|
| Tables one after the other | 21,859 | 8.1 |
| Same, 8 KB unused in between | 20,896 | 3.1 |
| Same, 16 KB unused | 21,079 | 4.1 |
| Input buffer 4 KB instead of 16 KB, no gap | 21,050 | 5.7 |

- A miss costs about 164 cycles there. The output is bit-identical in both layouts, and the gap costs RAM only.
- **On a B1Xon the 8 KB gap saves more than the bench says**: capture at 44.1 kHz + 1,024 taps, mean load 94 % ->
  86 % (bench: 3 points). At 33 / 44 kHz it was 6-9 points, at 22 kHz 1-2.
- **The best distance there was 16 KB (80 %), not the bench's 8 KB.** The load repeats every 32 KB in both, so
  0-32 KB is all there is to try. Quick way: a test build that reads the distance from a knob.
- **So: a build got slower without a reason? Compare the L2 misses** the bench prints, then try a few distances.
  Other effects in the patch use the same cache: confirm a layout on the pedal.
