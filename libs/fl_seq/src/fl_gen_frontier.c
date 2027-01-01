/* SPDX-License-Identifier: Apache-2.0 */
/* G3:GEN LAB academic/frontier generators, non-destructive editor & dispatch tables. */

#include "fl_gen_internal.h"

#include <math.h>
#include <string.h>

typedef int (*fl_gen_fn_t)(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
typedef int (*fl_edit_fn_t)(fl_seq_t *seq, uint32_t track, uint32_t len,
                            const fl_gen_edit_params_t *params);

/* 1st-order transition matrix across 8 scale degrees (row-unnormalized weights). */
static const float s_markov_w[8][8] = {
    { 0.10f, 0.25f, 0.25f, 0.10f, 0.18f, 0.04f, 0.04f, 0.04f },
    { 0.24f, 0.06f, 0.24f, 0.18f, 0.12f, 0.08f, 0.04f, 0.04f },
    { 0.18f, 0.20f, 0.08f, 0.20f, 0.20f, 0.06f, 0.04f, 0.04f },
    { 0.14f, 0.12f, 0.22f, 0.08f, 0.26f, 0.10f, 0.04f, 0.04f },
    { 0.26f, 0.06f, 0.14f, 0.18f, 0.08f, 0.12f, 0.08f, 0.08f },
    { 0.10f, 0.08f, 0.10f, 0.16f, 0.26f, 0.06f, 0.14f, 0.10f },
    { 0.24f, 0.04f, 0.06f, 0.08f, 0.18f, 0.16f, 0.06f, 0.18f },
    { 0.34f, 0.08f, 0.08f, 0.06f, 0.16f, 0.08f, 0.12f, 0.08f }
};

static uint32_t fl_markov_sample(uint32_t prev1, uint32_t prev2, uint8_t order,
                                 float temp, fl_gen_rng_t *rng)
{
    float probs[8];
    float sum = 0.0f;
    float inv_t = 1.0f / fl_gen_clampf(temp, 0.25f, 2.5f, 1.0f);
    float r;
    float acc = 0.0f;
    uint32_t j;

    for (j = 0u; j < 8u; ++j) {
        float w = s_markov_w[prev1 & 7u][j];
        if (order >= 2u) {
            int32_t trend = (int32_t)(prev1 & 7u) - (int32_t)(prev2 & 7u);
            if (trend > 0 && (int32_t)j > (int32_t)(prev1 & 7u)) {
                w *= 1.35f;
            } else if (trend < 0 && (int32_t)j < (int32_t)(prev1 & 7u)) {
                w *= 1.35f;
            }
        }
        probs[j] = powf(w > 1e-4f ? w : 1e-4f, inv_t);
        sum += probs[j];
    }
    r = fl_gen_rng_unit_f(rng) * sum;
    for (j = 0u; j < 8u; ++j) {
        acc += probs[j];
        if (r <= acc) {
            return j;
        }
    }
    return 0u;
}

int fl_gen_run_acad_markov(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint8_t order = (cfg->markov_order >= 2u) ? 2u : 1u;
    float temp = (cfg->chaos_r >= 0.25f && cfg->chaos_r <= 2.5f) ? cfg->chaos_r : 1.0f;
    float density = fl_gen_clampf(cfg->density, 0.0f, 1.0f, 0.7f);
    float s_prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 0.95f);
    uint32_t prev1 = 0u;
    uint32_t prev2 = 4u;
    uint32_t i;
    fl_gen_rng_t rng;

    fl_gen_rng_init(&rng, cfg->seed ^ 0x4D524B56u);
    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < len; ++i) {
        uint32_t deg;
        fl_seq_step_t st;
        if (i > 0u && fl_gen_rng_unit_f(&rng) > density) {
            continue;
        }
        deg = (i == 0u) ? 0u : fl_markov_sample(prev1, prev2, order, temp, &rng);
        prev2 = prev1;
        prev1 = deg;

        fl_gen_step_clear(&st);
        st.active = 1u;
        st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, (int32_t)deg);
        st.velocity = (uint8_t)fl_gen_rng_range_i32(&rng, (i & 3u) == 0u ? 88 : 62, 114);
        st.gate_pct = (i & 3u) == 0u ? 70u : 52u;
        st.ratchet = (fl_gen_rng_unit_f(&rng) < cfg->ratchet_prob) ? 2u : 1u;
        st.micro_ticks = fl_gen_clamp_i8(
            (int32_t)(fl_gen_clampf(cfg->groove_amount, 0.0f, 1.0f, 0.0f) *
                      (float)fl_gen_rng_range_i32(&rng, -10, 12)), -48, 48);
        st.probability = (i == 0u) ? 1.0f : s_prob;
        fl_seq_set_step(seq, track, i, &st);
    }
    return 1;
}

int fl_gen_run_acad_lsystem(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint8_t depth = fl_gen_clamp_u8((int32_t)cfg->lsys_depth, 1u, 6u);
    char buf_a[FL_SEQ_MAX_STEPS];
    char buf_b[FL_SEQ_MAX_STEPS];
    char *cur = buf_a;
    char *nxt = buf_b;
    size_t cur_len = 0u;
    uint32_t d;
    uint32_t i;
    int32_t deg = 0;
    int32_t stack[16];
    uint32_t sp = 0u;
    uint32_t step_pos = 0u;
    float s_prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 1.0f);

    if (cfg->lsys_depth == 0u) {
        depth = 4u;
    }
    memcpy(cur, "F+F[+F-R]-F", 11u);
    cur_len = 11u;

    for (d = 0u; d < (uint32_t)depth; ++d) {
        size_t n_len = 0u;
        size_t k;
        for (k = 0u; k < cur_len && n_len + 6u < FL_SEQ_MAX_STEPS; ++k) {
            const char *rep = NULL;
            size_t rlen = 0u;
            switch (cur[k]) {
            case 'F': rep = "F[+F]-F"; rlen = 7u; break;
            case 'R': rep = "RF+";     rlen = 3u; break;
            default:  break;
            }
            if (rep != NULL && n_len + rlen < FL_SEQ_MAX_STEPS) {
                memcpy(nxt + n_len, rep, rlen);
                n_len += rlen;
            } else {
                nxt[n_len++] = cur[k];
            }
        }
        {
            char *tmp = cur;
            cur = nxt;
            nxt = tmp;
        }
        cur_len = n_len;
    }

    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < (uint32_t)cur_len && step_pos < len; ++i) {
        char c = cur[i];
        if (c == '+') {
            deg = (deg + 1 > 14) ? 14 : deg + 1;
        } else if (c == '-') {
            deg = (deg - 1 < -7) ? -7 : deg - 1;
        } else if (c == '[') {
            if (sp < 16u) {
                stack[sp++] = deg;
            }
        } else if (c == ']') {
            if (sp > 0u) {
                deg = stack[--sp];
            }
        } else if (c == 'R') {
            step_pos++;
        } else if (c == 'F') {
            fl_seq_step_t st;
            fl_gen_step_clear(&st);
            st.active = 1u;
            st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, deg);
            st.velocity = fl_gen_clamp_u8((int32_t)(72 + (sp * 10u) + ((step_pos & 3u) == 0u ? 14 : 0)),
                                          1u, 127u);
            st.gate_pct = (sp > 0u) ? 45u : 68u;
            st.ratchet = 1u;
            st.probability = s_prob;
            fl_seq_set_step(seq, track, step_pos, &st);
            step_pos++;
        }
    }
    return 1;
}

int fl_gen_run_frontier_chaos(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len = fl_gen_clamp_len(cfg->length);
    double r = (double)fl_gen_clampf(cfg->chaos_r, 3.57f, 3.999f, 3.92f);
    double x;
    double prev_x;
    float density = fl_gen_clampf(cfg->density, 0.0f, 1.0f, 0.65f);
    float r_prob = fl_gen_clampf(cfg->ratchet_prob, 0.0f, 1.0f, 0.2f);
    float groove = fl_gen_clampf(cfg->groove_amount, 0.0f, 1.0f, 0.25f);
    fl_param_id_t pl_param = (cfg->p_lock_param < (uint8_t)FL_PARAM_COUNT)
        ? (fl_param_id_t)cfg->p_lock_param : FL_PARAM_MACRO_0;
    uint32_t i;
    uint32_t active_cnt = 0u;
    fl_gen_rng_t rng;

    fl_gen_rng_init(&rng, cfg->seed ^ 0x4348414Fu);
    x = 0.13 + 0.74 * (double)fl_gen_rng_unit_f(&rng);
    for (i = 0u; i < 32u; ++i) {
        x = r * x * (1.0 - x);
        if (x < 0.001 || x > 0.999 || !isfinite(x)) {
            x = 0.3719;
        }
    }
    prev_x = x;

    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < len; ++i) {
        double dx;
        fl_seq_step_t st;
        x = r * x * (1.0 - x);
        if (x < 0.001 || x > 0.999 || !isfinite(x)) {
            x = 0.19 + 0.62 * (double)fl_gen_rng_unit_f(&rng);
        }
        dx = fabs(x - prev_x);
        prev_x = x;

        if (x > (double)density && !(i == 0u && active_cnt == 0u)) {
            continue;
        }

        fl_gen_step_clear(&st);
        st.active = 1u;
        st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale,
                                           (int32_t)(x * 14.0) - 2);
        st.velocity = fl_gen_clamp_u8((int32_t)(52.0 + dx * 82.0), 1u, 127u);
        st.gate_pct = fl_gen_clamp_u8((int32_t)(30.0 + x * 55.0), 1u, 100u);
        st.ratchet = (dx > (double)(1.0f - r_prob) * 0.65)
            ? fl_gen_clamp_u8((int32_t)(1.0 + dx * 4.0), 1u, 4u) : 1u;
        st.micro_ticks = fl_gen_clamp_i8((int32_t)((x - 0.5) * 44.0 * (double)groove), -48, 48);
        st.probability = fl_gen_clampf((float)(0.35 + 0.65 * (1.0 - dx)), 0.35f, 1.0f, 0.8f);
        if (cfg->enable_plocks) {
            st.flags = FL_SEQ_STEP_FLAG_PLOCK;
            st.p_lock_param = (uint8_t)pl_param;
            st.p_lock_value = fl_param_from_normalized(pl_param, (float)x);
        }
        fl_seq_set_step(seq, track, i, &st);
        active_cnt++;
    }
    return 1;
}

static void fl_edit_reverse_range(fl_seq_t *seq, uint32_t track, uint32_t lo, uint32_t hi)
{
    while (lo < hi) {
        fl_seq_step_t a;
        fl_seq_step_t b;
        (void)fl_seq_get_step(seq, track, lo, &a);
        (void)fl_seq_get_step(seq, track, hi, &b);
        seq->tracks[track].steps[lo] = b;
        seq->tracks[track].steps[hi] = a;
        lo++;
        hi--;
    }
}

static int fl_edit_rotate(fl_seq_t *seq, uint32_t track, uint32_t len,
                          const fl_gen_edit_params_t *p)
{
    int64_t r = (int64_t)p->shift_steps % (int64_t)len;
    uint32_t k;
    if (r < 0) {
        r += (int64_t)len;
    }
    k = (uint32_t)r;
    if (k == 0u || len <= 1u) {
        return 1;
    }
    fl_edit_reverse_range(seq, track, 0u, len - 1u);
    fl_edit_reverse_range(seq, track, 0u, k - 1u);
    fl_edit_reverse_range(seq, track, k, len - 1u);
    return 1;
}

static int fl_edit_retrograde(fl_seq_t *seq, uint32_t track, uint32_t len,
                              const fl_gen_edit_params_t *p)
{
    (void)p;
    if (len > 1u) {
        fl_edit_reverse_range(seq, track, 0u, len - 1u);
    }
    return 1;
}

static int fl_edit_invert(fl_seq_t *seq, uint32_t track, uint32_t len,
                          const fl_gen_edit_params_t *p)
{
    int32_t axis = (int32_t)p->axis_note;
    uint32_t i;
    if (axis == 0) {
        int32_t sum = 0;
        uint32_t cnt = 0u;
        for (i = 0u; i < len; ++i) {
            if (seq->tracks[track].steps[i].active) {
                sum += (int32_t)seq->tracks[track].steps[i].note;
                cnt++;
            }
        }
        axis = cnt > 0u ? (sum / (int32_t)cnt) : 60;
    }
    for (i = 0u; i < len; ++i) {
        fl_seq_step_t *st = &seq->tracks[track].steps[i];
        if (st->active) {
            st->note = fl_gen_clamp_u8(2 * axis - (int32_t)st->note, 0u, 127u);
        }
    }
    return 1;
}

static int fl_edit_density(fl_seq_t *seq, uint32_t track, uint32_t len,
                           const fl_gen_edit_params_t *p)
{
    float amt = fl_gen_clampf(p->amount, -1.0f, 1.0f, 0.0f);
    fl_gen_rng_t rng;
    uint32_t i;
    fl_gen_rng_init(&rng, p->seed ^ 0x44454E53u);

    for (i = 0u; i < len; ++i) {
        fl_seq_step_t *st = &seq->tracks[track].steps[i];
        if (amt < 0.0f && st->active) {
            if (fl_gen_rng_unit_f(&rng) < -amt) {
                fl_gen_step_clear(st);
            }
        } else if (amt > 0.0f && !st->active) {
            if (fl_gen_rng_unit_f(&rng) < amt) {
                fl_seq_step_t ns;
                fl_gen_step_clear(&ns);
                ns.active = 1u;
                ns.note = fl_gen_scale_degree_note(
                    p->root_note > 0u ? p->root_note : 60u,
                    p->scale, fl_gen_rng_range_i32(&rng, 0, 7));
                ns.velocity = (uint8_t)fl_gen_rng_range_i32(&rng, 64, 108);
                ns.gate_pct = 50u;
                ns.ratchet = 1u;
                ns.probability = 1.0f;
                fl_seq_set_step(seq, track, i, &ns);
            }
        }
    }
    return 1;
}

static int fl_edit_humanize(fl_seq_t *seq, uint32_t track, uint32_t len,
                            const fl_gen_edit_params_t *p)
{
    float amt = fl_gen_clampf(p->amount, 0.0f, 1.0f, 0.4f);
    fl_gen_rng_t rng;
    uint32_t i;
    fl_gen_rng_init(&rng, p->seed ^ 0x48554D4Eu);

    for (i = 0u; i < len; ++i) {
        fl_seq_step_t *st = &seq->tracks[track].steps[i];
        if (!st->active) {
            continue;
        }
        st->velocity = fl_gen_clamp_u8(
            (int32_t)st->velocity + (int32_t)((fl_gen_rng_unit_f(&rng) - 0.5f) * 36.0f * amt),
            1u, 127u);
        st->micro_ticks = fl_gen_clamp_i8(
            (int32_t)st->micro_ticks + (int32_t)((fl_gen_rng_unit_f(&rng) - 0.5f) * 44.0f * amt),
            -48, 48);
    }
    return 1;
}

static int fl_edit_mutate(fl_seq_t *seq, uint32_t track, uint32_t len,
                          const fl_gen_edit_params_t *p)
{
    float amt = fl_gen_clampf(p->amount, 0.0f, 1.0f, 0.3f);
    fl_gen_rng_t rng;
    uint32_t i;
    fl_gen_rng_init(&rng, p->seed ^ 0x4D555441u);

    for (i = 0u; i < len; ++i) {
        fl_seq_step_t *st = &seq->tracks[track].steps[i];
        if (!st->active || fl_gen_rng_unit_f(&rng) > amt) {
            continue;
        }
        st->note = fl_gen_clamp_u8(
            (int32_t)st->note + fl_gen_rng_range_i32(&rng, -5, 5), 0u, 127u);
        st->velocity = fl_gen_clamp_u8(
            (int32_t)st->velocity + fl_gen_rng_range_i32(&rng, -18, 18), 1u, 127u);
        st->ratchet = (uint8_t)fl_gen_rng_range_i32(&rng, 1, 3);
        st->probability = fl_gen_clampf(
            st->probability + (fl_gen_rng_unit_f(&rng) - 0.5f) * 0.4f, 0.25f, 1.0f, 0.9f);
    }
    return 1;
}

static int fl_edit_quantize_scale(fl_seq_t *seq, uint32_t track, uint32_t len,
                                  const fl_gen_edit_params_t *p)
{
    uint32_t i;
    for (i = 0u; i < len; ++i) {
        fl_seq_step_t *st = &seq->tracks[track].steps[i];
        if (st->active) {
            st->note = fl_gen_quantize_note((int32_t)st->note, p->root_note, p->scale);
        }
    }
    return 1;
}

static const fl_gen_fn_t s_gen_table[FL_GEN_ALGO_COUNT] = {
    fl_gen_run_aksak,
    fl_gen_run_fl_pat_v2,
    fl_gen_run_symbolic_groove,
    fl_gen_run_polyrhythm,
    fl_gen_run_canon,
    fl_gen_run_chord_cond,
    fl_gen_run_tonnetz_macro,
    fl_gen_run_acad_markov,
    fl_gen_run_acad_lsystem,
    fl_gen_run_frontier_chaos,
    fl_gen_generate_priority,
    fl_gen_generate_priority,
    fl_gen_generate_priority,
    fl_gen_generate_priority,
    fl_gen_generate_priority,
    fl_gen_run_acad_ext,     /* 15: VITER */
    fl_gen_run_acad_ext,     /* 16: PCFG */
    fl_gen_run_acad_ext,     /* 17: SCHIL */
    fl_gen_run_acad_ext,     /* 18: HAWKS */
    fl_gen_run_acad_ext,     /* 19: XENAK */
    fl_gen_run_acad_ext,     /* 20: VOSS1F */
    fl_gen_run_frontier_ext, /* 21: MAPEL */
    fl_gen_run_frontier_ext, /* 22: CHIMR */
    fl_gen_run_frontier_ext, /* 23: HILBR */
    fl_gen_run_frontier_ext  /* 24: PETRI */
};

static const fl_edit_fn_t s_edit_table[FL_GEN_EDIT_COUNT] = {
    fl_edit_rotate,
    fl_edit_invert,
    fl_edit_retrograde,
    fl_edit_density,
    fl_edit_humanize,
    fl_edit_mutate,
    fl_edit_quantize_scale
};

void fl_gen_config_default(fl_gen_config_t *cfg, fl_gen_algo_t algo)
{
    if (cfg == NULL) {
        return;
    }
    memset(cfg, 0, sizeof(*cfg));
    cfg->algo = algo;
    cfg->seed = 0x13572468u;
    cfg->length = 16u;
    cfg->root_note = 60u;
    cfg->scale = FL_GEN_SCALE_MINOR_NATURAL;
    cfg->pulses = 0u;
    cfg->rotation = 0;
    cfg->density = 0.625f;
    cfg->accent = 0.7f;
    cfg->groove_amount = 0.35f;
    cfg->ratchet_prob = 0.15f;
    cfg->step_prob = 0.92f;
    cfg->chaos_r = (algo == FL_GEN_ALGO_ACAD_MARKOV) ? 1.0f : 3.92f;
    cfg->poly_m = 3u;
    cfg->poly_n = (algo == FL_GEN_ALGO_AKSAK) ? 7u : 4u;
    cfg->src_track = 0u;
    cfg->canon_flags = 0u;
    cfg->canon_transpose = 7;
    cfg->chord_rate = 8u;
    cfg->tonnetz_mode = 0u;
    cfg->markov_order = 2u;
    cfg->lsys_depth = 4u;
    cfg->enable_plocks = 1u;
    cfg->p_lock_param = (uint8_t)FL_PARAM_MACRO_0;
}

int fl_gen_generate_track(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    if (seq == NULL || cfg == NULL || track >= FL_SEQ_MAX_TRACKS ||
        (uint32_t)cfg->algo >= (uint32_t)FL_GEN_ALGO_COUNT) {
        return 0;
    }
    return s_gen_table[cfg->algo](seq, track, cfg);
}

int fl_gen_generate_ensemble(fl_seq_t *seq, const fl_gen_config_t *cfg)
{
    if (seq == NULL || cfg == NULL) {
        return 0;
    }
    if (cfg->algo == FL_GEN_ALGO_CHORD_COND) {
        return fl_gen_run_chord_cond_ensemble(seq, cfg);
    }
    if (cfg->algo == FL_GEN_ALGO_TONNETZ_MACRO) {
        return fl_gen_run_tonnetz_ensemble(seq, cfg);
    }
    return fl_gen_generate_track(seq, 0u, cfg);
}

int fl_gen_edit_track(fl_seq_t *seq, uint32_t track, const fl_gen_edit_params_t *params)
{
    uint32_t len;
    if (seq == NULL || params == NULL || track >= FL_SEQ_MAX_TRACKS ||
        (uint32_t)params->op >= (uint32_t)FL_GEN_EDIT_COUNT) {
        return 0;
    }
    len = fl_gen_clamp_len(seq->tracks[track].length);
    return s_edit_table[params->op](seq, track, len, params);
}
