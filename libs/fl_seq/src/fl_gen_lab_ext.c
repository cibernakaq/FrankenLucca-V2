/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 6 clean-room generative sequencing algorithms (25..30 -> 31 total in GEN LAB). */

#include "fl_v2/fl_gen_lab_ext.h"

#include <math.h>
#include <string.h>

static uint32_t gext_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6D2B79F5u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

uint32_t fl_gen_lab_total_algo_count(void) { return (uint32_t)FL_GEN_TOTAL_ALGO_COUNT; }

const char *fl_gen_ext_algo_name(uint32_t algo_id)
{
    switch (algo_id) {
    case FL_GEN_EXT_ISORHYTHM_TALEA: return "ISORHYTHM";
    case FL_GEN_EXT_TINTINNABULI:    return "TINTINNAB";
    case FL_GEN_EXT_MARKOV_2ND:      return "MARKOV-2";
    case FL_GEN_EXT_EUCLID_CANON:    return "EUCL-CAN";
    case FL_GEN_EXT_LSYSTEM_MELODY:  return "L-MELODY";
    case FL_GEN_EXT_GOLDEN_FIB:      return "FIB-GROOV";
    default: return "GEN";
    }
}

int fl_gen_ext_generate_track(fl_seq_t *seq, uint32_t track,
                              uint32_t algo_id, const fl_gen_config_t *cfg)
{
    static const uint8_t k_minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
    static const uint8_t k_triad[3] = { 0, 3, 7 };
    static const uint8_t k_talea[7] = { 1, 0, 1, 1, 0, 1, 0 };
    static const uint8_t k_color[5] = { 0, 2, 4, 3, 1 };
    static const uint8_t k_fib[13]  = { 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 0, 0, 1 };
    uint32_t len, i, rng, written = 0u;
    uint8_t root, prev1 = 0u, prev2 = 2u;

    if (seq == NULL || cfg == NULL || track >= FL_SEQ_MAX_TRACKS) { return 0; }
    if (algo_id < 25u || algo_id >= (uint32_t)FL_GEN_TOTAL_ALGO_COUNT) { return 0; }
    len = (cfg->length >= 1u && cfg->length <= FL_SEQ_MAX_STEPS) ? cfg->length : 16u;
    root = (cfg->root_note <= 96u) ? cfg->root_note : 48u;
    rng = cfg->seed ? cfg->seed : 0x51A7F00Du;
    fl_seq_clear_track(seq, track);
    (void)fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < len; ++i) {
        fl_seq_step_t st;
        int hit = 0;
        uint8_t note = root;
        uint8_t vel = 100u;
        memset(&st, 0, sizeof(st));
        st.gate_pct = 65u;
        st.ratchet = 1u;
        st.probability = 1.0f;

        switch (algo_id) {
        case FL_GEN_EXT_ISORHYTHM_TALEA: /* Medieval talea (7) x color (5) */
            hit = k_talea[i % 7u];
            note = (uint8_t)(root + k_minor[k_color[i % 5u]]);
            vel = (uint8_t)((i % 7u == 0u) ? 118u : 88u);
            break;
        case FL_GEN_EXT_TINTINNABULI: /* Arvo Part-inspired M-voice / T-voice triad pairing */
            hit = ((i % 2u) == 0u) || ((gext_rng(&rng) % 100u) < 35u);
            note = (i & 1u) ? (uint8_t)(root + k_triad[(i / 2u) % 3u])
                            : (uint8_t)(root + k_minor[(i / 2u) % 7u]);
            st.gate_pct = 82u;
            break;
        case FL_GEN_EXT_MARKOV_2ND: { /* Second-order Markov pitch walk */
            uint32_t r = gext_rng(&rng) % 100u;
            uint8_t next_d = (r < 45u) ? (uint8_t)((prev1 + 1u) % 7u)
                           : ((r < 75u) ? (uint8_t)((prev1 + 6u) % 7u)
                                        : (uint8_t)((prev2 + 2u) % 7u));
            hit = (r < 68u) || (i == 0u);
            note = (uint8_t)(root + k_minor[next_d]);
            prev2 = prev1; prev1 = next_d;
            break;
        }
        case FL_GEN_EXT_EUCLID_CANON: { /* Dual offset Euclidean canon */
            uint32_t p = (cfg->pulses > 0u) ? cfg->pulses : 5u;
            hit = (((i * p) % len) < p) || ((((i + 3u) * p) % len) < p);
            note = (uint8_t)(root + (((i * 2u) % 12u) < 6u ? k_minor[i % 7u] : (12u + k_triad[i % 3u])));
            break;
        }
        case FL_GEN_EXT_LSYSTEM_MELODY: { /* Deterministic L-system contour */
            uint32_t g = (i * 5u + (i >> 2u) * 3u) % 8u;
            hit = (g != 3u && g != 6u);
            note = (uint8_t)(root + k_minor[g % 7u] + ((i & 8u) ? 12u : 0u));
            vel = (uint8_t)(82u + (g * 5u));
            break;
        }
        case FL_GEN_EXT_GOLDEN_FIB: /* Fibonacci / golden-ratio quasiperiodic rhythm */
            hit = k_fib[i % 13u];
            {
                float phi_pos = fmodf((float)i * 0.61803398875f, 1.0f);
                note = (uint8_t)(root + k_minor[(uint32_t)(phi_pos * 7.0f) % 7u]);
                vel = (uint8_t)(85u + (uint32_t)(phi_pos * 38.0f));
            }
            break;
        default: break;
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
