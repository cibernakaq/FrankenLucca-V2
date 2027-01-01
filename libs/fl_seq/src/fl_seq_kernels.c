/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Implementations of Aksak, Polyrhythm, Canon, Chord Conductor & Symbolic Groove kernels. */

#include "fl_v2/fl_seq_kernels.h"

#include <string.h>

static const char *const k_aksak_names[FL_AKSAK_COUNT] = {
    "ISOCHRN", "2+2+3", "3+2+2", "2+3+2", "2+2+2+3", "3+2+2+2", "3+3+2", "2+2+3+2+2"
};

const char *fl_aksak_mode_name(uint8_t mode)
{
    return k_aksak_names[mode % FL_AKSAK_COUNT];
}

uint32_t fl_aksak_step_len_for_mode(uint8_t mode, uint32_t idx, uint32_t base_len)
{
    static const uint8_t k_cycles[FL_AKSAK_COUNT][6] = {
        { 2u, 0u, 0u, 0u, 0u, 0u },
        { 2u, 2u, 3u, 0u, 0u, 0u },
        { 3u, 2u, 2u, 0u, 0u, 0u },
        { 2u, 3u, 2u, 0u, 0u, 0u },
        { 2u, 2u, 2u, 3u, 0u, 0u },
        { 3u, 2u, 2u, 2u, 0u, 0u },
        { 3u, 3u, 2u, 0u, 0u, 0u },
        { 2u, 2u, 3u, 2u, 2u, 0u }
    };
    static const uint8_t k_cyc_len[FL_AKSAK_COUNT] = { 1u, 3u, 3u, 3u, 4u, 4u, 3u, 5u };
    static const uint8_t k_cyc_sum[FL_AKSAK_COUNT] = { 2u, 7u, 7u, 7u, 9u, 9u, 8u, 11u };
    uint32_t m, cl, unit;

    if (mode == FL_AKSAK_OFF || base_len == 0u) {
        return base_len;
    }
    m = (uint32_t)(mode % FL_AKSAK_COUNT);
    cl = (uint32_t)k_cyc_len[m];
    unit = (uint32_t)k_cycles[m][idx % cl];
    return (uint32_t)(((uint64_t)base_len * unit * cl) / (uint64_t)k_cyc_sum[m]);
}

int32_t fl_fs2002_swing_delta(int32_t bpm, int32_t sw_pct, uint32_t base_period)
{
    int32_t r_milli, num, den;
    if (sw_pct <= 0 || base_period == 0u) {
        return 0;
    }
    if (bpm < 40) { bpm = 40; }
    if (bpm > 240) { bpm = 240; }
    if (sw_pct > 100) { sw_pct = 100; }
    r_milli = 1000 + ((220 - bpm) > 0 ? (220 - bpm) * 12 : 0);
    if (r_milli > 3000) { r_milli = 3000; }
    num = (r_milli - 1000) * sw_pct;
    den = 2 * (r_milli + 1000) * 100;
    return (int32_t)(((int64_t)base_period * (int64_t)num) / (int64_t)den);
}

/* --- M:N Rational Polyrhythm Clock --- */
void fl_poly_clk_reset(fl_poly_clk_t *p)
{
    if (p == NULL) { return; }
    p->num = 1u;
    p->den = 1u;
    p->acc = 0u;
}

void fl_poly_clk_set(fl_poly_clk_t *p, uint8_t num, uint8_t den)
{
    if (p == NULL) { return; }
    p->num = (uint8_t)(num < 1u ? 1u : (num > 16u ? 16u : num));
    p->den = (uint8_t)(den < 1u ? 1u : (den > 16u ? 16u : den));
    p->acc = 0u;
}

uint32_t fl_poly_clk_scale(fl_poly_clk_t *p, uint32_t n)
{
    uint32_t prod, out;
    if (p == NULL || n == 0u || p->num == p->den) {
        return n;
    }
    prod = n * (uint32_t)p->num + p->acc;
    out = prod / (uint32_t)p->den;
    p->acc = prod % (uint32_t)p->den;
    return out;
}

/* --- 4-Head RT Temporal Canon --- */
static const uint16_t k_canon_speed_q8[10] = {
    64u, 128u, 192u, 256u, 384u, 512u, 205u, 320u, 362u, 414u
};

void fl_canon_lane_reset(fl_canon_lane_t *ct)
{
    uint32_t h;
    if (ct == NULL) { return; }
    memset(ct, 0, sizeof(*ct));
    for (h = 0u; h < FL_CANON_HEADS; ++h) {
        ct->head[h].speed_idx = 3u;
        ct->head[h].vel_scale = 100u;
    }
    ct->head[1].speed_idx = 1u;
    ct->head[1].dir = FL_CANON_REV;
    ct->head[1].transpose = 7;
}

void fl_canon_lane_reset_rt(fl_canon_lane_t *ct)
{
    uint32_t h;
    if (ct == NULL) { return; }
    for (h = 0u; h < FL_CANON_HEADS; ++h) {
        ct->head[h].acc_q8 = 0u;
        ct->head[h].rev_flag = 0u;
        ct->head[h].last_note = 0u;
        memset(ct->head[h].last_notes, 0, 4u);
    }
}

uint32_t fl_canon_speed_q16(const fl_canon_head_t *hd)
{
    uint32_t sp_q8;
    int32_t mult;
    if (hd == NULL) { return 65536u; }
    sp_q8 = (uint32_t)k_canon_speed_q8[hd->speed_idx < 10u ? hd->speed_idx : 3u];
    mult = 10000 + (int32_t)hd->drift_pct * 50;
    if (mult < 5000) { mult = 5000; }
    return (uint32_t)(((uint64_t)sp_q8 * 256u * (uint64_t)(uint32_t)mult) / 10000u);
}

uint16_t fl_canon_step_next(fl_canon_head_t *hd, uint32_t slen)
{
    uint32_t idx;
    if (hd == NULL || slen == 0u) { return 0u; }
    idx = (uint32_t)hd->cur_step % slen;
    if (hd->dir == FL_CANON_FWD) {
        idx = (idx + 1u) % slen;
    } else if (hd->dir == FL_CANON_REV) {
        idx = (idx == 0u) ? (slen - 1u) : (idx - 1u);
    } else {
        if (slen <= 1u) {
            idx = 0u;
        } else if (!hd->rev_flag) {
            if (idx + 1u >= slen) { hd->rev_flag = 1u; idx = slen - 2u; }
            else { idx++; }
        } else {
            if (idx == 0u) { hd->rev_flag = 0u; idx = 1u; }
            else { idx--; }
        }
    }
    hd->cur_step = (uint16_t)idx;
    return (uint16_t)((idx + (uint32_t)hd->offset) % slen);
}

int fl_canon_lane_advance_samples(fl_canon_lane_t *ct, uint32_t hi, uint32_t n,
                                  uint32_t period_samp, uint32_t slen, uint16_t *step_out)
{
    fl_canon_head_t *hd;
    uint32_t sp_q16;
    uint64_t inc, thr;

    if (ct == NULL || hi >= FL_CANON_HEADS || slen == 0u || period_samp == 0u) {
        return 0;
    }
    hd = &ct->head[hi];
    if (!ct->master_on || !hd->enabled) {
        return 0;
    }
    sp_q16 = fl_canon_speed_q16(hd);
    inc = ((uint64_t)n * (uint64_t)sp_q16) >> 8u;
    thr = (uint64_t)period_samp << 8u;
    hd->acc_q8 += (uint32_t)(inc > 0xFFFFFFFFu ? 0xFFFFFFFFu : inc);
    if ((uint64_t)hd->acc_q8 < thr) {
        return 0;
    }
    hd->acc_q8 -= (uint32_t)thr;
    if ((uint64_t)hd->acc_q8 >= thr) {
        hd->acc_q8 %= (uint32_t)thr;
    }
    if (step_out != NULL) {
        *step_out = fl_canon_step_next(hd, slen);
    }
    return 1;
}

int fl_canon_lane_advance_head(fl_canon_lane_t *ct, uint32_t hi, uint32_t slen,
                               uint16_t *step_out)
{
    fl_canon_head_t *hd;
    uint16_t sp;
    if (ct == NULL || hi >= FL_CANON_HEADS || slen == 0u) {
        return 0;
    }
    hd = &ct->head[hi];
    if (!ct->master_on || !hd->enabled) {
        return 0;
    }
    sp = k_canon_speed_q8[hd->speed_idx < 10u ? hd->speed_idx : 3u];
    hd->acc_q8 += (uint32_t)sp;
    if (hd->acc_q8 < 256u) {
        return 0;
    }
    hd->acc_q8 -= 256u;
    if (step_out != NULL) {
        *step_out = fl_canon_step_next(hd, slen);
    }
    return 1;
}

/* --- Global Harmonic Chord Conductor --- */
static const uint16_t k_ccond_masks[FL_CCOND_QUAL_N] = {
    0x091u, 0x089u, 0x049u, 0x111u, 0x085u, 0x0A1u, 0x081u, 0x891u, 0x489u,
    0x491u, 0x449u, 0x249u, 0x889u, 0x291u, 0x289u, 0x895u, 0x48Du, 0x495u
};

static const char *const k_ccond_qual_names[FL_CCOND_QUAL_N] = {
    "MAJ", "MIN", "DIM", "AUG", "SUS2", "SUS4", "5", "MAJ7", "MIN7",
    "DOM7", "M7B5", "DIM7", "MMAJ7", "MAJ6", "MIN6", "MAJ9", "MIN9", "DOM9"
};

static const char *const k_ccond_preset_names[FL_CCOND_PRESET_N] = {
    "NEO-SOUL", "CITY POP", "JAZZ 251", "PHRYG MTL",
    "LYDIAN AMB", "HUAYNO", "LO-FI", "BLUES 12"
};

const char *fl_ccond_qual_name(uint32_t quality)
{
    return k_ccond_qual_names[quality % FL_CCOND_QUAL_N];
}

const char *fl_ccond_preset_name(uint32_t preset_idx)
{
    return k_ccond_preset_names[preset_idx % FL_CCOND_PRESET_N];
}

uint16_t fl_ccond_qual_mask(uint32_t quality)
{
    return k_ccond_masks[quality % FL_CCOND_QUAL_N];
}

void fl_ccond_load_preset(fl_chord_cond_t *cc, uint32_t idx)
{
    static const fl_ccond_slot_t k_presets[FL_CCOND_PRESET_N][4] = {
        { { 5, 8, 0, 1 }, { 10, 17, 0, 1 }, { 3, 15, 0, 1 }, { 0, 8, 0, 1 } },
        { { 5, 7, 0, 1 }, {  7,  9, 0, 1 }, { 4,  8, 0, 1 }, { 9, 8, 0, 1 } },
        { { 2, 8, 0, 1 }, {  7,  9, 0, 1 }, { 0,  7, 0, 2 }, { 0, 15, 0, 0 } },
        { { 4, 6, 0, 2 }, {  5,  6, 0, 1 }, { 3,  6, 0, 1 }, { 4, 6, 0, 0 } },
        { { 5, 7, 0, 2 }, {  7,  0, 0, 2 }, { 9,  8, 0, 2 }, { 0, 15, 0, 2 } },
        { { 9, 1, 0, 2 }, {  0,  0, 0, 1 }, { 7,  0, 0, 1 }, { 9, 1, 0, 0 } },
        { { 2, 16, 0, 1 }, { 7, 17, 0, 1 }, { 0, 15, 0, 1 }, { 9, 8, 0, 1 } },
        { { 0, 9, 0, 2 }, {  5,  9, 0, 1 }, { 7,  9, 0, 1 }, { 0, 9, 0, 0 } }
    };
    uint32_t pi, cnt = 0u, i;
    if (cc == NULL) { return; }
    pi = idx % FL_CCOND_PRESET_N;
    cc->preset_idx = (uint8_t)pi;
    for (i = 0u; i < 4u; ++i) {
        if (k_presets[pi][i].bars > 0u) {
            cc->slots[cnt++] = k_presets[pi][i];
        }
    }
    cc->count = (uint8_t)(cnt != 0u ? cnt : 1u);
    cc->cur_slot = 0u;
}

void fl_ccond_reset(fl_chord_cond_t *cc)
{
    if (cc == NULL) { return; }
    memset(cc, 0, sizeof(*cc));
    cc->voice_lead = FL_CCOND_VL_NEAREST;
    fl_ccond_load_preset(cc, 1u);
}

void fl_ccond_eval_bar(fl_chord_cond_t *cc, uint32_t bar_idx)
{
    uint32_t total = 0u, pos, acc = 0u, i;
    if (cc == NULL || !cc->enabled || cc->count == 0u) { return; }
    for (i = 0u; i < cc->count; ++i) {
        total += cc->slots[i].bars ? (uint32_t)cc->slots[i].bars : 1u;
    }
    if (total == 0u) { return; }
    pos = bar_idx % total;
    for (i = 0u; i < cc->count; ++i) {
        uint32_t b = cc->slots[i].bars ? (uint32_t)cc->slots[i].bars : 1u;
        if (pos < acc + b) {
            cc->cur_slot = (uint8_t)i;
            return;
        }
        acc += b;
    }
}

int32_t fl_ccond_apply(const fl_chord_cond_t *cc, uint32_t lane, int32_t note)
{
    const fl_ccond_slot_t *s;
    uint16_t mask;
    int32_t pc, d;

    if (cc == NULL || !cc->enabled || lane >= 8u ||
        !((cc->follow_mask >> lane) & 1u) || cc->count == 0u) {
        return note;
    }
    s = &cc->slots[cc->cur_slot % cc->count];
    mask = k_ccond_masks[s->quality % FL_CCOND_QUAL_N];
    if (cc->voice_lead == FL_CCOND_VL_BASS) {
        int32_t out = note + (int32_t)s->root;
        return out < 12 ? 12 : (out > 115 ? 115 : out);
    }
    if (cc->voice_lead == FL_CCOND_VL_STRICT && s->inversion > 0u && note < 52) {
        int32_t inv_pc = ((int32_t)s->root + (int32_t)(s->inversion % 4u) * 4) % 12;
        int32_t cand = (note / 12) * 12 + inv_pc;
        if (cand - note > 6) { cand -= 12; }
        else if (note - cand > 6) { cand += 12; }
        return cand < 12 ? 12 : (cand > 115 ? 115 : cand);
    }
    pc = ((note - (int32_t)s->root) % 12 + 12) % 12;
    if ((mask >> pc) & 1u) {
        return note;
    }
    for (d = 1; d <= 6; ++d) {
        if (cc->voice_lead == FL_CCOND_VL_STRICT) {
            if ((mask >> ((pc + 12 - d) % 12)) & 1u) { return (note - d >= 0) ? note - d : note + d; }
            if ((mask >> ((pc + d) % 12)) & 1u) { return (note + d <= 127) ? note + d : note - d; }
        } else {
            if ((mask >> ((pc + d) % 12)) & 1u) { return (note + d <= 127) ? note + d : note - d; }
            if ((mask >> ((pc + 12 - d) % 12)) & 1u) { return (note - d >= 0) ? note - d : note + d; }
        }
    }
    return note;
}

/* --- Symbolic Groove & Masked FGG Inpainting --- */
static const int8_t k_sg_swing[5][16] = {
    {  0,  4, -1,  5,  2,  4, -1,  6,  0,  4, -1,  5,  2,  5, -1,  6 },
    { -2, 12, -3, 15,  5, 11, -2, 14, -2, 12, -3, 15,  6, 10, -2, 13 },
    {  0,  2, -1,  3,  1,  2, -1,  3,  0,  2,  1,  4,  1,  3, -1,  3 },
    {  0, 14,  0, 14,  2, 14,  0, 14,  0, 14,  1, 14,  2, 14,  0, 14 },
    {  0,  6,  2,  7, -1,  6,  2,  7,  0,  5,  2,  8, -1,  6,  2,  7 }
};

static const int8_t k_sg_accent[5][16] = {
    { 10, -12,  4, -8, 14, -10,  2, -8,  8, -12,  4, -8, 14, -10,  0, -10 },
    {  8, -16,  2,-12, 12, -14, -2,-10,  6, -16,  4,-12, 12, -14,  0, -12 },
    { 12,  -6, -2, -4, 10,  -6,  4, -2, 12,  -8, -2,  0, 10,  -4,  2,  -2 },
    {  6, -12,  2, -8,  8, -10,  2, -8,  6, -12,  2, -8,  8, -10,  2,  -8 },
    { 10,  -8,  6, -6, -2,  10, -6,  8, 10,  -8,  6, -6, -2,  10, -6,   8 }
};

static const uint8_t k_sg_metric_sal[16] = {
    100u, 20u, 55u, 25u, 85u, 20u, 50u, 25u, 92u, 20u, 55u, 25u, 82u, 20u, 48u, 30u
};

uint32_t fl_sg_extract_scale(uint16_t mask, uint8_t pcs[12])
{
    uint32_t n = 0u, i;
    for (i = 0u; i < 12u; ++i) {
        if ((mask >> i) & 1u) {
            pcs[n++] = (uint8_t)i;
        }
    }
    if (n == 0u) {
        pcs[0] = 0u;
        return 1u;
    }
    return n;
}

uint8_t fl_sg_snap_mask(int32_t note, uint8_t root, uint16_t mask)
{
    int32_t n, pc, d;
    if (mask == 0u) { mask = 0xAB5u; }
    n = note < 0 ? 0 : (note > 127 ? 127 : note);
    pc = ((n - (int32_t)root) % 12 + 12) % 12;
    if ((mask >> pc) & 1u) { return (uint8_t)n; }
    for (d = 1; d <= 6; ++d) {
        if ((mask >> ((pc + d) % 12)) & 1u) {
            return (uint8_t)(n + d <= 127 ? n + d : n - d);
        }
        if ((mask >> ((pc + 12 - d) % 12)) & 1u) {
            return (uint8_t)(n - d >= 0 ? n - d : n + d);
        }
    }
    return (uint8_t)n;
}

void fl_sg_humanize_groove(uint8_t style, uint8_t strength_pct,
                           const uint8_t in_vel[16],
                           int8_t out_nudge64[16], uint8_t out_vel[16])
{
    uint32_t st = style % 5u, i;
    int32_t str = (strength_pct > 100u) ? 100 : (int32_t)strength_pct;
    for (i = 0u; i < 16u; ++i) {
        int32_t v;
        out_nudge64[i] = (int8_t)((k_sg_swing[st][i] * str) / 100);
        v = (int32_t)(in_vel != NULL ? in_vel[i] : 96u) + ((k_sg_accent[st][i] * str) / 100);
        out_vel[i] = (uint8_t)(v < 12 ? 12 : (v > 127 ? 127 : v));
    }
}

uint32_t fl_sg_inpaint(uint32_t slen, uint32_t mask_start, uint32_t mask_end,
                       uint8_t density_pct, uint8_t root, uint16_t scale_mask,
                       uint32_t seed, uint8_t *notes_io, uint8_t *vels_io)
{
    uint8_t pcs[12];
    uint8_t prev_a, next_a;
    uint32_t span, rng, filled = 0u, i;
    int32_t cur_note;

    if (notes_io == NULL || vels_io == NULL || slen < 1u) { return 0u; }
    if (slen > 64u) { slen = 64u; }
    if (mask_start >= slen) { return 0u; }
    if (mask_end >= slen) { mask_end = slen - 1u; }
    if (mask_end < mask_start) { return 0u; }

    (void)fl_sg_extract_scale(scale_mask, pcs);
    prev_a = (mask_start > 0u && notes_io[mask_start - 1u])
        ? notes_io[mask_start - 1u] : (uint8_t)(60u + (root % 12u));
    next_a = (mask_end + 1u < slen && notes_io[mask_end + 1u])
        ? notes_io[mask_end + 1u] : prev_a;
    span = mask_end - mask_start + 1u;
    rng = seed != 0u ? seed : 0x6C8E9CF5u;
    cur_note = (int32_t)prev_a;

    for (i = mask_start; i <= mask_end; ++i) {
        uint32_t pos = i - mask_start;
        uint32_t sal, thr;
        int32_t step;
        rng ^= rng << 13u; rng ^= rng >> 17u; rng ^= rng << 5u;
        sal = (uint32_t)k_sg_metric_sal[i & 15u];
        thr = ((uint32_t)density_pct * 3u + sal) >> 2u;
        if ((rng % 100u) >= thr && i != mask_start) {
            notes_io[i] = 0u;
            vels_io[i] = 0u;
            continue;
        }
        step = (int32_t)((rng >> 8u) % 5u) - 2;
        if (pos * 2u >= span) {
            int32_t diff = (int32_t)next_a - cur_note;
            if (diff > 2) { step += 2; }
            else if (diff < -2) { step -= 2; }
        }
        cur_note = (int32_t)fl_sg_snap_mask(cur_note + step, root, scale_mask);
        if (cur_note < 36) { cur_note = 36 + (int32_t)pcs[0]; }
        if (cur_note > 88) { cur_note = 84 + (int32_t)pcs[0]; }
        notes_io[i] = (uint8_t)cur_note;
        vels_io[i] = (uint8_t)(76u + ((sal * 38u) / 100u) + ((rng >> 16u) % 12u));
        if (vels_io[i] > 127u) { vels_io[i] = 127u; }
        filled++;
    }
    return filled;
}
