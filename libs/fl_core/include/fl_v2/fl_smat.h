/* SPDX-License-Identifier: Apache-2.0 */
/* Per-instance Modulation Matrix (SMAT) for FrankenLucca V2. */

#ifndef FL_V2_SMAT_H
#define FL_V2_SMAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SMAT_MAX_SLOTS 40u

typedef enum fl_mod_curve {
    FL_MOD_CURVE_LIN  = 0,
    FL_MOD_CURVE_EXP  = 1,
    FL_MOD_CURVE_LOG  = 2,
    FL_MOD_CURVE_SCRV = 3,
    FL_MOD_CURVE_STEP = 4,
    FL_MOD_CURVE_COUNT
} fl_mod_curve_t;

typedef enum fl_mod_polarity {
    FL_MOD_POL_BI   = 0,
    FL_MOD_POL_UNI  = 1,
    FL_MOD_POL_ABS  = 2,
    FL_MOD_POL_GATE = 3,
    FL_MOD_POL_COUNT
} fl_mod_polarity_t;

typedef enum fl_mod_src {
    FL_MOD_SRC_NONE         = 0,
    FL_MOD_SRC_ENV_AMP      = 1,
    FL_MOD_SRC_ENV_MOD      = 2,
    FL_MOD_SRC_MSEG         = 3,
    FL_MOD_SRC_LFO1         = 4,
    FL_MOD_SRC_LFO2         = 5,
    FL_MOD_SRC_VELOCITY     = 6,
    FL_MOD_SRC_MPE_PRESSURE = 7,
    FL_MOD_SRC_MPE_SLIDE    = 8,
    FL_MOD_SRC_MPE_PITCH    = 9,
    FL_MOD_SRC_KEYTRACK     = 10,
    FL_MOD_SRC_MOD_WHEEL    = 11,
    FL_MOD_SRC_FLAVOUR      = 12,
    FL_MOD_SRC_RANDOM       = 13,
    FL_MOD_SRC_SLOPE_GEN    = 14,
    FL_MOD_SRC_NPU_X        = 15,
    FL_MOD_SRC_NPU_Y        = 16,
    FL_MOD_SRC_LFO3         = 17,
    FL_MOD_SRC_ENV_AUX      = 18,
    FL_MOD_SRC_MOTION_1     = 19,
    FL_MOD_SRC_MOTION_2     = 20,
    FL_MOD_SRC_COUNT
} fl_mod_src_t;

typedef enum fl_mod_dst {
    FL_MOD_DST_NONE            = 0,
    FL_MOD_DST_PITCH_SEMITONES = 1,
    FL_MOD_DST_DETUNE_CENTS    = 2,
    FL_MOD_DST_PULSE_WIDTH     = 3,
    FL_MOD_DST_AMP_GAIN        = 4,
    FL_MOD_DST_PAN             = 5,
    FL_MOD_DST_LFO1_RATE       = 6,
    FL_MOD_DST_FILTER_CUTOFF   = 7,
    FL_MOD_DST_FILTER_RESO     = 8,
    FL_MOD_DST_MACRO_0         = 9,
    FL_MOD_DST_MACRO_1         = 10,
    FL_MOD_DST_MACRO_2         = 11,
    FL_MOD_DST_MACRO_3         = 12,
    FL_MOD_DST_ENGINE_MORPH    = 13,
    FL_MOD_DST_FX_MIX          = 14,
    FL_MOD_DST_MACRO_4         = 15,
    FL_MOD_DST_MACRO_5         = 16,
    FL_MOD_DST_MACRO_6         = 17,
    FL_MOD_DST_MACRO_7         = 18,
    FL_MOD_DST_SEND1           = 19,
    FL_MOD_DST_SEND2           = 20,
    FL_MOD_DST_COUNT
} fl_mod_dst_t;

typedef struct fl_smat_slot {
    uint8_t src;
    uint8_t dst;
    uint8_t via_src;
    uint8_t enabled;
    uint8_t curve;
    uint8_t polarity;
    uint8_t bypass;
    uint8_t rsv;
    float   amount;
    float   slew_rise_ms;
    float   slew_fall_ms;
    float   slew_state;
} fl_smat_slot_t;

typedef struct fl_smat {
    fl_smat_slot_t slots[FL_SMAT_MAX_SLOTS];
} fl_smat_t;

/** Reset all 40 SMAT modulation slots to disabled linear defaults. [Control/RT] */
void fl_smat_init(fl_smat_t *smat);
/** Configure a basic modulation slot (`0..39`) with optional VIA multiplier. [Control/RT] */
int  fl_smat_set_slot(fl_smat_t *smat, uint32_t slot,
                      fl_mod_src_t src, fl_mod_dst_t dst,
                      fl_mod_src_t via_src, float amount);
/** Configure an extended slot with shaping curve, polarity, and bypass flag. [Control/RT] */
int  fl_smat_set_slot_ex(fl_smat_t *smat, uint32_t slot,
                         fl_mod_src_t src, fl_mod_dst_t dst,
                         fl_mod_src_t via_src, float amount,
                         fl_mod_curve_t curve, fl_mod_polarity_t polarity,
                         uint8_t bypass);
/** Configure per-slot asymmetric rise/fall slew limiter in milliseconds. [Control/RT] */
int  fl_smat_set_slot_slew(fl_smat_t *smat, uint32_t slot,
                           float rise_ms, float fall_ms);
/** Stateless evaluation of all active slots into destination accumulator array. [RT-safe] */
void fl_smat_eval(const fl_smat_t *smat,
                  const float srcs[FL_MOD_SRC_COUNT],
                  float dsts[FL_MOD_DST_COUNT]);
/** Stateful RT evaluation applying per-slot slew smoothing using `dt_sec`. [RT-safe] */
void fl_smat_eval_rt(fl_smat_t *smat,
                     const float srcs[FL_MOD_SRC_COUNT],
                     float dsts[FL_MOD_DST_COUNT],
                     double dt_sec);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SMAT_H */
