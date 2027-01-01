/* SPDX-License-Identifier: Apache-2.0 */
/* Per-instance LFO with deterministic xorshift32 Sample & Hold.
 * Equations & citations recorded in docs/ACADEMIC_REFERENCES.md. */

#ifndef FL_V2_LFO_H
#define FL_V2_LFO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_lfo_shape {
    FL_LFO_SINE     = 0,
    FL_LFO_TRI      = 1,
    FL_LFO_SAW_UP   = 2,
    FL_LFO_SAW_DOWN = 3,
    FL_LFO_SQUARE   = 4,
    FL_LFO_SH       = 5,
    FL_LFO_SWARM    = 6,  /* 3 detuned drifting sines */
    FL_LFO_TIDE     = 7   /* asymmetric ocean-wave contour */
} fl_lfo_shape_t;

typedef struct fl_lfo {
    double         phase;
    double         phase_inc;
    double         sample_rate;
    fl_lfo_shape_t shape;
    uint32_t       rng_state;
    float          sh_value;
    uint8_t        unipolar;
} fl_lfo_t;

void  fl_lfo_init(fl_lfo_t *lfo, double sample_rate, uint32_t seed);
void  fl_lfo_reset(fl_lfo_t *lfo);
void  fl_lfo_set_rate(fl_lfo_t *lfo, double rate_hz);
void  fl_lfo_set_bpm_sync(fl_lfo_t *lfo, double bpm, double div_beats);
void  fl_lfo_set_shape(fl_lfo_t *lfo, fl_lfo_shape_t shape);
void  fl_lfo_set_unipolar(fl_lfo_t *lfo, uint8_t unipolar);
float fl_lfo_next(fl_lfo_t *lfo);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_LFO_H */
