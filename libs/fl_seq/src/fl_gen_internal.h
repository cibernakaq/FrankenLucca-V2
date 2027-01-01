/* SPDX-License-Identifier: Apache-2.0 */
/* Internal shared helpers and TU dispatch prototypes for G3:GEN LAB. */

#ifndef FL_V2_GEN_INTERNAL_H
#define FL_V2_GEN_INTERNAL_H

#include "fl_v2/fl_gen_lab.h"

typedef struct fl_gen_rng {
    uint32_t s[4];
} fl_gen_rng_t;

void     fl_gen_rng_init(fl_gen_rng_t *rng, uint32_t seed);
uint32_t fl_gen_rng_u32(fl_gen_rng_t *rng);
float    fl_gen_rng_unit_f(fl_gen_rng_t *rng);
int32_t  fl_gen_rng_range_i32(fl_gen_rng_t *rng, int32_t lo, int32_t hi);

float    fl_gen_clampf(float v, float lo, float hi, float fallback);
uint8_t  fl_gen_clamp_u8(int32_t v, uint8_t lo, uint8_t hi);
int8_t   fl_gen_clamp_i8(int32_t v, int8_t lo, int8_t hi);
uint32_t fl_gen_clamp_len(uint32_t length);
uint8_t  fl_gen_scale_degree_note(uint8_t root_note, fl_gen_scale_t scale, int32_t degree);
void     fl_gen_step_clear(fl_seq_step_t *st);

/* Rhythm TU (fl_gen_rhythm.c) */
int fl_gen_run_aksak(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_run_fl_pat_v2(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_run_symbolic_groove(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_run_polyrhythm(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);

/* Harmony TU (fl_gen_harmony.c) */
int fl_gen_run_canon(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_run_chord_cond(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_run_tonnetz_macro(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_run_chord_cond_ensemble(fl_seq_t *seq, const fl_gen_config_t *cfg);
int fl_gen_run_tonnetz_ensemble(fl_seq_t *seq, const fl_gen_config_t *cfg);

/* Frontier & Academic TU (fl_gen_frontier.c) */
int fl_gen_run_acad_markov(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_run_acad_lsystem(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_run_frontier_chaos(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);

/* Wave M1 ported academic & frontier extensions */
int  fl_gen_run_acad_ext(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int  fl_gen_run_frontier_ext(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
void fl_pcfg_expand(uint8_t sym, uint8_t depth, uint8_t sec_dom_pct, uint32_t *rng,
                    uint8_t *out, uint32_t *cnt, uint32_t max_out);

#endif /* FL_V2_GEN_INTERNAL_H */
