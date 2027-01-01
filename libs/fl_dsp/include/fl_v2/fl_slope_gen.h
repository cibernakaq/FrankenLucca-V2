/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room 4-phase quadrature slope / function generator (FS-invariant,
 * zero globals, zero heap). Supports AD one-shot, AR sustain, and looping LFO. */

#ifndef FL_V2_SLOPE_GEN_H
#define FL_V2_SLOPE_GEN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SLOPE_GEN_OUTS 4u

typedef enum fl_slope_mode {
    FL_SLOPE_MODE_AD_ONESHOT  = 0,
    FL_SLOPE_MODE_AR_SUSTAIN  = 1,
    FL_SLOPE_MODE_LOOPING_LFO = 2,
    FL_SLOPE_MODE_COUNT
} fl_slope_mode_t;

typedef struct fl_slope_gen {
    double          sample_rate;
    double          phase;
    double          phase_inc;
    float           rate_hz;
    float           shape;        /* [0..1] rise/fall symmetry */
    float           slope;        /* [-1..+1] log..lin..exp curvature */
    float           smooth;       /* [0..1] corner-rounding lowpass amount */
    float           shift;        /* [0..1] quad-phase stagger (1.0 = 90 deg) */
    float           lp_state[FL_SLOPE_GEN_OUTS];
    fl_slope_mode_t mode;
    uint8_t         active;
    uint8_t         gate;
    uint8_t         holding_peak;
    uint8_t         rsv;
} fl_slope_gen_t;

/** Initialize `fl_slope_gen_init` state for the given sample rate. [Control thread] */
void fl_slope_gen_init(fl_slope_gen_t *gen, double sample_rate);
void fl_slope_gen_set_mode(fl_slope_gen_t *gen, fl_slope_mode_t mode);
void fl_slope_gen_set_params(fl_slope_gen_t *gen, float rate_hz,
                             float shape, float slope,
                             float smooth, float shift);
/** Core API `fl_slope_gen_gate_on` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void fl_slope_gen_gate_on(fl_slope_gen_t *gen);
void fl_slope_gen_gate_off(fl_slope_gen_t *gen);
void fl_slope_gen_process(fl_slope_gen_t *gen, float out4[FL_SLOPE_GEN_OUTS]);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SLOPE_GEN_H */
