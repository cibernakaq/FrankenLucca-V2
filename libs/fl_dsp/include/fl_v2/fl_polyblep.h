/* SPDX-License-Identifier: Apache-2.0 */
/* Band-limited 2-point PolyBLEP oscillator (Sine / Saw / zero-DC Pulse).
 * Equations & citations recorded in docs/ACADEMIC_REFERENCES.md. */

#ifndef FL_V2_POLYBLEP_H
#define FL_V2_POLYBLEP_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_polyblep_wave {
    FL_POLYBLEP_SINE  = 0,
    FL_POLYBLEP_SAW   = 1,
    FL_POLYBLEP_PULSE = 2
} fl_polyblep_wave_t;

typedef struct fl_polyblep_osc {
    double             phase;
    double             phase_inc;
    double             sample_rate;
    float              pulse_width;
    fl_polyblep_wave_t wave;
} fl_polyblep_osc_t;

/** Initialize `fl_polyblep_init` state for the given sample rate. [Control thread] */
void  fl_polyblep_init(fl_polyblep_osc_t *osc, double sample_rate);
void  fl_polyblep_reset(fl_polyblep_osc_t *osc);
void  fl_polyblep_set_freq(fl_polyblep_osc_t *osc, double freq_hz);
/** Update configuration or parameter state via `fl_polyblep_set_wave`. [Control/RT] */
void  fl_polyblep_set_wave(fl_polyblep_osc_t *osc, fl_polyblep_wave_t wave);
void  fl_polyblep_set_pulse_width(fl_polyblep_osc_t *osc, float pw);
float fl_polyblep_next(fl_polyblep_osc_t *osc);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_POLYBLEP_H */
