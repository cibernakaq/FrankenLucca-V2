/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/**
 * Deterministic Text-to-Music & Cut-Up seed engine inspired by Wotja Text Engine (WTE)
 * and Burroughs/Eno cut-up composition techniques.
 * Zero globals, zero heap allocation, 100% reproducible.
 */

#ifndef FL_V2_TEXT_SEED_H
#define FL_V2_TEXT_SEED_H

#include <stdint.h>

#include "fl_v2/fl_gen_rules.h"
#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_TEXT_SEED_MAX_LEN 128u

/**
 * Convert an ASCII/UTF-8 phrase (`<= 128` chars) into a deterministic melodic/rhythmic
 * sequence constrained by `rules`. When `cutup_mode != 0`, words are deterministically
 * permuted using `seed` before mapping vowels to contour and consonants to accents.
 * Returns number of active steps written, or `< 0` on invalid arguments. [Control/RT]
 */
int fl_text_seed_generate(const char *text, const fl_gen_rules_t *rules,
                          int cutup_mode, uint32_t seed,
                          fl_seq_t *seq, uint32_t track);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_TEXT_SEED_H */
