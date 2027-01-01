/* SPDX-License-Identifier: Apache-2.0 */
/* Standalone Zavalishin ZDF (TPT) virtual-analog filter suite (zero globals). */

#ifndef FL_V2_ZDF_FILTER_H
#define FL_V2_ZDF_FILTER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_zdf_mode {
    FL_ZDF_SVF_LP         = 0,
    FL_ZDF_SVF_BP         = 1,
    FL_ZDF_SVF_HP         = 2,
    FL_ZDF_SVF_NOTCH      = 3,
    FL_ZDF_LADDER_4P      = 4,
    FL_ZDF_DIODE_303      = 5,
    FL_ZDF_SALLEN_KEY_LP  = 6,
    FL_ZDF_SALLEN_KEY_HP  = 7,
    FL_ZDF_OBERHEIM_SEM   = 8,
    FL_ZDF_MODE_COUNT
} fl_zdf_mode_t;

typedef struct fl_zdf_filter {
    double        sample_rate;
    double        g;
    double        G;
    float         cutoff_hz;
    float         reso_01;
    float         drive;
    float         morph_01;
    fl_zdf_mode_t mode;
    float         s[4];
} fl_zdf_filter_t;

/** Initialize ZDF/TPT filter state at `sample_rate` with `mode`. [Control thread] */
void  fl_zdf_init(fl_zdf_filter_t *f, double sample_rate, fl_zdf_mode_t mode);
/** Clear integrator states without altering parameters. [RT-safe] */
void  fl_zdf_reset(fl_zdf_filter_t *f);
/** Update cutoff (`20..20000 Hz`), resonance (`0..1`), drive (`1..4`), and morph (`0..1`). [RT-safe] */
void  fl_zdf_set_params(fl_zdf_filter_t *f, float cutoff_hz, float reso_01,
                        float drive, float morph_01);
/** Process one audio sample through the active ZDF topology. [RT-safe] */
float fl_zdf_process_sample(fl_zdf_filter_t *f, float x);
/** Process one sample with per-sample audio-rate cutoff FM (`fm_octaves`). [RT-safe] */
float fl_zdf_process_sample_fm(fl_zdf_filter_t *f, float x, float fm_octaves);
/** Process a contiguous block of `frames` mono samples. [RT-safe] */
void  fl_zdf_process_block(fl_zdf_filter_t *f, const float *in,
                           float *out, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ZDF_FILTER_H */
