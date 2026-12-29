/*
 * MelodyBox (MeloBox): a note sequencer / player, in development.
 *
 * Two tracks of steps. Knob 1 picks the mode: MENU (value 0), TRK1 (1,
 * default), TRK2 (2) or INFO (3).
 *
 * TRK1 / TRK2: knobs 1-3 show three neighbouring items of the track's
 * list: "" (empty), the steps 1..n (n = the LENGTH setting: 16, 32, 64 or
 * 128, both tracks), then "END"; both tracks share the scroll offset. A step's
 * name is its number (2 digits; after 99 again 00, 01, ..) plus its value:
 * "01___" rest, "01Hld" hold (the note before goes on), "01_C2" a natural
 * note, "01C#2" a sharp one (octaves 2..5: C2..C5). Knob 3 scrolls: its
 * value is the scroll offset, so turning it right moves the three knobs one
 * item on. Knob 2 edits the value of the step it shows (0 rest, 1..37 =
 * C2..C5, 38 hold; the grid itself keeps 1 hold, 2.. notes); on a scroll it jumps to the new step's value. Knob
 * texts: knob 1 "TRK1" / "TRK2", knob 2 its own name, knob 3 "SCRLL".
 * INFO is the last value of knob 1; it shows the play position and
 * alternates Free and Used bit counts as SongBox does.
 *
 * MENU (as SongBox's): knob 2 picks the option (text TEMPO, SOUND1, VOL1, SOUND2,
 * VOL2, LENGTH, GRID, CLEAR: YES counts down 5 s, then both tracks are emptied), the knob names spell its question, knob 3 gives the
 * answer: TEMPO Pedal (0, default: the pedal's tempo) or 40..250 BPM (39 +
 * value), LENGTH 16 / 32 / 64 / 128 steps and GRID 1/16 or 1/8 (a step's
 * length in playback) for both tracks, SOUND1 / SOUND2 the sound source's
 * sound for track 1 / 2 (code 0 = None: silent, then the sounds of the sound
 * list, see "Sound names" below; "Saw" while there is no list) and VOL1 /
 * VOL2 its volume (8 steps, shown 13 25 38 50 63 75 88 100; default sound 1 /
 * 3 at 63). A value past the list's size (another bank) shows at the max.
 * Back on a track, knobs 2 and 3 jump back to the step and its value.
 *
 * Saving (as SongBox's): the steps and settings are saved in the patch
 * after each change, packed with packer/melopack.h into a storage chain:
 * part 0 = MelodyBox's own knobs 4-9 (also each track's sound code and volume,
 * 9 bits: 6 + 3 bits, or 7 + 2 with a list of more than 63 sounds, see
 * MB_SND_X, stored XOR it so an empty part reads its defaults), then the storage
 * effects in its owner range (the slots after it up to the next storage
 * user, wrapping; storage users publish an fxinfo USER item, as MelodyBox
 * does): SndBank first (a live info block with DATA and CHANNELS items),
 * then the Floppies (DATA only) in their part marker order (bits 0..3 of a
 * Floppy's part: MB_FL_MARK + its place 1..4; an unmarked Floppy gets the
 * next marker). MB_PK_WAIT calls after the last edit the
 * packer starts (a few units per call, MB_PK_CYC TSCL cycles); its result
 * is decoded again and compared with the grids, then all parts are written
 * in one call. A melody that doesn't fit the chain (or doesn't decode
 * back) stays editable in RAM and knobs 1-3 blink "Can't" "save:" "FULL!"
 * until a save fits. A SOUND change is written straight into the own part. Loads:
 * the chain is polled every MB_POLL calls (MB_POLLF until loaded and
 * settled; the info blocks a call earlier); a change counts once two polls
 * agree and the storage rows equal their records (after a patch change the
 * OS fills the rows late; Floppy markers are written only once loaded and
 * settled). Not loaded yet (a fresh state, back after a gap of MB_AWAY_CYC
 * in the audio calls, another patch number) or the same chain with other
 * words (another writer): the chain is decoded into the grids. The chain
 * changed within MB_SETTLE polls of a load (a part late) or together with
 * the own part (a whole patch sent): loaded again. Until loaded and within
 * MB_SETTLE polls of a load, knob 2 / 3 moves are no edits. The chain itself changed
 * (a storage effect added or removed): the melody in RAM is
 * packed into it; until a save (or load) succeeds a melody that doesn't
 * fit is not refused (over: the edits stay, "Can't save: FULL!" blinks, nothing is
 * written), so it can be made smaller step by step. A SndBank before
 * MelodyBox with no MelodyBox between it and the previous storage user is
 * ours moved out of the owner range (MelodyBox moved behind it): the
 * stored melody can't be read whole, so nothing is loaded or saved (sv 0,
 * the RAM melody plays on, DrumBox keeps its own tempo) until it is back
 * in range. Unknown firmware: nothing is loaded or saved.
 *
 * Playback (footswitch on): the n steps of both tracks in a loop, a step =
 * a 16th or an 8th at the TEMPO setting: Pedal = the pedal tempo (the
 * firmware's global BPM, 120 if unknown). A note goes as a note on (pitch
 * p = MIDI MB_BASE + p, velocity MB_VEL) over the MIDI bus (midibus.h) to
 * a sound source in the chain (SndBank), track 1 on MIDI
 * channel 5, track 2 on channel 6 (one voice each; a new note's note on
 * follows the held note's note off), a note off at MB_GATE of its last
 * step (holds after it make it longer); a rest is silent. The port block
 * is the arena's last MB_PORT bytes, the own info block below it (the
 * state lies below both); it is kept up every call while the own slot's
 * record is ours. A track goes to the bus while a live info block in the
 * chain (fxinfo.h, polled with the sound list) says its channel is played,
 * else to its own voice (taken at every step start); on the bus its SOUND
 * goes first as Program Change (sound) + CC 7 (level, (level * 107) >> 4),
 * at a step start when it changed and again after every poll; footswitch
 * off: note offs, stop. A patch's first load starts the
 * loop again at step 1 (it may start playing before the melody is loaded).
 * A DrumBox in the chain (known firmware, no SongBox leading) plays its own
 * song on our clock (mb_drums): our TEMPO, stopped while we are, started
 * with our step 1 (or at our next bar line), its 16ths put on ours at each
 * quarter.
 * A SongBox in the chain with a song (RAM or Floppy) is the master: we play
 * on its clock (its Tempo table word, songbox.c SS_CK_SYNC): while it plays,
 * at its position (16ths from its song's bar 1, wrapped at our length), so
 * its tempo and swing; our TEMPO and the footswitch's start / stop aren't
 * used (footswitch off mutes). SongBox drives DrumBox then; with an empty
 * song we lead, as without SongBox.
 * A MelodyBox before us in the chain leads in the same way (no SongBox clock):
 * we play its step (its clock word ck in its state, read every call, found in
 * mb_drums), its Tempo and PLAY;
 * only the first one drives DrumBox. The second one plays MIDI channels 7-8
 * (st->choff), a third its own voices.
 *
 * Own voices: with no sound source playing its channel (or an unknown
 * firmware) a track plays on one of MelodyBox's own simple voices (the notebus probe's:
 * a sawtooth through a one-pole low-pass, fast attack, slow fall while
 * held, short release), added to both ctx[5] channels; of the SOUND
 * settings only the level is used (taken at a note on).
 *
 * Sound names: SOUND1 / SOUND2 show the sound list of the first other
 * effect that publishes one (src/common/fxinfo/fxinfo.h; SndBank does),
 * read at every storage poll; knob 3's range follows its length. With no
 * list they show "Sw" (the own voice) and knob 3 sets only the level (the
 * sound part stays for when the list is back).
 *
 * The names are the descriptor entries of knobs 1-3, rewritten by the audio
 * callback every call (the OS may restore them). When a name changed, the
 * screen is redrawn (3 Event_post calls, ZM_POST_GAP calls apart, only while
 * this effect is on screen and the firmware is known: zmenu.h's table).
 * The knob maxes (descriptor +0x0C) follow the mode. Jumps write the own
 * patch columns, so they need a known firmware (else a knob keeps its
 * position and a turn sets the value from there). Audio passes through
 * (plus the own voices, see above).
 *
 * Knobs 4-9 are storage (the first part of the saved chain, 8+8+8+8+27+8
 * bits): names and texts "Data", locked as
 * SndBank's: a turn is undone by the edit handler (Mb_LockEdit) from a
 * shadow; a record value that differs from the shadow and was the same at
 * the previous look (MB_LOOK calls apart) is another writer's (zmenu) and
 * goes into the shadow. The shadow is first taken MB_LWAIT looks after a
 * fresh state or a slot change; until then turns pass.
 */

#include <stdint.h>

#define ZM_STREAM      1
#define ZM_DESC        _Fx_SFX_MeloBox_Desc
#define ZM_MAGIC       0x4D425831u      /* "MBX1" */
#define ZM_FLOPPY_FXID 530u             /* zmenu.h needs it; storage is found by fxinfo DATA items */
#include "zmenu.h"
#define MB_MSG_CALLED                   /* mb_out_msg: one called copy */
/* the own port / info header: the area's end (checked at the entry) */
#define MBX_AREA_END(d) (*(const volatile uint32_t *)(uintptr_t)((d) + 4u) & ~7u)
#define MB_OWN_PORT(d)  (MBX_AREA_END(d) - MB_PORT)
#define FI_OWN_HDR(d)   (MBX_AREA_END(d) - FI_TOP - FI_HDR)
#include "midibus.h"
#include "fxinfo.h"
#ifdef CH_STAMP
#include "chainmeter.h"                 /* chain meter stamp, probe builds only */
#endif
#ifdef CP_FIELD
#include "cpuprobe.h"                   /* load meter, probe builds only */
#endif
#include "melopack.h"
#include <c6x.h>                        /* TSCL */
#ifdef MB_SELFTEST
#include "melodybox_selftest.h"         /* generated by build.py --selftest */
#endif

#pragma CODE_SECTION(Fx_SFX_MeloBox, ".audio")

#ifdef MB_SELFTEST
#define MB_MAGIC  0x4D425447u           /* "MBTG": the self-test build's layout */
#define MB_TUNITS 1u                    /* self-test: packer units per call */
#else
#ifdef MB_FULLWHY
#define MB_MAGIC  0x4D42585Au           /* "MBXZ": the FULL-reason test build's layout */
#else
#define MB_MAGIC  0x4D42585Bu           /* "MBX["; new value on any state layout change */
#endif
#endif
#define MB_NKNOB  3u                    /* knobs showing items */
#define MB_DCHK   7u                    /* calls between two descriptor checks, minus 1 */
#define MB_MODE   0u                    /* knob 1 (0-based): MENU / TRK1 / TRK2 / INFO */
#define MB_EDIT   1u                    /* knob 2: the step's value / MENU option */
#define MB_SCRLL   2u                    /* knob 3: the scroll offset / MENU answer */
#define MB_INFO   3u                    /* knob 1's last value: status display */
#define MB_RESET  4u                    /* temporary mode: jump MENU / track knobs after load */
#define MB_TRACK(m) ((m) == 1u || (m) == 2u)
#define MB_NTRK   2u                    /* tracks */
#define MB_MAXN   128u                  /* most steps */
#define MB_MAXK3  211u                  /* knob 3 build max (run time: n - 1 / the option's max) */
#define MB_MAXVAL 38u                   /* knob 2 build max: 0 rest, 1 hold, 2..38 notes */
#define MB_REST   0u
#define MB_HOLD   1u
/* knob 2's value <-> a step value: the knob lists 0 rest, 1..37 notes, 38
 * hold (Hld last); the grid keeps 0 rest, 1 hold, 2.. notes */
#define MB_G2K(g) ((g) == MB_HOLD ? MB_MAXVAL : (g) > MB_HOLD ? (g) - 1u : (g))
#define MB_K2G(k) ((k) == MB_MAXVAL ? MB_HOLD : (k) ? (k) + 1u : 0u)
#define MB_NOPT   8u                    /* MENU options: */
#define MB_O_TEMPO 0u                   /* TEMPO: 0 Pedal, else 39 + value BPM (40..250) */
#define MB_O_SND  1u                    /* SOUND1, SOUND2 (options 1, 3): track 1 / 2's sound code, 0 None, 1.. the list's sounds */
#define MB_O_VOL  2u                    /* VOL1, VOL2 (options 2, 4): track 1 / 2's volume step 0..7 (shown 13 25 38 50 63 75 88 100) */
#define MB_O_LEN  5u                    /* LENGTH: n = 16 << value (both tracks) */
#define MB_O_GRID 6u                    /* GRID: 0 = 1/16, 1 = 1/8 (both tracks) */
#define MB_O_CLEAR 7u                   /* CLEAR: 0 NO, 1 YES (countdown, then both tracks empty; the value stays 0) */
#define MB_ISSND(o) ((o) == MB_O_SND || (o) == MB_O_SND + 2u)   /* option o is SOUND1 / SOUND2 */
#define MB_ISSV(o) ((o) - MB_O_SND < 4u)                        /* SOUND1, VOL1, SOUND2, VOL2 */
#define MB_CLR_SEC 5513u                /* audio calls per second (44100 / 8) */
#define MB_CLR_N   5u                   /* CLEAR: "YES 5" .. "YES 1", then cleared */
/* Part 0 holds each track's sound code and volume in 9 bits, split by the sound list's size (st->wide: more than 63
 * sounds, SndBank2): code 6 bits + step 3 bits, or code 7 bits + 2 bits (stored 0..3 = steps 1 3 5 7). Stored
 * XOR MB_SND_X: an empty part reads sound 1 / 3 at step 4 (63 %, or 75 % when wide: the same bits in both splits). */
#define MB_SND_X(t) (257u + 2u * (t))
/* The volume step u on the 20 scale (2 5 7 10 12 14 17 19), as SongBox's */
#define MB_LV20(u) ((((u) + 1u) * 19u + 4u) >> 3)
#define MB_OMAX(o) ((o) == MB_O_TEMPO ? MP_TEMPO_MAX : (o) == MB_O_LEN ? 3u : (o) >= MB_O_GRID ? 1u /* GRID, CLEAR */ \
                    : 7u)               /* VOL (the sounds' max: mb_o3) */
#define MB_MAXSND 127u                  /* sounds used of a sound list: the 7-bit code field's largest value (0 = None) */
#define MB_FXID   522u                 /* own effect id (mirrors FXID in build.py) */
#define MB_ID     ((7u << 24) | MB_FXID)    /* own slot record word */
#define MB_DB_ID  ((7u << 24) | 520u)   /* DrumBox (SFX 520): follows the playback */
#define MB_SB_ID  ((7u << 24) | 521u)   /* SongBox (SFX 521): drives DrumBox itself */
#define MB_DB_TEMPO 8u                  /* DrumBox's Tempo word in its row (2 + knob index) */
#define MB_DB_SYNC  0x100u              /* its sync bits (drumbox.c DB_SYNC ..): synced, */
#define MB_DB_PLAY  0x200u              /* playing, the quarter of our bar (2 bits), */
#define MB_DB_QSH   10u
#define MB_DB_T     0x1000u             /* flipped at each quarter / poll while stopped */
#define MB_DB_R     0x2000u             /* flipped at each start at step 1: DrumBox starts its song again */
#define MB_DB_READY 0x4000u             /* set by DrumBox: kit rendered (a start waits for it) */
#define MB_DB_WAIT  65536u              /* calls a start waits for it at most (~11.9 s; an older DrumBox) */
#define MB_SB_COL   8u                  /* SongBox's Tempo word in its row (2 + knob index 6): its clock */
#define MB_SB_SYNC  0x100u              /* songbox.c SS_CK_*: a song can play, */
#define MB_SB_PLAY  0x200u              /* it plays (not in the count-in), */
#define MB_SB_SSH   10u                 /* the 16th of the drum bar (4 bits), */
#define MB_SB_BSH   14u                 /* the drum bar from the song's bar 1 (7 bits), */
#define MB_SB_TSH   21u                 /* its Tempo (8 bits, 0 = Pedal) */
#define MB_SB_HOLD  64u                 /* calls the last clock word stays (a Tempo turn writes the plain value) */
#define MB_BASE   36u                   /* MIDI note of pitch 0 (C2: a bass octave) */
#define MB_VEL    100u                  /* note on velocity */
#define MB_GATE   0.75f                 /* note off at this part of the step */
#define MB_PH_PER_BPM 1.2093726e-05f    /* 16ths per audio call (8 samples) per BPM */
#define MB_G1_BPM 0x1181BB2Cu           /* G1on family: the global BPM int */
#define MB_NOSLOT 0xFFu
#define MB_SCOL   5u                    /* storage knobs 4-9: patch columns 5..10 */
#define MB_NS     6u
#define MB_LOOK   64u                   /* calls between lock looks (~12 ms) */
#define MB_LWAIT  16u                   /* looks before the shadow is taken (~190 ms) */
#define MB_V_ATT  0.25f                 /* own voices: attack, env += (tgt - env) MB_V_ATT per call */
#define MB_V_FALL 0.9998f               /* held note: tgt *= MB_V_FALL per call (~0.9 s) */
#define MB_V_REL  0.97f                 /* note off: env *= MB_V_REL per call (~6 ms) */
#define MB_V_LP   0.25f                 /* low-pass: lp += (saw - lp) MB_V_LP (~1.7 kHz) */
#define MB_V_GAIN 0.06f                 /* at level 10 (x1): SndBank's PB part level (244 / 4096) */
#define MB_POLL     1024u               /* calls between storage polls (~186 ms) once loaded and settled */
#define MB_POLLF    256u                /* ... before that (not loaded, settling): ~46 ms */
#define MB_PK_WAIT  2048u               /* calls after the last edit before packing (~0.37 s) */
#define MB_PK_CYC   1000u               /* packer TSCL cycles per call (at least one unit) */
#define MB_PK_MAX   8u                  /* most packer units per call (also when TSCL is stopped) */
#define MB_FULL     8192u               /* diagnostic marker duration (~1.5 s) */
#define MB_AWAY_CYC 9000000u            /* a TSCL gap between calls that means away (~50 ms) */
#define MB_PSTAB    4u                  /* polls the rows hold still after a patch change before they are loaded (~186 ms) */
#define MB_SETTLE   32u                 /* polls after a load: a chain change loads again (~1.5 s) */
#define MB_FL_MARK  11u                 /* Floppy part marker: MB_FL_MARK + its place 1..4 */
#define MB_NW       (4u * MP_MAXPARTS)  /* storage words */

/* State right below the info block's place (fxinfo.h: the arena's last
 * FI_TOP + FI_AREA bytes, MIDI port included; 64-B aligned, the MIDI out
 * state first), magic at both ends. */
typedef struct {
    MbOut out;                          /* MIDI out (midibus.h) */
    uint32_t bus;                       /* 1: the port is ours this call (mb_out_tick ran) */
    uint32_t magic0;
    uint32_t posts, postWait;           /* redraws left, calls until the next */
    uint32_t nkey[2];                   /* knob names: what they show at the last build (nkey[0] bit 31: built) */
    uint32_t used, cap;                 /* storage bits including the key and sound settings */
    uint32_t nvi;                       /* descriptor check: the next item (0..23 name characters, 24 / 25 knob maxes) */
    uint32_t nvt;                       /* descriptor check: calls until the next item */
    uint32_t mxc[2];                    /* knob 2 / 3 maxes as written into the descriptor */
    uint32_t fwc, fwx;                  /* zm_fw_ok() once (as zmenu): the result, its inverse (a mismatch: again) */
    uint32_t npend;                     /* knob names still to build after a change (bit k: knob k; one per call) */
    union {
        uint8_t bytes[MB_NKNOB][8];
        uint32_t words[MB_NKNOB][2];
    } nmc;                              /* knob names as written into the descriptor */
    uint32_t mode;                      /* 0 MENU, 1 TRK1, 2 TRK2, 3 INFO (4: jump after load) */
    uint32_t off, edit, k3;             /* scroll offset; knob 2 / knob 3 values as last seen */
    uint32_t opt, ov[MB_NOPT];          /* MENU option shown; values: tempo, sound 1, volume 1, sound 2, volume 2, length code, grid, clear */
    uint32_t wide;                      /* the sound list has more than 63 sounds: sound fields 7 bits + 2 volume, else 6 + 3 */
    uint32_t clr, clrc, cdone;          /* CLEAR countdown: seconds left (shown), calls left of this second; DONE shown until touched */
    uint8_t  grid[MB_NTRK][MB_MAXN];    /* step values per track: 0 rest, 1 hold, 2 + pitch */
    uint32_t play, step, len;           /* playing, step 0.., loop length in steps */
    float    ph;                        /* position in the step, 0..1 */
    uint32_t fw, bch;                   /* at the step start: zm_fw_ok(), channels a sound source plays (srcch >> choff) */
    uint32_t ck;                        /* our clock word for a follower: MB_SB_SYNC, + PLAY, step, Tempo at a step start */
    uint32_t choff;                     /* MIDI channel offset: 4 first MelodyBox in the chain, 6 second, 8 later (own voices) */
    uint32_t mnote[MB_NTRK], on[MB_NTRK];   /* per track: MIDI note sent last, a note is on */
    uint32_t psent[MB_NTRK];            /* per track: SOUND sent as Program Change + CC 7 (~0: send) */
    uint32_t vph[MB_NTRK], vinc[MB_NTRK], vgate[MB_NTRK];  /* own voice per track: phase, step per sample, note held */
    float    venv[MB_NTRK], vtgt[MB_NTRK], vlp[MB_NTRK];   /* own voice per track: level, its target, low-pass */
    float    vgn[MB_NTRK];              /* own voice per track: gain (SOUND's level, at the note on) */
    uint32_t src;                       /* sounds in the sound list (fxinfo), 0 = none: SOUND shows the own voice */
    uint32_t snm[MB_MAXSND];            /* the list's entries: kind, then up to 3 name characters (NUL padded; 2 / 3 B entries: no kind) */
    uint32_t srcch;                     /* channels played by live sound sources (fxinfo channels items, polled) */
    uint32_t chs[MB_NSLOT];             /* per slot: its channels as a source paired with us (mb_slist) */
    uint32_t sns;                       /* the slot of the sound list in snm + 1 (0: none) */
    uint32_t snk;                       /* the list as last copied: its block's sum ^ slot (0: copy again) */
    uint32_t fihb[MB_NSLOT];            /* per slot: the info block's heartbeat at the previous poll */
    uint32_t fiok;                      /* bit s: slot s had a valid info block at the previous poll */
    uint32_t dpl, dkp;                  /* bit s: slot s's live block offers storage (DATA): Floppy /
                                         * a sound source too (CHANNELS: SndBank) */
    uint32_t usr;                       /* bit s: slot s's live block has a USER item (a storage user) */
    uint32_t lk, lfw, lslot, lwait, lok;    /* lock: calls to the next look, its fw, slot, looks waited, shadow valid */
    uint32_t sh[MB_NS], pend[MB_NS];    /* lock: shadow (storage knobs' record values), values at the last look */
#ifndef MB_SELFTEST
    uint32_t sv;                        /* storage: 1 = loaded (saves allowed) */
    uint32_t pk, pwait, snd;            /* packer: 0 idle, 1 waiting, 2 running; calls left; a SOUND to write */
    uint32_t tick, last;                /* calls to the next poll; TSCL at the previous call */
    uint32_t np, sb, sig;               /* chain as polled: parts, SndBank is part 1, layout */
    uint32_t sbout;                     /* chain as polled: our SndBank is outside the owner range (mb_chain) */
    uint32_t psig, ppatch;              /* the previous poll's layout and patch number */
    uint32_t pst;                       /* polls left before a loaded patch's rows count as filled */
    uint32_t csig, cpatch;              /* as last loaded / saved */
    uint32_t full, over;                /* brief failure marker; over: the RAM melody isn't saved yet */
#ifdef MB_FULLWHY
    uint32_t why;                       /* test build: the check a save failed (1..7) */
#endif
    uint32_t unset, settle;             /* the poll saw rows unlike their records; polls left of the settle window */
    uint32_t pslot[MP_MAXPARTS];        /* slot of part q (part 0: the own) */
    uint32_t rw[MB_NW], pw[MB_NW], cw[MB_NW];  /* storage words: this poll, the previous, last loaded / saved */
    uint32_t sov[3];                    /* TEMPO, LENGTH, GRID as last saved (= ov[0], ov[5], ov[6]) */
    uint32_t dslot, dt, dwait;          /* DrumBox: slot (MB_NOSLOT none); MB_DB_T, MB_DB_R as last written; calls waited */
    uint32_t sbslot, sbw, sbage;        /* SongBox: slot (MB_NOSLOT none), its last clock word, calls since */
    uint32_t lead, lst;                 /* the first MelodyBox before us: its slot + 1 (0: we lead), its state address */
    uint8_t  sgrid[MB_NTRK][MB_MAXN];   /* the grids as last saved (a refused edit goes back) */
    uint8_t  vgrid[MB_NTRK][MP_MAXN];   /* the packer's result decoded again */
    MpJob    job;                       /* the packer */
#else
    uint32_t ti, tres, trep;            /* self-test: next decode vector, result, report timer */
    uint8_t  tgrid[2][MP_MAXN];         /* self-test: decoded grids */
#if MB_SELFTEST == 2
    uint32_t pi, pgo;                   /* self-test: next pack vector, its job started */
    MpJob    job;                       /* self-test: the pack job */
#endif
#endif
#ifdef CP_FIELD
    CpMeter cp;
#endif
#ifdef MB_PARTS
    CpMeter cpp[8];                     /* load probe: the call's parts (MB_PART) */
#endif
#ifdef CH_REPORT
    ChMeter ch;                         /* chain meter report (chainmeter.h), probe builds only */
#endif
    uint32_t stx[2];                    /* knob 2's step text without the size warning (its bottom row) */
    uint32_t itx[2][2];                 /* INFO knobs 2, 3: the bottom row text (Free: / Used:, the count) */
    uint32_t magic1;
} MbState;

static volatile MbState *mb_g = 0;      /* for the knob text callbacks */
#ifdef MB_SELFTEST
#define MB_FULLNZ(st) 0u                /* (no storage in the self-tests) */
#define MB_WARNING(st) 0u
#else
#define MB_FULLNZ(st) ((st)->over != 0u)
#define MB_WARNING(st) ((st)->over && (TSCL >> 28 & 1u))
#endif

/* Own voices: phase step per sample of MIDI notes 0..11 (8.18 .. 15.4 Hz,
 * 2^32 = one cycle at 44.1 kHz); note n = mb_inc[n mod 12] << (n / 12). */
static const uint32_t mb_inc[12] = {
    796254u, 843601u, 893765u, 946911u, 1003217u, 1062871u,
    1126073u, 1193033u, 1263974u, 1339134u, 1418763u, 1503127u,
};

/* The info block's record (fxinfo.h): a storage user. */
static const uint32_t mb_info[1] = { FI_ITEM(FI_USER, 0u, 0u) };

/* Note letters (index = pitch class + 1); sharps: 2, 4, 7, 9, 11. */
static const char mb_letter[13] = ".CCDDEFFGGAAB";
#define MB_SHARPS 0xA94u                /* bit i set: letter i is a sharp */

/* Texts: one pool of NUL-terminated strings (string i = mb_str(i)), <= 7
 * characters each. Knob texts (knob 1's = its value), MENU answers, then
 * the MENU questions (the names of knobs 1, 2, 3 per option, one word per
 * knob). */
#define MB_S_MODE   0u                  /* MENU, TRK1, TRK2, INFO */
#define MB_S_SCRLL   4u
#define MB_S_OPT    5u                  /* TEMPO, SOUND1, VOL1, SOUND2, VOL2, LENGTH, GRID, CLEAR */
#define MB_S_PEDAL  13u                 /* TEMPO 0 (the others: the BPM digits) */
#define MB_S_NO     14u                 /* CLEAR: NO, YES, DONE */
#define MB_S_LEN    17u                 /* 16 .. 128 */
#define MB_S_GRID   21u                 /* 1/16, 1/8 */
#define MB_S_Q      23u                 /* 3 words per option */
#define MB_S_FULL   47u                 /* an unsaved edit: the warning names of knobs 1, 2, 3 */
#define MB_S_NONE   50u                 /* SOUND code 0 */
#define MB_S_SAW    51u                 /* SOUND without a sound list: the own voice */
#define MB_VBASE(o) ((o) == MB_O_LEN ? MB_S_LEN : MB_S_GRID)
static const char mb_strs[] =
    "MENU \0" "TRK1 \0" "TRK2 \0" "INFO\0" "SCRLL\0"
    "TEMPO\0" "SOUND1\0" "VOL1\0" "SOUND2\0" "VOL2\0" "LENGTH\0" "GRID\0" "CLEAR\0"
    "Pedal\0"
    "NO\0" "YES\0" "DONE\0"
    "16\0" "32\0" "64\0" "128\0"
    "1/16\0" "1/8\0"
    "Song\0" "tempo\0" "is:\0"          /* TEMPO */
    "Trk1\0" "sound\0" "is:\0"          /* SOUND1 */
    "Trk1\0" "level\0" "is:\0"          /* VOL1 */
    "Trk2\0" "sound\0" "is:\0"          /* SOUND2 */
    "Trk2\0" "level\0" "is:\0"          /* VOL2 */
    "Steps\0" "in\0" "song:\0"          /* LENGTH */
    "Step\0" "grid\0" "is:\0"           /* GRID */
    "Clear\0" "the\0" "song?\0"         /* CLEAR */
    "Can't\0" "save:\0" "FULL!\0"      /* an unsaved edit doesn't fit the storage */
    "None\0" "Saw\0"
#ifdef MB_FULLWHY
    "F:1\0" "F:2\0" "F:3\0" "F:4\0" "F:5\0" "F:6\0" "F:7\0"     /* test build: why a save was refused */
#endif
    ;

/* String i of the pool. */
#pragma CODE_SECTION(mb_str, ".text")
#pragma FUNC_CANNOT_INLINE(mb_str)
#pragma FUNC_INTERRUPT_THRESHOLD(mb_str, 1)
static const char *mb_str(uint32_t i)
{
    const char *p = mb_strs;
#pragma UNROLL(1)
    while (i) {
        if (*p++ == 0) i--;
    }
    return p;
}

/* INFO knob names. Knob 1: "INFO" while stopped, else "S:" + the step
 * number. Knobs 2, 3: the note sounding on track k - 1 (its length's note
 * symbol: font 0x17 16th, 0x18 8th, 0x19 quarter, 0x1A half; "." dotted;
 * then the name; blank for a rest or while stopped); the bottom row text
 * (Free: / Used:, then the count) goes to itx for mb_text. */
#pragma CODE_SECTION(mb_info_name, ".text")
#pragma FUNC_CANNOT_INLINE(mb_info_name)
static void mb_info_name(volatile MbState *st, uint32_t k,
                         volatile unsigned char *nm, uint32_t blink)
{
    uint32_t x = 0u, h = 0u, t = 0u, lo = 0u, hi = 0u, il = 0u, ih = 0u;
    volatile uint32_t *dst = (volatile uint32_t *)nm;
    if (k == 0u && !st->play)
        lo = 'I' | 'N' << 8 | 'F' << 16 | 'O' << 24;
    else if (k == 1u) {
        il = blink ? 'U' | 's' << 8 | 'e' << 16 | 'd' << 24
                   : 'F' | 'r' << 8 | 'e' << 16 | 'e' << 24;
        ih = ':';
    } else {
        uint32_t neg = 0u;
        if (k == 0u) x = st->step + 1u;
        else {
            neg = !blink && st->used > st->cap;    /* over: Free shows the shortfall with a minus */
            x = blink ? st->used : neg ? st->used - st->cap : st->cap - st->used;
        }
        h = (x * 41u) >> 12;            /* x / 100, exact for x < 1000 */
        x -= 100u * h;
        t = (x * 205u) >> 11;           /* x / 10 */
        x -= 10u * t;
        if (k == 0u) {
            lo = 'S' | ':' << 8 | ('0' + h) << 16 | ('0' + t) << 24;
            hi = '0' + x;
        } else {
            il = h ? ('0' + h) | ('0' + t) << 8 | ('0' + x) << 16 :
                 t ? ('0' + t) | ('0' + x) << 8 : '0' + x;
            if (neg) il = '-' | il << 8;
        }
    }
    if (k) {
        const volatile uint8_t *gr = st->grid[k - 1u];
        uint32_t i = st->step, e, l, o, c;
        st->itx[k - 1u][0] = il;
        st->itx[k - 1u][1] = ih;
        if (st->play && i < st->len) {
#pragma UNROLL(1)
            while (i && gr[i] == MB_HOLD) i--;
            x = gr[i];
            if (x - 2u < MB_MAXVAL - 1u) {         /* (a rest, or a hold at step 1: blank) */
                for (e = i + 1u; e < st->len && gr[e] == MB_HOLD; e++) ;
                l = (e - i) << st->ov[MB_O_GRID];     /* in 16ths (GRID is 0 / 1) */
                o = 31u - _lmbd(1u, l);   /* glyph 0x17 + o: 1, 2, 4, 8 16ths */
                if (o > 3u) o = 3u;
                x -= 2u;                /* pitch 0..36 */
                c = '2' + ((x * 43u) >> 9);        /* octave (x / 12) */
                x = x - 12u * (c - '2') + 1u;      /* letter index 1..12 */
                lo = (0x17u + o) | (uint32_t)mb_letter[x] << 8;
                e = MB_SHARPS >> x & 1u;
                lo |= e ? '#' << 16 | c << 24 : c << 16;
                if (o && l == (3u << o >> 1)) {    /* dotted (a 16th has no dotted form) */
                    if (e) hi = '.';
                    else lo |= '.' << 24;
                }
            }
        }
    }
    st->nmc.words[k][0] = lo;
    st->nmc.words[k][1] = hi;
    dst[0] = lo;
    dst[1] = hi;
}

/* Track t's sound code and volume step as one value (to see a change). */
#pragma FUNC_CANNOT_INLINE(mb_sv)
#pragma CODE_SECTION(mb_sv, ".text")
static uint32_t mb_sv(const volatile MbState *st, uint32_t t)
{
    return st->ov[MB_O_SND + 2u * t] | st->ov[MB_O_VOL + 2u * t] << 7;
}

/* MENU option o: knob 3's value (max 0) or its max (max 1). The sounds' max:
 * the list's size (code 0 = None, then its sounds); with no list (loading) the
 * field's range, so a stored sound is never clamped. Out of line: four calls
 * from the knob code. */
#pragma FUNC_CANNOT_INLINE(mb_o3)
#pragma CODE_SECTION(mb_o3, ".text")
static uint32_t mb_o3(const volatile MbState *st, uint32_t o, uint32_t max)
{
    uint32_t m = MB_ISSND(o) ? (st->src ? st->src : 63u + 64u * st->wide) : MB_OMAX(o), v = st->ov[o];
    return max ? m : v > m ? m : v;     /* a value past the max (another bank): at the max */
}

/* Send one note event (note 0 = off) of track t: while a sound source
 * plays channel t + 1 + st->choff (st->bch, taken at the step start) over the
 * MIDI bus on that channel (the held note's note off first, then the new note on),
 * else to the track's own voice.
 * st->on[t]: a note is held (the caller's). Out of line: called at note
 * events only, from five places (inlined, each copy cost ~140 B). */
#pragma FUNC_CANNOT_INLINE(mb_send)
#pragma CODE_SECTION(mb_send, ".text")
static void mb_send(volatile MbState *st, uint32_t t, uint32_t note)
{
    MbOut *mo;
    uint32_t cnt, oct;
    if (!(st->bch >> t & 1u)) {
        if (note) {                     /* the track's own voice */
            cnt = st->ov[MB_O_SND + 2u * t] ? MB_LV20(st->ov[MB_O_VOL + 2u * t]) : 0u;    /* None: silent */
            st->vgn[t] = (float)cnt * (0.1f * MB_V_GAIN);
            oct = (note * 43u) >> 9;    /* note / 12, exact below 128 */
            st->vinc[t] = mb_inc[note - 12u * oct] << oct;
            st->vgate[t] = 1u;
            st->vtgt[t] = 1.0f;
        } else
            st->vgate[t] = 0u;
        return;
    }
    /* the bus: only into the own port (a removed sound source just stops
     * listening; a poll and the next step start find out) */
    if (!st->bus) return;               /* the own slot is being replaced */
    mo = (MbOut *)&st->out;             /* a plain local pointer: keeps midibus inlined */
    if (st->on[t]) mb_out_msg(mo, 0x80u | (t + st->choff), st->mnote[t], 64u);
    if (note) {
        mb_out_msg(mo, 0x90u | (t + st->choff), note, MB_VEL);
        st->mnote[t] = note;
    }
}

#ifndef MB_SELFTEST
/* Track t's SOUND to the sound source playing its channel: Program Change
 * (sound) + CC 7 (level), only into the own port (st->bus). Out of line:
 * rarely run. */
#pragma FUNC_CANNOT_INLINE(mb_pcc)
#pragma CODE_SECTION(mb_pcc, ".text")
static void mb_pcc(volatile MbState *st, uint32_t t)
{
    MbOut *mo = (MbOut *)&st->out;      /* a plain local pointer: keeps midibus inlined */
    uint32_t v = mb_sv(st, t), c = v & 127u, l = c ? MB_LV20(v >> 7) : 0u;    /* None: level 0 */
    if (!st->bus || mb_out_room(mo) < 5u) return;
    mb_out_msg(mo, 0xC0u | (t + st->choff), c ? c - 1u : 0u, 0u);
    mb_out_msg(mo, 0xB0u | (t + st->choff), 7u, (l * 107u) >> 4);
    st->psent[t] = v;
}

/* Storage code: rarely run, one copy in .text, called */
#define MB_COLD(f) MP_COLD(f)

/* The chain as it is now -> st->pslot, np, sb, sig and its words -> st->rw
 * (missing parts 0): part 0 the own knobs 4-9, then in the owner range
 * SndBank (the first one) and the Floppies in marker order (both found by
 * their fxinfo DATA items as of the last mb_slist: st->dkp, st->dpl); with `mark`
 * the other Floppies in range (unmarked, a repeated marker) get the next
 * markers. st->unset: a storage row (own knobs 4-9, SndBank, the Floppies
 * in range) differs from its record: after a patch change the OS fills the
 * rows from the records late, so nothing is marked and the poll doesn't
 * count. */
MB_COLD(mb_chain)
static void mb_chain(volatile MbState *st, const ZmFw *t, uint32_t me, uint32_t mark)
{
    uint32_t ns = t->slots, inr = 0u, np = 1u, sb = 0u, mf = 0u, i, s, f, q, c, p, v, sh, sig;
    uint32_t dk = st->dkp, dp = st->dpl;
    st->pslot[0] = me;
#pragma UNROLL(1)
    for (i = 1u; i < ns; i++) {         /* owner range: up to the next storage user */
        s = me + i; if (s >= ns) s -= ns;
        if (st->usr >> s & 1u) break;
        inr |= 1u << s;
    }
    st->unset = 0u;
#pragma UNROLL(1)
    for (s = 0u; s < ns; s++) {         /* rows as their records */
        if (s != me && !((inr & (dk | dp)) >> s & 1u)) continue;
#pragma UNROLL(1)
        for (c = s == me ? 3u : 0u; c < 9u; c++) {
            p = 44u * s + 4u * (2u + c);
            if ((ZM_U32(t->tab + p) ^ ZM_U32(t->rec + p)) & ((1u << zm_s_wid[c]) - 1u)) st->unset = 1u;
        }
    }
    if (st->unset) mark = 0u;
#pragma UNROLL(1)
    for (i = 1u; i < ns && !sb; i++) {  /* SndBank */
        s = me + i; if (s >= ns) s -= ns;
        if ((inr & dk) >> s & 1u) {
            st->pslot[1] = s;
            sb = 1u;
            np = 2u;
        }
    }
    /* none in range: a SndBank before us, back to the previous storage user,
     * is ours moved out of the range (as after moving MelodyBox behind it)
     * unless that user is another MelodyBox (then it is that one's) */
    st->sbout = 0u;
    if (!sb) {
        f = 0u;                         /* a SndBank seen before us */
#pragma UNROLL(1)
        for (i = 1u; i < ns; i++) {
            s = me + ns - i; if (s >= ns) s -= ns;
            if (st->usr >> s & 1u) {
                if (ZM_U32(t->rec + 44u * s + 4u) != MB_ID) st->sbout = f;
                break;
            }
            if (dk >> s & 1u) f = 1u;
        }
    }
#pragma UNROLL(1)
    for (f = 1u; f <= 4u; f++)          /* Floppies with markers, in marker order */
#pragma UNROLL(1)
        for (i = 1u; i < ns; i++) {
            s = me + i; if (s >= ns) s -= ns;
            if (((inr & dp) >> s & 1u) && (ZM_U32(t->tab + 44u * s + 8u) & 15u) == MB_FL_MARK + f) {
                if (np < MP_MAXPARTS) st->pslot[np++] = s;
                inr &= ~(1u << s);
                mf = f;
                break;
            }
        }
    if (mark)
#pragma UNROLL(1)
        for (i = 1u; i < ns; i++) {     /* the other Floppies: the next markers */
            s = me + i; if (s >= ns) s -= ns;
            if (((inr & dp) >> s & 1u) && mf < 4u && np < MP_MAXPARTS) {
                mf++;
                zm_set_col(t, s, 2u, (ZM_U32(t->tab + 44u * s + 8u) & 0x1FF0u) | (MB_FL_MARK + mf));
                st->pslot[np++] = s;
            }
        }
    sig = np | sb << 4;
#pragma UNROLL(1)
    for (q = 0u; q < MP_MAXPARTS; q++) {
        st->rw[4u * q] = 0u; st->rw[4u * q + 1u] = 0u; st->rw[4u * q + 2u] = 0u; st->rw[4u * q + 3u] = 0u;
        if (q >= np) continue;
        s = st->pslot[q];
        sig |= s << (8u + 4u * q);
#pragma UNROLL(1)
        for (c = q ? 0u : 3u, p = 0u; c < 9u; c++) {    /* part 0: columns 5..10 */
            v = ZM_U32(t->tab + 44u * s + 4u * (2u + c)) & ((1u << zm_s_wid[c]) - 1u);
            sh = p & 31u;
            st->rw[4u * q + (p >> 5)] |= v << sh;
            if (sh + zm_s_wid[c] > 32u) st->rw[4u * q + (p >> 5) + 1u] |= v >> (32u - sh);
            p += zm_s_wid[c];
        }
    }
    st->np = np;
    st->sb = sb;
    st->cap = MP_OWN_START + 3u * MP_NTOKS(np, sb);
    st->sig = sig;
}

/* The polled chain is the saved one now: words, layout, patch number. */
MB_COLD(mb_take)
static void mb_take(volatile MbState *st, uint32_t patch)
{
    uint32_t i;
#pragma UNROLL(1)
    for (i = 0u; i < MB_NW; i++) {
        st->cw[i] = st->rw[i];
        st->pw[i] = st->rw[i];
    }
    st->csig = st->sig;
    st->psig = st->sig;
    st->cpatch = patch;
    st->ppatch = patch;
}

/* The grids and TEMPO / LENGTH / GRID as saved now (or back to the saved ones). */
MB_COLD(mb_keep)
static void mb_keep(volatile MbState *st, uint32_t back)
{
    uint32_t i, k;
#pragma UNROLL(1)
    for (k = 0u; k < MB_NTRK; k++)
#pragma UNROLL(1)
        for (i = 0u; i < MB_MAXN; i++) {
            if (back) st->grid[k][i] = st->sgrid[k][i];
            else st->sgrid[k][i] = st->grid[k][i];
        }
#pragma UNROLL(1)
    for (i = 0u; i < 3u; i++) {         /* TEMPO, LENGTH, GRID (options 0, 5, 6) */
        k = i ? i + 4u : 0u;
        if (back) st->ov[k] = st->sov[i];
        else st->sov[i] = st->ov[k];
    }
}

/* SOUND1 / VOL1 / SOUND2 / VOL2 from part 0's polled words (bits 4..21, XOR
 * MB_SND_X), split by the sound list's size (wide). Again when wide changes
 * (the list is seen after the load). */
MB_COLD(mb_sndr)
static void mb_sndr(volatile MbState *st)
{
    uint32_t t, x, w = st->wide;
#pragma UNROLL(1)
    for (t = 0u; t < MB_NTRK; t++) {
        x = (st->rw[0] >> (MP_KEY_BITS + t * MP_SND_BITS) ^ MB_SND_X(t)) & 511u;
        st->ov[MB_O_SND + 2u * t] = x & (63u + 64u * w);
        x >>= 6u + w;
        st->ov[MB_O_VOL + 2u * t] = w ? 2u * x + 1u : x;
    }
}

/* Load: the polled chain's words -> grids, TEMPO, LENGTH, GRID and the
 * sounds (own part, bits 4..21); the knobs jump to them. */
MB_COLD(mb_load)
static void mb_load(volatile MbState *st, uint32_t patch)
{
    uint32_t n, s8, tp, x;
    n = mp_unpack((const uint32_t *)st->rw, st->np, st->sb, st->grid[0], st->grid[1],
                  &s8, &tp, &st->used);
    st->ov[MB_O_TEMPO] = tp;
    x = 27u - _lmbd(1u, n);             /* log2(n) - 4: 16 .. 128 -> 0 .. 3 */
    st->ov[MB_O_LEN] = x > 3u ? 3u : x;
    st->ov[MB_O_GRID] = s8;
    mb_sndr(st);
    if (st->off >= n) st->off = n - 1u;
    if (!st->sv || patch != st->cpatch)
        st->play = 0u;                  /* first load of a patch: playback starts again at step 1 */
    else
        st->len = n;                    /* another writer: the loop takes the new length now */
    mb_keep(st, 0u);
    mb_take(st, patch);
    st->mode = MB_RESET;                /* the knobs jump to the loaded values */
    st->pk = 0u;
    st->snd = 0u;
    st->full = 0u;
    st->over = 0u;
    st->settle = MB_SETTLE;
    st->sv = 1u;
}

/* The sounds and volumes into words w (part 0, bits 4..21, XOR MB_SND_X). */
MB_COLD(mb_sndw)
static void mb_sndw(volatile MbState *st, volatile uint32_t *w)
{
    uint32_t t, v = 0u, wd = st->wide;
#pragma UNROLL(1)
    for (t = 0u; t < MB_NTRK; t++)
        v |= ((st->ov[MB_O_SND + 2u * t] | (st->ov[MB_O_VOL + 2u * t] >> wd) << (6u + wd)) ^ MB_SND_X(t)) << (t * MP_SND_BITS);
    w[0] = (w[0] & ~(0x3FFFFu << MP_KEY_BITS)) | v << MP_KEY_BITS;
}

/* Write the packer's words into the chain's parts (only changed columns;
 * Floppy markers by place, SndBank's part unmarked; the own knobs' lock
 * shadow follows). */
MB_COLD(mb_write)
static void mb_write(volatile MbState *st, const ZmFw *t, const volatile uint32_t *w)
{
    uint32_t q, c, p, v, sh, s, o, sbp;
#pragma UNROLL(1)
    for (q = 0u; q < st->np; q++) {
        s = st->pslot[q];
        sbp = st->sb && q == 1u;
#pragma UNROLL(1)
        for (c = q ? 0u : 3u, p = 0u; c < 9u; c++) {
            sh = p & 31u;
            v = w[4u * q + (p >> 5)] >> sh;
            if (sh + zm_s_wid[c] > 32u) v |= w[4u * q + (p >> 5) + 1u] << (32u - sh);
            v &= (1u << zm_s_wid[c]) - 1u;
            if (q && c == 0u && !sbp)
                v = (v & ~15u) | (MB_FL_MARK + q - st->sb);
            o = 44u * s + 4u * (2u + c);
            *(volatile uint32_t *)(uintptr_t)(t->tab + o) = v;
            *(volatile uint32_t *)(uintptr_t)(t->rec + o) = v;
            if (!q) {
                st->sh[c - 3u] = v;
                st->pend[c - 3u] = v;
            }
            p += zm_s_wid[c];
        }
    }
}

/* The packer finished: save if it fits the chain and decodes back to the
 * grids; otherwise keep the edit in RAM and show the warning until it fits. */
MB_COLD(mb_done)
static void mb_done(volatile MbState *st, const ZmFw *t, uint32_t me)
{
    uint32_t n = 16u << st->ov[MB_O_LEN], ok, s8, tp, i, k, v, prev;
#ifdef MB_FULLWHY
    uint32_t un;
    st->why = st->job.err ? 1u : !st->job.parts ? 2u : st->job.parts > st->np ? 3u : 0u;
#endif
    ok = !st->job.err && st->job.parts && st->job.parts <= st->np;
    if (ok) {
#ifdef MB_FULLWHY
        un = mp_unpack((const uint32_t *)st->job.words, st->np, st->sb, st->vgrid[0], st->vgrid[1],
                       &s8, &tp, &st->used);
        st->why = un != n ? 4u : s8 != st->ov[MB_O_GRID] ? 5u : tp != st->ov[MB_O_TEMPO] ? 6u : 0u;
        ok = !st->why;
#else
        ok = mp_unpack((const uint32_t *)st->job.words, st->np, st->sb, st->vgrid[0], st->vgrid[1],
                       &s8, &tp, &st->used) == n
             && s8 == st->ov[MB_O_GRID] && tp == st->ov[MB_O_TEMPO];
#endif
#pragma UNROLL(1)
        for (k = 0u; k < MB_NTRK && ok; k++)
#pragma UNROLL(1)
            for (i = 0u, prev = MB_REST; i < n && ok; i++) {    /* as mp_start's normalising */
                v = st->grid[k][i];
                if (v > MB_MAXVAL || (v == MB_HOLD && prev == MB_REST)) v = MB_REST;
                ok = st->vgrid[k][i] == v;
                prev = v;
            }
#ifdef MB_FULLWHY
        if (!ok && !st->why) st->why = 7u;
#endif
    }
    if (ok) {
        mb_sndw(st, st->job.words);
        mb_write(st, t, st->job.words);
        mb_chain(st, t, me, 0u);
        mb_take(st, ZM_U32(t->patch));
        mb_keep(st, 0u);
        st->over = 0u;
    } else {
        st->over = 1u;
        st->full = MB_FULL;
    }
    st->used = MP_OWN_START + st->job.bits;
    st->pk = 0u;
}

/* The other slots' live info blocks (fxinfo.h; live = valid at the
 * previous poll too and the heartbeat moved since: a stale block, whose
 * heartbeat may differ from a fresh state's copy, never counts at once),
 * slot s on this call (the slots on calls in a row before the poll: one
 * block's cold reads per call), its bits updated in place. Sound sources:
 * the channels their channels items say they play -> st->chs[s], st->srcch
 * (all slots; ours: 5, 6); the first slot's sounds item ->
 * st->src, st->snm (st->sns: its slot + 1; none: src 0). A list change while
 * MENU shows a SOUND: knob 3 jumps to its value (its range changed) and
 * the screen is redrawn. Storage: a DATA item of the 9 knobs at the field
 * widths (zm_s_wid) -> st->dpl (nothing kept: a Floppy; with a CHANNELS
 * item too: a sound source -> st->dkp, SndBank) (any other layout is not
 * ours); a USER item -> st->usr (storage users: the owner range ends
 * there). After the last slot the SOUNDs are sent again (st->psent). */
MB_COLD(mb_slist)
static void mb_slist(volatile MbState *st, uint32_t d3, uint32_t me, uint32_t s, uint32_t last)
{
    uint32_t dd = d3 - 12u * me, a, p, q, t, sn = 0u, w, hb, n = 0u, i, e, chg = 0u, pl = 0u, d, bc = 0u,
             m = ~(1u << s), snp = 0u, nw = 4u;
    a = s == me ? 0u : fi_at_slot(dd, 0u, s);  /* dd: slot 0's descriptor */
    hb = a ? ((const FiHdr *)(uintptr_t)a)->hb : st->fihb[s];
    e = a && (st->fiok >> s & 1u) && hb != st->fihb[s];    /* live */
    st->fiok = (st->fiok & m) | (uint32_t)(a != 0u) << s;
    st->fihb[s] = hb;
    if (e) {                            /* sn: item types seen (the first of each type counts); pl: a storage
                                         * DATA item at the Floppy widths, nothing kept; bc: its channels */
#pragma UNROLL(1)
        for (p = fi_first(a); p < a; p = q) {   /* one walk */
            q = fi_next(p);
            w = *(const uint32_t *)(uintptr_t)p;
            t = w & 255u;
            if (t == FI_END || q > a) break;
            if (t < 8u && !(sn >> t & 1u)) {
                sn |= 1u << t;
                w &= 0xFFFFFFu;
                if (w == FI_ITEM(FI_CHANNELS, 1u, 4u))
                    bc = *(const uint32_t *)(uintptr_t)(p + 4u);
                else if (w == FI_ITEM(FI_DATA, 0u, 4u))
                    pl = 1u;                /* the short form: the same nine knobs, no entries */
                else if (w == FI_ITEM(FI_DATA, 9u, 4u)) {
                    pl = 1u;
#pragma UNROLL(1)
                    for (i = 0u; i < 9u; i++) {
                        d = *(const uint32_t *)(uintptr_t)(p + 4u + 4u * i) ^ ((i + 1u) | (uint32_t)zm_s_wid[i] << 8);
                        if (d) pl = 0u;
                    }
                } else if (t == FI_SOUNDS) {
                    n = w >> 8 & 255u;
                    if (n > MB_MAXSND) n = MB_MAXSND;
                    nw = w >> 16 & 255u;    /* entry bytes: 4 (kind + name), 3 or 2 (name characters only) */
                    if (nw < 2u || nw > 4u) n = 0u;
                    snp = p;
                }
            }
        }
    }
    st->chs[s] = bc;                    /* a source's channels */
    d = 0u;
#pragma UNROLL(1)
    for (i = 0u; i < MB_NSLOT; i++) d |= st->chs[i];
    st->srcch = d;
    i = sn >> FI_CHANNELS & 1u;         /* a sound source */
    st->dpl = (st->dpl & m) | (pl & ~i) << s;
    st->dkp = (st->dkp & m) | (pl & i) << s;
    st->usr = (st->usr & m) | (sn >> FI_USER & 1u) << s;
    if (snp && (!st->sns || s < st->sns)
        && (hb = ((const FiHdr *)(uintptr_t)a)->sum ^ s) != st->snk) {  /* the first slot's sound list, only when
                                         * its block changed (the copy cost ~15-25 % of a call at every poll) */
        st->sns = s + 1u;
        st->snk = hb;
#pragma UNROLL(1)
        for (i = 0u; i < n; i++) {      /* entries of 2, 3 or 4 bytes as words (width 4: the kind in byte 0; else the name
                                         * only, shifted up): mb_text checks the characters */
            e = 0u;
#pragma UNROLL(1)
            for (d = 0u; d < nw; d++) e |= (uint32_t)*(const volatile uint8_t *)(uintptr_t)(snp + 4u + nw * i + d) << 8 * d;
            if (nw < 4u) e <<= 8;
            if (e != st->snm[i]) chg = 1u;
            st->snm[i] = e;
        }
    } else if (!snp && st->sns == s + 1u) {    /* its list gone */
        st->sns = 0u;
        st->snk = 0u;
        n = 0u;
    } else
        n = st->src;
    if (n != st->src) chg = 1u;
    st->src = n;
    if ((n > 63u) != st->wide) {        /* the sound fields split again (the list's size is known now) */
        st->wide = n > 63u;
        mb_sndr(st);
        chg = 1u;
    }
    if (last) st->psent[0] = st->psent[1] = ~0u;    /* the SOUNDs again (the source may have restarted) */
    if (chg && !st->mode && MB_ISSV(st->opt)) {
        st->mode = MB_RESET;
        st->posts = ZM_POSTS;
        st->postWait = 0u;
    }
}

/* Storage, every call (known firmware, own slot in range): polls, loads,
 * the packer, saves; the sound list at each poll. */
MB_COLD(mb_store)
static void mb_store(volatile MbState *st, const ZmFw *t, uint32_t me, uint32_t d3)
{
    uint32_t t0 = TSCL, i, x, same, patch;
    if (t0 - st->last > MB_AWAY_CYC) {  /* away (ctx[3] may have been lent out): load again, the sound list too */
        st->sv = 0u;
        st->snk = 0u;
    }
    if (ZM_U32(t->patch) != st->cpatch) st->sv = 0u;   /* another patch (no gap): not loaded */
    st->last = t0;
    x = st->sv && !st->settle ? MB_POLL : MB_POLLF;
    i = t->slots < MB_NSLOT ? t->slots : MB_NSLOT;
    if (++st->tick < x && st->tick + i >= x)    /* the info blocks, a slot per call, on the calls before the poll */
        mb_slist(st, d3, me, st->tick + i - x, st->tick == x - 1u);
    else if (st->tick >= x) {
        st->tick = 0u;
        patch = ZM_U32(t->patch);
        mb_chain(st, t, me, st->sv && patch == st->cpatch && !st->settle);  /* markers: loaded, settled */
        if (st->sbout) {                /* our SndBank out of range: the stored melody can't be read whole */
            st->sv = 0u;                /* no load, no saves (the RAM melody plays on) until it is back */
            st->psig = 0xFFFFFFFFu;     /* then two polls again */
            return;
        }
        if (patch != st->ppatch) {      /* another patch: not loaded, and the rows must hold still for MB_PSTAB polls (the OS fills them late) */
            st->pst = MB_PSTAB;
        } else if (st->pst) st->pst--;
        same = st->sig == st->psig && patch == st->ppatch && !st->unset && !st->pst;
        if (st->settle) st->settle--;
        x = 0u;
#pragma UNROLL(1)
        for (i = 0u; i < MB_NW; i++) {
            if (st->rw[i] != st->pw[i]) same = 0u;
            st->pw[i] = st->rw[i];
            x |= st->rw[i] ^ st->cw[i];
        }
        st->psig = st->sig;
        st->ppatch = patch;
        if (same) {                     /* two polls agree */
            if (!st->sv || patch != st->cpatch) mb_load(st, patch);
            else if (st->sig != st->csig && (st->settle || ((st->rw[0] ^ st->cw[0]) | (st->rw[1] ^ st->cw[1])
                                                            | (st->rw[2] ^ st->cw[2])) != 0u))
                mb_load(st, patch);     /* a part late after a load, or a whole patch sent (own part changed) */
            else if (st->sig != st->csig) {     /* a storage effect added / removed: the RAM melody into it */
                mb_take(st, patch);
                st->pk = 1u;
                st->pwait = 0u;
                st->over = 1u;
            } else if (x) mb_load(st, patch);   /* another writer */
        }
    }
    if (!st->sv) return;
    if (st->snd && st->sig == st->csig) {     /* (a chain change: the pack after it takes them; another patch: the load reads the sounds) */
        st->snd = 0u;
        mb_sndw(st, st->cw);            /* the saved words with the new SOUNDs, written (own knobs 4-6) */
        mb_write(st, t, st->cw);
    }
    if (st->pk == 1u) {
        if (st->pwait) st->pwait--;
        else {
            mp_start((MpJob *)&st->job, st->grid[0], st->grid[1], 16u << st->ov[MB_O_LEN],
                     st->ov[MB_O_GRID], st->ov[MB_O_TEMPO], st->sb);
            st->pk = 2u;
        }
    } else if (st->pk == 2u) {
#pragma UNROLL(1)
        for (i = 0u; i < MB_PK_MAX; i++) {
            if (mp_run((MpJob *)&st->job, 1u)) {
                mb_done(st, t, me);
                break;
            }
            if (TSCL - t0 >= MB_PK_CYC) break;
        }
    }
}

/* DrumBox slot s: its Tempo word in the table row back to its record's (no
 * sync bits: on its own at once). */
MB_COLD(mb_dback)
static void mb_dback(const ZmFw *t, uint32_t s)
{
    if (s < t->slots && ZM_U32(t->rec + 44u * s + 4u) == MB_DB_ID)
        *(volatile uint32_t *)(uintptr_t)(t->tab + 44u * s + 4u * MB_DB_TEMPO)
            = ZM_U32(t->rec + 44u * s + 4u * MB_DB_TEMPO);
}

/* DrumBox in the chain (the first one; none while SongBox leads, i.e. its
 * clock word carries MB_SB_SYNC: it drives DrumBox then, and DrumBox's
 * Tempo word gets its record's value back once) plays its own song (its
 * knobs as set) on our clock:
 * DrumBox's synced mode (DB_SYNC in drumbox.c). Its Tempo word in the table
 * row := TEMPO | MB_DB_SYNC, MB_DB_PLAY while we play (loaded: before the
 * load the loop starts again), the quarter of our bar reached, MB_DB_T
 * flipped with flip (at each quarter; at each poll while stopped as a
 * heartbeat) and MB_DB_R (flipped at each start). DrumBox puts its 16ths on
 * each flipped quarter's start, starts its song again at a flip of MB_DB_R
 * and starts at a flip to quarter 0. Tempo bits: loaded our TEMPO (both 0
 * = Pedal, else BPM = 39 + value), before that its record's value. Only the
 * table word: DrumBox's record (its knob as saved) is never written, so a
 * wrong load or a chain change can't change its saved tempo. */
MB_COLD(mb_drums)
static void mb_drums(volatile MbState *st, const ZmFw *t, uint32_t me, uint32_t flip, uint32_t d3)
{
    uint32_t s, id, ds = MB_NOSLOT, w, sb = MB_NOSLOT, mk = 0u, a = 0u;
    volatile uint32_t *tb, *rc;
#pragma UNROLL(1)
    for (s = 0u; s < t->slots; s++) {
        id = ZM_U32(t->rec + 44u * s + 4u);
        if (id == MB_ID && s < me) mk |= 1u << s;           /* MelodyBoxes before us */
        if (id == MB_SB_ID && sb == MB_NOSLOT) sb = s;      /* its clock: we follow it while it leads */
        if (id == MB_DB_ID && ds == MB_NOSLOT && s != me) ds = s;
    }
    st->sbslot = sb;
    /* the first one leads (we follow its clock word ck, its state found as ours
     * from its area descriptor, magic checked at every read); our rank sets
     * the MIDI channels: 5-6 first, 7-8 second, later ones own voices */
    s = _lmbd(1u, _bitr(mk));            /* its slot (32: none) */
    if (mk) a = MBX_AREA_END(d3 - 12u * me + 12u * s);     /* (its record is a MelodyBox: the descriptor exists) */
    st->lead = mk ? s + 1u : 0u;
    st->lst = mk ? (a - FI_TOP - FI_AREA - (uint32_t)sizeof(MbState)) & ~63u : 0u;
    st->choff = mk ? ((mk & (mk - 1u)) ? 8u : 6u) : 4u;   /* (channel 1: a USB keyboard's, MidiGate) */
    if (mk) {                           /* a follower leaves DrumBox to the leader */
        if (st->dslot != MB_NOSLOT) {
            mb_dback(t, st->dslot);
            st->dslot = MB_NOSLOT;
        }
        return;
    }
    if (sb != MB_NOSLOT && st->sbage < MB_SB_HOLD) {
        mb_dback(t, st->dslot);
        ds = MB_NOSLOT;
    }
    st->dslot = ds;
    if (ds == MB_NOSLOT) return;
    tb = (volatile uint32_t *)(uintptr_t)(t->tab + 44u * ds + 4u * MB_DB_TEMPO);
    rc = (volatile uint32_t *)(uintptr_t)(t->rec + 44u * ds + 4u * MB_DB_TEMPO);
    w = st->sv ? st->ov[MB_O_TEMPO] : *rc & 0xFFu;
    if (flip) st->dt ^= MB_DB_T;
    w |= MB_DB_SYNC | st->dt | (*tb & MB_DB_READY);    /* DrumBox's bit kept */
    if (st->play && st->sv)             /* the quarter: 16ths into the bar / 4 */
        w |= MB_DB_PLAY | ((st->ov[MB_O_GRID] ? st->step << 1 : st->step) >> 2 & 3u) << MB_DB_QSH;
    *tb = w;
}
#define MB_EDITED(st) ((st)->pk = 1u, (st)->pwait = MB_PK_WAIT)
#define MB_DRUMS(go) do { if (dz) mb_drums(st, dz, (uint32_t)ctx[0], (go), (uint32_t)ctx[3]); } while (0)
/* a start waits (loaded) while DrumBox's kit isn't ready, up to MB_DB_WAIT calls */
#define MB_DWAIT (dz && st->sv && st->dslot < dz->slots && ++st->dwait < MB_DB_WAIT \
                  && !(ZM_U32(dz->tab + 44u * st->dslot + 4u * MB_DB_TEMPO) & MB_DB_READY))
#else
#define MB_EDITED(st) ((void)0)
#define MB_DRUMS(go) ((void)0)
#define MB_DWAIT 0
#endif

void Fx_SFX_MeloBox(unsigned int *ctx)
{
    unsigned int *magicSrc = (unsigned int *)(uintptr_t)ctx[12];
    unsigned int *magicDst = (unsigned int *)(uintptr_t)(*(unsigned int *)(uintptr_t)ctx[11]);
    float *params = (float *)(uintptr_t)ctx[1];
    volatile unsigned int *arena = (volatile unsigned int *)(uintptr_t)ctx[3];
    volatile MbState *st;
    uint32_t mode, r2, r3, k, n, x, tens, i, g, changed = 0u, fw, own, nmax, t, blink;
    uint32_t sbw = 0u;                  /* SongBox's clock word while we follow it (0: our own clock) */
    volatile uint8_t *grid;
#ifndef MB_SELFTEST
    const ZmFw *dz = 0;                 /* rows for DrumBox (own slot, known firmware) */
#endif
#ifdef CP_FIELD
    uint32_t cpt0 = TSCL;
#endif
#ifdef MB_PARTS
    uint32_t cpq = cpt0;                /* TSCL at the last part's end */
/* into the next slot's row (its SndBank; another host's parts can run at the same time) */
#define MB_PART(k) do { uint32_t tq_ = TSCL; st->cpp[k].slot = (uint32_t)ctx[0] + 2u; \
    cp_endf(&st->cpp[k], tq_ - cpq, (k) + 1u); cpq = tq_; } while (0)
#else
#define MB_PART(k) do { } while (0)
#endif

    *magicDst = *magicSrc;              /* audio passes through untouched */
#ifdef CH_STAMP
    ch_stamp(ctx, TSCL);               /* chain meter: slot start */
#endif

    if (!arena) return;
    {
        uintptr_t base = (uintptr_t)arena[0];
        uintptr_t end = (uintptr_t)arena[1] & ~(uintptr_t)7u;     /* as midibus.h's port */
        if (base == 0u || end <= base + FI_TOP + FI_AREA + sizeof(MbState) + 64u) return;
        st = (volatile MbState *)((end - FI_TOP - FI_AREA - sizeof(MbState)) & ~(uintptr_t)63u);
    }
#ifdef CH_REPORT
    ch_report((ChMeter *)&st->ch, ctx); /* the last whole chain into the chain meter */
#endif
    mode = zm_knob(params[5 + MB_MODE], MB_INFO);    /* 0 MENU, 1 TRK1, 2 TRK2, 3 INFO */
    r2 = zm_knob(params[5 + MB_EDIT], MB_MAXVAL);
    r3 = zm_knob(params[5 + MB_SCRLL], MB_MAXK3);

    if (st->magic0 != MB_MAGIC || st->magic1 != MB_MAGIC) {
        /* Clear all of it first: after a slot move or a patch switch the
         * arena holds another effect's data, and a field missed below would
         * keep it (DrumBox froze the pedal that way). Volatile word stores:
         * no unrolled uninterruptible store block. Every field not set
         * below starts at 0. */
        volatile uint32_t *w = (volatile uint32_t *)st;
#pragma UNROLL(1)
        for (i = 0u; i < sizeof(MbState) / 4u; i++)
            w[i] = 0u;
        st->magic0 = MB_MAGIC;
#pragma UNROLL(1)
        for (i = 0u; i < MB_MAXN; i++) {
            st->grid[0][i] = MB_REST;
            st->grid[1][i] = MB_REST;
        }
        /* MENU: the option knob 2 shows in the patch (the load's jump keeps it);
         * options at 0: TEMPO Pedal, LENGTH 16 steps, GRID 1/16 */
        st->opt = mode ? MB_O_TEMPO : r2 >= MB_NOPT ? MB_NOPT - 1u : r2;
        st->ov[MB_O_SND] = 1u;              /* sound 1 and 3 at step 4 (63 %), as an empty part reads */
        st->ov[MB_O_VOL] = 4u;
        st->ov[MB_O_SND + 2u] = 3u;
        st->ov[MB_O_VOL + 2u] = 4u;
        st->off = r3 < 16u ? r3 : 15u;
        if (MB_TRACK(mode)) st->grid[mode - 1u][st->off] = (uint8_t)r2;   /* knob 2's patch value: its step's */
        st->mode = mode ? mode : MB_RESET;    /* MENU: the knobs jump to its values below */
        st->edit = r2;
        st->k3 = r3;
        st->len = 16u;
        st->lslot = (uint32_t)ctx[0];
#ifndef MB_SELFTEST
        st->psig = 0xFFFFFFFFu;
        st->ppatch = 0xFFFFFFFFu;
        st->dslot = MB_NOSLOT;
        st->sbslot = MB_NOSLOT;
        st->sbage = MB_SB_HOLD;
        st->ck = MB_SB_SYNC;
#endif
        st->magic1 = MB_MAGIC;
    }
    mb_g = st;                          /* the active copy (knob texts) */
    n = 16u << st->ov[MB_O_LEN];
    if (st->fwx != ~st->fwc || st->fwc > ZM_NFW) {     /* the OS check once (fresh or overwritten state) */
        st->fwc = zm_fw_ok();
        st->fwx = ~st->fwc;
    }
    fw = st->fwc;
    own = fw && (uint32_t)ctx[0] < zm_fws[fw - 1u].slots       /* and the own slot's record is still ours */
          && ZM_U32(zm_fws[fw - 1u].rec + 44u * (uint32_t)ctx[0] + 4u) == MB_ID;  /* (else being replaced: the rows aren't ours) */

    MB_PART(0);                         /* (probe: entry, state) */
    /* MIDI out: the port's heartbeat every call while the slot is ours (being
     * replaced: the area is the next effect's, hands off) */
    {
        MbOut *mo = (MbOut *)&st->out;  /* a plain local pointer: keeps midibus inlined */
        st->bus = own && mb_out_tick(mo, ctx, MB_F_OUT) ? 1u : 0u;
    }

    /* lock of the storage knobs: a look every MB_LOOK calls */
    if (st->lk) st->lk--;
    else {
        st->lk = MB_LOOK;
        st->lfw = fw;
        if (own) fi_publish(ctx, mb_info, 1u);  /* the info block: a storage user (every MB_LOOK calls) */
        if (!own || (uint32_t)ctx[0] != st->lslot) {
            st->lok = 0u;               /* no rows, or moved: wait again */
            st->lwait = 0u;
            st->lslot = (uint32_t)ctx[0];
        } else {
            volatile uint32_t *rr = (volatile uint32_t *)(uintptr_t)
                (zm_fws[fw - 1u].rec + 44u * (uint32_t)ctx[0] + 4u * MB_SCOL);
            if (!st->lok) {
                if (++st->lwait >= MB_LWAIT) {
#pragma UNROLL(1)
                    for (i = 0u; i < MB_NS; ++i) {
                        x = rr[i];
                        st->sh[i] = x;
                        st->pend[i] = x;
                    }
                    st->lok = 1u;
                }
            } else {
#pragma UNROLL(1)
                for (i = 0u; i < MB_NS; ++i) {
                    x = rr[i];
                    if (x != st->sh[i] && x == st->pend[i])
                        st->sh[i] = x;  /* the same twice: another writer's */
                    st->pend[i] = x;
                }
            }
        }
    }

    MB_PART(1);                         /* (probe: MIDI out, lock) */
#ifndef MB_SELFTEST
    /* storage: load, save (a load or a refusal sets the grids, LENGTH and
     * reset mode: the knobs jump below) */
    if (own) mb_store(st, &zm_fws[fw - 1u], (uint32_t)ctx[0], (uint32_t)ctx[3]);
    MB_PART(2);                         /* (probe: storage) */
    if (st->full) st->full--;
    /* DrumBox: stopped every call until loaded (after a patch change the OS
     * fills the rows from the records a few calls late), while stopped at
     * each poll (a heartbeat); being replaced: DrumBox's Tempo word back to
     * its record's (no sync bits: on its own at once) */
    if (own) {
        dz = &zm_fws[fw - 1u];
        if (!st->sv || (!st->play && st->tick == 0u)) MB_DRUMS(st->sv);
    } else if (fw) {
        mb_dback(&zm_fws[fw - 1u], st->dslot);
        st->dslot = MB_NOSLOT;
    }
    /* Being replaced or removed (known OS, our slot's record is another
     * effect's or none): nothing more outside the own state, no knob names /
     * maxes in the descriptor, no redraw posts, no note words (removing
     * MelodyBox while it was on froze the pedal; the audio passes through). */
    if (fw && !own) return;
    /* SongBox in the chain (slot from mb_drums): its clock word, every call;
     * the last one with MB_SB_SYNC stays MB_SB_HOLD calls (a turn of its
     * Tempo knob writes the plain value for a call) */
    if (own && st->sbslot < zm_fws[fw - 1u].slots
        && ZM_U32(zm_fws[fw - 1u].rec + 44u * st->sbslot + 4u) == MB_SB_ID) {
        x = ZM_U32(zm_fws[fw - 1u].tab + 44u * st->sbslot + 4u * MB_SB_COL);
        if (x & MB_SB_SYNC) {
            st->sbw = x;
            st->sbage = 0u;
        } else if (st->sbage < MB_SB_HOLD) st->sbage++;
        if (st->sbage < MB_SB_HOLD) sbw = st->sbw;
    }
    /* no SongBox clock: the MelodyBox before us leads (its clock word, every call) */
    if (own && !sbw && st->lst && st->lead <= zm_fws[fw - 1u].slots
        && ZM_U32(zm_fws[fw - 1u].rec + 44u * (st->lead - 1u) + 4u) == MB_ID
        && ((const volatile MbState *)(uintptr_t)st->lst)->magic0 == MB_MAGIC)
        sbw = ((const volatile MbState *)(uintptr_t)st->lst)->ck;
    n = 16u << st->ov[MB_O_LEN];
#endif
    MB_PART(3);                         /* (probe: DrumBox, SongBox's clock) */

    /* knob k jumps to v (own patch columns + params, as zmenu's jump);
     * unknown firmware: it stays (pickup). Not before the first load: the
     * knobs keep the patch's values (a jump to the defaults would reach the
     * patch record while the OS is still loading it, and its saved copy:
     * the patch shows EDITED); the load's jump sets the same values */
#ifndef MB_SELFTEST
#define MB_CANJUMP (own && st->sv)
#else
#define MB_CANJUMP own
#endif
#define MB_JUMP(k, v, r) do { \
        if (MB_CANJUMP) { \
            zm_set_col(&zm_fws[fw - 1u], (uint32_t)ctx[0], 2u + (k), (v)); \
            params[5 + (k)] = (float)(v) * 0.01f; \
            (r) = (v); \
        } \
    } while (0)

#ifndef MB_SELFTEST
    if (!st->sv || st->settle) {
        /* not loaded, settling or another patch (not noticed yet): knobs 2 and 3 moving is the OS filling
         * the patch in, not an edit (the scroll offset follows knob 3); the MENU option is the patch's */
        if (!mode) st->opt = r2 >= MB_NOPT ? MB_NOPT - 1u : r2;
        st->edit = r2;
        st->k3 = r3;
        if (MB_TRACK(mode)) st->off = r3 >= n ? n - 1u : r3;
    }
#endif

    if (st->clr && --st->clrc == 0u) {
        /* CLEAR's countdown: the next second (redraw the digit) */
        st->clrc = MB_CLR_SEC;
        st->posts = ZM_POSTS;
        st->postWait = 0u;
        if (--st->clr == 0u) {
            /* ran out: both tracks empty (saved like an edit), DONE; knob 3
             * jumps to NO (ov[MB_O_CLEAR], always 0) by the mode jump below */
#pragma UNROLL(1)
            for (i = 0u; i < MB_MAXN; i++) {
                st->grid[0][i] = MB_REST;
                st->grid[1][i] = MB_REST;
            }
            st->cdone = 1u;
            MB_EDITED(st);
            st->mode = MB_RESET;
        }
    }

    if (mode != st->mode) {
        /* Another mode: knobs 2 and 3 jump to its values. */
        uint32_t v2, v3;
        st->mode = mode;
        st->clr = 0u;                   /* CLEAR stopped (knob 3 jumps to NO) */
        if (mode) st->cdone = 0u;       /* (MENU: DONE stays after the countdown's own jump) */
        if (!mode) {
            v2 = st->opt;
            v3 = mb_o3(st, st->opt, 0u);
        } else if (mode == MB_INFO) {
            v2 = v3 = 0u;
        } else {
            if (st->off >= n) st->off = n - 1u;
            v2 = st->grid[mode - 1u][st->off];
            v2 = MB_G2K(v2);
            v3 = st->off;
        }
        MB_JUMP(MB_EDIT, v2, r2);
        MB_JUMP(MB_SCRLL, v3, r3);
        st->edit = r2;
        st->k3 = r3;
    } else if (!mode) {
        if (r2 != st->edit) {
            /* MENU: another option; knob 3 jumps to its value */
            st->edit = r2;
            st->opt = r2 >= MB_NOPT ? MB_NOPT - 1u : r2;
            st->clr = 0u;               /* CLEAR: stopped, back to NO */
            st->cdone = 0u;
            x = mb_o3(st, st->opt, 0u);
            MB_JUMP(MB_SCRLL, x, r3);
            st->k3 = r3;
        } else if (r3 != st->k3) {
            /* MENU: the option's new value */
            st->k3 = r3;
            x = mb_o3(st, st->opt, 1u);
            if (r3 < x) x = r3;
            st->ov[st->opt] = x;
            n = 16u << st->ov[MB_O_LEN];
            if (st->off >= n) st->off = n - 1u;
#ifndef MB_SELFTEST
            if (MB_ISSV(st->opt)) st->snd = 1u;   /* written straight into the own part */
            else if (st->opt == MB_O_CLEAR) {     /* YES starts the countdown, NO stops it */
                st->ov[MB_O_CLEAR] = 0u;          /* (a jump to CLEAR: NO) */
                st->cdone = 0u;
                if (!x) st->clr = 0u;
                else if (!st->clr) {      /* "YES 5" (redraw) */
                    st->clr = MB_CLR_N;
                    st->clrc = MB_CLR_SEC;
                    st->posts = ZM_POSTS;
                    st->postWait = 0u;
                }
            } else MB_EDITED(st);
#endif
        }
    } else if (mode == MB_INFO) {
        if (r2 || r3) {
            MB_JUMP(MB_EDIT, 0u, r2);
            MB_JUMP(MB_SCRLL, 0u, r3);
            st->edit = r2;
            st->k3 = r3;
        }
    } else {
        grid = st->grid[mode - 1u];
        x = r3 >= n ? n - 1u : r3;
        if (x != st->off) {
            /* scrolled: knob 2 jumps to its new step's value */
            st->off = x;
            g = x < n ? grid[x] : 0u;
            g = MB_G2K(g);
            MB_JUMP(MB_EDIT, g, r2);
            st->edit = r2;
        } else if (r2 != st->edit) {
            /* knob 2 turned: the value of its step */
            st->edit = r2;
            if (x < n) {
                grid[x] = (uint8_t)MB_K2G(r2);
                MB_EDITED(st);
            } else {
                g = 0u;                 /* END / INFO are read-only */
                MB_JUMP(MB_EDIT, g, r2);
                st->edit = r2;
            }
        }
        st->k3 = r3;
    }
#undef MB_JUMP
#undef MB_CANJUMP

    /* knob maxes (descriptor +0x0C): knob 2 the values / options, knob 3 the
     * scroll range / the option's values (INFO: 2; max 0 / 1 draw a box / a
     * switch instead of a knob); written when they change (the copy
     * mxc; the descriptor check below compares the descriptor with it) */
    {
        volatile unsigned int *d = (volatile unsigned int *)ZM_DESC;
        uint32_t m2 = !st->mode ? MB_NOPT - 1u : st->mode == MB_INFO ? 2u : MB_MAXVAL;
        uint32_t m3 = !st->mode ? mb_o3(st, st->opt, 1u) : MB_TRACK(st->mode) ? n - 1u : 2u;
        if (st->mxc[0] != m2) { st->mxc[0] = m2; d[12u * (2u + MB_EDIT) + 3u] = m2; }
        if (st->mxc[1] != m3) { st->mxc[1] = m3; d[12u * (2u + MB_SCRLL) + 3u] = m3; }
    }
    MB_PART(4);                         /* (probe: knobs, modes, maxes) */

    /* knob k's name. MENU: the option's question word k. A track: item off
     * + k: "" for item 0, "END" after step n, else the step's 2 digits, then
     * "___" (rest), "Hld" (hold), "_" + a natural note + octave or a sharp
     * note + octave. INFO shows position and alternating storage counts. Built only when
     * what they show changed (mode, option, position, length, warning, INFO): reading and
     * writing the descriptor every call cost ~28 % of a call. Then one knob
     * per call, in turn (as SongBox), compared with the copy nmc (own
     * state); the descriptor check below compares the descriptor with it. */
    nmax = n;
    grid = st->grid[st->mode == 2u ? 1u : 0u];
    x = st->off;
    r2 = 0u;                            /* the three shown steps' values (track modes) */
#pragma UNROLL(1)
    for (k = 0u; k < MB_NKNOB; k++)
        r2 = r2 << 8 | (MB_TRACK(st->mode) && x + k - 1u < nmax ? grid[x + k - 1u] : 255u);
    r3 = 1u << 31 | st->mode | st->opt << 2 | nmax << 8 | x << 16 | MB_FULLNZ(st) << 30;
    if (st->mode == MB_INFO) {
        blink = TSCL >> 28 & 1u;
        if (st->play) r3 |= (st->step & 31u) << 24 | 1u << 29;
        r2 = st->used | st->cap << 10 | blink << 20 | (st->step & 127u) << 21;  /* (the notes are the names) */
    } else
        r2 |= MB_WARNING(st) << 24;
#ifdef MB_FULLWHY
    r2 ^= st->full << 24;               /* (test build: the numbers change while FULL shows) */
#endif
    if (r3 != st->nkey[0] || r2 != st->nkey[1]) {
        st->nkey[0] = r3;
        st->nkey[1] = r2;
        st->npend = (1u << MB_NKNOB) - 1u;      /* all three, one per call (as SongBox) */
    }
    if (st->npend) {
    k = st->npend & 1u ? 0u : st->npend & 2u ? 1u : 2u;
    st->npend &= ~(1u << k);
    {
        volatile unsigned char *nm = (volatile unsigned char *)&ZM_DESC[12u * (2u + k)];
        const char *q = 0;
        uint32_t item = st->off + k, c2, c3, c4, o, end = 0u;        if (!st->mode) q = mb_str(MB_S_Q + 3u * st->opt + k);
#ifndef MB_SELFTEST
#ifdef MB_FULLWHY
        if (MB_WARNING(st) && st->mode != MB_INFO)
            q = mb_str(k == MB_EDIT && st->why - 1u < 7u ? MB_S_SAW + st->why : MB_S_FULL + k);
#else
        if (MB_WARNING(st) && st->mode != MB_INFO) q = mb_str(MB_S_FULL + k); /* "Can't" "save:" "FULL!" */
#endif
#endif
        x = item >= 100u ? item - 100u : item;
        tens = (x * 205u) >> 11;        /* x / 10, exact for x < 1029 */
        g = item - 1u < nmax ? grid[item - 1u] : MB_REST;
        if (g > MB_MAXVAL) g = MB_REST;
        if (g == MB_REST) c2 = c3 = c4 = '_';
        else if (g == MB_HOLD) { c2 = 'H'; c3 = 'l'; c4 = 'd'; }
        else {
            g -= 2u;                    /* pitch 0..36 */
            o = (g * 43u) >> 9;         /* g / 12, exact for g < 128 */
            g = g - 12u * o + 1u;       /* letter index 1..12 */
            c4 = '2' + o;
            if (MB_SHARPS >> g & 1u) { c2 = (uint32_t)mb_letter[g]; c3 = '#'; }
            else { c2 = '_'; c3 = (uint32_t)mb_letter[g]; }
        }
        if (st->mode == MB_INFO)
            { mb_info_name(st, k, nm, blink); changed = 1u; }
        else {
#pragma UNROLL(1)
        for (i = 0u; i < 8u; i++) {
            unsigned char v, w;
            w = item == 0u ? 0u :
                item == nmax + 1u ? (i == 0u ? 'E' : i == 1u ? 'N' : i == 2u ? 'D' : 0u) :
                item > nmax ? 0u :
                i == 0u ? (unsigned char)('0' + tens) :
                i == 1u ? (unsigned char)('0' + x - 10u * tens) :
                i == 2u ? (unsigned char)c2 :
                i == 3u ? (unsigned char)c3 :
                i == 4u ? (unsigned char)c4 : 0u;
            v = w;
            if (q) {
                v = end ? 0u : (unsigned char)q[i];
                if (v == 0u) end = 1u;
            }
            if (k == MB_EDIT && ((volatile unsigned char *)st->stx)[i] != w) {   /* the step text, for the bottom row while the warning blinks */
                ((volatile unsigned char *)st->stx)[i] = w;
                changed = 1u;           /* (the names stay the warning: redraw the value) */
            }
#if defined(MB_FULLWHY) && !defined(MB_SELFTEST)
            if (MB_WARNING(st) && k != MB_EDIT) {     /* test build: knob 1 "B" + the packer's bits; knob 3 the
                                                   parts needed, parts found, track 2 not empty, SndBank part */
                uint32_t b = k ? st->job.parts | st->np << 4 | st->job.has2 << 8 | st->sb << 12 : st->job.bits;
                uint32_t hu, te;
                if (!k && b > 999u) b = 999u;
                hu = (b * 41u) >> 12;           /* b / 100, exact for b < 1000 */
                te = ((b - 100u * hu) * 205u) >> 11;
                v = k ? (i < 4u ? (unsigned char)('0' + (b >> 4u * i & 15u)) : 0u) :
                    i == 0u ? 'B' : i == 1u ? (unsigned char)('0' + hu) : i == 2u ? (unsigned char)('0' + te) :
                    i == 3u ? (unsigned char)('0' + b - 100u * hu - 10u * te) : 0u;
            }
#endif
            if (st->nmc.bytes[k][i] != v) {
                st->nmc.bytes[k][i] = v;
                nm[i] = v;
                changed = 1u;
            }
        }
        }
    }
    }
    /* descriptor check, one item every MB_DCHK calls: a name character or
     * a knob max against its copy (a descriptor reset is fixed) */
    if (st->nvt) st->nvt--;
    else {
        st->nvt = MB_DCHK;
        k = st->nvi >> 3;
        i = st->nvi & 7u;
        st->nvi = st->nvi >= 8u * MB_NKNOB + 1u ? 0u : st->nvi + 1u;
        if (k < MB_NKNOB) {
            volatile unsigned char *nm = (volatile unsigned char *)&ZM_DESC[12u * (2u + k)];
            if (nm[i] != st->nmc.bytes[k][i]) {
                nm[i] = st->nmc.bytes[k][i];
                changed = 1u;
            }
        } else {
            volatile unsigned int *dm = (volatile unsigned int *)&ZM_DESC[12u * (2u + MB_EDIT + i) + 3u];
            if (*dm != st->mxc[i]) *dm = st->mxc[i];
        }
    }
    if (changed) {
        st->posts = ZM_POSTS;
        st->postWait = 0u;
    }
    MB_PART(5);                        /* (probe: knob names) */

#ifdef MB_SELFTEST
    /* self-test: decoder, one vector per call (n, step flag, FNV-1a hash of
     * both grids + the tempo code); then (pack build, MB_SELFTEST 2) packer,
     * one P vector at a time (key, bits, parts, words); result into the own
     * knob 1 record column for `patch`: 0 running, 1 all passed, 2000 + i
     * decode vector i failed first, 3000 + i pack vector i, 4000 + i its
     * emitted bits != the DP's */
    if (st->ti < MB_NTEST) {
        uint32_t vv = mb_test.vec[st->ti][0], s8, tp, nn, h, j;
        nn = mp_unpack(&mb_test.words[vv & 0xFFFFu], vv >> 16 & 15u, vv >> 28 & 1u,
                       st->tgrid[0], st->tgrid[1], &s8, &tp, 0);
        h = 2166136261u;
#pragma UNROLL(1)
        for (j = 0u; j < 2u * nn; j++) h = (h ^ st->tgrid[j >= nn][j >= nn ? j - nn : j]) * 16777619u;
        h = (h ^ tp) * 16777619u;
        if ((nn != 16u << (vv >> 24 & 3u) || s8 != (vv >> 20 & 15u) || h != mb_test.vec[st->ti][1])
            && !st->tres)
            st->tres = 2000u + st->ti;
        st->ti++;
#if MB_SELFTEST == 2
    } else if (st->pi < MB_NPTEST) {
        uint32_t pv = mb_test.pvec[st->pi][0], pb = mb_test.pvec[st->pi][1], parts, j, bad, nn;
        if (!st->pgo) {
            nn = 16u << (pv >> 20 & 3u);
            mp_start((MpJob *)&st->job, &mb_test.grids[pv & 0xFFFu],
                     (pv >> 23 & 1u) ? &mb_test.grids[(pv & 0xFFFu) + nn] : 0, nn, pv >> 22 & 1u,
                     pv >> 12 & 0xFFu, pb >> 15 & 1u);
            st->pgo = 1u;
        } else if (mp_run((MpJob *)&st->job, MB_TUNITS)) {
            parts = pv >> 24 & 15u;
            bad = st->job.okey != (pv >> 28 & 15u)
                  || st->job.bits != (pb & 0x7FFFu) || st->job.parts != parts;
#pragma UNROLL(1)
            for (j = 0u; j < 4u * parts && !bad; j++)
                bad = st->job.words[j] != mb_test.words[(pb >> 16) + j];
            if (!st->tres && st->job.err) st->tres = 4000u + st->pi;
            if (!st->tres && bad) st->tres = 3000u + st->pi;
            st->pgo = 0u;
            st->pi++;
        }
#endif
    } else if ((++st->trep & 4095u) == 0u) {
        if (!st->tres) st->tres = 1u;   /* all done, none failed */
        if (own)
            *(volatile uint32_t *)(uintptr_t)(zm_fws[fw - 1u].rec + 44u * (uint32_t)ctx[0] + 8u)
                = st->tres;
    }
#endif

    /* playback: footswitch on plays both tracks' steps over the note bus.
     * Following SongBox (sbw): it plays while SongBox plays, our step = its
     * 16ths (GRID 1/8: 8ths) from the song's bar 1, wrapped at our length
     * (so its tempo, swing and song wrap are ours; added mid-song we start
     * at once in place); the footswitch only mutes. */
    {
        uint32_t start = 0u, stop = 0u, s, on = params[0] >= 0.5f;
        int b;
        if (sbw) {
            if (!(sbw & MB_SB_PLAY)) stop = st->play;
            else {
                s = (sbw >> MB_SB_SSH & 15u) | (sbw >> MB_SB_BSH & 127u) << 4;
                if (st->ov[MB_O_GRID]) s >>= 1;
                s &= n - 1u;            /* n = 16 << LENGTH */
                if (!st->play || s != st->step) {
                    st->play = 1u;
                    st->step = s;
                    st->ph = 0.0f;
                    st->len = n;
                    start = 1u;
                }
            }
        } else if (!on) {
            stop = st->play;
        } else if (!st->play && MB_DWAIT) {     /* DrumBox's kit renders (after a patch change): both start once it's ready */
        } else if (!st->play) {         /* start at step 1 */
            st->play = 1u;
#ifndef MB_SELFTEST
            st->dt ^= MB_DB_R;          /* DrumBox: its song from the start (also without a stop) */
            st->dwait = 0u;
#endif
            st->step = 0u;
            st->ph = 0.0f;
            st->len = n;
            start = 1u;
        }
        if (st->play && !start && !stop) {
            /* the step's position (note offs at MB_GATE); TEMPO (following:
             * SongBox's Tempo value, the same code), Pedal: the pedal tempo
             * (as SongBox's ss_pedal_bpm) */
            x = st->fw;
            t = sbw ? (sbw >> MB_SB_TSH & 0xFFu) : st->ov[MB_O_TEMPO];
            b = t ? 39 + (int)t :
                x ? (int)ZM_U32(zm_fws[x - 1u].mstride ? zm_fws[x - 1u].cursor + 8u : MB_G1_BPM) : 120;
            st->ph += (float)(b >= 40 && b <= 250 ? b : 120)
                      * (st->ov[MB_O_GRID] ? 0.5f * MB_PH_PER_BPM : MB_PH_PER_BPM);
            if (!sbw && st->ph >= 1.0f) {   /* own clock: the next step */
                st->ph -= 1.0f;
                if (++st->step >= st->len) {
                    st->step = 0u;
                    st->len = n;
                }
                start = 1u;
            }
        }
        if (stop) {                     /* footswitch off (SongBox stopped): stop */
            st->play = 0u;
            st->ck = MB_SB_SYNC;
            MB_DRUMS(0u);               /* DrumBox stops too (as both Len on Skip) */
            if (st->mode == MB_INFO) {
                st->posts = ZM_POSTS;
                st->postWait = 0u;
            }
#pragma UNROLL(1)
            for (t = 0u; t < MB_NTRK; t++)
                if (st->on[t]) {
                    mb_send(st, t, 0u);
                    st->on[t] = 0u;
                }
        }
        if (st->play && start) {        /* step start: the tracks a sound source plays */
            st->fw = x = fw;            /* (the cached OS check) */
            st->bch = x && own ? st->srcch >> st->choff : 0u;
            x = st->step << st->ov[MB_O_GRID];      /* the clock word: our step in 16ths */
            st->ck = MB_SB_SYNC | MB_SB_PLAY | (x & 15u) << MB_SB_SSH | (x >> 4 & 127u) << MB_SB_BSH
                     | st->ov[MB_O_TEMPO] << MB_SB_TSH;
#pragma UNROLL(1)
            for (t = 0u; t < MB_NTRK; t++)
                if (st->bch >> t & 1u) {
                    st->vgate[t] = 0u;  /* played on the bus: its own voice stops */
                    if (st->psent[t] != mb_sv(st, t)) mb_pcc(st, t);   /* SOUND before the note */
                }
            /* DrumBox: our position, a flip at each quarter (4 16ths, 2 8ths) */
            MB_DRUMS(!((st->ov[MB_O_GRID] ? st->step << 1 : st->step) & 3u));
            if (st->mode == MB_INFO) {
                st->posts = ZM_POSTS;
                st->postWait = 0u;
            }
        }
#pragma UNROLL(1)
        for (t = 0u; t < MB_NTRK && st->play; t++) {
            grid = st->grid[t];
            g = grid[st->step];
            if (!on) {                  /* following, footswitch off: muted */
                if (st->on[t]) {
                    mb_send(st, t, 0u);
                    st->on[t] = 0u;
                }
            } else if (start) {         /* step start: the note */
                if (g >= 2u && g <= MB_MAXVAL) {
                    mb_send(st, t, MB_BASE + g - 2u);
                    st->on[t] = 1u;
                } else if (st->on[t] && (g != MB_HOLD || st->step == 0u)) {
                    mb_send(st, t, 0u); /* a rest (a hold at step 1 is one too) */
                    st->on[t] = 0u;
                }
            } else if (st->on[t] && st->ph >= MB_GATE) {
                s = st->step + 1u;      /* the note's last step: off, else a hold follows */
                if (s >= st->len || grid[s] != MB_HOLD) {
                    mb_send(st, t, 0u);
                    st->on[t] = 0u;
                }
            }
        }
    }

    MB_PART(6);                         /* (probe: playback, notes) */
    /* the own voices: level steps once per call, ramps linearly over the 8
     * samples; added to both channels while the footswitch is on */
#pragma UNROLL(1)
    for (t = 0u; t < MB_NTRK; t++) {
        float *fx = (float *)(uintptr_t)ctx[5];
        float env0 = st->venv[t], env, de, lp, saw, gn = st->vgn[t];
        uint32_t ph, inc;
        if (st->vgate[t]) {
            st->vtgt[t] *= MB_V_FALL;
            env = env0 + (st->vtgt[t] - env0) * MB_V_ATT;
        } else
            env = env0 * MB_V_REL;
        st->venv[t] = env;
        if (params[0] >= 0.5f && (env0 > 1e-5f || env > 1e-5f)) {
            de = (env - env0) * 0.125f;
            ph = st->vph[t];
            inc = st->vinc[t];
            lp = st->vlp[t];
            for (i = 0u; i < 8u; ++i) {
                ph += inc;
                saw = (float)(int)ph * (1.0f / 2147483648.0f);
                lp += (saw - lp) * MB_V_LP;
                env0 += de;
                saw = lp * env0 * gn;
                fx[i] += saw;
                fx[8u + i] += saw;
            }
            st->vph[t] = ph;
            st->vlp[t] = lp;
        }
    }

#ifdef MB_PARTS
    MB_PART(7);                         /* (probe: own voices) */
#elif defined(CP_FIELD)
    cp_end(&st->cp, TSCL - cpt0);       /* (before the redraw: its post call stays the tail call) */
#endif
    /* redraw after a rename (only on a known OS, own card on screen) */
    if (st->posts) {
        if (st->postWait) st->postWait--;
        else {
            st->posts--;
            st->postWait = ZM_POST_GAP;
            if (fw) {
                const ZmFw *t = &zm_fws[fw - 1u];
                if (zm_visible(t, (uint32_t)ctx[0])) {     /* (t->event: a table constant) */
                    uint32_t ev = ZM_U32(t->event);
                    if (zm_in_ram(ev) && !(ev & 3u))
                        ((zm_post_fn)t->post)((void *)(uintptr_t)ev, 0x01u);
                }
            }
        }
    }
}

/* ---- knob texts (UI thread) ---- */

/* Knob k (0-based), value v: knob 1 MENU / TRK1 / TRK2 / INFO; knob 2 its own
 * name (a track: descriptor entry 3 as the audio callback wrote it) or the
 * MENU option; knob 3 SCRLL or the MENU option's value (TEMPO: Pedal or
 * the BPM). The INFO item is in the step names. One shared copy in .text. */
#pragma CODE_SECTION(mb_text, ".text")
#pragma FUNC_CANNOT_INLINE(mb_text)
static int mb_text(uint32_t k, uint32_t v, char *s)
{
    const volatile MbState *st = mb_g;
    const volatile unsigned char *nm = (const volatile unsigned char *)&ZM_DESC[12u * 3u];
    const char *p;
    uint32_t menu = st && st->mode == 0u, o, x, d = 0u;
    int n = 0;
    if (k == MB_MODE) p = mb_str(MB_S_MODE + (v < MB_INFO ? v : MB_INFO));
    else if ((st && st->mode == MB_INFO) || (k == MB_EDIT && !menu)) {
        /* INFO knobs 2, 3: Free: / Used: and the count (the notes are the
         * names); a track's knob 2: its own name */
        if (st && st->mode == MB_INFO) nm = (const volatile unsigned char *)st->itx[k - 1u];
        else if (st && st->over) nm = (const volatile unsigned char *)st->stx;   /* the name is the blinking "save:": the step text */
#pragma UNROLL(1)
        while (n < 7 && nm[n] >= ' ' && nm[n] <= '~') {
            s[n] = (char)nm[n];
            n++;
        }
        s[n] = 0;
        return n;
    }
    else if (k == MB_EDIT && menu) p = mb_str(MB_S_OPT + (v < MB_NOPT ? v : MB_NOPT - 1u));
    else if (menu) {
        o = st->opt < MB_NOPT ? st->opt : MB_NOPT - 1u;
        x = mb_o3(st, o, 1u);
        if (v > x) v = x;
        if ((o == MB_O_TEMPO && v) || (o == MB_O_VOL || o == MB_O_VOL + 2u)) {     /* the BPM, 40..250; VOL1 / VOL2: 13 25 .. 100 */
            v = o == MB_O_TEMPO ? v + 39u : (25u * v + 26u) >> 1;
            if (v >= 100u) {
                o = v >= 200u ? 2u : 1u;
                s[n++] = (char)('0' + o);
                v -= 100u * o;
            }
            o = (v * 205u) >> 11;       /* v / 10, exact for v < 1029 */
            s[n++] = (char)('0' + o);
            s[n++] = (char)('0' + v - 10u * o);
            s[n] = 0;
            return n;
        }
        if (o == MB_O_CLEAR) {          /* NO / YES / YES 5 .. YES 1 / DONE */
            p = mb_str(MB_S_NO + (v ? 1u : st->cdone ? 2u : 0u));
            if (v) d = st->clr;
        } else if (MB_ISSND(o)) {       /* sound code: None, the list's name, "Saw" (no list) */
            p = mb_str(v ? MB_S_SAW : MB_S_NONE);
            if (v && v <= st->src) {
                x = st->snm[v - 1u] >> 8;
#pragma UNROLL(1)
                for (; (x & 255u) >= 0x20u && (x & 255u) <= 0x7Eu; x >>= 8) s[n++] = (char)x;
                p = 0;
            }
        } else
            p = o == MB_O_TEMPO ? mb_str(MB_S_PEDAL) : mb_str(MB_VBASE(o) + v);
    } else p = mb_str(MB_S_SCRLL);
#pragma UNROLL(1)
    for (; p && n < 7 && p[n]; n++) s[n] = p[n];
    if (k == MB_MODE && (v == 1u || v == 2u) && st && !(st->off & 3u))
        s[4] = 0x19;                    /* TRK1 / TRK2 (padded to 5 chars): the mark on steps 1, 5, 9, .. */
    if (d) {                            /* CLEAR counting down: " 5" .. " 1" */
        s[n++] = ' ';
        s[n++] = (char)('0' + d);
    }
    s[n] = 0;
    return n;
}

#pragma CODE_SECTION(GetString_Mb1, ".text")
int GetString_Mb1(unsigned int v, char *s) { return mb_text(0u, v, s); }
#pragma CODE_SECTION(GetString_Mb2, ".text")
int GetString_Mb2(unsigned int v, char *s) { return mb_text(1u, v, s); }
#pragma CODE_SECTION(GetString_Mb3, ".text")
int GetString_Mb3(unsigned int v, char *s) { return mb_text(2u, v, s); }

#ifdef MB_DIRTY
/* Probe (G1on family): the live patch (record rows + header, 264 B at
 * 0x1181B160) against the saved copy right after it, the OS's EDITED test.
 * Knobs 4-9: count of differing bytes, first offset, its saved > live
 * bytes, second offset, its bytes, last offset (hex; "-" none). */
#define MB_DLIVE 0x1181B160u
#define MB_DLEN  264u

#pragma CODE_SECTION(mb_hex, ".text")
#pragma FUNC_CANNOT_INLINE(mb_hex)
static int mb_hex(char *s, int n, uint32_t v, uint32_t d)
{
    uint32_t c;
#pragma UNROLL(1)
    while (d--) {
        c = v >> (4u * d) & 15u;
        s[n++] = (char)(c < 10u ? '0' + c : 'A' + c - 10u);
    }
    s[n] = 0;
    return n;
}

#pragma CODE_SECTION(mb_dtext, ".text")
#pragma FUNC_CANNOT_INLINE(mb_dtext)
static int mb_dtext(uint32_t k, char *s)
{
    const volatile uint8_t *a = (const volatile uint8_t *)(uintptr_t)MB_DLIVE, *b = a + MB_DLEN;
    uint32_t i, n = 0u, f0 = MB_DLEN, f1 = MB_DLEN, fl = MB_DLEN, o;
    int m;
#pragma UNROLL(1)
    for (i = 0u; i < MB_DLEN; i++)
        if (a[i] != b[i]) {
            n++;
            if (f0 == MB_DLEN) f0 = i;
            else if (f1 == MB_DLEN) f1 = i;
            fl = i;
        }
    if (k == 0u) { s[0] = 'N'; return mb_hex(s, 1, n, 3u); }
    o = k <= 2u ? f0 : k <= 4u ? f1 : fl;
    if (o == MB_DLEN) { s[0] = '-'; s[1] = 0; return 1; }
    if (k == 1u || k == 3u || k == 5u) { s[0] = '@'; return mb_hex(s, 1, o, 3u); }
    m = mb_hex(s, 0, b[o], 2u);
    s[m++] = '>';
    return mb_hex(s, m, a[o], 2u);
}

#pragma CODE_SECTION(GetString_MbP4, ".text")
int GetString_MbP4(unsigned int v, char *s) { (void)v; return mb_dtext(0u, s); }
#pragma CODE_SECTION(GetString_MbP5, ".text")
int GetString_MbP5(unsigned int v, char *s) { (void)v; return mb_dtext(1u, s); }
#pragma CODE_SECTION(GetString_MbP6, ".text")
int GetString_MbP6(unsigned int v, char *s) { (void)v; return mb_dtext(2u, s); }
#pragma CODE_SECTION(GetString_MbP7, ".text")
int GetString_MbP7(unsigned int v, char *s) { (void)v; return mb_dtext(3u, s); }
#pragma CODE_SECTION(GetString_MbP8, ".text")
int GetString_MbP8(unsigned int v, char *s) { (void)v; return mb_dtext(4u, s); }
#pragma CODE_SECTION(GetString_MbP9, ".text")
int GetString_MbP9(unsigned int v, char *s) { (void)v; return mb_dtext(5u, s); }
#endif

/* Storage knobs 4-9 (the values are stored data): names and texts "Data".
 * Byte stores, no table (no .rela.dyn entry). */
#pragma CODE_SECTION(GetString_MbData, ".text")
int GetString_MbData(unsigned int v, char *s)
{
    (void)v;
    s[0] = 'D'; s[1] = 'a'; s[2] = 't'; s[3] = 'a'; s[4] = 0;
    return 4;
}

typedef void (*MbWrite)(float *dst, float v, float k);

/* Edit handler of knobs 4-9 (linker Param.edit; A4 = state, B4 = column
 * 5..10). The OS has just written the turned value: put the shadow back
 * into the table and record rows, then the usual state[7] tail call. Only
 * while the shadow's slot still holds MelodyBox: an effect deleted before
 * it moves it, and the old slot then holds the next effect. */
#pragma FUNC_CANNOT_INLINE(Mb_LockEdit)
#pragma CODE_SECTION(Mb_LockEdit, ".text")
void Mb_LockEdit(uint32_t *state, uint32_t col)
{
    volatile MbState *st = mb_g;
    union { uint32_t u; float f; } k;
    if (st && st->magic0 == MB_MAGIC && st->magic1 == MB_MAGIC && st->lok && st->lfw &&
        col - MB_SCOL < MB_NS) {
        const ZmFw *t = &zm_fws[st->lfw - 1u];
        uint32_t c = col - MB_SCOL, v = st->sh[c], o = 44u * st->lslot + 4u * col;
        if (st->lslot < t->slots && ZM_U32(t->rec + 44u * st->lslot + 4u) == MB_ID) {
            *(volatile uint32_t *)(uintptr_t)(t->tab + o) = v;
            *(volatile uint32_t *)(uintptr_t)(t->rec + o) = v;
            st->pend[c] = v;
        }
    }
    k.u = 0x44306666u;
    ((MbWrite)(uintptr_t)state[7])((float *)(uintptr_t)(state[1] + 12u + 4u * col), 0.0f, k.f);
}
