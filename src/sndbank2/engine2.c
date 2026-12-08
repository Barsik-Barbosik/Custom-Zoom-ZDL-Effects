/* SndBank 2's instrument engine: SongBox's wavetable voice (src/songbox/
 * instruments/engine.c) plus the model's extensions (engine.py EXTRA): a
 * pitch envelope, FM / ring mod (SsInst.mx) and a noise source. Mirror:
 * engine.py (the sample formula is in its docstring). Included by
 * sndbank2.c after SsConst (SsInst: engine2.h); needs SsVoice (with nz,
 * nl) and inst_lib.h.
 *
 * ss_wt_build (out of line, .text): rows of every table from the term
 * lists ss_wt_terms (ends per table half in ss_wt_end); first the records
 * (SsState.inst) from ss_inst_pool / ss_inst_idx, and their block steps
 * (SsBlk). ss_run: a voice over a block of SS_BLK samples. The levels
 * (envelopes, LFO pitch) step once per block, exactly as SS_BLK samples of
 * the recurrences would, and ramp linearly inside it; then two loops (cl6x
 * at -ms3 only overlaps samples in loops with short chains): b = phases and
 * table reads -> sf; c = soft clip, DC blocker, block gain. */

/* ss_sin out of line: one copy for the table build and the LFO (neither
 * runs per sample) */
SS_COLD(ss_sin1)
static float ss_sin1(float p)
{
    return ss_sin(p);
}

/* term w of row i: amp x sin / cos of harmonic h (engine.py term_val) */
SS_COLD(ss_wt_term)
static float ss_wt_term(uint32_t i, uint32_t w)
{
    uint32_t ph = ((w & 0x3FFu) * i + ((w >> 10) & 1u) * (SS_WT_N / 4u)) & (SS_WT_N - 1u);
    return (float)((int)w >> 16) * ss_sin1((float)(int)ph * (1.0f / (float)SS_WT_N));
}

/* rows i .. i + n - 1 of every table (t: the tables one after the other;
 * c: SongBox's tables); at row 0 also the records rec[] from the pool and
 * their block steps bk[] */
SS_COLD(ss_wt_build)
static void ss_wt_build(const SsConst *c, uint32_t *t, uint32_t i, uint32_t n, uint32_t *rec, SsBlk *bk)
{
    uint32_t k, e, m, j;
    float a, b;
    if (i == 0u) {                      /* each record: the default, its mask's words from p */
        const SsInst *r = (const SsInst *)rec;
        const SS_IDX_T *p = c->inst_idx + SS_INST_WORDS;
        #pragma UNROLL(1)
        for (k = 0u; k < SS_NREC; ++k) {
            #pragma UNROLL(1)
            for (j = 0u; j < SS_INST_WORDS; ++j) {  /* mask: word 2k (bits 0..31), 2k + 1 */
                m = j < 32u ? c->inst_mask[2u * k] >> j : c->inst_mask[2u * k + 1u] >> (j - 32u);
                e = c->inst_idx[j];
                e += (*p - e) & (0u - (m & 1u));    /* the record's own word */
                p += m & 1u;
                *(volatile uint32_t *)rec++ = c->inst_pool[e];
            }
        }
        #pragma UNROLL(1)
        for (k = 0u; k < SS_NREC; ++k, ++r, ++bk) {
            float l = 1.0f, p = 1.0f, q = 1.0f, ma = 1.0f, rl = 1.0f, at = 1.0f, se = 0.0f, sm = 0.0f;
            #pragma UNROLL(1)
            for (j = 0u; j < SS_BLK; ++j) {
                l *= r->dec;                    /* dec ^ (j + 1) */
                p *= r->bdec;
                q *= r->bd2;
                se = se * (1.0f - r->att) + l;  /* Horner: sum (1 - att)^(8-j) dec^j */
                sm = sm * r->ma + p;
                ma *= r->ma;
                rl *= r->rel;
                at *= 1.0f - r->att;
            }
            ((volatile SsBlk *)bk)->dec8 = l;
            ((volatile SsBlk *)bk)->bdec8 = p;
            ((volatile SsBlk *)bk)->bd28 = q;
            ((volatile SsBlk *)bk)->ma8 = ma;
            ((volatile SsBlk *)bk)->rel8 = rl;
            ((volatile SsBlk *)bk)->at8 = at;
            ((volatile SsBlk *)bk)->se = se * r->att;
            ((volatile SsBlk *)bk)->sm = sm * r->mb;
        }
    }
    for (; n; --n, ++i) {               /* the halves in turn: low (a), high (b) */
        e = 0u;
        a = 0.0f;
        #pragma UNROLL(1)
        for (k = 0u; k < 2u * SS_NTAB; ++k) {
            b = 0.0f;
            for (; e < c->wt_end[k]; ++e) b += ss_wt_term(i, c->wt_terms[e]);
            if (k & 1u)
                ((volatile uint32_t *)t)[(k >> 1) * SS_WT_ROWS + i] =
                    (((uint32_t)(int)(a + 32768.5f) - 32768u) & 0xFFFFu)
                    | (uint32_t)(int)(b + (SS_WT_OFS + 0.5f)) << 16;
            a = b;
        }
    }
}

/* the piece gain at LFO phase u (without the voice level) */
ZM_INLINE(ss_lfo)
static inline float ss_lfo(uint32_t u, const SsInst *r)
{
    return (r->t0 + r->ts * ss_sin((float)(int)(u >> 8) * (1.0f / 16777216.0f))
            + r->tt * (float)_abs((int)(u >> 1) - 0x40000000) * (1.0f / 1073741824.0f)) * r->post;
}

/* voice v by instrument r (block steps bk): a new note (v->trig) first,
 * then SS_BLK samples x g added to acc[], the gate counting down by ginc
 * per sample (t: r's table; scratch sf[SS_BLK]). The voice is copied to w
 * (its fields stay in registers), the record's fields to locals. Per
 * sample (engine.py): ip / ip2 by the block's steps; the three read levels
 * from the block's start to its end values (as the per-sample recurrences
 * give them at its last sample). */
/* Out of line in .text, compiled at --opt_for_space=2 (the file: 3): the
 * setup's float maths then runs in parallel instead of one operation per
 * packet. Emulator bench (c6xzdl, L1 cold per call): SndBank2 21.4 -> 17.5 %
 * of a call, the same output, +32 B. Levels 0 / 1 were no faster, inline at 3
 * slower (20.1 % out of line at 3). */
#pragma FUNCTION_OPTIONS(ss_run, "--opt_for_space=2")
#pragma FUNC_CANNOT_INLINE(ss_run)
#pragma CODE_SECTION(ss_run, ".text")
static void ss_run(SsVoice *v, const SsInst *restrict r, const SsBlk *restrict bk, float g,
                          float ginc, float *restrict acc, const uint32_t *restrict t,
                          const uint32_t *restrict tm, const int8_t *restrict trl, float *restrict sf)
{
    SsVoice w;
    uint32_t i, j, j2, j3, d1, d2, q, ip0, sh = r->sh, mx = r->mx;
    float m0f = (float)(int)(mx == 0u), m1f = (float)(int)(mx == 1u), m2f = 1.0f - m0f - m1f;   /* the record's kind as factors (no selects) */
    float k, tf, f, f2, oa, ob, ca, cb, x, c, y, a0, a1, a2, a3, a4, e0, e1, e2, e3, e4, h, sc, m, n, gp, k1;
    float e = r->e, la = r->la, dc = r->dc, m3x, m4x;
    SS_MARK(0);
#ifdef SB_COLD
    {                                                   /* cold test: read the voice, record and block steps once, timed apart */
        volatile const uint32_t *tp;
        uint32_t z = 0u;
        tp = (volatile const uint32_t *)v;
        for (i = 0u; i < sizeof(SsVoice) / 4u; ++i) z += tp[i];
        tp = (volatile const uint32_t *)r;
        for (i = 0u; i < sizeof(SsInst) / 4u; ++i) z += tp[i];
        tp = (volatile const uint32_t *)bk;
        for (i = 0u; i < sizeof(SsBlk) / 4u; ++i) z += tp[i];
        v->trig |= z & 0u;                              /* (keeps the reads) */
    }
    SS_MARK(6);
#endif
    SS_VIN(w, *v);
    if (w.trig) {
        w.trig = 0u;
        w.lp2 = 1.0f;
        w.bp = r->bp0;
        w.bq = r->bq0;
        w.tp = 0.0f;
        w.vsl = (1.0f - r->vl) + r->vl * w.vel;         /* velocity: level, brightness */
        w.vsb = (1.0f - r->vb) + r->vb * w.vel;
        w.menv = w.menv * r->mk + r->m0;
        w.ip2 = w.ip2 * r->r0 + w.ip * r->m2;
    }
    w.p3 = ss_lfo(w.ip3, r) * g;
    tf = (float)_abs((int)(w.ip3 >> 1) - 0x40000000);  /* triangle 0..2^30 */
    w.ip3 += r->rot * SS_BLK;
    gp = w.inc * (1.0f + r->pe * w.bp);                 /* the pitch envelope */
    d1 = (uint32_t)(int)(gp * (r->pa + r->pb * tf));
    d2 = (uint32_t)(int)(gp * (r->pc + r->pb * tf));
    /* the read levels now: s0 low, s1 high (added: x s0; FM: x env, in cycles; ring: depth), s2 the
     * third read, s3 the noise, s4 the mid band */
    a0 = w.env * (r->g0 + r->g1 * w.menv) * w.vsl;
    h = (r->r2 + r->q2 * w.menv + r->b2 * w.bp) * w.vsb;
    sc = m0f * a0 + m1f * w.env + m2f;
    a1 = sc * h;
    a2 = a0 * r->b3 * w.bp;
    a3 = w.env * (r->n0 + r->n1 * w.bp) * w.vsl;
    a4 = m0f * a0 * (r->c0 + r->c1 * w.bq) * w.vsb;
    k = (float)(int)(w.gate > 0.0f);
    k1 = w.dk;                                          /* key-follow: the decay rates x dk (first-order power; 1 without) */
    w.env = w.env * (bk->rel8 + k * (bk->at8 - bk->rel8)) + k * bk->se * w.lp2;
    w.lp2 *= 1.0f - k1 * (1.0f - bk->dec8);
    w.menv = w.menv * bk->ma8 + bk->sm * w.bp;
    w.bp *= 1.0f - k1 * (1.0f - bk->bdec8);
    w.bq *= 1.0f - k1 * (1.0f - bk->bd28);
    w.gate -= ginc * (float)SS_BLK;
    e0 = w.env * (r->g0 + r->g1 * w.menv) * w.vsl;     /* ... at the block's end */
    h = (r->r2 + r->q2 * w.menv + r->b2 * w.bp) * w.vsb;
    sc = m0f * e0 + m1f * w.env + m2f;
    e1 = sc * h;
    e2 = e0 * r->b3 * w.bp;
    e3 = w.env * (r->n0 + r->n1 * w.bp) * w.vsl;
    e4 = m0f * e0 * (r->c0 + r->c1 * w.bq) * w.vsb;
    m3x = _fabsf(a3) + _fabsf(e3);                      /* the noise / mid band levels over the block: below -100 dB the loop is skipped */
    m4x = _fabsf(a4) + _fabsf(e4);
    e0 = (e0 - a0) * (1.0f / (float)SS_BLK);           /* steps per sample */
    e1 = (e1 - a1) * (1.0f / (float)SS_BLK);
    e2 = (e2 - a2) * (1.0f / (float)SS_BLK);
    e3 = (e3 - a3) * (1.0f / (float)SS_BLK);
    e4 = (e4 - a4) * (1.0f / (float)SS_BLK);
    SS_MARK(1);
    ip0 = w.ip;
    if (mx == 0u) {                                     /* high added (SongBox's loop) */
        for (i = 0u; i < SS_BLK; ++i) {
            w.ip += d1;
            w.ip2 += d2;
            a0 += e0;
            a1 += e1;
            a2 += e2;
            j = w.ip >> (32u - SS_WT_BITS);                 /* low half at ip, linear */
            f = (float)(int)(w.ip & ((1u << (32u - SS_WT_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - SS_WT_BITS)));
            j2 = w.ip2 >> (32u - SS_WT_BITS);               /* high half at ip2, linear */
            f2 = (float)(int)(w.ip2 & ((1u << (32u - SS_WT_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - SS_WT_BITS)));
            j3 = (w.ip << sh) >> (32u - SS_WT_BITS);        /* high half at ip << sh, nearest */
            oa = (float)((const int16_t *)t)[2u * j];
            ob = (float)((const int16_t *)t)[2u * j + 2u];
            ca = (float)((const uint16_t *)t)[2u * j2 + 1u];
            cb = (float)((const uint16_t *)t)[2u * j2 + 3u];
            sf[i] = a0 * (oa + (ob - oa) * f)
                  + a1 * (ca + (cb - ca) * f2 - SS_WT_OFS)
                  + a2 * ((float)((const uint16_t *)t)[2u * j3 + 1u] - SS_WT_OFS);
        }
        if ((r->c0 != 0.0f || r->c1 != 0.0f) && m4x > 1e-5f) {     /* the mid band: a third table at ip */
            q = ip0;
            for (i = 0u; i < SS_BLK; ++i) {
                q += d1;
                a4 += e4;
                j = q >> (32u - SS_WT_BITS);
                f = (float)(int)(q & ((1u << (32u - SS_WT_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - SS_WT_BITS)));
                oa = (float)((const int16_t *)tm)[2u * j];
                ob = (float)((const int16_t *)tm)[2u * j + 2u];
                sf[i] += a4 * (oa + (ob - oa) * f);
            }
        }
    } else if (mx == 1u) {                              /* FM: low read at ip + high x a1 (cycles) */
        for (i = 0u; i < SS_BLK; ++i) {                 /* (a) the high read: the phase offset's fraction (cycles) */
            w.ip2 += d2;
            a1 += e1;
            j2 = w.ip2 >> (32u - SS_WT_BITS);
            f2 = (float)(int)(w.ip2 & ((1u << (32u - SS_WT_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - SS_WT_BITS)));
            ca = (float)((const uint16_t *)t)[2u * j2 + 1u];
            cb = (float)((const uint16_t *)t)[2u * j2 + 3u];
            m = a1 * (ca + (cb - ca) * f2 - SS_WT_OFS);
            sf[i] = m - (float)(int)m;
        }
        q = ip0;
        for (i = 0u; i < SS_BLK; ++i) {                 /* (b) the low read at ip + the offset */
            q += d1;
            a0 += e0;
            j3 = q + ((uint32_t)(int)(sf[i] * 2147483648.0f) << 1);
            j = j3 >> (32u - SS_WT_BITS);
            f = (float)(int)(j3 & ((1u << (32u - SS_WT_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - SS_WT_BITS)));
            oa = (float)((const int16_t *)t)[2u * j];
            ob = (float)((const int16_t *)t)[2u * j + 2u];
            sf[i] = a0 * (oa + (ob - oa) * f);
        }
        w.ip = q;
    } else {                                            /* ring mod: low x (rc + high x a1) */
        for (i = 0u; i < SS_BLK; ++i) {
            w.ip += d1;
            w.ip2 += d2;
            a0 += e0;
            a1 += e1;
            j = w.ip >> (32u - SS_WT_BITS);
            f = (float)(int)(w.ip & ((1u << (32u - SS_WT_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - SS_WT_BITS)));
            j2 = w.ip2 >> (32u - SS_WT_BITS);
            f2 = (float)(int)(w.ip2 & ((1u << (32u - SS_WT_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - SS_WT_BITS)));
            oa = (float)((const int16_t *)t)[2u * j];
            ob = (float)((const int16_t *)t)[2u * j + 2u];
            ca = (float)((const uint16_t *)t)[2u * j2 + 1u];
            cb = (float)((const uint16_t *)t)[2u * j2 + 3u];
            sf[i] = a0 * (oa + (ob - oa) * f) * (r->rc + a1 * (ca + (cb - ca) * f2 - SS_WT_OFS));
        }
    }
    SS_MARK(2);
    if ((r->n0 != 0.0f || r->n1 != 0.0f) && m3x > 1e-5f) {     /* noise: white, one-pole low-passed, mixed; two samples a step (the generator and the filter
                                                         * both jump two samples, so the chain is one multiply-add per two samples) */
        float k2, kn, n2, l1, l2;
        uint32_t z1, z2;
        k = 1.0f - r->nk;
        k2 = k * k;
        kn = k * r->nk;
        for (i = 0u; i < SS_BLK; i += 2u) {
            z1 = w.nz * 1664525u + 1013904223u;
            z2 = w.nz * (1664525u * 1664525u) + 1013904223u * 1664526u;
            w.nz = z2;
            n = (float)(int)z1 * (1.0f / 2147483648.0f);
            n2 = (float)(int)z2 * (1.0f / 2147483648.0f);
            l1 = w.nl * k + r->nk * n;
            l2 = w.nl * k2 + (kn * n + r->nk * n2);
            w.nl = l2;
            a3 += e3;
            sf[i] += a3 * (r->na * n + r->nb * l1) * (1.0f + r->nm * sf[i]);
            a3 += e3;
            sf[i + 1u] += a3 * (r->na * n2 + r->nb * l2) * (1.0f + r->nm * sf[i + 1u]);
        }
    }
    if (r->tr && w.tp < (float)(SS_TR_LEN - 1u)) {      /* the transient one-shot (played once per note) */
        m = r->tg * w.vsl;
        for (i = 0u; i < SS_BLK; ++i) {
            if (w.tp < (float)(SS_TR_LEN - 1u)) {
                j = (uint32_t)(int)w.tp;
                oa = (float)trl[j];
                sf[i] += m * (oa + ((float)trl[j + 1u] - oa) * (w.tp - (float)(int)j));
                w.tp += r->tw;
            }
        }
    }
    SS_MARK(3);
    for (i = 0u; i < SS_BLK; ++i) {                     /* (a) the soft clip */
        x = sf[i];
        c = _fabsf(x + 1.0f) - _fabsf(x - 1.0f);        /* 2 clamp1(x) */
        sf[i] = 0.75f * c + c * c * (e - 0.0625f * c);  /* soft clip (+ even part) */
    }
    {                                                   /* (b) the DC blocker, two samples a step: one multiply-add per two samples in its chain */
        float la2 = la * la, ld = la * dc, y1;
        for (i = 0u; i < SS_BLK; i += 2u) {
            y = sf[i];
            y1 = sf[i + 1u];
            acc[i] += (y - w.lp) * w.p3;
            acc[i + 1u] += (y1 - (w.lp * la + y * dc)) * w.p3;
            w.lp = w.lp * la2 + (y * ld + y1 * dc);         /* DC blocker */
        }
    }
    SS_MARK(4);
    SS_VOUT(*v, w);
    SS_MARK(5);
}
