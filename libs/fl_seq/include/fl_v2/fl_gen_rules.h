/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/**
 * Global Mix Rules & harmonic/interval next-note constraints inspired by
 * classic generative systems (SSEYO Koan / Wotja Mix Rules, Markov guardrails).
 * Zero mutable globals, zero heap allocations, deterministic xorshift64*.
 */

#ifndef FL_V2_GEN_RULES_H
#define FL_V2_GEN_RULES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_GEN_RULES_MAX_TRACKS 8u

typedef struct fl_gen_rules {
    uint8_t  root_pc;              /* Root pitch class [0..11] */
    uint8_t  scale_id;             /* Scale index (matching fl_gen_scale_t) */
    uint8_t  chord_degree;         /* Active diatonic degree [0..6] */
    uint8_t  tonnetz_op;           /* 0=none, 1=P, 2=L, 3=R */
    uint16_t avoid_pc_mask;        /* Bitmask of pitch classes (0..11) to avoid */
    uint8_t  seed_lock;            /* 1 = freeze PRNG seed across cycles */
    uint8_t  rsv;
    float    evolve_drift;         /* Global drift rate [0..1] */
    uint8_t  next_note_weights[12];/* Relative weights for semitone intervals 0..11 */
    uint8_t  oct_min[FL_GEN_RULES_MAX_TRACKS];
    uint8_t  oct_max[FL_GEN_RULES_MAX_TRACKS];
    uint64_t rng_state;
} fl_gen_rules_t;

/** Initialize default pleasant ambient/tonal Mix Rules rooted at C3. [Control/RT] */
void fl_gen_rules_default(fl_gen_rules_t *rules, uint64_t seed);

/** Return 12-bit scale mask for `scale_id` (0=Chromatic, 1=Major, 2=Minor, etc.). [Thread-safe] */
uint16_t fl_gen_rules_scale_mask(uint8_t scale_id);

/** Quantize any MIDI note `[0..127]` to the nearest legal in-scale, non-avoided pitch. [RT-safe] */
uint8_t fl_gen_rules_quantize_note(const fl_gen_rules_t *rules, uint8_t midi_note, uint32_t track);

/**
 * Sample the next harmonically valid pitch from `prev_note` using `next_note_weights`,
 * avoiding `avoid_pc_mask` and clamping within `[oct_min, oct_max]` for `track`. [RT-safe]
 */
uint8_t fl_gen_rules_next_pitch(fl_gen_rules_t *rules, uint8_t prev_note, uint32_t track);

/** Return deterministic next pseudo-random uint64 using xorshift64*. [RT-safe] */
uint64_t fl_gen_rules_rand(fl_gen_rules_t *rules);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_GEN_RULES_H */
