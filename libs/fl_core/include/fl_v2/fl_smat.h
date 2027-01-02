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
    FL_MOD_SRC_VEL_INV      = 21,
    FL_MOD_SRC_MACRO_0      = 22,
    FL_MOD_SRC_MACRO_1      = 23,
    FL_MOD_SRC_MACRO_2      = 24,
    FL_MOD_SRC_MACRO_3      = 25,
    FL_MOD_SRC_MACRO_4      = 26,
    FL_MOD_SRC_MACRO_5      = 27,
    FL_MOD_SRC_MACRO_6      = 28,
    FL_MOD_SRC_MACRO_7      = 29,
    FL_MOD_SRC_BPM_PHASE    = 30,
    FL_MOD_SRC_CHAOS        = 31,
    FL_MOD_SRC_VOICE_ID     = 32,
    FL_MOD_SRC_MOTION_3     = 33,
    FL_MOD_SRC_MOTION_4     = 34,
    FL_MOD_SRC_TIDE1        = 35,
    FL_MOD_SRC_TIDE2        = 36,
    FL_MOD_SRC_TIDE3        = 37,
    FL_MOD_SRC_SWARM        = 38,
    FL_MOD_SRC_COUNT        = 39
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
    FL_MOD_DST_SEND3           = 21,
    FL_MOD_DST_FLT2_CUTOFF     = 22,
    FL_MOD_DST_FLT2_RESO       = 23,
    FL_MOD_DST_FLT_DRIVE       = 24,
    FL_MOD_DST_FLT_MORPH       = 25,
    FL_MOD_DST_FLT2_DRIVE      = 26,
    FL_MOD_DST_FLT_FM          = 27,
    FL_MOD_DST_ENV_ATK         = 28,
    FL_MOD_DST_ENV_DEC         = 29,
    FL_MOD_DST_ENV_SUS         = 30,
    FL_MOD_DST_ENV_REL         = 31,
    FL_MOD_DST_LFO2_RATE       = 32,
    FL_MOD_DST_LFO3_RATE       = 33,
    FL_MOD_DST_LFO1_DEPTH      = 34,
    FL_MOD_DST_LFO2_DEPTH      = 35,
    FL_MOD_DST_FX1_MIX         = 36,
    FL_MOD_DST_FX1_P0          = 37,
    FL_MOD_DST_FX1_P1          = 38,
    FL_MOD_DST_FX1_P2          = 39,
    FL_MOD_DST_FX2_MIX         = 40,
    FL_MOD_DST_FX2_P0          = 41,
    FL_MOD_DST_FX2_P1          = 42,
    FL_MOD_DST_FX2_P2          = 43,
    FL_MOD_DST_FX3_MIX         = 44,
    FL_MOD_DST_FX3_P0          = 45,
    FL_MOD_DST_FX3_P1          = 46,
    FL_MOD_DST_FX3_P2          = 47,
    FL_MOD_DST_PORTAMENTO      = 48,
    FL_MOD_DST_FLAVOUR         = 49,
    FL_MOD_DST_OSC_A_PITCH     = 50,
    FL_MOD_DST_OSC_B_PITCH     = 51,
    FL_MOD_DST_OSC_SHAPE       = 52,
    FL_MOD_DST_OSC_SUB         = 53,
    FL_MOD_DST_ARP_RATE        = 54,
    FL_MOD_DST_ARP_GATE        = 55,
    FL_MOD_DST_ARP_SWING       = 56,
    FL_MOD_DST_DRAWEQ_TILT     = 57,
    FL_MOD_DST_COMP_DRIVE      = 58,
    FL_MOD_DST_LIMIT_CEIL      = 59,
    FL_MOD_DST_RING_AMT        = 60,
    FL_MOD_DST_FOLD_AMT        = 61,
    FL_MOD_DST_STEREO_WIDTH    = 62,
    FL_MOD_DST_MASTER_GAIN     = 63,
    FL_MOD_DST_COUNT           = 64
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
