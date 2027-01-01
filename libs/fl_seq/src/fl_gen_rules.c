/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
#include "fl_v2/fl_gen_rules.h"

#include <math.h>
#include <string.h>

static uint16_t rot_mask12(uint16_t m, uint8_t shift)
{
    uint16_t s = (uint16_t)(shift % 12u);
    return (uint16_t)(((m << s) | (m >> (12u - s))) & 0x0FFFu);
}

uint16_t fl_gen_rules_scale_mask(uint8_t scale_id)
{
    static const uint16_t k_masks[12] = {
        0x0FFFu, /* 0: Chromatic */
        0x0AB5u, /* 1: Major (0,2,4,5,7,9,11) */
        0x05ADu, /* 2: Natural Minor (0,2,3,5,7,8,10) */
        0x06ADu, /* 3: Dorian */
        0x05ABu, /* 4: Phrygian */
        0x0AD5u, /* 5: Lydian */
        0x06B5u, /* 6: Mixolydian */
        0x09ADu, /* 7: Harmonic Minor */
        0x04A9u, /* 8: Pentatonic Minor (0,3,5,7,10) */
        0x0295u, /* 9: Pentatonic Major (0,2,4,7,9) */
        0x0555u, /* 10: Whole-Tone */
        0x0DB6u  /* 11: Octatonic */
    };
    return k_masks[scale_id < 12u ? scale_id : 2u];
}

void fl_gen_rules_default(fl_gen_rules_t *rules, uint64_t seed)
{
    static const uint8_t k_weights[12] = { 10u, 1u, 14u, 12u, 12u, 11u, 0u, 15u, 4u, 6u, 5u, 2u };
    uint32_t t;
    if (rules == NULL) {
        return;
    }
    memset(rules, 0, sizeof(*rules));
    rules->root_pc = 0u; /* C */
    rules->scale_id = 2u; /* Natural Minor */
    rules->chord_degree = 0u;
    rules->tonnetz_op = 0u;
    rules->avoid_pc_mask = 0u;
    rules->seed_lock = 0u;
    rules->evolve_drift = 0.25f;
    memcpy(rules->next_note_weights, k_weights, sizeof(k_weights));
    for (t = 0u; t < FL_GEN_RULES_MAX_TRACKS; ++t) {
        rules->oct_min[t] = (t == 0u) ? 2u : 3u;
        rules->oct_max[t] = (t == 0u) ? 4u : 6u;
    }
    rules->rng_state = (seed != 0u) ? seed : 0x574F544A41434C4EULL;
}

uint64_t fl_gen_rules_rand(fl_gen_rules_t *rules)
{
    uint64_t x;
    if (rules == NULL) {
        return 0u;
    }
    x = (rules->rng_state != 0u) ? rules->rng_state : 0x9E3779B97F4A7C15ULL;
    x ^= x >> 12u;
    x ^= x << 25u;
    x ^= x >> 27u;
    rules->rng_state = x;
    return x * 2685821657736338717ULL;
}

static uint16_t effective_mask(const fl_gen_rules_t *rules)
{
    uint16_t raw = fl_gen_rules_scale_mask(rules->scale_id);
    uint8_t root = (uint8_t)((rules->root_pc + (rules->tonnetz_op == 1u ? 7u :
                                                rules->tonnetz_op == 2u ? 4u :
                                                rules->tonnetz_op == 3u ? 9u : 0u)) % 12u);
    uint16_t rot = rot_mask12(raw, root);
    uint16_t filtered = (uint16_t)(rot & (uint16_t)(~rules->avoid_pc_mask) & 0x0FFFu);
    return (filtered != 0u) ? filtered : rot;
}

uint8_t fl_gen_rules_quantize_note(const fl_gen_rules_t *rules, uint8_t midi_note, uint32_t track)
{
    uint16_t mask;
    int lo, hi, n, best, best_dist, d;
    if (rules == NULL) {
        return midi_note > 127u ? 127u : midi_note;
    }
    if (track >= FL_GEN_RULES_MAX_TRACKS) {
        track = 0u;
    }
    lo = (int)rules->oct_min[track] * 12;
    hi = (int)(rules->oct_max[track] + 1u) * 12 - 1;
    if (lo < 0) lo = 0;
    if (hi > 127) hi = 127;
    if (lo > hi) { lo = 36; hi = 84; }

    n = (int)midi_note;
    if (n < lo) n = lo;
    if (n > hi) n = hi;

    mask = effective_mask(rules);
    if ((mask & (uint16_t)(1u << (n % 12))) != 0u) {
        return (uint8_t)n;
    }

    best = n;
    best_dist = 999;
    for (d = 1; d <= 12; ++d) {
        if (n - d >= lo && (mask & (uint16_t)(1u << ((n - d) % 12))) != 0u) {
            best = n - d;
            best_dist = d;
            break;
        }
        if (n + d <= hi && (mask & (uint16_t)(1u << ((n + d) % 12))) != 0u) {
            best = n + d;
            best_dist = d;
            break;
        }
    }
    (void)best_dist;
    return (uint8_t)(best < 0 ? 0 : (best > 127 ? 127 : best));
}

uint8_t fl_gen_rules_next_pitch(fl_gen_rules_t *rules, uint8_t prev_note, uint32_t track)
{
    uint32_t total = 0u, i, pick, acc = 0u;
    int interval = 0, dir, candidate;
    if (rules == NULL) {
        return prev_note;
    }
    for (i = 0u; i < 12u; ++i) {
        total += rules->next_note_weights[i];
    }
    if (total == 0u) {
        return fl_gen_rules_quantize_note(rules, prev_note, track);
    }
    pick = (uint32_t)(fl_gen_rules_rand(rules) % total);
    for (i = 0u; i < 12u; ++i) {
        acc += rules->next_note_weights[i];
        if (pick < acc) {
            interval = (int)i;
            break;
        }
    }
    dir = ((fl_gen_rules_rand(rules) & 1u) == 0u) ? 1 : -1;
    candidate = (int)prev_note + dir * interval;
    if (candidate < 0) candidate = 0;
    if (candidate > 127) candidate = 127;
    return fl_gen_rules_quantize_note(rules, (uint8_t)candidate, track);
}
