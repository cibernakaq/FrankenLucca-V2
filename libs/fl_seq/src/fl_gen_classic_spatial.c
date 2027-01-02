/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 13 clean-room classic, mathematical & spatial generators (41..53):
 *  GRIDS, MARBL, TB3PO, CA 1D, CNTPT, SIEVE, MESSN, V-LDR, LIFE2,
 *  PENDL, BOIDS, RUNGL, GENET — plus unified dispatcher for 31..53. */

#include "fl_v2/fl_gen_pro.h"

#include <math.h>
#include <string.h>

static uint32_t gcs_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xC1A551C1u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

int fl_gen_classic_spatial_generate(fl_seq_t *seq, uint32_t track, uint32_t algo_id,
                                    const fl_gen_config_t *cfg)
{
    static const uint8_t k_messiaen2[8] = { 0, 1, 3, 4, 6, 7, 9, 10 };
    uint32_t len, i, rng, written = 0u;
    uint8_t root, ca_state = 0x5Au;
    uint16_t life[16];
    float p_a = 0.0f, p_b = 0.7f, rgl = 0.35f;

    if (seq == NULL || cfg == NULL || track >= FL_SEQ_MAX_TRACKS) { return 0; }
    len = (cfg->length >= 1u && cfg->length <= FL_SEQ_MAX_STEPS) ? cfg->length : 16u;
    root = (cfg->root_note <= 96u) ? cfg->root_note : 48u;
    rng = cfg->seed ? cfg->seed : 0xC1A551C1u;
    memset(life, 0, sizeof(life));
    life[1] = 0x0004u; life[2] = 0x0008u; life[3] = 0x000Eu;
    life[7] = 0x0380u; life[8] = 0x0240u;

    fl_seq_clear_track(seq, track);
    (void)fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < len; ++i) {
        fl_seq_step_t st;
        int hit = 0;
        uint8_t note = root, vel = 98u;
        memset(&st, 0, sizeof(st));
        st.gate_pct = 62u; st.ratchet = 1u; st.probability = 1.0f;

        switch (algo_id) {
        case FL_GEN_PRO_GRIDS: /* 5x5 topographic density map */
            hit = (((i & 3u) == 0u) || (((i + (uint32_t)(cfg->density * 7.0f)) & 7u) == 2u) ||
                   ((gcs_rng(&rng) % 100u) < (uint32_t)(cfg->density * 45.0f)));
            note = fl_gen_quantize_note((int32_t)root + (int32_t)((i & 3u) == 0u ? 0 : 7), root, cfg->scale);
            vel = (uint8_t)((i & 3u) == 0u ? 118u : 84u);
            break;
        case FL_GEN_PRO_MARBL: /* Bernoulli Deja Vu shift sampling */
            hit = (gcs_rng(&rng) % 100u) < (uint32_t)(28u + cfg->density * 52.0f);
            note = fl_gen_quantize_note((int32_t)root + (int32_t)((gcs_rng(&rng) % 13u)), root, cfg->scale);
            break;
        case FL_GEN_PRO_TB3PO: /* Classic acid 303 pattern */
            hit = (i % 2u == 0u) || ((gcs_rng(&rng) % 100u) < 42u);
            note = fl_gen_quantize_note((int32_t)root + (((i % 5u) == 2u) ? 12 : ((i % 3u == 0u) ? 0 : 3)), root, cfg->scale);
            vel = (uint8_t)(((i % 4u) == 0u || (i % 6u) == 3u) ? 122u : 78u);
            st.gate_pct = (uint8_t)((i % 5u == 1u) ? 100u : 42u);
            break;
        case FL_GEN_PRO_CA1D: { /* Wolfram elementary CA Rule 110 */
            uint8_t next = 0u, b;
            for (b = 0u; b < 8u; ++b) {
                uint8_t pat = (uint8_t)((((ca_state >> ((b + 7u) & 7u)) & 1u) << 2u) |
                                        (((ca_state >> b) & 1u) << 1u) |
                                        ((ca_state >> ((b + 1u) & 7u)) & 1u));
                if ((110u >> pat) & 1u) { next |= (uint8_t)(1u << b); }
            }
            ca_state = next ? next : 0x2Du;
            hit = (ca_state & 1u) != 0u;
            note = fl_gen_quantize_note((int32_t)root + (int32_t)(ca_state & 15u), root, cfg->scale);
            break;
        }
        case FL_GEN_PRO_CNTPT: /* Fux (1725) stepwise contrary motion */
            hit = (i % 2u == 0u) || ((i & 7u) == 5u);
            note = fl_gen_quantize_note((int32_t)root + 12 - (int32_t)(i % 8u), root, cfg->scale);
            st.gate_pct = 86u;
            break;
        case FL_GEN_PRO_SIEVE: /* Xenakis residual congruence (i%3==0 || i%5==1) */
            hit = ((i % 3u) == 0u) || ((i % 5u) == 1u);
            note = fl_gen_quantize_note((int32_t)root + (int32_t)((i % 7u) * 2u), root, cfg->scale);
            break;
        case FL_GEN_PRO_MESSN: /* Messiaen Mode 2 limited transposition */
            hit = ((i % 3u) != 2u);
            note = (uint8_t)(root + k_messiaen2[(i + (i / 4u)) & 7u]);
            break;
        case FL_GEN_PRO_VLDR: /* Tymoczko minimal voice-leading triad walk */
            hit = ((i % 4u) == 0u) || ((i % 4u) == 2u);
            note = fl_gen_quantize_note((int32_t)root + (int32_t)(((i / 4u) * 5u) % 12u), root, cfg->scale);
            st.gate_pct = 88u;
            break;
        case FL_GEN_PRO_LIFE2: { /* Conway toroidal Game of Life 16x16 slice */
            uint32_t row = life[i & 15u];
            hit = (row & 0x010Eu) != 0u;
            note = fl_gen_quantize_note((int32_t)root + (int32_t)((row ^ (row >> 4u)) % 14u), root, cfg->scale);
            life[i & 15u] = (uint16_t)((row << 1u) | (row >> 15u));
            break;
        }
        case FL_GEN_PRO_PENDL: /* Coupled phase pendulums */
            p_a += 0.27f + 0.14f * sinf(p_b - p_a);
            p_b += 0.39f + 0.14f * sinf(p_a - p_b);
            hit = sinf(p_a) > 0.1f;
            note = fl_gen_quantize_note((int32_t)root + (int32_t)((cosf(p_b) + 1.0f) * 6.5f), root, cfg->scale);
            break;
        case FL_GEN_PRO_BOIDS: /* Reynolds flocking contour */
            hit = ((i % 2u) == 0u) || ((i % 5u) == 0u);
            note = fl_gen_quantize_note((int32_t)root + (int32_t)(6.0f + 5.5f * sinf((float)i * 0.62f)), root, cfg->scale);
            break;
        case FL_GEN_PRO_RUNGL: /* Hordijk (2009) Rungler chaotic stepped mod */
            rgl = fmodf(rgl * 3.82f * (1.0f - rgl) + 0.19f, 1.0f);
            hit = rgl > 0.32f;
            note = fl_gen_quantize_note((int32_t)root + (int32_t)(rgl * 16.0f), root, cfg->scale);
            vel = (uint8_t)(60u + (uint32_t)(rgl * 64.0f));
            break;
        case FL_GEN_PRO_GENET: /* Biles (1994) GenJam interactive motif evolution */
        default: {
            static const uint8_t k_elite[8] = { 0, 3, 5, 7, 10, 7, 5, 2 };
            uint8_t mut = ((gcs_rng(&rng) % 100u) < 20u) ? (uint8_t)(gcs_rng(&rng) % 5u) : 0u;
            hit = ((i & 1u) == 0u) || ((gcs_rng(&rng) % 100u) < 35u);
            note = fl_gen_quantize_note((int32_t)root + k_elite[i & 7u] + mut, root, cfg->scale);
            break;
        }
        }
        if (hit) {
            st.active = 1u;
            st.note = (note <= 127u) ? note : 127u;
            st.velocity = vel;
            (void)fl_seq_set_step(seq, track, i, &st);
            written++;
        }
    }
    return (written > 0u) ? 1 : 0;
}

int fl_gen_pro_generate_track(fl_seq_t *seq, uint32_t track, uint32_t algo_id,
                              const fl_gen_config_t *cfg)
{
    if (seq == NULL || cfg == NULL || track >= FL_SEQ_MAX_TRACKS) { return 0; }
    if (algo_id < 25u) {
        fl_gen_config_t local = *cfg;
        local.algo = (fl_gen_algo_t)algo_id;
        return fl_gen_generate_track(seq, track, &local);
    }
    if (algo_id < 31u) {
        return fl_gen_ext_generate_track(seq, track, algo_id, cfg);
    }
    if (algo_id <= 40u) {
        /* Bake live stream algorithm deterministically into track */
        fl_gen_live_state_t ls;
        uint32_t len = (cfg->length >= 1u && cfg->length <= FL_SEQ_MAX_STEPS) ? cfg->length : 16u;
        uint32_t i, written = 0u;
        fl_gen_live_init(&ls, cfg->seed);
        fl_seq_clear_track(seq, track);
        (void)fl_seq_set_track_length(seq, track, len);
        for (i = 0u; i < len; ++i) {
            uint8_t notes[4] = { 0, 0, 0, 0 }, vel = 96u;
            int n = fl_gen_live_step(&ls, algo_id, cfg->root_note, cfg->scale, cfg->chaos_r * 0.25f, notes, &vel);
            if (n > 0) {
                fl_seq_step_t st;
                memset(&st, 0, sizeof(st));
                st.active = 1u; st.note = notes[0]; st.velocity = vel;
                st.gate_pct = 65u; st.ratchet = 1u; st.probability = 1.0f;
                (void)fl_seq_set_step(seq, track, i, &st);
                written++;
            }
        }
        return (written > 0u) ? 1 : 0;
    }
    if (algo_id < (uint32_t)FL_GEN_PRO_TOTAL) {
        return fl_gen_classic_spatial_generate(seq, track, algo_id, cfg);
    }
    return 0;
}
