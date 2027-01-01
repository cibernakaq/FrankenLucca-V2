/* SPDX-License-Identifier: Apache-2.0 */
/* Wave 5 priority GEN LAB algorithms (ORACL, WITEK, XRONO, SERIS, MORPH),
 * true 64-bit non-isochronous Aksak mask, FL-PAT v2 parser, and 8-track macro composer. */

#include "fl_v2/fl_gen_lab.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

static uint32_t gp_rng(uint32_t *s)
{
    uint32_t x = (*s != 0u) ? *s : 0x5EED1234u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

/* Build a 64-bit non-isochronous Aksak onset bitmask from additive groupings (e.g. 2+2+3). */
uint64_t fl_gen_aksak64_mask(const uint8_t *group_lens, uint32_t group_count, uint32_t steps)
{
    uint64_t mask = 0u;
    uint32_t pos = 0u, g = 0u;
    if (group_lens == NULL || group_count == 0u || steps == 0u) {
        return 0u;
    }
    if (steps > 64u) { steps = 64u; }
    while (pos < steps) {
        uint8_t step = group_lens[g % group_count];
        if (step == 0u) { step = 1u; }
        mask |= (UINT64_C(1) << pos);
        pos += (uint32_t)step;
        g++;
    }
    return mask;
}

/* Clean-room FL-PAT v2 compact pattern parser:
 * 'X' = accent, 'x' = hit, 'o' = soft ghost, '.'/'-' = rest, 'r' = ratchet x2,
 * digits '0'..'9' set scale degree offset for the next hit. */
int fl_gen_parse_fl_pat_v2(const char *pat, fl_seq_t *seq, uint32_t track,
                           uint8_t root_note, fl_gen_scale_t scale)
{
    uint32_t step = 0u;
    int32_t deg = 0;
    const char *p = pat;

    if (pat == NULL || seq == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return 0;
    }
    fl_seq_clear_track(seq, track);

    while (*p != '\0' && step < FL_SEQ_MAX_STEPS) {
        char ch = *p++;
        if (isspace((unsigned char)ch) || ch == '|') {
            continue;
        }
        if (ch >= '0' && ch <= '9') {
            deg = (int32_t)(ch - '0');
            continue;
        }
        {
            fl_seq_step_t st;
            memset(&st, 0, sizeof(st));
            st.gate_pct = 55u;
            st.ratchet = 1u;
            st.probability = 1.0f;
            if (ch == 'X' || ch == 'x' || ch == 'o' || ch == 'r') {
                st.active = 1u;
                st.note = fl_gen_quantize_note((int32_t)root_note + deg * 2, root_note, scale);
                st.velocity = (ch == 'X') ? 118u : ((ch == 'o') ? 64u : 96u);
                if (ch == 'r') { st.ratchet = 2u; }
                (void)fl_seq_set_step(seq, track, step, &st);
                step++;
            } else if (ch == '.' || ch == '-' || ch == '_') {
                step++;
            }
        }
    }

    if (step == 0u) {
        return 0;
    }
    return fl_seq_set_track_length(seq, track, step);
}

int fl_gen_generate_priority(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    static const int8_t k_row12[12] = { 0, 11, 7, 4, 2, 9, 3, 8, 10, 1, 5, 6 };
    static const uint8_t k_aksak_7[3] = { 2u, 2u, 3u };
    static const uint8_t k_witek_wt[16] = {
        112, 58, 88, 62, 104, 60, 92, 70, 110, 56, 94, 68, 102, 74, 86, 80
    };
    uint32_t rng, len, i;
    uint64_t mask64;

    if (seq == NULL || cfg == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return 0;
    }
    rng = cfg->seed ^ (track * 0x9E3779B9u + 0xA5A5u);
    len = (cfg->length >= 1u && cfg->length <= FL_SEQ_MAX_STEPS) ? cfg->length : 16u;
    fl_seq_clear_track(seq, track);
    (void)fl_seq_set_track_length(seq, track, len);
    mask64 = fl_gen_aksak64_mask(k_aksak_7, 3u, (len > 64u) ? 64u : len);

    for (i = 0u; i < len; ++i) {
        fl_seq_step_t st;
        int fire = 0;
        int32_t pitch = (int32_t)cfg->root_note;
        uint8_t vel = 96u;
        memset(&st, 0, sizeof(st));
        st.gate_pct = 55u;
        st.ratchet = 1u;
        st.probability = (cfg->step_prob > 0.0f) ? cfg->step_prob : 1.0f;

        switch (cfg->algo) {
        case FL_GEN_ALGO_ORACL: {
            /* Factor-Oracle-style suffix recombination over short motif memory. */
            uint32_t k = (gp_rng(&rng) & 7u) == 0u ? (i % 5u) : (i % 4u);
            fire = (k == 0u || k == 2u || (gp_rng(&rng) & 3u) == 0u);
            pitch += (int32_t)((k * 3u) % 12u);
            vel = (uint8_t)(78u + ((k == 0u) ? 32u : 12u));
            break;
        }
        case FL_GEN_ALGO_WITEK: {
            /* Syncopation curve favoring offbeat anticipation scaled by density. */
            float th = 0.25f + 0.65f * (1.0f - cfg->density);
            float w = (float)k_witek_wt[i & 15u] * (1.0f / 127.0f);
            fire = (w >= th) || ((i & 3u) == 3u && (gp_rng(&rng) & 1u) != 0u);
            pitch += (int32_t)((i & 3u) == 3u ? 7 : 0);
            vel = k_witek_wt[i & 15u];
            break;
        }
        case FL_GEN_ALGO_XRONO: {
            /* True 64-bit Aksak cyclic grouping. */
            fire = ((mask64 >> (i & 63u)) & 1u) != 0u;
            pitch += (int32_t)((i % 7u) * 2u);
            vel = (uint8_t)(((i % 7u) == 0u) ? 116u : 88u);
            break;
        }
        case FL_GEN_ALGO_SERIS: {
            /* 12-tone Serial row P / I / R / RI by track parity. */
            uint32_t idx = ((track & 1u) != 0u) ? (11u - (i % 12u)) : (i % 12u);
            int32_t iv = (int32_t)k_row12[idx];
            if ((track & 2u) != 0u) { iv = -iv; }
            fire = (i < len);
            pitch += iv;
            vel = (uint8_t)(80u + (idx % 4u) * 9u);
            break;
        }
        case FL_GEN_ALGO_MORPH: {
            /* 1D Optimal Transport linear interpolation between 3/8 and 5/8 onsets. */
            float t = (len > 1u) ? ((float)i / (float)(len - 1u)) : 0.0f;
            uint32_t pos = (uint32_t)floorf((1.0f - t) * (float)((i * 3u) % 8u) +
                                            t * (float)((i * 5u) % 8u) + 0.5f);
            fire = (pos == 0u || pos == 3u || pos == 5u);
            pitch += (int32_t)(pos * 2u);
            vel = (uint8_t)(76u + pos * 6u);
            break;
        }
        default:
            return 0;
        }

        if (fire) {
            st.active = 1u;
            st.note = fl_gen_quantize_note(pitch, cfg->root_note, cfg->scale);
            st.velocity = vel;
            (void)fl_seq_set_step(seq, track, i, &st);
        }
    }
    return 1;
}

/* Clean-room 8-track macro arrangement composer populating T0..T7 with distinct roles. */
int fl_gen_macro_compose(fl_seq_t *seq, uint32_t seed, uint8_t root_note,
                         fl_gen_scale_t scale, uint32_t bar_steps)
{
    static const fl_gen_algo_t k_algos[8] = {
        FL_GEN_ALGO_XRONO, FL_GEN_ALGO_WITEK, FL_GEN_ALGO_ORACL, FL_GEN_ALGO_SERIS,
        FL_GEN_ALGO_MORPH, FL_GEN_ALGO_WITEK, FL_GEN_ALGO_XRONO, FL_GEN_ALGO_ORACL
    };
    static const int8_t k_oct[8] = { -12, -12, 0, 0, 12, 12, 0, 24 };
    uint32_t t;
    uint32_t len = (bar_steps >= 4u && bar_steps <= 64u) ? bar_steps : 16u;

    if (seq == NULL) {
        return 0;
    }
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        fl_gen_config_t cfg;
        int32_t r = (int32_t)root_note + (int32_t)k_oct[t & 7u];
        if (r < 24) { r = 24; }
        if (r > 96) { r = 96; }
        fl_gen_config_default(&cfg, k_algos[t & 7u]);
        cfg.seed = seed ^ (t * 0x27D4EB2Du + 17u);
        cfg.length = len;
        cfg.root_note = (uint8_t)r;
        cfg.scale = scale;
        cfg.density = 0.35f + 0.06f * (float)(t & 7u);
        if (!fl_gen_generate_priority(seq, t, &cfg)) {
            return 0;
        }
    }
    return 1;
}
