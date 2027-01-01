/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 ul_seq_phrases.h by sole author cibernakaq) */
/* 72 Built-In Multi-Bar Step Sequencer Phrases across 8 Genres (32..128 steps).
 * Strictly engine/preset-agnostic: loading a phrase NEVER touches fl_core_t
 * engine, preset, FX, LFOs, envelopes, or SMAT 40. */

#ifndef FL_V2_SEQ_PHRASES_H
#define FL_V2_SEQ_PHRASES_H

#include <stdint.h>

#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SEQ_PHRASE_GENRE_COUNT 8u
#define FL_SEQ_PHRASE_COUNT       72u

#define FL_PH_FLAG_NONE   0u
#define FL_PH_FLAG_ACCENT (1u << 0)
#define FL_PH_FLAG_SLIDE  (1u << 1)
#define FL_PH_RATCH_SHIFT 2u

typedef struct fl_seq_phrase_ev {
    uint8_t step;
    uint8_t n[4];
    uint8_t dur;
    uint8_t vel;
    uint8_t flags;
} fl_seq_phrase_ev_t;

typedef struct fl_seq_phrase_def {
    const char               *name;
    uint16_t                  len;
    uint8_t                   div;
    uint8_t                   swing;
    uint8_t                   gate;
    uint8_t                   is_poly;
    uint8_t                   genre;
    const fl_seq_phrase_ev_t *ev;
    uint16_t                  nev;
} fl_seq_phrase_def_t;

/** Return item count reported by `fl_seq_phrase_count`. [Thread-safe] */
uint32_t    fl_seq_phrase_count(void);
uint32_t    fl_seq_phrase_genre_count(void);
const char *fl_seq_phrase_genre_name(uint32_t genre_idx);
/** Return static display name string from `fl_seq_phrase_name`. [Thread-safe] */
const char *fl_seq_phrase_name(uint32_t phrase_idx);
uint32_t    fl_seq_phrase_genre(uint32_t phrase_idx);
uint16_t    fl_seq_phrase_length(uint32_t phrase_idx);
/** Query current state or metadata via `fl_seq_phrase_is_poly`. [Thread-safe] */
uint8_t     fl_seq_phrase_is_poly(uint32_t phrase_idx);

/* Load phrase strictly into seq->tracks[track]. NEVER touches fl_core_t. */
int fl_seq_load_phrase(fl_seq_t *seq, uint32_t track, uint32_t phrase_idx);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SEQ_PHRASES_H */
