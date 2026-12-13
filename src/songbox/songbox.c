/*
 * SongBox -- chord song sequencer: bass and chords play a song edited on
 * the pedal, DrumBox in the same patch follows it, MelodyBox follows its
 * clock (SS_CK_SYNC).
 *
 * Knobs: page 1 the song menu Bar / Chord / Rhthm (Rhythm). Knobs 4-9
 * hold the settings (set on MENU): Rhy1..3 (the
 * pattern each rhythm plays, one of patterns/patterns.json, or Randm: a
 * pattern picked per run of bars with that rhythm, again on every pass),
 * Tempo
 * (Pedal, 40..250 BPM), Bass and Keys (a sound of the sound source and its
 * level, value = sound * 20 + level, shown "OJ:70": 00 = off .. 95, 50 =
 * x1; drums follow at every level; at most SS_NSND sounds: the Rhythm knob
 * is a store knob, read from its patch column, so its max isn't bound by a
 * range law). They are storage knobs: names and texts "Data",
 * locked as MelodyBox's: a turn is undone by the edit handler
 * (Ss_LockEdit) from a shadow; a record value that differs from the
 * shadow and was the same at the previous look (SS_LLOOK calls apart) is
 * another writer's and goes into the shadow; the shadow is first taken
 * SS_LWAIT looks after a fresh state or a slot change, until then turns
 * pass. The settings live in memory (sv[], set by a load and on MENU); a
 * change is saved as an edit (packed and written again).
 * Knobs 4-9 (fields 8, 8, 8, 8, 27, 8 bits): Rhy1, Rhy2, Rhy3, Tempo,
 * knob 8 = Bass | Keys << 9 | SS_OWN_U | the song's bits 0..7 << 19, knob
 * 9 its bits 8..15. While no bar uses rhythm 2 or 3 (SS_OWN_U clear),
 * knobs 5 / 6 hold its bits 16..31 instead (Rhy2 / Rhy3 then in memory
 * only, the defaults after a load). These 32 / 16 bits are the song's part
 * 0 (key + 9 / 4 tokens, songpack.h n0, SS_N0); the storage after SongBox
 * holds parts 1... All zeros: an empty song. Without storage the song
 * must fit part 0.
 *
 * Sound: the bass (MIDI channel 3) and the chords (channel 4, three notes)
 * go over the MIDI bus (src/common/midibus/midibus.h) to the sound source
 * playing them (SndBank anywhere in the chain: it plays every sender),
 * while its live info block (src/common/fxinfo/fxinfo.h) lists the
 * channel; Bass / Keys go to it as Program
 * Change (sound) + CC 7 (level) at a change and again after every look.
 * Without one a part plays on SongBox's own simple voices (a sawtooth
 * through a one-pole low-pass, as MelodyBox's; only the level is used,
 * names "Saw"). Bass / Keys show the sound source's names (its fxinfo
 * sound list). Played while the footswitch is on (in a loop), added to
 * the guitar. The 16ths swing like the DrumBox beat of the pattern.
 *
 * The song (up to 128 bars, chord + rhythm each) is kept in RAM and saved
 * as one packed token stream (songpack.h, zmenu.h stream mode): its start
 * in knobs 4-9 (see above), the rest in the storage after SongBox: every
 * live info block with a DATA item at the
 * Floppy widths, nothing kept (Floppy, SndBank), in the owner range (the
 * slots after SongBox up to the next storage user = a live block with a
 * USER item, wrapping; SongBox publishes one). Up to 4 storage copies hold
 * a longer stream: 106 bits + 102 per extra copy; zmenu finds them as
 * parts 1..4 (ZM_S_FX: the first non-empty unmarked copy is part 1, the
 * others get markers). The info blocks are looked at every SS_LOOK calls
 * (the look before a poll one call earlier); after a patch change or a gap
 * none counts until seen live again. Every edit
 * changes the candidate list `cand` and (re)starts the packer, which runs a
 * few steps per audio call (TSCL budget). When it finishes: fits and
 * decodes back to `cand` -> committed (`bars`) and written (knobs 4-9 and
 * the storage);
 * not saved (doesn't fit; never decoded back to `cand` in 3 tries; or the
 * song needs a Floppy that is missing: its stream stops inside an event, or
 * at the end of the parts present while a later part is there) -> the edit
 * plays from RAM and can be edited on, and the page 1 knob names blink
 * "Can't" "save:" "FULL!" ("Err", "Flop?") until an edit is saved again;
 * storage added meanwhile (same patch) gets the song instead of a load.
 *
 * Bar: 0 = "MENU", 1..128 bars, then "STATUS"; the song's bars and the one
 * after its end (while the free bits can still hold a bar, 3 bits) can be
 * edited, STATUS follows
 * the last of them; Bar doesn't go past STATUS
 * (turned further, it jumps back). Rhythm shows "Rhy1".."Rhy3". On MENU Chord
 * picks an option and Rhythm shows its value; the three knob names spell the
 * option's question: OCTAVE ("Shift chords by:") -1 / 0 / +1 (the chords one octave down / up), CH/BAR ("Chord
 * per bar:") 1 / 2 / 4 (a song bar is 16 / 8 / 4 sixteenths; the rhythm
 * patterns and DrumBox still run in whole bars, a song ending inside one
 * rests up to its end; OCTAVE and CH/BAR are saved with the song, 3 bits,
 * 6 for -1 or +1 with BEAT), RHY1..RHY3, TEMPO, BASS, KEYS (the settings
 * saved in knobs 4-9: Rhythm turns the value, saved as an edit), TRIM NO / YES (YES counts down 5 s, "YES 5" .. "YES 1", then
 * removes the first END and every bar after it and shows DONE; NO or leaving
 * MENU stops it; the knob's third position snaps back to YES), CLEAR NO / YES
 * (the same, then empties the song). STATUS (read only): the first knob
 * name the playing bar "B:012"; the second and third names are the
 * playing chord after 2 spaces ("  A#m") and, after an arrow (font glyph
 * 0x1C), the next chord.
 * The values: "INFO", then (taking turns, ~1.5 s each) "Free:" "51" (bits
 * left; a song that doesn't fit: the shortfall with a minus, "-12") and
 * "Used:" "55" (the song's bits), both "Pack" while packing.
 * Chord: END, 24 chords (sharp names), Drums (bass and keys silent, the
 * drums play the bar's rhythm), Rest (silent). END on a bar of the song marks
 * the end: the song plays and is saved up to the first END; the END and the
 * bars after it stay only in memory (lost on a reload) until MENU TRIM
 * removes them, or until the END is turned back into a chord. The bar after
 * the end sits on END / "---"; a Chord turn there adds a bar with that
 * chord, a Rhythm turn a copy of the last bar with that rhythm.
 *
 * Code size: the linker calls .audio at its start, so every helper is
 * inlined; the big ones (packer start / step, unpacker, field jumps) have one
 * call site each, driven by request fields (sreq, lreq / vreq, jreq).
 */

#include <stdint.h>
#include <c6x.h>                        /* TSCL */

#define ZM_STREAM 1
#define ZM_DESC _Fx_SFX_SongBox_Desc
#define ZM_MAGIC 0x53505232u            /* 'SPR2' */
#define ZM_FLOPPY_FXID 530u
#define ZM_S_SELF ((7u << 24) | 521u)  /* own record word (= SS_ID): zm_s_poll touches no Floppy while being replaced */
#define ZM_S_FX 1                       /* storage and storage users from fxinfo (ss_slist sets the masks) */
/* Code that runs rarely (loads, packing, edits, knob reads): one copy in
 * .text, called from the audio function, instead of inlined into it (the
 * linker resolves the calls; their loops stay interruptible). */
#define SS_DO_PRAGMA(x) _Pragma(#x)
#define SS_EXPAND_PRAGMA(x) SS_DO_PRAGMA(x)
#define SS_COLD(f) SS_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(f)) SS_EXPAND_PRAGMA(CODE_SECTION(f, ".text")) SS_EXPAND_PRAGMA(FUNC_INTERRUPT_THRESHOLD(f, 1))
#define ZM_COLD(f) SS_COLD(f)
#define SP_COLD(f) SS_COLD(f)
#include "zmenu.h"
#ifdef CH_STAMP
#include "chainmeter.h"                 /* chain meter stamp, probe builds only */
#endif
#ifdef CP_FIELD
#include "cpuprobe.h"                   /* load meter, probe builds only */
#endif
#include "songpack.h"
#include "songbox_sound.h"              /* patterns + note steps, from proto.py */
#include "songbox_drums.h"              /* per style: DrumBox beat, fills; swing amounts */
/* the own port / info header: the area's end (checked at the entry) */
#define SS_AREA_END(d) (*(const volatile uint32_t *)(uintptr_t)((d) + 4u) & ~7u)
#define MB_OWN_PORT(d) (SS_AREA_END(d) - MB_PORT)
#define MB_MSG_CALLED                   /* mb_out_msg: one called copy */
#define FI_OWN_HDR(d)  (SS_AREA_END(d) - FI_TOP - FI_HDR)
#include "midibus.h"                    /* MIDI out: notes, Program Change, CC 7 */
#include "fxinfo.h"                     /* sound source, storage, storage users; own USER item */

/* DrumBox control (any known OS, MS pedals untested; DrumBox's follow mode,
 * ../drumbox/drumbox.c): DrumBox (SFX + 520) in
 * another slot gets its knobs written into its state[31] table row only (the
 * patch record keeps the user's values; DrumBox's follow mode copies changed
 * columns into its params[]). Stopped: LenA "Song-" (= Skip), LenB Skip.
 * Playing: Tempo, LenB Skip, LenA "Song" (= 1 bar), BeatA / FillA of the current bar, from step
 * SS_DB_AHEAD on those of the next bar (DrumBox reads them at its bar line). */
#define SS_DB_ID    ((7u << 24) | 520u)
#define SS_ID       ((7u << 24) | 521u)  /* SongBox's own record word (a second copy, ss_second) */
#define SS_DB_AHEAD 12u
#define SS_DB_BEATA 0u                  /* DrumBox knob indices, 0-based */
#define SS_DB_FILLA 1u
#define SS_DB_LENA  2u
#define SS_DB_LENB  5u
#define SS_DB_READY 0x4000u             /* DrumBox's Tempo word: kit rendered and checked (DB_SYNC_READY) */
#define SS_DB_WAIT  32768u              /* calls a start waits for it at most (~6 s; an older DrumBox) */
#define SS_DB_TEMPO 6u                 /* as SongBox's Tempo: 0 = Pedal, BPM = 39 + value */
#define SS_DB_NONE  0xFFFFu
#define SS_DB_SONG_ON  90u              /* LenA markers (DrumBox DB_SONG_ON / _OFF): */
#define SS_DB_SONG_OFF 91u              /* 1 bar / Skip, shown "Song" / "Song-" */
#define SS_DB_SONG_CNT 92u              /* 1 bar played as count bars (hat quarters) */
#define SS_COUNT_BARS  2u              /* count-in after a patch change, with DrumBox */

/* The clock MelodyBox follows (melodybox.c MB_SB_*): our own knob 7 word in
 * the table row, above the knob's 8-bit field (stream bits; the patch
 * record, and so a save, keeps the field alone; a turn writes the plain
 * value, the bits come back at the next call). SS_CK_SYNC while we have a
 * song (RAM or Floppy; then we lead, footswitch off = stopped; empty:
 * MelodyBox leads), SS_CK_PLAY while it plays (not in the count-in), the
 * 16th of the drum bar, the drum bar counted from the song's bar 1 (back to
 * 0 at the wrap) and our Tempo (0 = Pedal). */
#define SS_CK_SYNC  0x100u
#define SS_CK_PLAY  0x200u
#define SS_CK_SSH   10u                 /* 4 bits */
#define SS_CK_BSH   14u                 /* 7 bits */
#define SS_CK_TSH   21u                 /* 8 bits */

#define SS_AUDIO_FUNC Fx_SFX_SongBox
ZM_EXPAND_PRAGMA(CODE_SECTION(SS_AUDIO_FUNC, ".audio"))
ZM_EXPAND_PRAGMA(FUNC_INTERRUPT_THRESHOLD(SS_AUDIO_FUNC, 1))

#define SS_MAGIC     0x53535632u       /* "SSV2"; bump on a state layout change */
/* Patch change (a gap between audio calls, as DrumBox's DB_AWAY_CYC): the
 * song starts again at bar 1 after SS_AWAY_HOLD calls of silence, which also
 * gives DrumBox time for its cache check (else beat 1 would be dropped). */
#define SS_AWAY_CYC  9000000u           /* TSCL cycles, ~50 ms */
#define SS_AWAY_HOLD 768u               /* calls, ~140 ms (two info block looks: the sound list is known by then) */
/* The current patch number: zmenu's zm_fws[].patch (G1on: 0..99, B14 + 220;
 * MS-70CDR 2.10: 0..49, B14 + 324, stored before the patch apply, as
 * midistomp's CUR_PATCH; MS-50G 3.10 / MS-60B 2.10: B14 + 332; MS untested).
 * A patch change between two patches that both hold this effect leaves no
 * gap between calls, so it is detected by this number. */
#define SS_CYC       1000u              /* packer TSCL cycles per call (~3 %; from its start, at least one step) */
#define SS_MAX_STEPS 8u                 /* also the limit when TSCL is stopped */

#define SS_K_BAR    0u                  /* knob indices, 0-based */
#define SS_K_CHORD  1u
#define SS_K_RHYTHM 2u
#define SS_K_RHY1   3u                  /* Rhy1..3 = knobs 3..5 */
#define SS_K_TEMPO  6u
#define SS_TEMPO_MAX 211u               /* 0 = Pedal, BPM = 39 + value (build.py's Tempo max) */
/* Pedal tempo (ss_pedal_bpm): the G1on family's global BPM int (settings
 * menu, rhythm, looper) */
#define SS_G1_BPM   0x1181BB2Cu
#define SS_K_BASS   7u                  /* Bass, Keys: 9 bits = sound code | volume << 6 (sound code 0 = None, 1.. = the list's */
#define SS_K_KEYS   8u                  /* sounds; volume 3 bits, or with a list of more than 63 sounds code 7 bits, volume 2) */
#define SS_POLL_CALLS 4096u             /* calls (~0.74 s) between slot / Floppy polls (a power of 2) */
#define SS_CLR_SEC  5513u               /* audio calls per second (44100 / 8) */
#define SS_CLR_CALLS (5u * SS_CLR_SEC)  /* Clear: "YES 5" .. "YES 1", then cleared */

/* One voice: a note's step and gate (in 16ths, counts down); the own
 * voice's level, its target, low-pass and phase. */
#define SS_VB 3u                        /* vk[SS_VB] = the bass voice */
#define SS_CH0 2u                       /* MIDI bus channels: c 0 / 1 (bass / keys) = channel 3 / 4 (MelodyBox: 1, 2);
                                         * bch: the source's CHANNELS item >> SS_CH0 */
typedef struct {
    float inc, env, tgt, lp, gate;
    uint32_t ip;                        /* phase (2^32 = a cycle) */
} SsVoice;
#define SS_BLK      8u                  /* samples per call */
#define SS_NSND     127u                /* sounds of a sound list kept: the 7-bit code field's largest value (0 = None) */
/* Bass / Keys in RAM: the sound code (sv[4], sv[5]: 0 = None, 1.. = the list's sounds) and the volume step u
 * (sv[6], sv[7]: 0..7 = shown 13 25 38 50 63 75 88 100), on the 20 scale 2 5 7 10 12 14 17 19 */
#define SS_LV20(u) ((((u) + 1u) * 19u + 4u) >> 3)
#define SS_V_ATT    0.25f               /* own voices: attack, env += (tgt - env) SS_V_ATT per call */
#define SS_V_FALL   0.9998f             /* held note: tgt *= SS_V_FALL per call (~0.9 s) */
#define SS_V_REL    0.97f               /* note off: env *= SS_V_REL per call (~6 ms) */
#define SS_V_LP     0.25f               /* low-pass: lp += (saw - lp) SS_V_LP (~1.7 kHz) */
#define SS_V_GAIN   0.06f               /* at level 10 (x1), as MelodyBox's own voice */
#define SS_VEL      100u                /* note on velocity */
/* After a patch change (SS_AWAY_HOLD calls) the knobs are the patch's, not ours: ss_edit follows them without edits and ss_jump waits
 * (hold): our state (option, Bar, settings) is still the old patch's until the load, and a jump now would write it into the patch
 * the OS is still filling and its saved copy: the patch shows EDITED. The request stays; the load asks for the jump again. */
#define SS_LOOK     256u                /* calls between info block looks (fxinfo FI_LOOK), a power of 2 */
#define SS_PUB      64u                 /* calls between own info block publishes (<= fxinfo FI_PUB) */
#define SS_NSLOT    6u                  /* slots looked at */
#define SS_INSTR_NAMES_INIT "Saw\0" "None"   /* Bass / Keys without a sound list: the own voice; None */
#define SS_CH_END   0u                  /* Chord knob: END, 1..24 = chord + 1, Drums, Rest (last) */
#define SS_CH_DRUMS 25u
#define SS_CH_REST  26u
#define SS_B_END    25u                 /* END bar in cand / bars (never packed); SP_DRUMS 26 */

#define SS_NOPT     12u                 /* MENU options (0..CH/BAR: values in ms[]): */
/* shown in the order TEMPO, BASS, BVOL, KEYS, KVOL, RHY1..3, OCTAVE, CH/BAR, TRIM,
 * CLEAR (SS_S_WORD's option names are in that order = the Chord knob's value v):
 * Chord value v < 8 -> option nibble v of SS_OPT_BY_V, v 8, 9 -> option v - 8,
 * else v; option o < 8 -> value nibble o of SS_V_BY_OPT, o 8, 9 -> 2 * o - 14,
 * else o */
#define SS_OPT_BY_V 0x43297865u
#define SS_V_BY_OPT 0x31076598u
#define SS_OPT_OCT  0u                  /* "Octave": the chords -1 / 0 / +1 octave (saved) */
#define SS_OPT_CPB  1u                  /* "Chord per bar": 1 / 2 / 4, a song bar 16 / 8 / 4 steps (saved) */
#define SS_OPT_SET  2u                  /* 2..9: Rhy1..3, Tempo, Bass, Keys (sound codes), Bass, Keys volume = sv[o - 2] */
#define SS_NSET     6u
#define SS_OPT_TRIM 10u                 /* "Trim": Rhythm NO / YES removes the first END and after */
#define SS_OPT_CLEAR 11u                /* "Clear": NO / YES empties the song */
#define SS_SCOL     5u                  /* storage knobs 4-9: patch columns 5..10 */
#define SS_LLOOK    64u                 /* calls between lock looks (~12 ms) */
#define SS_OWN_U    (1u << 18)          /* knob 8: Rhy2 / Rhy3 in knobs 5 / 6 (a bar uses one) */
#define SS_OWN_SH   19u                 /* knob 8: song bits 0..7 */
/* part 0's tokens: 32 bits = key + 9 tokens, 16 with SS_OWN_U = key + 4 */
#define SS_N0(u)    ((u) ? 4u : 9u)
#define SS_LWAIT    16u                 /* looks before the shadow is taken (~190 ms) */

/* All texts in one pool of NUL-terminated strings (ss_strs, string i =
 * ss_str(k, i)), <= 7 characters each:
 * - SS_S_KNOB: page 1 knob names Bar, Chord, Rhthm, then on MENU the
 *   names of knobs 1, 2, 3 per option, one word per knob (the OS centres
 *   each name over its knob, so words split across knobs don't join).
 *   STATUS builds its names at run time.
 * - SS_S_WORD: knob texts: MENU options 0..SS_NOPT - 1 (Chord knob on
 *   MENU), the fixed knob texts and STATUS's texts.
 * - SS_S_CHORD: chord names by bar code >> 1: roots 0..11, Rest 12,
 *   Drums 13.
 * - SS_S_INSTR: "Saw" (Bass / Keys without a sound list). */
#define SS_S_KNOB   0u
#define SS_S_WORD   (3u * (SS_NOPT + 1u))  /* string counts (ss_str), not bytes */
#define SS_S_CHORD  (SS_S_WORD + SS_NWORDS)
#define SS_S_INSTR  (SS_S_CHORD + 14u)
#define SS_KNOB_NAMES_INIT \
    "Bar\0"    "Chord\0"  "Rhthm\0" \
    "Shift\0"  "keys\0"   "by:\0" \
    "Chord\0"  "per\0"    "bar:\0" \
    "Rhy1\0"   "plays\0"  "beat:\0" \
    "Rhy2\0"   "plays\0"  "beat:\0" \
    "Rhy3\0"   "plays\0"  "beat:\0" \
    "Song\0"   "tempo\0"  "is:\0" \
    "Bass\0"   "sound\0"  "is:\0" \
    "Keys\0"   "sound\0"  "is:\0" \
    "Bass\0"   "level\0"  "is:\0" \
    "Keys\0"   "level\0"  "is:\0" \
    "Trim\0"  "after\0"  "END?\0" \
    "Clear\0"  "the\0"    "song?\0"

/* Knob texts (SS_S_WORD + SS_W_*) */
#define SS_W_MENU   (SS_NOPT + 0u)
#define SS_W_DASH3  (SS_NOPT + 1u)
#define SS_W_END    (SS_NOPT + 2u)
#define SS_W_FULL   (SS_NOPT + 3u)      /* "FULL!", "Flop?", "Err": the third word of "Can't" "save:" (SS_W_FULL - 1 + unsv) */
#define SS_W_OPTV   (SS_NOPT + 6u)      /* 3 values each for OCTAVE, CH/BAR */
#define SS_W_NO     (SS_NOPT + 12u)
#define SS_W_YES    (SS_NOPT + 13u)
#define SS_W_PACK   (SS_NOPT + 14u)
#define SS_W_DONE   (SS_NOPT + 15u)
#define SS_W_INFO   (SS_NOPT + 16u)
#define SS_W_FREE   (SS_NOPT + 17u)     /* "Free:" (the Floppies' bits left) */
#define SS_W_USED   (SS_NOPT + 18u)     /* "Used:" (the song's bits) */
#define SS_W_PEDAL  (SS_NOPT + 19u)     /* Tempo 0 */
#define SS_W_CANT   (SS_NOPT + 20u)     /* "Can't" "save:" (an unsaved song: the knob names blink) */
#define SS_W_BAR    (SS_NOPT + 22u)     /* "B:" (STATUS: the playing bar) */
#define SS_W_NONE   (SS_NOPT + 23u)     /* "" (STATUS: a number only) */
#define SS_NWORDS   (SS_NOPT + 24u)
#define SS_WORDS_INIT \
    "TEMPO\0" "BASS\0" "B.VOL\0" "KEYS\0" "K.VOL\0" "RHY1\0" "RHY2\0" "RHY3\0" "OCTAVE\0" "CH/BAR\0" "TRIM\0" "CLEAR\0" \
    "MENU \0" /* space: room for a 6-character option beside it (MS) */ \
    "---\0" "END\0" "FULL!\0" "Flop?\0" "Err\0" \
    "-1\0" "0\0" "+1\0" \
    "1\0" "2\0" "4\0" \
    "NO\0" "YES\0" "Pack\0" \
    "DONE\0" "INFO\0" "Free:\0" "Used:\0" \
    "Pedal\0" \
    "Can't\0" "save:\0" "B:\0" "\0"
#define SS_CHORD_NAMES_INIT \
    "C\0" "C#\0" "D\0" "D#\0" "E\0" "F\0" \
    "F#\0" "G\0" "G#\0" "A\0" "A#\0" "B\0" \
    "Rest\0" "Drums\0"
#define SS_STRS_INIT SS_KNOB_NAMES_INIT SS_WORDS_INIT SS_CHORD_NAMES_INIT SS_INSTR_NAMES_INIT

/* All of SongBox's tables in one struct, so the linker's rela_const_base
 * gives every MVKL / MVKH of them one dynamic symbol (+ the member offset
 * as addend) instead of one per table. The generated headers give the
 * initializers; the old table names stay as aliases. */
typedef struct {
    uint32_t pat_names[SS_NPAT + 1u];
    float swing[4];
    int8_t bass_ofs[SS_NBASS * 2u];
    uint8_t key_ofs[SS_NKEY * 6u];
    uint16_t pat[SS_NPAT * 4u];
    uint8_t pat_notes[SS_NNOTES];
    uint8_t db_style[SS_NPAT * 2u];
    int8_t bdelta[16];
    uint8_t bar2[SS_NBAR2];
    uint8_t omax[SS_NOPT];              /* MENU option's Rhythm max (ss_vmax; 0: Bass / Keys) */
    char strs[sizeof(SS_STRS_INIT)];
} SsConst;
static const SsConst ss_c = {
    SS_PAT_NAMES_INIT,
    SS_SWING_INIT, SS_BASS_OFS_INIT, SS_KEY_OFS_INIT, SS_PAT_INIT, SS_PAT_NOTES_INIT, SS_DB_STYLE_INIT, SS_BDELTA_INIT, SS_BAR2_INIT,
    { 2u, 2u, SS_NPAT, SS_NPAT, SS_NPAT, SS_TEMPO_MAX, 0u, 0u, 7u, 7u, 1u, 1u },
    SS_STRS_INIT
};
/* The own info block's record (fxinfo.h): a storage user. */
static const uint32_t ss_info[1] = { FI_ITEM(FI_USER, 0u, 0u) };
/* SS_K: the tables' base. In the player code st->k (set each call): a load
 * from the state instead of an MVKL / MVKH pair with two .rela.dyn entries
 * per use; &ss_c where no state is at hand (the engine). */
#define SS_K (&ss_c)
#define ss_swing_amt   (SS_K->swing)
#define ss_bass_ofs    (SS_K->bass_ofs)
#define ss_key_ofs     (SS_K->key_ofs)
#define ss_pat         (SS_K->pat)
#define ss_pat_notes   (SS_K->pat_notes)
#define ss_db_style    (SS_K->db_style)
#define ss_bdelta      (SS_K->bdelta)
#define ss_bar2        (SS_K->bar2)
#define ss_pat_names   (SS_K->pat_names)

#undef SS_K
#define SS_K (st->k)

#define SS_PK_IDLE 0u
#define SS_PK_EDIT 1u                   /* write Floppy when it fits */
#define SS_PK_LOAD 2u                   /* only measure (loaded song) */


typedef struct {
    uint32_t opt, sel, stat, cn, pn, n, spn, packing;   /* (the most used fields first: short offsets) */
    uint32_t lreq, vreq, ereq, jreq, unsv, clr, used, sum;
    ZmStream zm;
    uint32_t magic;
    const SsConst *k;                 /* &ss_c (SS_K), set every call */
    uint32_t pad;                       /* keeps the later fields' 8-byte pairs (LDDW / STDW) */
    uint32_t last[9];                   /* knob values as last seen */
    uint32_t key;                       /* the committed stream's key */
    uint32_t parts, cap, need;          /* Floppies used (>= 1), their bits; song needs a missing one */
    uint32_t csum;                      /* checksums of bars (sum) / cand */
    uint32_t sreq, sparts, spre;        /* start the packer on spsrc[0..spn), for sparts Floppies */
    const uint8_t *spsrc;
    uint32_t upatch;                    /* the song in RAM isn't saved (unsv): 1 too big, 2 storage missing,
                                         * 3 never verified (knob names blink); the patch then */
    uint32_t clrd;                      /* key of the MENU value shown (clr: Clear countdown, calls left) */
    uint32_t cdone;                     /* CLEAR / TRIM finished: value shows DONE until touched */
    uint32_t blink;                     /* STATUS names: 0 free, 1 used */
    uint32_t nkey, ntick;               /* what the knob names show (last written); (ntick unused) */
    uint32_t nk, npend;                 /* next knob name to write; names left to write */
    uint32_t play, bar, step, fire, arp;  /* player: song bar / 16th of the drum bar, events due, arp voice */
    uint32_t alast;                     /* the last arpeggio tone (MIDI) */
    /* the next step's events, prepared by ss_events, applied at the step */
    uint32_t pkey, psum;                /* SS_EV_KEY of their bar, step, pass (SS_EV_NONE: none); the bars' sum */
    uint32_t pact;                      /* per voice 2 bits: 1 release, 2 trigger */
    uint32_t parp, palast;              /* arp, alast after them */
    uint32_t pla;                       /* this step's look-ahead is due */
    float pinc[4], pgate[4];            /* the triggers' increments and gates */
    uint32_t dbar;                      /* first song bar of the drum bar playing */
    uint32_t ms[2];                     /* MENU values: octave, length */
    uint32_t fset;                      /* settings code on the Floppy (ss_ms_pre form) */
    float stepPh;                       /* 16th phase 0..slen */
    float swing, slen;                  /* the drum bar's swing; this 16th's length (1 +- swing) */
    uint32_t swm;                       /* swing step bit: a step with step & swm lasts 1 - swing */
    uint32_t rseed, pass;               /* Randm: TSCL at the playback's start; passes through the song */
    uint32_t psent[2];                  /* Keys / Bass: the value as last sent (~0: send) */
    float pg[2];                        /* Keys / Bass: own voices' gains (0: skipped) */
    uint32_t tick, pfull, pscan, sec;   /* calls; this call polls the Floppies, scans the slots; ss_second's last scan */
    /* (every call's fields together, before the voices: fewer cache lines) */
    uint32_t dslot, dtgt, dbeat, dfill; /* DrumBox: slot, bar whose values are written, they */
    uint32_t ddrv, dwait;               /* DrumBox driven (its live values are ours); join wait */
    uint32_t dok, dwt;                  /* a start may go (no DrumBox, or its kit is ready); calls a start has waited */
    uint32_t dv, dpos, dla;             /* fills: drum bars since the song start (wraps at pn), since
                                         * the run's start; this drum bar's look-ahead done */
    uint32_t cin, cpend;                /* count-in bars left; count-in at the next start */
    uint32_t lastCall, hold;            /* TSCL at the previous call; calls left stopped */
    uint32_t patch;                     /* patch number last seen (G1on) */
    uint32_t retry;                     /* packs again after a failed verify */
    uint32_t dcol[SS_DB_TEMPO + 1u];    /* DrumBox columns as last written (ss_db_col) */
    const ZmFw *lft;                    /* lock: OS rows at the last look (0: none) */
    uint32_t lk, lslot, lwait, lok;     /* lock: calls to the next look, slot, looks waited, shadow valid */
    uint32_t sh[SS_NSET], pend[SS_NSET];    /* lock: shadow (storage knobs' record values), values at the last look */
    uint32_t ocol[SS_NSET];             /* knobs 4-9's fields as last read / written (ss_own_dirty) */
    uint32_t sv[SS_NSET + 2u];          /* settings Rhy1..3, Tempo, Bass, Keys (sound codes), Bass, Keys volume step 0..7 */
    uint32_t ow[SS_NSET];               /* knobs 4-9's fields: the load's (ss_own_get), to write (ss_own_put) */
    uint32_t sopt, lparts, ln0;         /* the pack's layout (1: SS_OWN_U); the load's parts, part 0 tokens */
    SsVoice vk[4];                      /* keys 0..2, bass SS_VB */
    float acc[8];                       /* ss_play: this call's own voices' samples */
    MbOut out;                          /* MIDI out (midibus.h) */
    uint32_t bus, bch;                  /* the port is ours this call; channels our sound source plays */
    uint32_t pnote[4], mnote[4];        /* per voice: note prepared (ss_trigger); held on the bus (0x80 | note) */
    uint32_t fihb[SS_NSLOT], fiok;      /* info blocks: heartbeats at the last look; bit s: valid then */
    uint32_t ssl;                       /* our sound source's slot at its last look (ss_slist) */
    uint32_t src;                       /* sounds in our sound source's list (0: none, "Saw") */
    uint32_t w[SP_NWORDS];
    uint8_t bars[SP_MAX_BARS], cand[SP_MAX_BARS];
    uint8_t tmp[SP_MAX_BARS], trh[SP_MAX_BARS];
    uint8_t rs[SP_MAX_BARS];            /* ss_style: first bar of bar q's run (same rhythm) */
    uint32_t rsk;                       /* rs[] built for this key (ss_runs_key) */
    SpPack pk;
#ifdef CP_FIELD
    CpMeter cp;                         /* load meter (cpuprobe.h), probe builds only */
#endif
#ifdef SS_PARTS
    CpMeter cpp[8];                     /* load probe: the call's parts (SS_PART) */
    uint32_t cpq;                       /* TSCL at the last part's end */
#endif
    uint32_t wide;                      /* the list has more than 63 sounds: Bass / Keys fields 7 bits code + 2 volume, else 6 + 3 */
    uint8_t snm[3u * SS_NSND];          /* the list's names, 3 name characters per sound (NUL padded; the kind byte is dropped) */
    uint32_t tail;                      /* SS_MAGIC again, the state's last word: another
                                         * effect's (smaller) state at the arena's end
                                         * overwrites it first */
} SsState;

static volatile SsState *ss_g = 0;      /* for the knob text callbacks */

/* Load probe (SS_PARTS): part k's cycles into knob field k + 1 of the next
 * slot's record row (its SndBank). */
#ifdef SS_PARTS
#define SS_PART(k) do { uint32_t tq_ = TSCL; st->cpp[k].slot = (uint32_t)ctx[0] + 2u; \
    cp_endf(&st->cpp[k], tq_ - st->cpq, (k) + 1u); st->cpq = tq_; } while (0)
#else
#define SS_PART(k)
#endif

#ifdef SS_PROBE
/* ------------------------------------------------------------------------
 * Load probe (build.py --probe, never a release build): TSCL cycles per
 * call of [0] the start up to zm_s_poll (checksums, OS check, slot scans),
 * [1] then up to the knob names (patch change, edits, packer, unpack,
 * jumps), [2] the knob names / STATUS texts, [3] the own voices, [4] the
 * whole call up to zm_s_post, each as the peak and the busiest 4096-call
 * mean, in % of the time between calls. STATUS shows
 * [4], [1], [3] as its knob names "T60/22" "E30/2" "V25/11" (peak / mean;
 * [0], [2] not shown). Footswitch off clears them.
 * The meter sits just below the state.
 * ---------------------------------------------------------------------- */
#define SS_PM_MAGIC 0x50524242u   /* 'PRBB' */
#define SS_PM_BYTES (sizeof(SsMeter) + 8u)
#define SS_PM_N 10u                     /* 5 = the rest, 6 drums, 7 events, 8 the look-ahead, 9 the longest packer step */

typedef struct {
    uint32_t magic;
    uint32_t period, perSum, perCnt;    /* ticks between calls, 4096-call mean */
    uint32_t cur[SS_PM_N];              /* this call's cycles */
    uint32_t shown[3];                  /* the shown percents per knob (redraw key) */
    uint32_t pk[SS_PM_N], av[SS_PM_N], win[SS_PM_N], winCnt;
    uint32_t snap[SS_PM_N];             /* the parts of the call with the highest whole (meter 4) */
    uint32_t info, sinfo;               /* this call's step | ev << 4 | bar << 6; the snap's */
    uint32_t ec, miss;                  /* the last event call's meter 7 (0: counted); events not prepared */
    uint32_t emn, amn;                  /* event calls: ~min of meter 7, of meter 8 */
    uint32_t esum, ecnt, eav;           /* event calls: 64-call sum, count, last mean */
    uint32_t tick, seq;                 /* ss_pm_rec: TSCL >> 28 last written, writes */
} SsMeter;

#define SS_PM_OF(st) ((SsMeter *)(((uintptr_t)(st) - sizeof(SsMeter)) & ~(uintptr_t)7u))

/* end of a call: its costs into the peaks and windows (once the period is
 * known), cur cleared */
ZM_INLINE(ss_pm_end)
static inline void ss_pm_end(SsMeter *m)
{
    uint32_t k, c;
    if (m->period != 0u && m->cur[4] > m->pk[4])
    {
        for (k = 0u; k < SS_PM_N; ++k) m->snap[k] = m->cur[k];
        m->sinfo = m->info;
    }
    for (k = 0u; k < SS_PM_N; ++k) {
        c = m->cur[k];
        m->cur[k] = 0u;
        if (m->period == 0u) continue;
        if (c > m->pk[k]) m->pk[k] = c;
        m->win[k] += c;
    }
    if (m->period != 0u && ++m->winCnt == 4096u) {
        for (k = 0u; k < SS_PM_N; ++k) {
            c = m->win[k] >> 12;
            if (c > m->av[k]) m->av[k] = c;
            m->win[k] = 0u;
        }
        m->winCnt = 0u;
    }
}

/* c cycles in % of the period (RCPSP + 2 Newton steps, no divide), 0..999 */
ZM_INLINE(ss_pm_pct)
static inline uint32_t ss_pm_pct(const SsMeter *m, uint32_t c)
{
    float p = (float)(int32_t)m->period, r, x;
    if (m->period == 0u) return 0u;
    r = _rcpsp(p);
    r = r * (2.0f - p * r);
    r = r * (2.0f - p * r);
    x = (float)(int32_t)c * 100.0f * r + 0.5f;
    return x > 999.0f ? 999u : (uint32_t)(int32_t)x;
}

/* The meters into part 1's Floppy, record row only (the patch dump, USB
 * request 29, reads it; the table row, which zm_s_poll and the song read,
 * stays). Saving the patch would store them over the song. Knob fields
 * (0-based, % capped at 255; the dump keeps 8 bits of fields 3..6 and 8,
 * 13 of 2, 28 of 7): 2 = the call with the highest whole (meter 4): its
 * step | ev << 4 | bar << 6; 3 = meter 9 (the longest packer step) peak,
 * 4 = meter 1 (edits, packer, unpack, jumps) peak, 5 = meter 1 busiest
 * 4096-call mean, 6 = meter 4 (whole) peak; 7 = meter 4 mean | meter 3
 * (voices) peak << 8 | the highest whole's meter 1 << 16; 8 = the highest
 * whole's meter 9; fields 0, 1 untouched. ss_pm_map: a byte each, meter
 * << 4 | 3 the highest whole's, 7 peak, 12 the event calls' min (meter 7
 * or 8), 13 the busiest mean, 14 the event calls' mean, 15 the events not
 * prepared. */
static const uint8_t ss_pm_map[8] = { 0x97, 0x17, 0x1D, 0x47, 0x4D, 0x37, 0x13, 0x93 };

SS_COLD(ss_pm_rec)
static void ss_pm_rec(SsMeter *m, const ZmStream *z)
{
    const ZmFw *t = z->ft;
    volatile uint32_t *r;
    uint32_t k, p, q, w, w2;
    if (!t || z->fslot >= t->slots) return;
    r = (volatile uint32_t *)(uintptr_t)(t->rec + 44u * z->fslot + 8u);   /* knob 1's field */
    r[2] = m->sinfo & 8191u;
    w = 0u;
#pragma UNROLL(1)
    for (k = 0u; k < 8u; ++k) {
        p = ss_pm_map[k];
        q = p >> 4;
        p &= 15u;
        w2 = p == 3u ? m->snap[q] : p == 7u ? m->pk[q] : p == 13u ? m->av[q]
           : p == 12u ? ~(q == 7u ? m->emn : m->amn) : m->eav;
        p = p == 15u ? m->miss : ss_pm_pct(m, w2);
        if (p > 255u) p = 255u;
        if (k < 4u) r[3u + k] = p;
        else if (k < 7u) w |= p << (8u * (k - 4u));
        else { r[7] = w; r[8] = p; }
    }
}
#else
#define SS_PM_BYTES 0u
#endif



SS_COLD(ss_sum)
static uint32_t ss_sum(const uint8_t *b, uint32_t n)
{
    uint32_t s = n * 0x9E3779B1u, i;
    for (i = 0u; i < n; ++i) s = s * 31u + b[i] + 1u;
    return s;
}

/* Rhythm state before bar q: the last chord or drums bar's rhythm (not a
 * rest or END), else 0. */
SS_COLD(ss_state_at)
static uint32_t ss_state_at(const uint8_t *b, uint32_t q)
{
    while (q > 0u) {
        q--;
        if (SP_HAS_RHY(b[q] & 31u)) return b[q] >> 5;
    }
    return 0u;
}

/* Index of the first END in b[0..n), else n: the bars played and saved. */
ZM_INLINE(ss_end)
static inline uint32_t ss_end(const uint8_t *b, uint32_t n)
{
    uint32_t i;
    for (i = 0u; i < n && (b[i] & 31u) != SS_B_END; ++i) {}
    return i;
}

/* Last bar that can be edited: the song's bars and one more (at most 128;
 * an edit that doesn't fit stays in RAM, see ss_pack_done). */
SS_COLD(ss_limit)
static uint32_t ss_limit(uint32_t cn)
{
    return cn < SP_MAX_BARS ? cn + 1u : SP_MAX_BARS;
}

/* Clear countdown calls left -> seconds shown (5..1, 0 = not counting). */
ZM_INLINE(ss_clr_digit)
static inline uint32_t ss_clr_digit(uint32_t clr)
{
    uint32_t d = 0u, t = 0u;
    while (t < clr) { d++; t += SS_CLR_SEC; }
    return d;
}

/* Settings code for the packer (0..8, songpack.h): a + 3 * length, a = 0
 * for 0, 1 for +1, 2 for -1, so 0 = the defaults (0, BAR) and -1 / +1 with
 * BEAT (7, 8) take the escape. */
ZM_INLINE(ss_ms_pre)
static inline uint32_t ss_ms_pre(const SsState *st)
{
    uint32_t o = st->ms[SS_OPT_OCT];
    return (o == 1u ? 0u : o == 2u ? 1u : 2u) + 3u * st->ms[SS_OPT_CPB];
}

/* OCTAVE and CH/BAR from a settings code c (0..8). */
SS_COLD(ss_ms_set)
static void ss_ms_set(SsState *st, uint32_t c)
{
    uint32_t len = c >= 6u ? 2u : c >= 3u ? 1u : 0u, a = c - 3u * len;
    st->ms[SS_OPT_OCT] = a == 0u ? 1u : a == 1u ? 2u : 0u;
    st->ms[SS_OPT_CPB] = len;
    st->fset = c;
}

/* n bytes s -> d (bar lists; one copy loop for all). */
SS_COLD(ss_bcpy)
static void ss_bcpy(uint8_t *d, const uint8_t *s, uint32_t n)
{
    uint32_t i;
    for (i = 0u; i < n; ++i) d[i] = s[i];
}

/* Keys (j 0) / Bass (j 1): sound code | volume step << 7, to see a change. */
SS_COLD(ss_bkv)
static uint32_t ss_bkv(const SsState *st, uint32_t j)
{
    return st->sv[5u - j] | st->sv[7u - j] << 7;
}

/* The settings from the load's knob fields ow (ss_own_get). Bass / Keys
 * (sv[4..7]) from the two 9-bit values in knob 8, split by the sound list's
 * size (wide): sound code 6 bits + volume 3 (the menu's steps 0..7), or
 * 7 + 2 (stored 0 1 2 3 = steps 1 3 5 7). Again when wide changes (the list
 * is seen after the load). */
SS_COLD(ss_set_load)
static void ss_set_load(SsState *st)
{
    uint32_t k8 = st->ow[4], w = st->wide, m = 63u + 64u * w, a = k8 & 511u, b = k8 >> 9 & 511u;
    st->sv[0] = st->ow[0];
    st->sv[1] = k8 & SS_OWN_U ? st->ow[1] : SS_RHY2_DEF;
    st->sv[2] = k8 & SS_OWN_U ? st->ow[2] : SS_RHY3_DEF;
    st->sv[3] = st->ow[3];
    st->sv[4] = a & m;
    st->sv[5] = b & m;
    a >>= 6u + w;
    b >>= 6u + w;
    st->sv[6] = w ? 2u * a + 1u : a;
    st->sv[7] = w ? 2u * b + 1u : b;
}

/* Pack cand. */
SS_COLD(ss_request_pack)
static void ss_request_pack(SsState *st, uint32_t mode)
{
    st->csum = ss_sum(st->cand, st->cn);
    st->vreq = 0u;                      /* a stale result is never saved */
    st->retry = 0u;
    st->spsrc = st->cand;
    st->spn = st->cn;                   /* cut at the first END where the packer starts */
    st->sparts = st->parts;
    st->spre = ss_ms_pre(st);
    st->sreq = 1u;
    st->packing = mode;
}

SS_COLD(ss_fresh)
static inline void ss_fresh(SsState *st, unsigned int *ctx)
{
    float *params = (float *)(uintptr_t)ctx[1];
    uint32_t i;
    /* all of it: another effect's state (DrumBox's) may have used this
     * arena, and its magic must not survive in a field we never write */
    for (i = 0u; i < sizeof(SsState) / 4u; ++i) ((volatile uint32_t *)st)[i] = 0u;
    st->magic = SS_MAGIC;
    st->tail = SS_MAGIC;
    for (i = 0u; i < 3u; ++i) st->last[i] = zm_knob(params[5u + i], 150u);
    /* the rest stays 0: no song (ss_sum of an empty list 0), MENU option 0,
     * no requests, not packing (SS_PK_IDLE), stopped, octave code 1 */
    st->sel = st->last[SS_K_BAR];
    st->npend = 3u;                     /* write the knob names once */
    st->used = SP_KEY_BITS;
    st->parts = 1u; st->cap = SP_KEY_BITS + 3u * SS_N0(0u);
    st->ow[0] = SS_RHY1_DEF;            /* the defaults (as build.py's knobs 4-9) */
    st->ow[4] = SS_BASS_DEF | SS_KEYS_DEF << 9;
    ss_set_load(st);
    st->patch = 0xFFFFFFFFu;
    st->ms[SS_OPT_OCT] = 1u;
    st->dslot = ZM_NOSLOT; st->dtgt = SS_DB_NONE;
}

/* Setting k (SS_K_RHY1.. : Rhy1..3, Tempo 0 = Pedal, Bass, Keys), at most
 * max (sv[]: params[] of knobs 4-9 hold stream bits). */
SS_COLD(ss_setv)
static uint32_t ss_setv(const SsState *st, uint32_t k, uint32_t max)
{
    uint32_t v = st->sv[k - SS_K_RHY1];
    return v > max ? max : v;
}

/* Knob 4 + c's field (c 0..5, its patch width: the Tempo word's clock bits
 * SS_CK_* are above it); 0 on an unknown OS. */
SS_COLD(ss_col)
static uint32_t ss_col(const SsState *st, uint32_t c)
{
    const ZmFw *t = zm_s_fw(&st->zm);
    if (!t || st->zm.slot >= t->slots) return 0u;
    return ZM_U32(t->tab + 44u * st->zm.slot + 4u * (SS_SCOL + c)) & (c == 4u ? 0x07FFFFFFu : 255u);
}

/* Rhythm r's (0..2) pattern value. */
#define ss_rhy(st, r) ss_setv((st), SS_K_RHY1 + (r), SS_NPAT)

/* 1 if a bar of b[0..n) uses rhythm 2 or 3 (knobs 5 / 6 keep their Rhy). */
SS_COLD(ss_own_used)
static uint32_t ss_own_used(const uint8_t *b, uint32_t n)
{
    uint32_t u = 0u, i;
    for (i = 0u; i < n; ++i)
        if (SP_HAS_RHY(b[i] & 31u)) u |= b[i] >> 5;
    return u != 0u;
}

/* Knobs 4-9 differ from what was last read / written (a patch change,
 * another writer): the song and the settings are loaded again. */
SS_COLD(ss_own_dirty)
static uint32_t ss_own_dirty(SsState *st)
{
    uint32_t c, v, d = 0u;
#pragma UNROLL(1)
    for (c = 0u; c < SS_NSET; ++c) {
        v = ss_col(st, c);
        if (v != st->ocol[c]) { st->ocol[c] = v; d = 1u; }
    }
    return d;
}

/* The words for a load: knobs 4-9 -> ow (the settings: ss_set_load at the
 * load), its song bits -> part 0, the storage -> parts 1... */
SS_COLD(ss_own_get)
static void ss_own_get(SsState *st)
{
    uint32_t c, u;
#pragma UNROLL(1)
    for (c = 0u; c < SS_NSET; ++c) st->ow[c] = ss_col(st, c);
    u = st->ow[4] & SS_OWN_U;
    st->w[0] = st->ow[4] >> SS_OWN_SH | st->ow[5] << 8
               | (u ? 0u : st->ow[1] << 16 | st->ow[2] << 24);
    st->w[1] = 0u; st->w[2] = 0u; st->w[3] = 0u;
    zm_s_get(&st->zm, st->w + 4);
    st->lparts = 1u + st->zm.nparts;
    st->ln0 = SS_N0(u);
}

/* Save the settings and part 0 of the packed song (the pack's layout sopt)
 * into knobs 4-9. */
SS_COLD(ss_own_put)
static void ss_own_put(SsState *st)
{
    const ZmFw *t = zm_s_fw(&st->zm);
    uint32_t c, v, s = st->zm.slot, u = st->sopt, w0 = st->pk.words[0];
    st->ow[0] = st->sv[0];
    st->ow[1] = u ? st->sv[1] : w0 >> 16 & 255u;
    st->ow[2] = u ? st->sv[2] : w0 >> 24;
    st->ow[3] = st->sv[3];
    st->ow[4] = (st->sv[4] | (st->sv[6] >> st->wide) << (6u + st->wide))
                | (st->sv[5] | (st->sv[7] >> st->wide) << (6u + st->wide)) << 9
                | (u ? SS_OWN_U : 0u) | (w0 & 255u) << SS_OWN_SH;
    st->ow[5] = w0 >> 8 & 255u;
    if (t && s < t->slots) {
        volatile uint32_t *r = (volatile uint32_t *)(uintptr_t)(t->tab + 44u * s + 4u * SS_SCOL);
        volatile uint32_t *rr = (volatile uint32_t *)(uintptr_t)(t->rec + 44u * s + 4u * SS_SCOL);
#pragma UNROLL(1)
        for (c = 0u; c < SS_NSET; ++c) {
            v = st->ow[c];
            r[c] = v;
            rr[c] = v;
            st->sh[c] = st->pend[c] = st->ocol[c] = v;
        }
    }
}

/* The packer finished. */
SS_COLD(ss_pack_done)
static void ss_pack_done(SsState *st)
{
    uint32_t ok;
    /* a song that needs a missing Floppy: only clearing it is saved */
    ok = st->packing == SS_PK_EDIT && st->need && st->cn;
    if (st->pk.fits && st->retry < 3u && !ok) {
        st->vreq = 1u;                  /* never save what doesn't decode to cand */
        return;
    }
    if (st->packing == SS_PK_EDIT) {    /* not saved (doesn't fit, storage missing, never verified): */
        ss_bcpy(st->bars, st->cand, st->cn);    /* the edit plays from RAM, the knob names warn */
        st->n = st->cn;
        st->pn = st->spn;
        st->sum = st->csum;
        st->unsv = ok ? 2u : st->pk.fits ? 3u : 1u;
        st->upatch = st->patch;
        st->used = st->pk.bits;         /* (over: the bits it needs) */
    } else {
        st->used = st->pk.bits;         /* loaded song the packer can't fit: the same */
    }
    st->packing = SS_PK_IDLE;
}

/* The one unpack of this call: a load first, then a verify. */
SS_COLD(ss_unpack_job)
static void ss_unpack_job(SsState *st)
{
    const uint32_t *src;
    uint32_t req, n, ok, i, parts, n0, how, set;
    if (st->lreq) { req = 1u; st->lreq = 0u; src = st->w; parts = st->lparts; n0 = st->ln0; }
    else { req = 2u; st->vreq = 0u; src = st->pk.words; parts = st->pk.parts; n0 = st->pk.n0; }
    n = sp_unpack(src, st->tmp, st->trh, parts, n0, st->pk.tok);  /* (tok: free outside sp_emit's step) */
    how = (n >> 8) & 3u;
    set = n >> 16;
    n &= 255u;
    if (req == 1u) {      /* song from Floppy (patch load, Floppy added) */
        ss_bcpy(st->bars, st->tmp, n);
        ss_bcpy(st->cand, st->tmp, n);
        st->n = n;
        st->cn = n;
        st->pn = n;
        st->used = st->cap;             /* until the packer has measured it */
        st->key = st->w[0] & 15u;
        /* cut inside an event, or ran out with a later part there */
        st->need = how == SP_END_CUT || (how == SP_END_OUT && st->zm.gap);
        st->unsv = 0u;
        ss_ms_set(st, set);             /* saved OCTAVE, CH/BAR */
        ss_set_load(st);                /* Rhy1..3, Tempo, Bass, Keys (ss_own_get's ow) */
        st->dtgt = SS_DB_NONE;          /* DrumBox's beat / fill from this song (a load in the count-in) */
        if (st->play) {                 /* a load while playing = a chain change that gave no gap and no */
            st->play = 0u;              /* patch number change (same slot): as a patch change: DrumBox's */
            st->hold = SS_AWAY_HOLD;    /* row was refilled, it plays on its own; stop, start again with a */
            st->cpend = 1u;             /* count-in once DrumBox is ready (dok) */
        }
        ss_request_pack(st, SS_PK_LOAD);
        st->sum = st->csum;
        st->jreq = 1u;
    } else {                            /* verify the packer's result (for the Floppies there now) */
        ok = n == st->spn && st->pk.n == st->spn && st->pk.parts == st->parts && set == st->pk.pre;
        for (i = 0u; ok && i < n; ++i) ok = st->tmp[i] == st->cand[i];
        if (!ok) {                      /* state disturbed (or a packer bug): pack again, */
            st->retry++;                /* 3 failures = refused */
            st->spsrc = st->cand; st->spn = st->cn; st->sparts = st->parts; st->sreq = 1u;
            return;
        }
        st->used = st->pk.bits;
        st->key = st->pk.bkey;
        if (st->packing == SS_PK_EDIT) {
            ss_bcpy(st->bars, st->cand, st->cn);
            st->n = st->cn;             /* with the END and the bars after it */
            st->pn = st->spn;
            st->sum = st->csum;
            st->need = 0u;              /* the whole song is in the parts now */
            st->unsv = 0u;
            st->fset = set;
            zm_s_put(&st->zm, st->pk.words + 4);    /* parts 1..: the storage */
            ss_own_put(st);                         /* the settings + part 0: knobs 4-9 */
        }
        st->packing = SS_PK_IDLE;
    }
}

/* The Rhythm knob's max: on bars 2 (Rhy1..3), on MENU the option's
 * (Rhy1..3 the patterns, Tempo, Bass / Keys None + the sound list's sounds
 * (none: the own voice), BVOL / KVOL 3, TRIM / CLEAR 1, else 2). */
SS_COLD(ss_vmax)
static uint32_t ss_vmax(const SsState *st)
{
    uint32_t m = st->k->omax[st->opt];
    return st->sel != 0u ? 2u : m ? m : st->src ? st->src : 63u + 64u * st->wide;  /* no list (loading): the stored field's range, not clamped */
}

/* The field knobs jump to the bar's values (jreq), out of line. */
SS_COLD(ss_jump)
static void ss_jump(SsState *st, unsigned int *ctx)
{
    uint32_t ch, rh, idx;
    st->jreq = 0u;
    if (st->sel == 0u) {
        ch = st->opt >= SS_OPT_TRIM ? st->opt : st->opt < 8u ? SS_V_BY_OPT >> 4u * st->opt & 15u : 2u * st->opt - 14u;
        rh = st->opt < SS_OPT_SET ? st->ms[st->opt] : st->opt < SS_OPT_TRIM ? st->sv[st->opt - SS_OPT_SET] : st->last[SS_K_RHYTHM];
        idx = ss_vmax(st);
        if (rh > idx) rh = idx;         /* a sound the list lacks (other bank): the knob at its max */
    } else {
        idx = st->sel - 1u;
        ch = 0u;
        if (idx < st->cn) {
            ch = st->cand[idx] & 31u;                   /* knob: chord + 1, Drums 25, Rest 26, END 0 */
            rh = SP_HAS_RHY(ch) ? (uint32_t)(st->cand[idx] >> 5) : ss_state_at(st->cand, idx);
            ch = ch < SP_REST ? ch + 1u : ch == SP_REST ? SS_CH_REST : ch == SP_DRUMS ? SS_CH_DRUMS : SS_CH_END;
        } else {
            rh = ss_state_at(st->cand, st->cn);
        }
    }
    zm_s_jump(&st->zm, ctx, SS_K_BAR, st->sel);    /* held at the last editable bar */
    zm_s_jump(&st->zm, ctx, SS_K_CHORD, ch);
    zm_s_jump(&st->zm, ctx, SS_K_RHYTHM, rh);
    st->last[SS_K_CHORD] = ch;
    st->last[SS_K_RHYTHM] = rh;
}

SS_COLD(ss_edit)
static void ss_edit(SsState *st, unsigned int *ctx)
{
    float *params = (float *)(uintptr_t)ctx[1];
    const ZmFw *t;
    uint32_t sel, v, idx, lim, f, b, w;

    /* MENU CLEAR / TRIM's value jumps to last[Rhythm] (NO / YES), see jreq. */
    if (st->clr) {                      /* countdown ran out: empty the song (cut at the first END), NO */
        st->clr--;
        if (st->clr == 0u) {            /* what stays: CLEAR nothing, TRIM the bars before the first END */
            st->cn = st->opt == SS_OPT_TRIM ? ss_end(st->cand, st->cn) : 0u;
            st->ereq = 1u; st->jreq = 1u; st->last[SS_K_RHYTHM] = 0u;
            st->cdone = 1u;
            return;                     /* the knob still reads YES until the jump: not a new turn */
        }
    }
    /* SS_AWAY_HOLD calls after a patch change the knobs are the patch's, not ours: they are followed (Bar, option, value),
     * with no edit; the jumps (jreq) wait, ss_jump writes the old patch's state otherwise into the patch the OS is
     * still filling, which then shows EDITED. The load's jump comes after the window. */
    w = st->hold != 0u;                 /* (SS_AWAY_HOLD calls from the patch change) */
    sel = zm_knob(params[5u + SS_K_BAR], SP_MAX_BARS + 1u);
    lim = ss_limit(st->cn);
    if (sel > lim + 1u) {               /* past STATUS: Bar jumps back to it */
        if (st->lreq | w) return;       /* song not loaded yet, lim not known */
        sel = lim + 1u;
        st->jreq = 1u;
    }
    st->stat = sel > lim;               /* STATUS: read only */
    if (sel != st->sel) {
        st->sel = sel;
        st->last[SS_K_BAR] = sel;
        goto fresh;                     /* MENU: shows NO */
    }
    if (st->stat) return;
    idx = sel - 1u;

    v = zm_knob(params[5u + SS_K_CHORD], SS_CH_REST);
    if (v != st->last[SS_K_CHORD]) {
        st->last[SS_K_CHORD] = v;
        if (sel == 0u) {                                /* MENU: pick an option */
            st->opt = v >= SS_OPT_TRIM ? (v < SS_NOPT ? v : SS_NOPT - 1u) : v < 8u ? SS_OPT_BY_V >> 4u * v & 15u : v - 8u;
fresh:
            st->clr = 0u;
            st->cdone = 0u;
            st->last[SS_K_RHYTHM] = 0u;
            st->jreq = 1u;                              /* Chord to it, value to No */
            return;
        }
        if (w) return;
        f = v == SS_CH_DRUMS ? SP_DRUMS : v - 1u;      /* bar code of a chord or Drums */
        if (idx < st->cn) {
            if (v == SS_CH_END) b = SS_B_END;
            else if (v == SS_CH_REST) b = SP_REST;
            else if (!SP_HAS_RHY(st->cand[idx] & 31u)) b = f | ss_state_at(st->cand, idx) << 5;
            else b = f | (uint32_t)(st->cand[idx] >> 5) << 5;
            if (b != st->cand[idx]) { st->cand[idx] = (uint8_t)b; st->ereq = 1u; }
        } else if (v != SS_CH_END) {
            /* the bar after the end (idx == cn): a new bar with that chord */
            st->cand[idx] = (uint8_t)(v == SS_CH_REST ? SP_REST : f | ss_state_at(st->cand, idx) << 5);
            st->cn = idx + 1u;
            st->ereq = 1u;
        }
        return;
    }

    /* Rhythm: a store knob (its params[] stops at 150): the patch column */
    t = zm_s_fw(&st->zm);
    v = t && st->zm.slot < t->slots ? ZM_U32(t->tab + 44u * st->zm.slot + 4u * (2u + SS_K_RHYTHM))
        : zm_knob(params[5u + SS_K_RHYTHM], 150u);
    f = sel == 0u && st->opt >= SS_OPT_SET && st->opt < SS_OPT_TRIM;   /* a setting (knobs 4-9, a volume) */
    b = f ? ss_vmax(st) : 2u;          /* (a setting: before its max is in the descriptor) */
    if (v > b) v = b;
    if (w) {
        st->last[SS_K_RHYTHM] = v;
        return;
    }
    if (v != st->last[SS_K_RHYTHM]) {
        if (sel == 0u && st->opt >= SS_OPT_TRIM && v > 1u) {        /* TRIM, CLEAR */
            v = 1u;                                     /* NO / YES / YES: snap back to YES */
            st->jreq = 1u;
        }
        st->last[SS_K_RHYTHM] = v;
        st->cdone = 0u;
        if (sel == 0u) {                                /* MENU option value */
            if (st->opt < SS_OPT_TRIM) {                /* Rhy1..KVOL: in memory, saved as an edit (knobs 4-9 */
                if (st->opt < SS_OPT_SET) st->ms[st->opt] = v;  /* packed again); OCTAVE, CH/BAR: saved with the song */
                else st->sv[st->opt - SS_OPT_SET] = v;
                st->ereq = 1u;
            } else {                                    /* TRIM, CLEAR: YES starts the countdown, NO stops it */
                if (v == 0u) st->clr = 0u;
                else if (st->clr == 0u) st->clr = SS_CLR_CALLS;
            }
            return;
        }
        if (idx < st->cn) {
            b = st->cand[idx];
            if (!SP_HAS_RHY(b & 31u)) return;           /* a rest or END has no rhythm */
            b = (b & 31u) | v << 5;
            if (b != st->cand[idx]) { st->cand[idx] = (uint8_t)b; st->ereq = 1u; }
        } else {                                        /* the bar after the end */
            f = st->cn ? st->cand[st->cn - 1u] : 0u;    /* C, rhythm 1 for an empty song */
            if ((f & 31u) == SS_B_END) return;          /* after an END: no copy */
            st->cand[idx] = (uint8_t)((f & 31u) == SP_REST ? SP_REST : (f & 31u) | v << 5);
            st->cn = idx + 1u;
            st->ereq = 1u;
            st->jreq = 1u;                              /* Chord shows the copied chord */
        }
    }
}

/* ------------------------------------------------------------- player
 * Mirror of proto.py's renderer (16th steps by a phase accumulator
 * instead of whole samples per step); the instruments in instruments/. */

/* Voice j's trigger into the prepared events (ss_events). */
SS_COLD(ss_trigger)
static void ss_trigger(SsState *st, uint32_t j, uint32_t note, float gate)
{
    float inc = SS_INC0;
    st->pnote[j] = note;                /* note 0 = MIDI 0 (SS_INC0: 8.18 Hz) */
    while (note >= 12u) { note -= 12u; inc *= 2.0f; }
    for (; note; --note) inc *= SS_SEMI;    /* equal temperament, as proto.py's FREQ */
    st->pinc[j] = inc;
    st->pgate[j] = gate;
    st->pact = (st->pact & ~(3u << (2u * j))) | 2u << (2u * j);
}

/* Style (pattern index) of bar q, a chord or drums bar of the song: its
 * rhythm's Rhy knob, 1..SS_NPAT = pattern + 1, 0 = Randm: one of the first
 * SS_NRAND patterns per run of bars with this rhythm (a rest, another
 * rhythm or bar 1 starts a run), the same for every bar of the run, new
 * for each run and each pass w through the song (and each playback,
 * rseed); a function of (rseed, w, run start), so the player, the drums'
 * look-ahead (w + 1 across the wrap) and the swing agree. Integer only
 * (as DrumBox's db_pick_beat). The run starts come from st->rs, built once
 * per change of the bars (a walk back per call cost up to a whole song). */
SS_COLD(ss_style)
static uint32_t ss_style(SsState *st, const float *params, uint32_t q, uint32_t w)
{
    uint32_t rh = st->bars[q] >> 5, v = ss_rhy(st, rh), h, i, s;
    if (v) return v - 1u;
    h = st->sum ^ ~st->n;               /* the bars' key: rs again when it changes */
    if (st->rsk != h) {
        st->rsk = h;
        s = 0u;
        #pragma UNROLL(1)
        for (i = 1u; i < st->n; ++i) {  /* a run: bars with a rhythm, the same one */
            if ((st->bars[i - 1u] >> 5) != (st->bars[i] >> 5) || !SP_HAS_RHY(st->bars[i - 1u] & 31u)) s = i;
            ((volatile uint8_t *)st->rs)[i] = (uint8_t)s;
        }
        st->rs[0] = 0u;
    }
    q = st->rs[q];
    h = st->rseed ^ (q << 2 | rh) * 0x9E3779B1u ^ w * 0x85EBCA6Bu;
    h ^= h << 13;
    h ^= h >> 17;
    h ^= h << 5;
    return ((h >> 16) * SS_NRAND) >> 16;
}

/* The swing of the drum bar from dbar (as DrumBox takes it from its beat
 * at its bar line): its first song bar's style; straight in a count-in or
 * when that bar is a rest (DrumBox plays None, straight). */
SS_COLD(ss_swing)
static void ss_swing(SsState *st, const float *params)
{
    uint32_t q = st->dbar, c = 0u;
    if (q < st->pn && (st->bars[q] & 31u) != SP_REST && !st->cin)
        c = ss_pat[ss_style(st, params, q, st->pass) * 4u + 3u] >> 14;
    st->swing = ss_swing_amt[c];
    st->swm = SS_SWING_MASK(c);
}

/* Pitch classes (bit = semitone) of the song's key: the packer's key
 * (st->key, the one whose chord set fits the song best) as a major scale;
 * when the first chord bar is the key's vi (Am in C: a minor song) also
 * the vi's leading tone (G#), for the major V chord. */
SS_COLD(ss_key_mask)
static uint32_t ss_key_mask(const SsState *st)
{
    uint32_t k = st->key < 12u ? st->key : 0u, m = 0xAB5u << k, i, c;
    m = (m | m >> 12) & 0xFFFu;
    for (i = 0u; i < st->pn && (st->bars[i] & 31u) >= SP_REST; ++i) {}
    c = k + 9u;
    if (c >= 12u) c -= 12u;
    if (i < st->pn && (st->bars[i] & 31u) == (c << 1 | 1u)) {
        c = k + 8u;
        if (c >= 12u) c -= 12u;
        m |= 1u << c;
    }
    return m | m << 12 | m << 24;       /* three octaves: ss_in_key's p < 32 without a fold */
}

/* 1 when pitch class p (0..31: root 0..11 + an offset <= 16) is in key mask m. */
ZM_INLINE(ss_in_key)
static inline uint32_t ss_in_key(uint32_t m, uint32_t p)
{
    return (m >> p) & 1u;
}

/* ss_events: triad tone c as t when it isn't the last arpeggio tone and is
 * nearer to pat than the best so far (distance in minor). */
#define SS_NEAR(c) do { if ((c) != st->alast) { b = (c) > pat ? (c) - pat : pat - (c); \
    if (b < minor) { minor = b; t = (c); } } } while (0)

/* Keys tone n (MIDI) of offset o above root: folded into 55..66 (G3..F#4)
 * with fh 12, fl 55; unfolded (48 + root + o) with fh 99, fl 0. */
#define SS_KEY_TONE(n, o) do { (n) = root + (o); if ((n) >= fh) (n) -= 12u; \
    (n) += 48u; if ((n) < fl) (n) += 12u; } while (0)

#define SS_EV_NONE 0xFFFFFFFFu
#define SS_EV_KEY(bar, step, pass) ((bar) | (step) << 8 | (pass) << 12)

/* Events of bar / step in pass: bass and keys from the bar's pattern (step
 * = the 16th of the drum bar, so a short song bar plays part of it). Note
 * codes are relative to the bar's chord (song_patterns.py: BASS_OFS,
 * KEY_OFS). Only prepared here (st->pact .., keyed by pkey / psum; no voice
 * or player field changes): ss_play applies them at the step, so this runs
 * ahead of it (ss_look) in a call without a note start. */
SS_COLD(ss_events)
static void ss_events(SsState *st, const float *params, uint32_t bar, uint32_t step, uint32_t pass)
{
    uint32_t b = bar < st->pn ? st->bars[bar] : SP_REST, root, minor, pat, code, i, t, n0, n1, n2, x, km;
    uint32_t fh = 12u, fl = 55u;        /* SS_KEY_TONE's fold */
    float len;
    st->pkey = SS_EV_KEY(bar, step, pass);
    st->psum = st->sum;
    st->pact = 0u;
    st->parp = st->arp;
    st->palast = st->alast;
    if ((b & 31u) >= SP_REST) {         /* rest, drums bar (or past the end): bass and keys released */
        if ((step & (15u >> st->ms[SS_OPT_CPB])) == 0u) st->pact = 0x55u;
        return;
    }
    root = (b & 31u) >> 1;
    minor = b & 1u;
    pat = ss_style(st, params, bar, pass) * 4u;
    /* lane = onset mask (bit = step) + the offset of its notes in
     * ss_pat_notes (the keys offset carries the swing code in bits 14-15) */
    i = step;
    code = 0u;
    #pragma UNROLL(1)
    for (n0 = 0u; n0 < 2u; ++n0) {      /* code = bass note, then keys note */
        t = ss_pat[pat + n0];
        x = ss_pat[pat + 2u + n0] & 0x0FFFu;   /* (bits 12-15 bar2, 14-15 swing) */
        n1 = code;
        code = (t >> i) & 1u ? ss_pat_notes[x + SS_BITS(t & ((1u << i) - 1u))] : 0u;
    }
    pat = code;                         /* keys note */
    code = n1;                          /* bass note */
    km = ss_key_mask(st);
    /* 6th, b7, 7th, 2nd outside the song's key: the root */
    if ((code & 15u) - 4u < 4u && !ss_in_key(km, root + (uint32_t)ss_bass_ofs[(code & 15u) * 2u + minor]))
        code &= ~15u;
    if (code) {
        t = root;
        if ((code & 15u) == SS_BASS_APPROACH) {     /* a half step below the next bar's root */
            x = bar + 1u < st->pn ? st->bars[bar + 1u] & 31u : st->bars[0] & 31u;
            if (x < SP_REST) t = x >> 1;
        }
        t += 8u;                        /* 28 + (root - 4) mod 12: E1..D#2, + the code's interval */
        if (t >= 12u) t -= 12u;
        t = (uint32_t)((int32_t)(t + 28u) + ss_bass_ofs[(code & 15u) * 2u + minor]);
        ss_trigger(st, SS_VB, t, (float)(code >> 4) - 0.25f);
    }
    code = pat;                         /* keys note */
    if (!code) return;
    /* a tone neither in the triad nor in the song's key (sus4 on IV, sus2
     * on iii or a minor song's V, ...): the triad; a single tone: pat =
     * the replaced tone, played as the triad tone nearest to it (below);
     * the rooted codes are chord tones */
    pat = 0u;
    if ((code & 15u) - 4u < SS_KEY_ROOTED - 4u) {
        x = (code & 15u) * 6u + minor * 3u;
        n1 = 0u;
        #pragma UNROLL(1)
        for (i = 0u; i < 3u; ++i) {
            t = ss_key_ofs[x + i];
            if (t != 0u && t != 7u && t != 4u - minor && !ss_in_key(km, root + t)) n1 = 1u;
        }
        if (n1 && (code & 15u) >= SS_KEY_SINGLE) SS_KEY_TONE(pat, ss_key_ofs[x]);
        if (n1) code = (code & ~15u) | ((code & 15u) >= SS_KEY_SINGLE ? 1u : 0u);
    }
    /* the code's three tones folded into 55..66 (G3..F#4), sorted, then
     * OCTAVE; the rooted codes unfolded above the root at C3..B3 (their
     * offsets ascend, so the sort keeps them) */
    if ((code & 15u) >= SS_KEY_ROOTED) { fh = 99u; fl = 0u; }
    x = (code & 15u) * 6u + minor * 3u;
#pragma UNROLL(1)
    for (i = 0u; i < 3u; ++i) {         /* the tones into pnote[0..2] (ss_apply reads only triggered voices') */
        SS_KEY_TONE(n0, ss_key_ofs[x + i]);
        st->pnote[i] = n0;
    }
    n0 = st->pnote[0]; n1 = st->pnote[1]; n2 = st->pnote[2];
    if (n0 > n1) { x = n0; n0 = n1; n1 = x; }
    if (n1 > n2) { x = n1; n1 = n2; n2 = x; }
    if (n0 > n1) { x = n0; n0 = n1; n1 = x; }
    x = st->ms[SS_OPT_OCT] * 12u - 12u;    /* -1 / 0 / +1: -12 / 0 / +12 */
    st->pnote[0] = n0 + x; st->pnote[1] = n1 + x; st->pnote[2] = n2 + x;
    len = (float)(code >> 4);
    if ((SS_KEY_CHORDS >> (code & 15u)) & 1u) {     /* chord: all three voices */
#pragma UNROLL(1)
        for (i = 0u; i < 3u; ++i) ss_trigger(st, i, st->pnote[i], len - 0.25f);
    } else {                            /* arpeggio: one tone (1 / 2 / 3 the triad's low / mid /
                                         * high; single-tone codes: all three equal), voices in turn */
        st->pact = (st->pact & ~0x3Fu) | 0x15u;     /* the three released */
        t = (code & 15u) - 2u < 2u ? st->pnote[(code & 15u) - 1u] : st->pnote[0];
        if (pat) {                      /* a replaced tone: the triad tone nearest to it, not the last one */
            pat += x;
            minor = 99u;
#pragma UNROLL(1)
            for (i = 0u; i < 3u; ++i) SS_NEAR(st->pnote[i]);
        }
        i = step == 0u ? 0u : st->arp;
        ss_trigger(st, i, t, len);
        st->palast = t;
        st->parp = i < 2u ? i + 1u : 0u;
    }
}

/* Voice j's note (0 = off) on the bus: keys channel 4, bass channel 3,
 * while our sound source plays that channel; the held note's note off
 * first. Only into the own port (st->bus). */
SS_COLD(ss_note)
static void ss_note(SsState *st, uint32_t j, uint32_t note)
{
    uint32_t c = j < SS_VB ? 1u : 0u;
    if (!st->bus) return;
    if (st->mnote[j]) mb_out_msg(&st->out, (0x80u + SS_CH0) | c, st->mnote[j], 64u);
    st->mnote[j] = 0u;
    if (note && (st->bch >> c & 1u)) {
        mb_out_msg(&st->out, (0x90u + SS_CH0) | c, note, SS_VEL);
        st->mnote[j] = 0x80u | note;
    }
}

/* Keys (j 0, channel 4) / Bass (j 1, channel 3): the raw value v (kept to
 * see a change): sound code - 1 as Program Change, the volume's level as
 * CC 7 ((level * 107) >> 4: 19 -> 127; None: 0), while our sound source
 * plays the channel. */
SS_COLD(ss_pcc)
static void ss_pcc(SsState *st, uint32_t j, uint32_t v)
{
    uint32_t c = j ? 0u : 1u, ki = v & 127u, bi = v >> 7;
    bi = ki ? SS_LV20(bi) : 0u;
    ki = ki ? ki - 1u : 0u;
    st->pg[j] = (float)bi * (0.1f * SS_V_GAIN);         /* the own voices' gain */
    if (!(st->bus && (st->bch >> c & 1u)) || mb_out_room(&st->out) < 5u) return;
    mb_out_msg(&st->out, (0xC0u + SS_CH0) | c, ki, 0u);
    mb_out_msg(&st->out, (0xB0u + SS_CH0) | c, 7u, (bi * 107u) >> 4);
    st->psent[j] = v;
}

/* The step's events into the voices: prepared by the look-ahead, else
 * now. Small, so the note start's call reads little cold code. */
SS_COLD(ss_apply)
static void ss_apply(SsState *st, const float *params)
{
    uint32_t j, a = st->pact;
    if (st->pkey != SS_EV_KEY(st->bar, st->step, st->pass) || st->psum != st->sum) {
        ss_events(st, params, st->bar, st->step, st->pass);
        a = st->pact;
#ifdef SS_PROBE
        SS_PM_OF(st)->miss++;
#endif
    }
    st->pkey = SS_EV_NONE;
    #pragma UNROLL(1)
    for (j = 0u; j < 4u; ++j, a >>= 2) {
        SsVoice *v = &st->vk[j];
        if (a & 2u) { v->inc = st->pinc[j]; v->gate = st->pgate[j]; v->tgt = 1.0f; }
        else if (a & 1u) v->gate = 0.0f;
        if (a & 3u) ss_note(st, j, a & 2u ? st->pnote[j] : 0u);
    }
    st->arp = st->parp;
    st->alast = st->palast;
}

/* Look-ahead, once per step in a call without a note start: the next
 * step's events prepared (the sequencer's step in ss_play, without its
 * stores). Nothing prepared for a count-in; whatever differs
 * at the step (an edit, a restart) fails the key there and ss_play prepares
 * again. */
SS_COLD(ss_look)
static void ss_look(SsState *st, const float *params)
{
    uint32_t step = st->step + 1u, bar = st->bar, pass = st->pass;
    st->pkey = SS_EV_NONE;
    if (st->cin) return;
    if (step == 16u) step = 0u;
    if ((step & (15u >> st->ms[SS_OPT_CPB])) == 0u && ++bar >= st->pn) {
        bar = st->pn;
        if (step == 0u) {
            bar = 0u;
            pass++;
        }
    }
    ss_events(st, params, bar, step, pass);
}

#ifdef SS_PROBE
/* ss_look timed (meter 8), and the last event call's meter 7 into the
 * event calls' min and 64-call mean (here: not in the event call) */
SS_COLD(ss_pm_ev)
static void ss_pm_ev(SsState *st, const float *params)
{
    SsMeter *m = SS_PM_OF(st);
    uint32_t te = TSCL, c, a;
    ss_look(st, params);
    a = TSCL - te;
    c = m->ec;
    m->ec = 0u;
    m->cur[8] = a;
    if (m->period == 0u || c == 0u) return;
    if (~c > m->emn) m->emn = ~c;
    if (~a > m->amn) m->amn = ~a;
    m->esum += c;
    if (++m->ecnt == 64u) { m->eav = m->esum >> 6; m->esum = 0u; m->ecnt = 0u; }
}
#endif

/* DrumBox knob k := v in its table row, and with rec in its patch record
 * row too (written only when it differs). Between scan calls only a value
 * that changed since the last write (no OS memory read); a scan call checks
 * all (DrumBox's own knob turns, a restored row, and after a patch change
 * the record the OS puts into the row, a few calls late: every call is a
 * scan call until the count-in ends, see pscan). */
SS_COLD(ss_db_col)
static void ss_db_col(SsState *st, const ZmFw *t, uint32_t k, uint32_t v, uint32_t rec)
{
    uint32_t slot = st->dslot;
    volatile uint32_t *p = (volatile uint32_t *)(uintptr_t)(t->tab + 44u * slot + 4u * (2u + k));
    if (!st->pscan && st->dcol[k] == v) return;
    st->dcol[k] = v;
    v |= k == SS_DB_TEMPO ? *p & SS_DB_READY : 0u;  /* the table word keeps DrumBox's ready bit */
    if (*p != v) *p = v;
    v &= ~SS_DB_READY;
    p = (volatile uint32_t *)(uintptr_t)(t->rec + 44u * slot + 4u * (2u + k));
    if (rec && *p != v) *p = v;
}

/* 1 when a SongBox sits in an earlier slot: this one is a second copy
 * (both would read and write the same Floppy and DrumBox; also while the
 * effect list is scrolled past SongBox), so it stays passive: the guitar
 * passes, nothing is written. The first slot wins (slot records: seen by
 * every copy, whether or not they share code). Also 1 when the own slot's
 * record no longer holds SongBox (being replaced in the effect list: the
 * new effect's id may be there before the last call; ss_drums would take
 * it for a DrumBox to drive). */
ZM_INLINE(ss_second)
static inline uint32_t ss_second(SsState *st)
{
    const ZmFw *t = zm_s_fw(&st->zm);
    uint32_t s, m, r = st->pscan ? 0u : st->sec;    /* the earlier slots: on scan calls */
    if (t && st->zm.slot < t->slots)
        for (s = st->pscan ? 0u : st->zm.slot; s <= st->zm.slot; ++s) {
            m = ZM_U32(t->rec + 44u * s + 4u) == SS_ID;
            if (m != (s == st->zm.slot)) r = 1u;
        }
    st->sec = r;
    return r;
}

/* The pedal's tempo for Tempo 0 ("Pedal"), as DrumBox's db_pedal_bpm, so a
 * DrumBox driven to its Pedal value plays the same BPM: the OS's tempo int,
 * the G1on family's global BPM; on the MS pedals the patch TEMPO, 8 B past
 * the zm_fws cursor word (MS-70CDR / MS-50G 0xC009C06C, MS-60B 0xC008C75C;
 * only the G1on row has no map stride), which MIDISTOMP keeps on the MIDI
 * clock's tempo in whole BPM. Else 120. */
ZM_INLINE(ss_pedal_bpm)
static inline float ss_pedal_bpm(const ZmFw *t)
{
    int b;
    if (!t) return 120.0f;
    b = (int)ZM_U32(t->mstride ? t->cursor + 8u : SS_G1_BPM);
    return (b >= 40 && b <= 250) ? (float)b : 120.0f;
}

/* Find DrumBox; write its knobs for the player's state (see SS_DB_ID). */
SS_COLD(ss_drums)
static inline void ss_drums(SsState *st, const float *params, uint32_t tempo)
{
    const ZmFw *t = zm_s_fw(&st->zm);  /* own rows of the known OS, 0 = none */
    uint32_t s, ds = ZM_NOSLOT, b, nb, tg, rh, sty, q, la, k, e, w, beat = 0u, fill = 0u;
    /* the record id test as for Floppy: (gid << 24) | fxid on every known OS */
    /* the slots scanned on scan calls; between them the last one found is
     * checked (it may have been replaced) */
    if (t) {
        if (st->pscan) {
            for (s = 0u; s < t->slots; ++s)
                if (ZM_U32(t->rec + 44u * s + 4u) == SS_DB_ID) { ds = s; break; }
        } else if (st->dslot < t->slots && ZM_U32(t->rec + 44u * st->dslot + 4u) == SS_DB_ID) {
            ds = st->dslot;
        }
        if (st->zm.slot < t->slots) {   /* the clock (SS_CK_SYNC); the state as the last call left it */
            volatile uint32_t *cw = (volatile uint32_t *)(uintptr_t)(t->tab + 44u * st->zm.slot + 4u * (2u + SS_K_TEMPO));
            b = *cw & 0xFFu;
            if (st->pn)                 /* a song: we lead (Play OFF = stopped) */
                b |= SS_CK_SYNC | (st->play && !st->cin ? SS_CK_PLAY : 0u) | st->step << SS_CK_SSH
                     | (st->dbar >> st->ms[SS_OPT_CPB] & 127u) << SS_CK_BSH
                     | tempo << SS_CK_TSH;
            if (*cw != b) *cw = b;
        }
    }
    st->dslot = ds;                     /* one store: the knob text reads it */
    /* a start waits for DrumBox's kit (rendered, checked), else the count-in's
     * first hits are silent and the song runs ahead of the drums */
    st->dok = ds == ZM_NOSLOT || st->dwt >= SS_DB_WAIT
              || (ZM_U32(t->tab + 44u * ds + 4u * (2u + SS_DB_TEMPO)) & SS_DB_READY) != 0u;
    if (ds == ZM_NOSLOT) {
        st->ddrv = 0u;
        return;
    }
    /* No song (an empty Floppy, or this effect only passing by while the
     * effect list is scrolled): leave DrumBox alone, and once give it back
     * its own values (table row BeatA..LenB := its patch record; ours went
     * only into the table) so it plays on its own again. */
    if (st->pn == 0u) {
        if (st->ddrv) {
            volatile uint32_t *tb = (volatile uint32_t *)(uintptr_t)(t->tab + 44u * ds + 8u);
            const volatile uint32_t *rc = (const volatile uint32_t *)(uintptr_t)(t->rec + 44u * ds + 8u);
            for (s = 0u; s <= SS_DB_LENB; ++s) tb[s] = rc[s];
            st->ddrv = 0u;
        }
        return;
    }
    /* Found while the song plays (added to the chain, or the song came
     * back): keep it stopped until our next bar line, then start it there,
     * so its bars line up with ours (2: wait for a step past 0, 1: for
     * step 0 again; the bar began within the last call). Not when the song
     * starts in this call (fire set): DrumBox starts with it. */
    if (!st->ddrv) st->dwait = (st->play && !st->fire) ? 2u : 0u;
    st->ddrv = 1u;
    if (st->dwait == 2u && st->step != 0u) st->dwait = 1u;
    if (st->dwait == 1u && st->step == 0u) st->dwait = 0u;
    /* Stopped (or waiting): no drums (LenA, LenB Skip). The other columns
     * are written too, so none of DrumBox's own values (a patch load puts
     * its record in the row) stay there when the song starts. */
    if (!st->play || st->dwait) {
        st->dtgt = SS_DB_NONE;
        la = SS_DB_SONG_OFF;
        goto wr;
    }
    /* A drum bar holds k = 1 << ms[SS_OPT_CPB] song bars, the playing one from dbar
     * on. Count-in: dbar stays 0, so its last bar's look-ahead is bar 0.
     * Fills count drum bars (dv, dpos), so they come as often at every
     * CH/BAR as at 1 (k = 1: dv = tg): the end fill at drum bar pn of the
     * song, the middle fill at drum bar 4 of every 8 of a run. */
    k = 1u << st->ms[SS_OPT_CPB];
    q = st->dbar < st->pn ? st->dbar : 0u;
    tg = (st->step < SS_DB_AHEAD || st->cin) ? q : (q + k < st->pn ? q + k : 0u);
    /* tg's pass: the next one when the look-ahead wraps to bar 1 */
    w = st->pass + (st->step >= SS_DB_AHEAD && !st->cin && q + k >= st->pn);
    la = st->step >= SS_DB_AHEAD;
    if (!la) st->dla = 0u;
    la &= !(st->cin | st->dla);         /* the next drum bar's look-ahead (pn <= k: the same bar) */
    if (tg != st->dtgt || la) {
        s = st->dv + la;
        st->dv = s < st->pn ? s : 0u;
        st->dpos += la;
        if (st->dtgt == SS_DB_NONE) st->dv = tg, st->dpos = 0u;   /* start (or joined at bar tg) */
        st->dla |= la;
        st->dtgt = tg;
        e = tg + k < st->pn ? tg + k : st->pn;      /* the next drum bar's first song bar */
        /* the drum bar's first song bar decides (DrumBox changes only at
         * its bar lines): a rest -> beat None, no fill (silent; a "Drums"
         * bar keeps the drums), else its rhythm */
        q = (st->bars[tg] & 31u) == SP_REST ? e : tg;
        if (q < e) {
            b = st->bars[q];
            rh = b >> 5;
            sty = ss_style(st, params, q, w);
            beat = sty + ss_bdelta[(ss_pat[sty * 4u + 3u] >> 12 & 3u) | ss_pat_names[sty + 1u] >> 30 << 2];
            s = e < st->pn ? e : 0u;
            nb = st->bars[s];
            /* the run ends: last bar, a rest, another rhythm, another style
             * (a Randm run at the song's wrap) */
            if (st->dv + 1u >= st->pn
                || (nb & 31u) == SP_REST || (nb >> 5) != rh || ss_style(st, params, s, w + (e >= st->pn)) != sty) {
                fill = ss_db_style[sty * 2u + 1u];           /* end fill */
                q = e;                                  /* the next drum bar starts a run */
            } else if ((st->dpos & 7u) == 3u) {         /* middle fill: drum bar 4 of every 8 of the run */
                fill = ss_db_style[sty * 2u];
            } else if (st->dpos & 1u) {                 /* every second drum bar: the bar2 fill (0 none) */
                fill = ss_bar2[ss_pat[sty * 4u + 2u] >> 12];
            }
        }
        if (q >= e) st->dpos = ~0u;     /* after an end fill or a rest */
        st->dbeat = beat;
        st->dfill = fill;
    }
    /* count-in until the last count bar's look-ahead (step 12), so its
     * next bar line is the song's bar 1 */
    la = st->cin > (uint32_t)(st->step >= SS_DB_AHEAD) ? SS_DB_SONG_CNT : SS_DB_SONG_ON;
wr:
    /* Tempo also in the record: DrumBox's page shows it, a save keeps it */
    ss_db_col(st, t, SS_DB_TEMPO, tempo, 1u);
    ss_db_col(st, t, SS_DB_LENB, 0u, 0u);
    ss_db_col(st, t, SS_DB_BEATA, st->dbeat, 0u);
    ss_db_col(st, t, SS_DB_FILLA, st->dfill, 0u);
    /* last: from Skip, DrumBox starts now */
    ss_db_col(st, t, SS_DB_LENA, la, 0u);
}

/* The other slots' live info blocks (fxinfo.h; live = valid at the
 * previous look too and the heartbeat moved since), slot s on this call
 * (the slots on SS_NSLOT calls in a row: one block's cold reads per call),
 * its bits updated in place: a DATA item at the Floppy widths, nothing
 * kept -> storage (zm.fxst); a USER item -> a storage user (zm.fxus); a
 * block whose CHANNELS item has our channels (3, 4): our sound source
 * (ssl) -> its CHANNELS (bch) and its first sound list (src, snm); the
 * source's slot without that: no source. Keys / Bass are sent again after the last
 * slot. A patch change or a gap clears the bits (fiok 0: no block counts
 * until seen live again). */
SS_COLD(ss_slist)
static void ss_slist(SsState *st, uint32_t d3, uint32_t me, uint32_t s)
{
    uint32_t a, p, q, w, hb, e, i, j, bc = 0u, sn = 0u, pl = 0u, ty = 0u, m = ~(1u << s);
    a = s == me ? 0u : fi_at_slot(d3, me, s);
    hb = a ? ((const FiHdr *)(uintptr_t)a)->hb : st->fihb[s];
    e = a && (st->fiok >> s & 1u) && hb != st->fihb[s];    /* live */
    st->fiok = (st->fiok & m) | (uint32_t)(a != 0u) << s;
    st->fihb[s] = hb;
    if (e) {
#pragma UNROLL(1)
        for (p = fi_first(a); p < a; p = q) {   /* one walk; the first item of each type counts */
            q = fi_next(p);
            w = *(const uint32_t *)(uintptr_t)p;
            if ((w & 255u) == FI_END || q > a) break;
            if ((w & 255u) >= 8u || (ty >> (w & 255u) & 1u)) continue;
            ty |= 1u << (w & 255u);
            w &= 0xFFFFFFu;
            if (w == FI_ITEM(FI_CHANNELS, 1u, 4u)) bc = *(const uint32_t *)(uintptr_t)(p + 4u);
            else if ((w & 255u) == FI_SOUNDS) sn = p;
            else if (w == FI_ITEM(FI_DATA, 0u, 4u)) pl = 1u;    /* the short form: the same nine knobs, no entries */
            else if (w == FI_ITEM(FI_DATA, 9u, 4u)) {
                pl = 1u;
#pragma UNROLL(1)
                for (i = 0u; i < 9u; i++)
                    if (*(const uint32_t *)(uintptr_t)(p + 4u + 4u * i) != ((i + 1u) | (uint32_t)zm_s_wid[i] << 8))
                        pl = 0u;
            }
        }
    }
    st->zm.fxst = (st->zm.fxst & m) | pl << s;
    st->zm.fxus = (st->zm.fxus & m) | (ty >> FI_USER & 1u) << s;
    if (bc >> SS_CH0 & 3u) {            /* our sound source: plays our channels */
        st->ssl = s;
        st->bch = bc >> SS_CH0;
        e = sn ? *(const uint32_t *)(uintptr_t)sn >> 8 & 255u : 0u;
        if (e > SS_NSND) e = SS_NSND;
        w = sn ? *(const uint32_t *)(uintptr_t)sn >> 16 & 255u : 0u;   /* entry width 2, 3 or 4 (4: the kind byte comes first) */
        if (w < 2u || w > 4u) e = 0u;
        q = w == 4u;                    /* the kind byte (width 4) is skipped */
        p = sn + 4u;
        if (e != st->src) {             /* a new list (its size changed; a patch change or gap, a source gone: src 0):
                                         * the names, and the knobs' maxes change: jump (a value past the new max
                                         * comes back). Not at every look: the copy cost ~30 % of a call */
            st->jreq = 1u;
#pragma UNROLL(1)
            for (i = 0u; i < e; i++, p += w) {
#pragma UNROLL(1)
                for (j = 0u; j < 3u; j++)   /* width 2: two characters, the third stays 0 */
                    st->snm[3u * i + j] = j + q < w ? *(const volatile uint8_t *)(uintptr_t)(p + q + j) : 0u;
            }
        }
        st->src = e;
        if ((e > 63u) != st->wide) {    /* Bass / Keys split again (the list's size is known now) */
            st->wide = e > 63u;
            ss_set_load(st);
        }
    } else if (st->ssl == s) {          /* it was: gone */
        st->bch = 0u;
        st->src = 0u;
    }
    if (s == SS_NSLOT - 1u)
        st->psent[0] = st->psent[1] = ~0u;  /* Keys / Bass again (the source may have restarted) */
}

/* One call of the player: the sequencer steps sample by sample; an event
 * (a 16th is thousands of samples long: at most one per call) takes effect
 * at the start of the call, up to 7 samples early (proto.py's renderer: at
 * its sample): notes to the sound source over the bus, or the own voices
 * (8 samples, summed in st->acc, added to both channels of ctx[5]). */
ZM_INLINE(ss_play)
static inline void ss_play(SsState *st, unsigned int *ctx)
{
    float *params = (float *)(uintptr_t)ctx[1];
    float *fx = (float *)(uintptr_t)ctx[5];
    float inc, s, bg, kg, len;
    uint32_t i, j, bi, lm, ev;

    if (st->hold) st->hold--;                       /* after a patch change */
    if (params[0] < 0.5f || st->pn == 0u || st->hold) {
        st->play = 0u;                              /* stopped */
    } else if (!st->play && !st->dok) {
        st->dwt++;                                  /* DrumBox's kit isn't ready: wait */
    } else if (!st->play) {                         /* start at bar 1 */
        st->dwt = 0u;
        st->play = 1u; st->bar = 0u; st->dbar = 0u; st->step = 0u; st->stepPh = 0.0f; st->fire = 1u;
        st->pkey = SS_EV_NONE; st->pla = 1u;        /* no events prepared */
        /* after a patch change with DrumBox: 2 count-in bars (its sounds
         * load; bass and keys wait), DrumBox plays them as hat quarters */
        st->cin = (st->cpend && st->dslot != ZM_NOSLOT) ? SS_COUNT_BARS : 0u;
        st->cpend = 0u;
        st->rseed = TSCL | 1u;                      /* Randm: new picks */
        st->pass = 0u;
        ss_swing(st, params);                       /* step 0 of the first drum bar */
        st->slen = 1.0f + st->swing;
    }
    if (!st->play) {
        for (j = 0u; j < 4u; ++j) st->vk[j].gate = 0.0f;
    }
    if (st->bar > st->pn) st->bar = 0u;              /* song got shorter (pn: rest to the drum bar's end) */
    j = ss_setv(st, SS_K_TEMPO, SS_TEMPO_MAX);       /* 0 = Pedal */
#ifdef SS_PROBE
    { uint32_t td = TSCL;
    ss_drums(st, params, j);
    SS_PM_OF(st)->cur[6] = TSCL - td; }
#else
    ss_drums(st, params, j);
#endif
    inc = (j ? (float)(39u + j) : ss_pedal_bpm(zm_s_fw(&st->zm))) * SS_STEP_PER_BPM;
    /* Keys (j 0), Bass (j 1): value = sound code | volume << 7: to the sound
     * source at a change (ss_pcc), the level for the own voices */
#pragma UNROLL(1)
    for (j = 0u; j < 2u; ++j) {
        bi = ss_bkv(st, j);
        if (bi != st->psent[j]) ss_pcc(st, j, bi);
    }
    kg = st->pg[0]; bg = st->pg[1];
    lm = 15u >> st->ms[SS_OPT_CPB];                 /* song bar line: step & lm == 0 */

    for (i = 0u; i < 8u; ++i) st->acc[i] = 0.0f;
    len = st->slen;                                 /* this 16th's length (swing) */
    ev = 0u;                                        /* 1 events */
    for (i = 0u; i < 8u && st->play; ++i) {
        st->stepPh += inc;
        if (st->stepPh >= len) {
            st->stepPh -= len;
            st->fire = 1u;
            st->pla = 1u;
            if (++st->step == 16u) st->step = 0u;
            if ((st->step & lm) == 0u) {        /* a song bar line (step 0: also a drum bar line) */
                if (st->cin) {
                    if (st->step == 0u) st->cin--;      /* a count-in bar ended */
                } else if (++st->bar >= st->pn) {
                    st->bar = st->pn;           /* ended inside a drum bar: rest up to its end */
                    if (st->step == 0u) {
                        st->bar = 0u;
                        st->pass++;             /* Randm picks again */
                    }
                }
                if (st->step == 0u) {
                    st->dbar = st->bar;
                    ss_swing(st, params);
                }
            }
            len = (st->step & st->swm) ? 1.0f - st->swing : 1.0f + st->swing;
            st->slen = len;
        }
        if (st->fire) {
            st->fire = 0u;
            if (!st->cin) ev = 1u;              /* count-in: silent */
        }
    }
#ifdef SS_PROBE
    { uint32_t te = TSCL;
#endif
    if (ev == 1u) {
        ss_apply(st, params);
    } else if (st->pla && st->play && st->stepPh >= 0.5f * len) {
        st->pla = 0u;                   /* mid-step: the next step's events */
#ifdef SS_PROBE
        ss_pm_ev(st, params);
#else
        ss_look(st, params);
#endif
    }
#ifdef SS_PROBE
    if (ev == 1u) SS_PM_OF(st)->ec = SS_PM_OF(st)->cur[7] = TSCL - te;
    SS_PM_OF(st)->info = st->step | ev << 4 | (st->bar & 127u) << 6; }
#endif
    SS_PART(6);                         /* (probe: drums, tempo, PC / CC, sequencer) */
#ifdef SS_PROBE
    { uint32_t tv = TSCL;
#endif
    /* the voices: the gate counts down (a note's end: note off on the bus);
     * a part our sound source plays skips the own voice: a sawtooth through
     * a one-pole low-pass, level stepped once per call, ramped over the 8
     * samples */
    for (j = 0u; j < 4u; ++j) {
        SsVoice *v = &st->vk[j];
        float g = j < SS_VB ? kg : bg, e0 = v->env, e, de, lp = v->lp, x;
        uint32_t ph = v->ip, pi;
        if (v->gate > 0.0f) {
            v->tgt *= SS_V_FALL;
            e = e0 + (v->tgt - e0) * SS_V_ATT;
        } else
            e = e0 * SS_V_REL;
        v->gate -= inc * (float)SS_BLK;
        v->env = e;
        if (v->gate <= 0.0f && st->mnote[j]) ss_note(st, j, 0u);   /* the note's length is over */
        if (st->bch >> (j < SS_VB ? 1u : 0u) & 1u) continue;
        if (g > 0.0f && (e0 > 1e-5f || e > 1e-5f)) {
            de = (e - e0) * 0.125f;
            pi = (uint32_t)(int)(v->inc * 2147483648.0f) << 1;
            for (i = 0u; i < SS_BLK; ++i) {
                ph += pi;
                x = (float)(int)ph * (1.0f / 2147483648.0f);
                lp += (x - lp) * SS_V_LP;
                e0 += de;
                st->acc[i] += lp * e0 * g;
            }
            v->ip = ph;
            v->lp = lp;
        }
    }
#ifdef SS_PROBE
    SS_PM_OF(st)->cur[3] += TSCL - tv; }
#endif
    for (i = 0u; i < 8u; ++i) {
        s = st->acc[i];                 /* the own voices (the old Volume's x2 limit) */
        if (s > 1.98f) s = 1.98f;
        if (s < -1.98f) s = -1.98f;
        fx[i] += s;
        fx[8u + i] += s;
    }
    SS_PART(7);                         /* (probe: voices, note offs, output) */
}

/* v (< 1000) as decimal digits + NUL at s, z != 0: always 3 digits
 * ("007"); returns the digits. */
SS_COLD(ss_num)
static uint32_t ss_num(char *s, uint32_t v, uint32_t z)
{
    uint32_t h = 0u, t = 0u, n = 0u;
    while (v >= 100u) { v -= 100u; h++; }
    while (v >= 10u) { v -= 10u; t++; }
    if (h | z) s[n++] = (char)('0' + h);
    if (h | t | z) s[n++] = (char)('0' + t);
    s[n++] = (char)('0' + v);
    s[n] = 0;
    return n;
}

/* Byte n of a knob name (<= 7 characters + NUL), written only when it
 * differs. Returns n + 1. */
SS_COLD(ss_nput)
static uint32_t ss_nput(volatile unsigned char *nm, uint32_t n, uint32_t c)
{
    if (n < 8u && nm[n] != (unsigned char)c) nm[n] = (unsigned char)c;
    return n + 1u;
}

/* String i of the text pool (SS_S_*). */
SS_COLD(ss_str)
static const char *ss_str(const SsConst *k, uint32_t i)
{
    const char *p = k->strs;
    while (i)
        if (*p++ == 0) --i;
    return p;
}


#define SS_T_NAME   8u                  /* ss_text k flag: the STATUS name line */
ZM_EXPAND_PRAGMA(CODE_SECTION(ss_text, ".text"))
ZM_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(ss_text))
static int ss_text(uint32_t k, uint32_t v, char *s);

/* page 1 name k (0-based) into nm (8 bytes): the name from the pool, the
 * rest NUL; STATUS: the playing bar "B:012", then the playing chord "Am"
 * and the arrow + next chord (the values show "Free:" "51" (the bits left
 * in knobs 4-9 and the storage) and "Used:" "55" (the song's bits), both
 * "Pack" while packing). Out of line: runs on a few calls only. */
SS_COLD(ss_name)
static void ss_name(SsState *st, uint32_t k, volatile unsigned char *nm)
{
    uint32_t v, num, n, w;
    const char *p;
#ifdef SS_PROBE
    uint32_t v2 = 0u, h, d, f;
    SsMeter *pm = SS_PM_OF(st);
#endif
    n = 0u; num = 0u; w = SS_S_WORD + SS_W_NONE;
    if (!st->stat)                      /* an unsaved song: every other ~1.5 s "Can't" "save:" "FULL!" ("Flop?", "Err") */
        w = st->unsv && st->blink
            ? SS_S_WORD + (k < 2u ? SS_W_CANT + k : SS_W_FULL - 1u + st->unsv)
            : SS_S_KNOB + (st->sel != 0u ? 0u : 3u + 3u * st->opt) + k;
    else
#ifdef SS_PROBE
    if (1) {                    /* load probe: "T" / "E" / "V" + peak % "/" mean % (the rest: dead) */
        uint32_t m = k == 0u ? 4u : k == 1u ? 1u : 3u;  /* meters 4 (whole), 1 (edits), 3 (voices) */
        n = ss_nput(nm, n, k == 0u ? 'T' : k == 1u ? 'E' : 'V');
        num = 2u; v = ss_pm_pct(pm, pm->pk[m]); v2 = ss_pm_pct(pm, pm->av[m]);
        pm->shown[k] = (v << 10) + v2;
    } else
#endif
    if (k == 0u) {              /* "B:" + bar, 3 digits ("B:001") */
        w = SS_S_WORD + SS_W_BAR;
        num = 2u; v = st->bar + 1u;     /* < 1000; num 2: 3 digits */
    } else {                    /* the playing chord / the arrow + next chord, written in place */
        n = (uint32_t)ss_text(k | SS_T_NAME, 0u, (char *)nm);
    }
    for (p = ss_str(st->k, w); *p; ++p) n = ss_nput(nm, n, (uint32_t)*p);
#ifndef SS_PROBE
    if (num) n += ss_num((char *)nm + n, v, num - 1u);  /* v < 1000 */
#else
    while (num) {               /* v < 3000; num 2: then "/" v2 */
        f = 0u;                 /* a digit written: zeros count from here */
        for (d = 1000u; d > 1u; d = d == 1000u ? 100u : d == 100u ? 10u : 1u) {
            h = 0u;
            while (v >= d) { v -= d; h++; }
            if (h | f) { n = ss_nput(nm, n, '0' + h); f = 1u; }
        }
        n = ss_nput(nm, n, '0' + v);
        if (--num) n = ss_nput(nm, n, '/');
        v = v2;
    }
#endif
    while (n < 8u) n = ss_nput(nm, n, 0u);
}

void SS_AUDIO_FUNC(unsigned int *ctx)
{
    unsigned int *magicSrc = (unsigned int *)(uintptr_t)ctx[12];
    unsigned int *magicDst = (unsigned int *)(uintptr_t)(*(unsigned int *)(uintptr_t)ctx[11]);
    volatile unsigned int *desc;
    uintptr_t base, end;
    SsState *st;
    uint32_t t0, i, busy, ch, rh, away;
#ifdef SS_PROBE
    SsMeter *pm;
    uint32_t tq;                        /* TSCL at the end of the last part */
#endif
    *magicDst = *magicSrc;
#ifdef CH_STAMP
    ch_stamp(ctx, TSCL);               /* chain meter: slot start */
#endif
#ifdef SS_X2
    /* cost probe: pass-through only (ctx[5] untouched); the test is never
     * false (slot < 1000) but unknown to the compiler: all code stays */
    if ((uint32_t)ctx[0] < 1000u) return;
#endif
#ifdef SS_W1
    /* headroom probe: pass-through + a busy wait of Keys % of a call
     * (1 % = 326 cycles); the test is never false (see SS_X2) */
    if ((uint32_t)ctx[0] < 1000u) {
        t0 = TSCL;
        i = zm_knob(((float *)(uintptr_t)ctx[1])[5u + SS_K_KEYS], 100u) * 326u;
        while ((uint32_t)(TSCL - t0) < i) {}
        return;
    }
#endif
    t0 = TSCL;

    desc = (volatile unsigned int *)(uintptr_t)ctx[3];
    if (!desc) return;
    base = (uintptr_t)desc[0];
    end = (uintptr_t)desc[1];
    end = (end & ~(uintptr_t)7u) - FI_TOP - FI_AREA;     /* the MIDI port and the info block */
    if (base == 0u || end <= base + sizeof(SsState) + 8u + SS_PM_BYTES) return;
    /* state at the arena's end below them (a following delay reads the start first) */
    st = (SsState *)((end - sizeof(SsState)) & ~(uintptr_t)7u);
#ifdef SS_PROBE
    pm = SS_PM_OF(st);
    if (pm->magic != SS_PM_MAGIC || ((float *)(uintptr_t)ctx[1])[0] < 0.5f) {
        for (i = 0u; i < sizeof(SsMeter); ++i) ((volatile uint8_t *)pm)[i] = 0u;
        pm->magic = SS_PM_MAGIC;
    }
    i = t0 - st->lastCall;              /* the period (before lastCall is set) */
    if (i != 0u && i <= SS_AWAY_CYC) {
        pm->perSum += i;
        if (++pm->perCnt == 4096u) {
            pm->period = pm->perSum >> 12;
            pm->perSum = pm->perCnt = 0u;
        }
    }
#endif

    /* the tail (~17 KB further: its own cache line) only after a gap:
     * ctx[3] is lent out only while this slot isn't called */
    if (st->magic != SS_MAGIC
        || (t0 - st->lastCall > SS_AWAY_CYC && st->tail != SS_MAGIC)) ss_fresh(st, ctx);
    st->k = &ss_c;
#ifdef SS_PARTS
    st->cpq = t0;
#endif
    /* Floppies (pfull: zm_s_poll) and the other slots (pscan: SongBox,
     * DrumBox; OS memory reads) every SS_POLL_CALLS calls, on two calls in
     * turn (one call's peak), and both after a reset, a gap or a patch
     * change; the poll also on a load or verify (+ save) call (the
     * Floppies as now). Edits, pack starts and knob jumps use the last
     * values (a verify catches a Floppy changed meanwhile). After a patch
     * change both every call while the song holds (hold) and through the
     * count-in (cin): the OS fills the slot rows from the new patch's
     * records a few calls late, so the first poll may still see the old
     * patch's Floppy (the old song) and DrumBox's row before its record
     * (its own Tempo, LenB). The count-in plays no bass / keys: the
     * poll's peak fits there. */
    zm_s_keep(&st->zm, ctx);
    ch = st->zm.ft ? ZM_U32(st->zm.ft->patch) : st->patch;    /* the patch number */
    away = t0 - st->lastCall > SS_AWAY_CYC || ch != st->patch;
    if (away) {                         /* another chain: no info block counts until seen live again */
        st->fiok = 0u;
        st->zm.fxst = 0u;
        st->zm.fxus = 0u;
        st->bch = 0u;
        st->src = 0u;
    }
    SS_PART(0);                         /* (probe: entry, zm_s_keep) */
    i = away || st->zm.magic != ZM_MAGIC || (st->hold | st->cin) != 0u;
    st->tick++;
    st->pfull = i || (st->lreq | st->vreq) != 0u || (st->tick & (SS_POLL_CALLS - 1u)) == 0u;
    st->pscan = i || (st->tick & (SS_POLL_CALLS - 1u)) == 1u;
    i = (st->tick & (SS_LOOK - 1u)) - (SS_LOOK - SS_NSLOT);
    if (i < SS_NSLOT)                   /* the last slot on the call before a poll too */
        ss_slist(st, (uint32_t)ctx[3], st->zm.slot, i);
    i = st->pfull ? zm_s_poll(&st->zm, ctx) | ss_own_dirty(st) : 0u;
    if (ss_second(st)) {                /* a second copy: passive; polled afresh */
        st->zm.magic = 0u;              /* (and the Floppy loaded) once it is the first */
        st->zm.posts = 0u;
        goto out;                       /* (one function end: a return costs code) */
    }
    SS_PART(1);                         /* (probe: info look, storage poll) */
    ss_g = st;                         /* the active copy (knob texts) */
    /* lock of the storage knobs 4-9: a look every SS_LLOOK calls */
    if (st->lk) st->lk--;
    else {
        const ZmFw *ft = zm_s_fw(&st->zm);
        uint32_t s = (uint32_t)ctx[0], x, j;
        st->lk = SS_LLOOK;
        st->lft = ft;
        if (!ft || s >= ft->slots || ZM_U32(ft->rec + 44u * s + 4u) != ZM_S_SELF || s != st->lslot) {
            st->lok = 0u;               /* no rows, not ours (being replaced) or moved: wait again */
            st->lwait = 0u;
            st->lslot = s;
        } else {
            volatile uint32_t *rr = (volatile uint32_t *)(uintptr_t)(ft->rec + 44u * s + 4u * SS_SCOL);
            if (!st->lok) {
                if (++st->lwait >= SS_LWAIT) {
#pragma UNROLL(1)
                    for (j = 0u; j < SS_NSET; ++j) { x = rr[j]; st->sh[j] = x; st->pend[j] = x; }
                    st->lok = 1u;
                }
            } else {
#pragma UNROLL(1)
                for (j = 0u; j < SS_NSET; ++j) {
                    x = rr[j];
                    if (x != st->sh[j] && x == st->pend[j])
                        st->sh[j] = x;          /* the same twice: another writer's */
                    st->pend[j] = x;
                }
            }
        }
    }
    st->bus = mb_out_tick(&st->out, ctx, MB_F_OUT) ? 1u : 0u;  /* MIDI out (our slot: not being replaced) */
    if ((st->tick & (SS_PUB - 1u)) == 3u) fi_publish(ctx, ss_info, 1u);   /* a storage user */
    if (i) {
        ss_own_get(st);
        st->lreq = 1u;
    }
    SS_PART(2);                         /* (probe: MIDI out, info publish) */
#ifdef SS_PROBE
    tq = TSCL;
    pm->cur[0] = tq - t0;
#endif
    st->parts = 1u + st->zm.nparts;    /* part 0 = knobs 4-9, then the storage */
    st->cap = SP_KEY_BITS + 3u * SS_N0(st->sopt) + SP_BUDGET * st->zm.nparts;
    /* patch change (a gap between calls, or another patch number): from bar 1 */
    i = ch;
    /* ctx[3] is lent out only while away: the checksums then, the bounds
     * every call; overwritten: empty song, reload from Floppy (next call) */
    if (st->n > SP_MAX_BARS || st->cn > SP_MAX_BARS || st->pn > st->n
        || (away && (ss_sum(st->bars, st->n) != st->sum || ss_sum(st->cand, st->cn) != st->csum))) {
        st->n = 0u; st->cn = 0u; st->pn = 0u;
        st->sum = 0u; st->csum = 0u;
        st->used = SP_KEY_BITS;
        st->packing = SS_PK_IDLE;
        st->vreq = 0u;
        st->zm.magic = 0u;
    }
    if (away) {
        st->rsk = ~st->rsk;             /* ss_style's run starts again */
        st->play = 0u;
        st->hold = SS_AWAY_HOLD;
        st->lslot = ~0u;
        st->cpend = 1u;                 /* count in (if DrumBox is there) */
        /* MENU settings: OCTAVE, CH/BAR as last loaded / saved (a load
         * this call overrides them) */
        ss_ms_set(st, st->fset);
    }
    st->patch = i;
    st->lastCall = t0;

    /* storage added or changed (same patch) while the song in RAM isn't
     * saved: save it there instead of loading */
    if (st->lreq && st->unsv && st->upatch == st->patch && st->cn) {
        st->lreq = 0u;
        st->ereq = 1u;
    }
    ss_edit(st, ctx);
    if (st->ereq) {
        st->ereq = 0u;
        ss_request_pack(st, SS_PK_EDIT);
    }

    if (st->sreq) {                     /* the one packer start */
        st->sreq = 0u;
        st->spn = ss_end(st->spsrc, st->spn);           /* songs: up to the first END */
        st->sopt = ss_own_used(st->spsrc, st->spn);     /* part 0's size: Rhy2 / Rhy3 used */
        sp_start(&st->pk, st->spsrc, st->spn, st->sparts, st->spre, SS_N0(st->sopt));
    }
    busy = !(st->lreq | st->vreq) && st->packing;
    rh = TSCL;                          /* the packer's start */
    for (i = 0u; busy && i < SS_MAX_STEPS; ++i) {      /* the one packer step site */
#ifdef SS_PROBE
        uint32_t ts = TSCL;
#endif
        if (sp_step(&st->pk)) { ss_pack_done(st); busy = 0u; }
#ifdef SS_PROBE
        ts = TSCL - ts;                 /* meter 9: the call's longest step */
        if (ts > SS_PM_OF(st)->cur[9]) SS_PM_OF(st)->cur[9] = ts;
#endif
        if ((uint32_t)(TSCL - rh) >= SS_CYC) busy = 0u;
    }
    /* the one unpack site; a verify (+ save) waits for a polled call (the
     * next one after the packer's last step): Floppies as now, not with
     * the packer in the same call */
    if (st->lreq | (st->vreq & st->pfull)) ss_unpack_job(st);

    if (st->jreq && !st->hold) ss_jump(st, ctx);   /* field knobs jump to the bar's values */
    SS_PART(3);                         /* (probe: state checks, edits, packer, load) */
    /* Page 1 knob maxes (descriptor +0x0C) follow the values each knob can
     * reach now: the OS draws a knob at value / max and stops a turned knob
     * at max. Bar MENU..STATUS (at least 2: max 1 draws an on/off switch),
     * Chord the MENU options or END..Rest, Rhythm ss_vmax (NO / YES on TRIM,
     * CLEAR: max 1, a switch). The jumps above stay as the fallback. Every
     * 8th call (own descriptor, written only when changed; its reads cost ~2 % of a call every call). */
    if ((st->tick & 7u) == 6u) {
        volatile unsigned int *d = (volatile unsigned int *)ZM_DESC + 12u * (2u + SS_K_BAR) + 3u;
        uint32_t mb = ss_limit(st->cn) + 1u;
        uint32_t mc = st->sel == 0u ? SS_NOPT - 1u : SS_CH_REST;
        uint32_t mr = ss_vmax(st), k, mx;
        if (mb < 2u) mb = 2u;
        for (k = 0u; k < 3u; ++k, d += 12u) {
            mx = k == 0u ? mb : k == 1u ? mc : mr;
            if ((k != 0u || !st->lreq) && d[0] != mx) d[0] = mx;
        }
    }
    SS_PART(4);                         /* (probe: knob maxes) */
#ifdef SS_PROBE
    i = TSCL;
    pm->cur[1] = i - tq;
    tq = i;
#endif
    /* STATUS, an unsaved song's warning: the next message every ~1.5 s (TSCL >> 28) */
    if (st->stat | st->unsv)
        st->blink = t0 >> 28 & 1u;
    /* redraw when a text shown changes: the countdown digit, STATUS's names
     * and values (playing bar) */
    i = ss_clr_digit(st->clr);
    if (st->stat)
        i ^= 1u << 3 ^ st->blink << 4 ^ st->bar << 12 ^ st->used << 6 ^ st->packing << 15 ^ st->cap << 20 ^ st->zm.nparts << 25;
    else if (st->unsv)
        i ^= st->blink << 4 ^ st->unsv << 5;
#ifdef SS_PROBE
    i ^= pm->shown[0] ^ pm->shown[1] << 11 ^ pm->shown[2] << 22;
#endif
    if (i != st->clrd) {
        st->clrd = i;
        if (st->zm.posts == 0u) { st->zm.posts = 1u; st->zm.postWait = 0u; }
    }
    /* page 1 names: Bar / Chord / Rhythm, on MENU the option's three words;
     * STATUS: built by ss_name. One name per call, in turn; all three after a
     * fresh state, at once when what they
     * show changes (the redraw key, Bar, the MENU option; the redraw then
     * waits until all three are written) and while a redraw is due. */
    i ^= st->sel << 7 ^ st->opt << 26 ^ st->stat << 31;
    if (i != st->nkey) {
        st->nkey = i;
        st->npend = 3u;
        if (st->zm.posts && st->zm.postWait < 2u) st->zm.postWait = 2u;
    }
    if (st->zm.posts) st->npend = 3u;
    if (st->npend) {
        uint32_t k = st->nk > 2u ? 0u : st->nk;    /* (overwritten while lent out) */
        volatile unsigned char *nm = (volatile unsigned char *)&ZM_DESC[12u * (2u + SS_K_BAR + k)];
        st->nk = k + 1u;
        st->npend--;
        ss_name(st, k, nm);
    }
    SS_PART(5);                         /* (probe: redraw key, knob names) */
#ifdef SS_PROBE
    pm->cur[2] = TSCL - tq;
#endif
#ifdef SS_X3
    /* cost probe: all but the player (sequencer, voices, DrumBox control);
     * never false, unknown to the compiler (see SS_X2) */
    if ((uint32_t)ctx[0] < 1000u) goto out;
#endif
#ifdef SS_PROBE
    ss_play(st, ctx);
    pm->cur[4] = TSCL - t0;
    pm->cur[5] = pm->cur[4] - pm->cur[1] - pm->cur[3] - pm->cur[6] - pm->cur[7];
    ss_pm_end(pm);
    if (t0 >> 28 != pm->tick) {         /* ~1.5 s */
        pm->tick = t0 >> 28;
        ss_pm_rec(pm, &st->zm);
    }
#else
    ss_play(st, ctx);
#endif
#if defined(CP_FIELD) && !defined(SS_PARTS)
    cp_end(&st->cp, TSCL - t0);        /* (calls that leave early to out: not counted) */
#endif
out:
    zm_s_post(&st->zm);                 /* last: the OS call ends the function */
}

/* ------------------------------------------------------------- knob texts */

/* Up to m characters of p into s (NUL-terminated); returns the length. */
ZM_INLINE(ss_cpy)
static inline int ss_cpy(char *s, const char *p, int m)
{
    int i;
    for (i = 0; i < m && p[i]; ++i) s[i] = p[i];
    s[i] = 0;
    return i;
}

/* Knob k (0-based), raw value v. One shared copy in .text (called by the
 * GetString_Ss* wrappers, PC-relative, no relocation). A text = s[0..n)
 * prefix + text pool string w (+ "m" for a minor chord), copied once at the
 * end; numbers go through the one digit routine: s[0..n), then v (0..299). */
static int ss_text(uint32_t k, uint32_t v, char *s)
{
    const SsState *st = (const SsState *)ss_g;
    uint32_t sw = k & SS_T_NAME;        /* STATUS name line: the chords (see ss_name) */
    k &= ~SS_T_NAME;
    uint32_t sel = 0u, stat = 0u, idx, h = 0u, t = 0u, w = ~0u;  /* w: text pool string (~0: a number) */
    int n = 0, m = 7;                   /* m: text length limit */
    if (st) { sel = st->sel; stat = st->stat; }
    idx = sel - 1u;
    if (k == SS_K_RHYTHM && st && sel == 0u && st->opt - SS_OPT_SET < SS_NSET)
        k = SS_K_RHY1 + st->opt - SS_OPT_SET;   /* MENU RHY1..KEYS: as the setting's knob was shown */
    if (k - SS_K_RHY1 < 3u) {           /* Rhy1..3: "Randm", pattern names (6 bits a character) */
        h = ss_pat_names[v < SS_NPAT ? v : SS_NPAT];
        for (; n < 5 && (t = h & 63u) != 0u; ++n, h >>= 6)
            s[n] = (char)(t + (t < 11u ? '0' - 1u : t < 37u ? 'A' - 11u : 'a' - 37u));
        s[n] = 0;
        return n;
    } else if (k >= SS_K_BASS) {        /* Bass / Keys: the list's sound name "PB", "Saw" (no list), "None" */
        h = v - 1u;                     /* the list entry (none: wraps) */
        w = v ? SS_S_INSTR : SS_S_INSTR + 1u;
        if (st && h < st->src) {      /* the entry's name characters */
            for (; n < 3 && st->snm[3u * h + n] >= 0x20u; ++n) s[n] = (char)st->snm[3u * h + n];
            s[n] = 0;
            return n;
        }
    } else if (k == SS_K_TEMPO) {       /* "Pedal", BPM (the table word may carry the clock: SS_CK_SYNC) */
        v &= 0xFFu;
        if (v == 0u) w = SS_S_WORD + SS_W_PEDAL;
        else v = 39u + (v > SS_TEMPO_MAX ? SS_TEMPO_MAX : v);
    } else if (!st) {
        /* plain number */
    } else if (k == SS_K_BAR) {
        if (v == 0u) w = SS_S_WORD + SS_W_MENU;
        else if (v > ss_limit(st->cn)) w = SS_S_WORD + SS_W_INFO;
    } else if (stat && !sw) {   /* STATUS values: "Free:" / "Used:" (blink), the bits (or "Pack") */
        if (k == SS_K_CHORD) w = SS_S_WORD + SS_W_FREE + st->blink;
        else if (st->packing) w = SS_S_WORD + SS_W_PACK;
        else {                          /* Used: the bits; Free: the bits left, over: the shortfall with a minus */
            v = st->used;
            if (!st->blink) {
                if (v > st->cap) { s[n++] = '-'; v -= st->cap; }
                else v = st->cap - v;
            }
            if (v > 999u) v = 999u;
        }
    } else if (stat) {      /* STATUS names: playing chord "Am", arrow + the next chord ("---": no song) */
        idx = st->bar;
        if (idx >= st->pn) {
            w = SS_S_WORD + SS_W_DASH3;
        } else {
            if (k == SS_K_RHYTHM) idx = idx + 1u < st->pn ? idx + 1u : 0u;    /* next bar (wraps) */
            h = st->bars[idx] & 31u;    /* 0..23 root * 2 + minor, "Rest", "Drums" */
            if (h == SS_B_END) h = SP_REST;
            if (k == SS_K_RHYTHM) {     /* glyph 0x1C (arrow), a space before a chord; <= 5 characters ("Drums" -> "Drum") */
                s[0] = 0x1C; n = 1; m = 5;
                if (h < 24u) s[n++] = ' ';
            } else { s[0] = s[1] = ' '; n = 2; m = 6; }     /* the playing chord: 2 spaces + <= 4 characters */
            w = SS_S_CHORD;
        }
    } else if (k == SS_K_CHORD) {
        if (sel == 0u)                  /* MENU options */
            w = SS_S_WORD + (v < SS_NOPT ? v : SS_NOPT - 1u);
        else if (v == SS_CH_END) w = SS_S_WORD + SS_W_END;
        else {
            h = v == SS_CH_DRUMS ? SP_DRUMS : v >= SS_CH_REST ? SP_REST : v - 1u;
            w = SS_S_CHORD;
        }
    } else if (k == SS_K_RHYTHM) {
        if (sel == 0u) {
            h = st->opt;
            if (h >= SS_OPT_SET && h < SS_OPT_TRIM)     /* B.VOL, K.VOL: 13 25 38 50 63 75 88 100 */
                v = (25u * v + 26u) >> 1;
            else if (h < SS_OPT_SET)    /* -1 / 0 / +1, 1 / 2 / 4 */
                w = SS_S_WORD + SS_W_OPTV + 3u * h + (v > 2u ? 2u : v);
            else                       /* TRIM, CLEAR: NO / YES / YES 5 .. YES 1, DONE */
                w = SS_S_WORD + (v ? SS_W_YES : st->cdone ? SS_W_DONE : SS_W_NO);
        } else if (idx >= st->cn || !SP_HAS_RHY(st->cand[idx] & 31u)) {
            w = SS_S_WORD + SS_W_DASH3; /* no rhythm: past the song end, a rest or END */
        } else {
            s[0] = 'R'; s[1] = 'h'; s[2] = 'y'; n = 3;      /* "Rhy1".."Rhy3" */
            v = (v > 2u ? 2u : v) + 1u;
        }
    }
    if (w != ~0u) {                     /* the one string copy */
        t = 0u;
        if (w == SS_S_CHORD) {          /* bar code h: root * 2 + minor, Rest 24, Drums 26 */
            w += h >> 1;                /* Rest 12, Drums 13 */
            t = h < 24u && (h & 1u);
        }
        n += ss_cpy(s + n, ss_str(st->k, w), m - n);
        if (t) { s[n++] = 'm'; s[n] = 0; }
        if (m == 5 || m == 6) {         /* spaces to m characters: the arrow text (5), so the arrow stays put
                                         * (MS right-aligns values, G1on centres those of 5 characters); the
                                         * playing chord's name (6) */
            while (n < m) s[n++] = ' ';
            s[n] = 0;
        }
        if (w ==SS_S_WORD + SS_W_YES && st->clr) {
            s[3] = ' '; s[4] = (char)('0' + ss_clr_digit(st->clr)); s[5] = 0;
            n = 5;
        }
        return n;
    }
    return n + (int)ss_num(s + n, v, 0u);
}

ZM_EXPAND_PRAGMA(CODE_SECTION(GetString_Ss1, ".text"))
int GetString_Ss1(unsigned int v, char *s) { return ss_text(0u, v, s); }
ZM_EXPAND_PRAGMA(CODE_SECTION(GetString_Ss2, ".text"))
int GetString_Ss2(unsigned int v, char *s) { return ss_text(1u, v, s); }
ZM_EXPAND_PRAGMA(CODE_SECTION(GetString_Ss3, ".text"))
int GetString_Ss3(unsigned int v, char *s) { return ss_text(2u, v, s); }

/* Storage knobs 4-9 (the settings, set on MENU): names and texts "Data".
 * Byte stores, no table (no .rela.dyn entry). */
ZM_EXPAND_PRAGMA(CODE_SECTION(GetString_SsData, ".text"))
int GetString_SsData(unsigned int v, char *s)
{
    (void)v;
    s[0] = 'D'; s[1] = 'a'; s[2] = 't'; s[3] = 'a'; s[4] = 0;
    return 4;
}

typedef void (*SsWrite)(float *dst, float v, float k);

/* Edit handler of knobs 4-9 (linker Param.edit; A4 = state, B4 = column
 * 5..10). The OS has just written the turned value: put the shadow back
 * into the table and record rows (only while the shadow's slot still holds
 * SongBox: an effect deleted before it moves it, and the old slot then
 * holds the next effect), then the usual state[7] tail call (target 0:
 * params[] of knobs 4-9 is unused: they hold the stream). */
ZM_EXPAND_PRAGMA(FUNC_CANNOT_INLINE(Ss_LockEdit))
ZM_EXPAND_PRAGMA(CODE_SECTION(Ss_LockEdit, ".text"))
void Ss_LockEdit(uint32_t *state, uint32_t col)
{
    volatile SsState *st = ss_g;
    union { uint32_t u; float f; } k;
    if (st && st->magic == SS_MAGIC && st->lok && st->lft && col - SS_SCOL < SS_NSET) {
        const ZmFw *t = st->lft;
        uint32_t c = col - SS_SCOL, v = st->sh[c], o = 44u * st->lslot + 4u * col;
        if (st->lslot < t->slots && ZM_U32(t->rec + 44u * st->lslot + 4u) == ZM_S_SELF && ZM_U32(t->patch) == st->patch) {
            *(volatile uint32_t *)(uintptr_t)(t->tab + o) = v;
            *(volatile uint32_t *)(uintptr_t)(t->rec + o) = v;
            st->pend[c] = v;
        }
    }
    k.u = 0x44306666u;
    ((SsWrite)(uintptr_t)state[7])((float *)(uintptr_t)(state[1] + 12u + 4u * col), 0.0f, k.f);
}
