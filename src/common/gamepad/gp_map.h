/* gp_map: guitar notes -> buttons, and learning a note (part of gamepad.h).
 *
 * A binding = {kind, note, button}. The bindings are the extension point:
 * a new way to control (a pitch zone around a center note, pitch = position)
 * is a new kind with its own case in gp_map_update; the table, the knob
 * storage and the games stay as they are.
 *
 *   GP_K_NOTE    the button is held while this note sounds (+- GP_TOL)
 *   GP_K_ZONE    reserved: below / above a center note = LEFT / RIGHT
 *   GP_K_SLIDER  reserved: pitch sets `axis` (0..GP_AXIS_MAX)
 *
 * Knob storage: one knob per binding (value 0 = none, 1..GP_NOTE_N = MIDI
 * GP_NOTE_LO..). The knob shows the note's name (gp_note_name) and can be
 * turned by hand. Values above GP_NOTE_N are left for the other kinds. */
#ifndef GP_MAP_H
#define GP_MAP_H

#define GP_LEFT     0x01u               /* buttons */
#define GP_RIGHT    0x02u
#define GP_A        0x04u
#define GP_B        0x08u
#define GP_UP       0x10u
#define GP_DOWN     0x20u

#define GP_K_NONE   0u                  /* kinds */
#define GP_K_NOTE   1u
#define GP_K_ZONE   2u                  /* reserved */
#define GP_K_SLIDER 3u                  /* reserved */

/* Bindings, one knob each. Default 4 (LEFT, RIGHT, A, B); a game that needs
 * more defines GP_NBIND (up to 6) before gamepad.h and gives each binding
 * its button bit in gp_bind_knob (e.g. binding 4 = GP_DOWN). */
#ifndef GP_NBIND
#define GP_NBIND    4u
#endif
#define GP_TOL      0.4f                /* semitones a note may be off */
#define GP_NOTE_LO  28u                 /* knob 1 = E1 (MIDI 28) */
#define GP_NOTE_N   64u                 /* .. knob 64 = G6 (MIDI 91) */
#define GP_AXIS_MAX 1023
#define GP_LEARN_N  1650u               /* calls a note must hold to be learned (~0.3 s) */

typedef struct { uint8_t kind, note, button, pad; } GpBind;

typedef struct {
    GpBind b[GP_NBIND];
    uint32_t held, pressed, released;   /* button bits: now, new this call, let go this call */
    int32_t axis;                       /* reserved (GP_K_SLIDER) */
} GpMap;

typedef struct {
    uint32_t target;                    /* binding being learned + 1, 0 = none */
    uint32_t note, count;               /* the note heard, calls it held */
} GpLearn;

/* Binding i from its knob value (0..GP_NOTE_N; above: none for now). */
GP_INLINE(gp_bind_knob)
static inline void gp_bind_knob(GpMap *m, uint32_t i, uint32_t v, uint32_t button)
{
    GpBind *b = &m->b[i];
    b->button = (uint8_t)button;
    if (v >= 1u && v <= GP_NOTE_N) { b->kind = GP_K_NOTE; b->note = (uint8_t)(v + GP_NOTE_LO - 1u); }
    else { b->kind = GP_K_NONE; b->note = 0u; }
}

/* MIDI note -> knob value (0 = out of range). */
GP_INLINE(gp_note_knob)
static inline uint32_t gp_note_knob(uint32_t note)
{
    return (note >= GP_NOTE_LO && note < GP_NOTE_LO + GP_NOTE_N) ? note - GP_NOTE_LO + 1u : 0u;
}

/* Once per call, after gp_pitch_run. */
GP_INLINE(gp_map_update)
static inline void gp_map_update(GpMap *m, const GpPitch *p)
{
    uint32_t i, cur = 0u;
    if (p->valid) {
        _Pragma("UNROLL(1)")
        for (i = 0u; i < GP_NBIND; i++) {
            const GpBind *b = &m->b[i];
            float d = p->midi - (float)b->note;
            if (d < 0.0f) d = -d;
            if (b->kind == GP_K_NOTE && d < GP_TOL) cur |= b->button;
        }
    }
    m->pressed = cur & ~m->held;
    m->released = m->held & ~cur;
    m->held = cur;
}

/* Start learning binding i (or stop: GP_NBIND). */
GP_INLINE(gp_learn_start)
static inline void gp_learn_start(GpLearn *l, uint32_t i)
{
    l->target = i < GP_NBIND ? i + 1u : 0u;
    l->note = 0u;
    l->count = 0u;
}

/* Once per call while learning. Returns the learned MIDI note once (and
 * stops), else 0. */
GP_INLINE(gp_learn_run)
static inline uint32_t gp_learn_run(GpLearn *l, const GpPitch *p)
{
    uint32_t n = gp_pitch_note(p);
    if (!l->target || !gp_note_knob(n)) { l->count = 0u; return 0u; }
    if (n != l->note) { l->note = n; l->count = 0u; }
    if (++l->count < GP_LEARN_N) return 0u;
    l->target = 0u;
    return n;
}

/* Note name, 2..3 chars + NUL ("E2", "A#3"); 0 -> "--". No divide. */
GP_INLINE(gp_note_name)
static inline int gp_note_name(uint32_t note, char *s)
{
    static const char nm[24] = { 'C',' ','C','#','D',' ','D','#','E',' ','F',' ',
                                 'F','#','G',' ','G','#','A',' ','A','#','B',' ' };
    uint32_t o;
    int k = 0;
    if (!note) { s[0] = '-'; s[1] = '-'; s[2] = 0; return 2; }
    if (note > 127u) note = 127u;
    o = (note * 2731u) >> 15;           /* note / 12, exact for 0..127 (MIDI 12 = C0) */
    note -= o * 12u;
    s[k++] = nm[2u * note];
    if (nm[2u * note + 1u] == '#') s[k++] = '#';
    s[k++] = (char)('0' + (o ? o - 1u : 0u));
    s[k] = 0;
    return k;
}

#endif /* GP_MAP_H */
