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
    double         elapsed_s;
    fl_lfo_shape_t shape;
    uint32_t       rng_state;
    float          sh_value;
    float          sh_smooth;
    float          delay_ms;
    float          fade_ms;
    float          phase_offset;
    float          sh_slew_ms;
    uint8_t        unipolar;
    uint8_t        one_shot;
    uint8_t        done;
    uint8_t        rsv;
} fl_lfo_t;

/** Initialize `fl_lfo_init` state for the given sample rate. [Control thread] */
void  fl_lfo_init(fl_lfo_t *lfo, double sample_rate, uint32_t seed);
void  fl_lfo_reset(fl_lfo_t *lfo);
void  fl_lfo_set_rate(fl_lfo_t *lfo, double rate_hz);
/** Update configuration or parameter state via `fl_lfo_set_bpm_sync`. [Control/RT] */
void  fl_lfo_set_bpm_sync(fl_lfo_t *lfo, double bpm, double div_beats);
void  fl_lfo_set_shape(fl_lfo_t *lfo, fl_lfo_shape_t shape);
void  fl_lfo_set_unipolar(fl_lfo_t *lfo, uint8_t unipolar);
/** Update configuration or parameter state via `fl_lfo_set_advanced`. [Control/RT] */
void  fl_lfo_set_advanced(fl_lfo_t *lfo, float delay_ms, float fade_ms,
                          float phase_offset, uint8_t one_shot, float sh_slew_ms);
float fl_lfo_next(fl_lfo_t *lfo);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_LFO_H */
