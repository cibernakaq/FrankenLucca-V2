/* SPDX-License-Identifier: Apache-2.0 */
/* G3:GEN LAB rhythm engines: Aksak, FL-PAT v2, Symbolic Groove, Polyrhythm. */

#include "fl_gen_internal.h"

#include <math.h>
#include <string.h>

typedef struct fl_scale_def {
    uint8_t count;
    uint8_t intervals[12];
} fl_scale_def_t;

static const fl_scale_def_t s_scales[FL_GEN_SCALE_COUNT] = {
    { 12u, { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u } }, /* CHROMATIC */
    {  7u, { 0u, 2u, 4u, 5u, 7u, 9u, 11u, 0u, 0u, 0u,  0u,  0u } }, /* MAJOR */
    {  7u, { 0u, 2u, 3u, 5u, 7u, 8u, 10u, 0u, 0u, 0u,  0u,  0u } }, /* MINOR_NATURAL */
    {  7u, { 0u, 2u, 3u, 5u, 7u, 9u, 10u, 0u, 0u, 0u,  0u,  0u } }, /* DORIAN */
    {  7u, { 0u, 1u, 3u, 5u, 7u, 8u, 10u, 0u, 0u, 0u,  0u,  0u } }, /* PHRYGIAN */
    {  7u, { 0u, 2u, 4u, 6u, 7u, 9u, 11u, 0u, 0u, 0u,  0u,  0u } }, /* LYDIAN */
    {  7u, { 0u, 2u, 4u, 5u, 7u, 9u, 10u, 0u, 0u, 0u,  0u,  0u } }, /* MIXOLYDIAN */
    {  7u, { 0u, 2u, 3u, 5u, 7u, 8u, 11u, 0u, 0u, 0u,  0u,  0u } }, /* HARMONIC_MINOR */
    {  5u, { 0u, 3u, 5u, 7u, 10u, 0u, 0u, 0u, 0u, 0u,  0u,  0u } }, /* PENTATONIC_MINOR */
    {  6u, { 0u, 3u, 4u, 7u, 8u, 11u, 0u, 0u, 0u, 0u,  0u,  0u } }, /* HEXATONIC_AUG */
    {  8u, { 0u, 1u, 3u, 4u, 6u, 7u, 9u, 10u, 0u, 0u,  0u,  0u } }  /* OCTATONIC_HW */
};

static uint32_t fl_gen_splitmix32(uint32_t *state)
{
    uint32_t z = (*state += 0x9E3779B9u);
    z = (z ^ (z >> 16u)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13u)) * 0xC2B2AE35u;
    return z ^ (z >> 16u);
}

static uint32_t fl_gen_rotl32(uint32_t x, uint32_t k)
{
    return (x << k) | (x >> (32u - k));
}

void fl_gen_rng_init(fl_gen_rng_t *rng, uint32_t seed)
{
    uint32_t sm = seed != 0u ? seed : 0xA53C9E17u;
    rng->s[0] = fl_gen_splitmix32(&sm);
    rng->s[1] = fl_gen_splitmix32(&sm);
    rng->s[2] = fl_gen_splitmix32(&sm);
    rng->s[3] = fl_gen_splitmix32(&sm);
}

uint32_t fl_gen_rng_u32(fl_gen_rng_t *rng)
{
    uint32_t *s = rng->s;
    uint32_t result = s[0] + s[3];
    uint32_t t = s[1] << 9u;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = fl_gen_rotl32(s[3], 11u);
    return result;
}

float fl_gen_rng_unit_f(fl_gen_rng_t *rng)
{
    return (float)(fl_gen_rng_u32(rng) >> 8u) * (1.0f / 16777216.0f);
}

int32_t fl_gen_rng_range_i32(fl_gen_rng_t *rng, int32_t lo, int32_t hi)
{
    uint32_t span;
    if (hi <= lo) {
        return lo;
    }
    span = (uint32_t)(hi - lo) + 1u;
    return lo + (int32_t)(fl_gen_rng_u32(rng) % span);
}

float fl_gen_clampf(float v, float lo, float hi, float fallback)
{
    if (!isfinite(v)) {
        return fallback;
    }
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

uint8_t fl_gen_clamp_u8(int32_t v, uint8_t lo, uint8_t hi)
{
    if (v < (int32_t)lo) {
        return lo;
    }
    if (v > (int32_t)hi) {
        return hi;
    }
    return (uint8_t)v;
}

int8_t fl_gen_clamp_i8(int32_t v, int8_t lo, int8_t hi)
{
    if (v < (int32_t)lo) {
        return lo;
    }
    if (v > (int32_t)hi) {
        return hi;
    }
    return (int8_t)v;
}

uint32_t fl_gen_clamp_len(uint32_t length)
{
    if (length == 0u) {
        return 16u;
    }
    if (length > FL_SEQ_MAX_STEPS) {
        return FL_SEQ_MAX_STEPS;
    }
    return length;
}

void fl_gen_step_clear(fl_seq_step_t *st)
{
    memset(st, 0, sizeof(*st));
}

uint8_t fl_gen_quantize_note(int32_t raw_note, uint8_t root_note, fl_gen_scale_t scale)
{
    const fl_scale_def_t *def;
    int32_t root_pc;
    int32_t clamped;
    int32_t rel;
    int32_t oct;
    int32_t pc;
    int32_t best_dist = 128;
    int32_t best_note = 60;
    uint32_t i;

    if ((uint32_t)scale >= (uint32_t)FL_GEN_SCALE_COUNT) {
        scale = FL_GEN_SCALE_CHROMATIC;
    }
    def = &s_scales[scale];
    clamped = raw_note < 0 ? 0 : (raw_note > 127 ? 127 : raw_note);
    if (scale == FL_GEN_SCALE_CHROMATIC) {
        return (uint8_t)clamped;
    }

    root_pc = (int32_t)(root_note % 12u);
    rel = clamped - root_pc;
    oct = rel >= 0 ? (rel / 12) : ((rel - 11) / 12);
    pc = clamped;

    for (i = 0u; i < (uint32_t)def->count; ++i) {
        int32_t cand_oct;
        for (cand_oct = oct - 1; cand_oct <= oct + 1; ++cand_oct) {
            int32_t cand = root_pc + cand_oct * 12 + (int32_t)def->intervals[i];
            int32_t dist;
            if (cand < 0 || cand > 127) {
                continue;
            }
            dist = cand >= pc ? (cand - pc) : (pc - cand);
            if (dist < best_dist || (dist == best_dist && cand < best_note)) {
                best_dist = dist;
                best_note = cand;
            }
        }
    }
    return fl_gen_clamp_u8(best_note, 0u, 127u);
}

uint8_t fl_gen_scale_degree_note(uint8_t root_note, fl_gen_scale_t scale, int32_t degree)
{
    const fl_scale_def_t *def;
    int32_t n;
    int32_t oct;
    int32_t idx;
    int32_t midi;

    if ((uint32_t)scale >= (uint32_t)FL_GEN_SCALE_COUNT) {
        scale = FL_GEN_SCALE_MINOR_NATURAL;
    }
    def = &s_scales[scale];
    n = (int32_t)def->count;
    if (degree >= 0) {
        oct = degree / n;
        idx = degree % n;
    } else {
        oct = (degree - (n - 1)) / n;
        idx = degree - oct * n;
    }
    midi = (int32_t)root_note + oct * 12 + (int32_t)def->intervals[idx];
    return fl_gen_clamp_u8(midi, 0u, 127u);
}

uint32_t fl_gen_bjorklund(uint32_t pulses, uint32_t steps, int32_t rotation,
                          uint8_t *out_mask)
{
    uint32_t i;
    uint32_t rot_mod;
    uint32_t count = 0u;

    if (out_mask == NULL || steps == 0u) {
        return 0u;
    }
    if (pulses == 0u) {
        memset(out_mask, 0, steps);
        return 0u;
    }
    if (pulses >= steps) {
        memset(out_mask, 1, steps);
        return steps;
    }

    {
        int64_t r = (int64_t)rotation % (int64_t)steps;
        if (r < 0) {
            r += (int64_t)steps;
        }
        rot_mod = (uint32_t)r;
    }

    memset(out_mask, 0, steps);
    for (i = 0u; i < steps; ++i) {
        uint8_t hit;
        if (i == 0u) {
            hit = 1u;
        } else {
            uint64_t cur = ((uint64_t)i * (uint64_t)pulses) / (uint64_t)steps;
            uint64_t prev = ((uint64_t)(i - 1u) * (uint64_t)pulses) / (uint64_t)steps;
            hit = (cur != prev) ? 1u : 0u;
        }
        if (hit) {
            uint32_t dst = (i + rot_mod) % steps;
            out_mask[dst] = 1u;
            count++;
        }
    }
    return count;
}

static uint32_t fl_gen_aksak_partition(uint32_t meter, uint8_t *groups, uint32_t max_groups)
{
    static const uint8_t p5[2]  = { 2u, 3u };
    static const uint8_t p7[3]  = { 2u, 2u, 3u };
    static const uint8_t p8[3]  = { 3u, 3u, 2u };
    static const uint8_t p9[4]  = { 2u, 2u, 2u, 3u };
    static const uint8_t p11[5] = { 2u, 2u, 3u, 2u, 2u };
    static const uint8_t p13[5] = { 3u, 2u, 3u, 2u, 3u };
    const uint8_t *src = NULL;
    uint32_t n = 0u;
    uint32_t rem;

    switch (meter) {
    case 5u:  src = p5;  n = 2u; break;
    case 7u:  src = p7;  n = 3u; break;
    case 8u:  src = p8;  n = 3u; break;
    case 9u:  src = p9;  n = 4u; break;
    case 11u: src = p11; n = 5u; break;
    case 13u: src = p13; n = 5u; break;
    default:  break;
    }
    if (src != NULL && n <= max_groups) {
        memcpy(groups, src, n);
        return n;
    }

    rem = meter;
    while (rem > 0u && n < max_groups) {
        uint8_t g;
        if (rem == 3u) {
            g = 3u;
        } else if (rem == 4u) {
            g = 2u;
        } else if (rem >= 5u && (rem & 1u) != 0u) {
            g = 3u;
        } else if (rem >= 2u) {
            g = 2u;
        } else {
            g = 1u;
        }
        groups[n++] = g;
        rem -= g;
    }
    return n;
}

int fl_gen_run_aksak(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint32_t meter = (cfg->poly_n >= 4u && cfg->poly_n <= 13u) ? (uint32_t)cfg->poly_n : 7u;
    uint8_t groups[16];
    uint8_t accent_mask[16];
    uint32_t ng;
    uint32_t pos = 0u;
    uint32_t g;
    uint32_t i;
    float accent = fl_gen_clampf(cfg->accent, 0.0f, 1.0f, 0.7f);
    float density = fl_gen_clampf(cfg->density, 0.0f, 1.0f, 0.6f);
    float groove = fl_gen_clampf(cfg->groove_amount, 0.0f, 1.0f, 0.2f);
    float prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 1.0f);
    fl_gen_rng_t rng;

    fl_gen_rng_init(&rng, cfg->seed ^ 0x414B5341u);
    memset(accent_mask, 0, sizeof(accent_mask));
    ng = fl_gen_aksak_partition(meter, groups, 16u);
    for (g = 0u; g < ng && pos < meter; ++g) {
        accent_mask[pos] = (g == 0u) ? 2u : 1u;
        pos += groups[g];
    }

    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < len; ++i) {
        uint32_t phase = i % meter;
        uint8_t level = accent_mask[phase];
        int fire = 0;
        fl_seq_step_t st;

        if (level == 2u) {
            fire = 1;
        } else if (level == 1u) {
            fire = (fl_gen_rng_unit_f(&rng) <= (0.55f + 0.45f * density));
        } else if (density > 0.45f && fl_gen_rng_unit_f(&rng) < (density - 0.35f) * 0.65f) {
            fire = 1;
        }
        if (!fire) {
            continue;
        }

        fl_gen_step_clear(&st);
        st.active = 1u;
        st.note = fl_gen_scale_degree_note(
            cfg->root_note, cfg->scale,
            level == 2u ? 0 : (level == 1u ? fl_gen_rng_range_i32(&rng, 0, 4)
                                           : fl_gen_rng_range_i32(&rng, -2, 6)));
        if (level == 2u) {
            st.velocity = fl_gen_clamp_u8((int32_t)(98.0f + 26.0f * accent), 1u, 127u);
            st.gate_pct = 62u;
        } else if (level == 1u) {
            st.velocity = fl_gen_clamp_u8((int32_t)(78.0f + 26.0f * accent), 1u, 127u);
            st.gate_pct = 50u;
        } else {
            st.velocity = fl_gen_clamp_u8((int32_t)(42.0f + 26.0f * fl_gen_rng_unit_f(&rng)), 1u, 127u);
            st.gate_pct = 32u;
        }
        st.ratchet = (level == 1u && fl_gen_rng_unit_f(&rng) < cfg->ratchet_prob)
            ? (uint8_t)fl_gen_rng_range_i32(&rng, 2, 3) : 1u;
        st.micro_ticks = fl_gen_clamp_i8(
            (int32_t)((phase & 1u) ? (groove * 14.0f) : (-groove * 6.0f)), -48, 48);
        st.probability = level == 2u ? 1.0f : prob;
        fl_seq_set_step(seq, track, i, &st);
    }
    return 1;
}

int fl_gen_run_fl_pat_v2(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint8_t mask[FL_SEQ_MAX_STEPS];
    uint32_t pulses = cfg->pulses;
    float density = fl_gen_clampf(cfg->density, 0.0f, 1.0f, 0.375f);
    float accent = fl_gen_clampf(cfg->accent, 0.0f, 1.0f, 0.65f);
    float groove = fl_gen_clampf(cfg->groove_amount, 0.0f, 1.0f, 0.25f);
    float r_prob = fl_gen_clampf(cfg->ratchet_prob, 0.0f, 1.0f, 0.15f);
    float s_prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 0.92f);
    uint32_t i;
    uint32_t hits = 0u;
    fl_gen_rng_t rng;

    if (pulses == 0u) {
        pulses = (uint32_t)((float)len * density + 0.5f);
        if (pulses == 0u) {
            pulses = 1u;
        }
    }
    if (pulses > len) {
        pulses = len;
    }

    fl_gen_rng_init(&rng, cfg->seed ^ 0x464C5032u);
    (void)fl_gen_bjorklund(pulses, len, cfg->rotation, mask);

    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < len; ++i) {
        fl_seq_step_t st;
        int is_ghost = 0;

        if (!mask[i]) {
            if (accent > 0.5f && density > 0.5f &&
                fl_gen_rng_unit_f(&rng) < (density - 0.45f) * 0.45f) {
                is_ghost = 1;
            } else {
                continue;
            }
        }

        fl_gen_step_clear(&st);
        st.active = 1u;
        if (is_ghost) {
            st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale,
                                               fl_gen_rng_range_i32(&rng, 0, 5));
            st.velocity = fl_gen_clamp_u8((int32_t)(34.0f + 22.0f * fl_gen_rng_unit_f(&rng)),
                                          1u, 127u);
            st.gate_pct = 28u;
            st.ratchet = 1u;
            st.probability = fl_gen_clampf(s_prob * 0.65f, 0.1f, 1.0f, 0.6f);
        } else {
            int is_strong = ((hits % 3u) == 0u) || ((i % 4u) == 0u);
            int32_t deg = is_strong ? 0 : fl_gen_rng_range_i32(&rng, 0, 7);
            st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, deg);
            st.velocity = fl_gen_clamp_u8(
                (int32_t)(is_strong ? (92.0f + 32.0f * accent) : (68.0f + 24.0f * accent)),
                1u, 127u);
            st.gate_pct = is_strong ? 60u : 45u;
            st.ratchet = (fl_gen_rng_unit_f(&rng) < r_prob)
                ? (uint8_t)fl_gen_rng_range_i32(&rng, 2, 4) : 1u;
            st.probability = is_strong ? 1.0f : s_prob;
            hits++;
        }
        st.micro_ticks = fl_gen_clamp_i8(
            (int32_t)(((i & 1u) ? 1.0f : -0.35f) * groove * 22.0f), -48, 48);
        fl_seq_set_step(seq, track, i, &st);
    }
    return 1;
}

int fl_gen_run_symbolic_groove(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    static const float s_metric_vel[16] = {
        1.00f, 0.42f, 0.68f, 0.45f,
        0.88f, 0.40f, 0.64f, 0.48f,
        0.95f, 0.44f, 0.70f, 0.46f,
        0.84f, 0.42f, 0.66f, 0.50f
    };
    static const float s_pocket[16] = {
        -0.10f, 0.85f, 0.08f, 0.75f,
        -0.05f, 0.90f, 0.10f, 0.80f,
        -0.08f, 0.82f, 0.06f, 0.72f,
        -0.04f, 0.92f, 0.12f, 0.78f
    };
    uint32_t len = fl_gen_clamp_len(cfg->length);
    float density = fl_gen_clampf(cfg->density, 0.0f, 1.0f, 0.65f);
    float accent = fl_gen_clampf(cfg->accent, 0.0f, 1.0f, 0.7f);
    float groove = fl_gen_clampf(cfg->groove_amount, 0.0f, 1.0f, 0.65f);
    uint32_t i;
    fl_gen_rng_t rng;

    fl_gen_rng_init(&rng, cfg->seed ^ 0x47525631u);
    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < len; ++i) {
        uint32_t ph = i & 15u;
        float w = s_metric_vel[ph];
        float thresh = 0.25f + density * 0.75f;
        fl_seq_step_t st;
        int32_t jitter;
        float base_vel;

        if ((ph & 3u) != 0u && fl_gen_rng_unit_f(&rng) > w * thresh + 0.15f) {
            continue;
        }

        fl_gen_step_clear(&st);
        st.active = 1u;
        st.note = fl_gen_scale_degree_note(
            cfg->root_note, cfg->scale,
            (ph & 3u) == 0u ? (int32_t)((ph >> 2u) % 3u) * 2
                            : fl_gen_rng_range_i32(&rng, 0, 6));
        base_vel = 48.0f + w * (48.0f + 30.0f * accent);
        jitter = fl_gen_rng_range_i32(&rng, -6, 6);
        st.velocity = fl_gen_clamp_u8((int32_t)base_vel + jitter, 1u, 127u);
        st.gate_pct = (ph & 3u) == 0u ? 72u : 46u;
        st.ratchet = ((ph == 14u || ph == 6u) && fl_gen_rng_unit_f(&rng) < cfg->ratchet_prob)
            ? 2u : 1u;
        st.micro_ticks = fl_gen_clamp_i8(
            (int32_t)(s_pocket[ph] * groove * 38.0f) + fl_gen_rng_range_i32(&rng, -3, 3),
            -48, 48);
        st.probability = (ph == 0u) ? 1.0f : fl_gen_clampf(cfg->step_prob, 0.2f, 1.0f, 0.9f);
        fl_seq_set_step(seq, track, i, &st);
    }
    return 1;
}

int fl_gen_run_polyrhythm(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint8_t m = fl_gen_clamp_u8((int32_t)cfg->poly_m, 1u, 16u);
    uint8_t n = fl_gen_clamp_u8((int32_t)cfg->poly_n, 1u, 16u);
    uint8_t mask[FL_SEQ_MAX_STEPS];
    float accent = fl_gen_clampf(cfg->accent, 0.0f, 1.0f, 0.65f);
    float s_prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 1.0f);
    uint32_t i;
    fl_gen_rng_t rng;

    if (cfg->poly_m == 0u) { m = 3u; }
    if (cfg->poly_n == 0u) { n = 4u; }

    fl_gen_rng_init(&rng, cfg->seed ^ 0x504F4C59u);
    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);
    fl_seq_set_track_clock(seq, track, m, n);

    (void)fl_gen_bjorklund((uint32_t)m <= len ? (uint32_t)m : len,
                           len, cfg->rotation, mask);

    for (i = 0u; i < len; ++i) {
        fl_seq_step_t st;
        if (!mask[i]) {
            continue;
        }
        fl_gen_step_clear(&st);
        st.active = 1u;
        st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale,
                                           (int32_t)(i % 5u));
        st.velocity = fl_gen_clamp_u8(
            (int32_t)(i == 0u ? (94.0f + 30.0f * accent) : (72.0f + 22.0f * accent)),
            1u, 127u);
        st.gate_pct = 55u;
        st.ratchet = (fl_gen_rng_unit_f(&rng) < cfg->ratchet_prob) ? 2u : 1u;
        st.micro_ticks = fl_gen_clamp_i8(
            (int32_t)(fl_gen_clampf(cfg->groove_amount, 0.0f, 1.0f, 0.0f) *
                      ((i & 1u) ? 14.0f : -4.0f)), -48, 48);
        st.probability = s_prob;
        fl_seq_set_step(seq, track, i, &st);
    }
    return 1;
}
