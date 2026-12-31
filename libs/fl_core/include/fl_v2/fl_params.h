/* SPDX-License-Identifier: Apache-2.0 */
/* Typed parameter bus and immutable descriptor metadata for FrankenLucca V2. */

#ifndef FL_V2_PARAMS_H
#define FL_V2_PARAMS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_param_id {
    FL_PARAM_MASTER_GAIN      = 0,
    FL_PARAM_OSC_DETUNE_CENTS = 1,
    FL_PARAM_OSC_WAVEFORM     = 2,
    FL_PARAM_OSC_PULSE_WIDTH  = 3,
    FL_PARAM_ENV_SMOOTH_MS    = 4,
    FL_PARAM_ENV_DELAY_MS     = 5,
    FL_PARAM_ENV_ATTACK_MS    = 6,
    FL_PARAM_ENV_DECAY_MS     = 7,
    FL_PARAM_ENV_SUSTAIN      = 8,
    FL_PARAM_ENV_RELEASE_MS   = 9,
    FL_PARAM_PORTAMENTO_MS    = 10,
    FL_PARAM_LFO1_RATE_HZ     = 11,
    FL_PARAM_LFO1_SHAPE       = 12,
    FL_PARAM_LFO2_RATE_HZ     = 13,
    FL_PARAM_LFO2_SHAPE       = 14,
    FL_PARAM_MPE_PITCH_RANGE  = 15,
    FL_PARAM_ENGINE_ID        = 16,
    FL_PARAM_MACRO_0          = 17,
    FL_PARAM_MACRO_1          = 18,
    FL_PARAM_MACRO_2          = 19,
    FL_PARAM_MACRO_3          = 20,
    FL_PARAM_MACRO_4          = 21,
    FL_PARAM_MACRO_5          = 22,
    FL_PARAM_MACRO_6          = 23,
    FL_PARAM_MACRO_7          = 24,
    FL_PARAM_FX_TYPE          = 25,
    FL_PARAM_FX_MIX           = 26,
    FL_PARAM_FX_P0            = 27,
    FL_PARAM_FX_P1            = 28,
    FL_PARAM_FX_P2            = 29,
    FL_PARAM_FILTER_ENABLED   = 30,
    FL_PARAM_FILTER_MODE      = 31,
    FL_PARAM_FILTER_CUTOFF    = 32,
    FL_PARAM_FILTER_RESO      = 33,
    FL_PARAM_FILTER_DRIVE     = 34,
    FL_PARAM_FILTER_MORPH     = 35,
    FL_PARAM_COUNT
} fl_param_id_t;

typedef enum fl_param_flags {
    FL_PARAM_FLAG_NONE        = 0u,
    FL_PARAM_FLAG_AUTOMATABLE = 1u << 0,
    FL_PARAM_FLAG_STEPPED     = 1u << 1,
    FL_PARAM_FLAG_SMOOTHED    = 1u << 2
} fl_param_flags_t;

typedef struct fl_param_desc {
    fl_param_id_t id;
    uint32_t      stable_tag;
    const char   *name;
    const char   *unit;
    float         min_val;
    float         max_val;
    float         default_val;
    float         safe_nan_val;
    uint32_t      flags;
} fl_param_desc_t;

uint32_t               fl_param_count(void);
const fl_param_desc_t *fl_param_get_desc(fl_param_id_t id);
int                    fl_param_find_by_tag(uint32_t stable_tag, fl_param_id_t *out_id);
float                  fl_param_sanitize(fl_param_id_t id, float value);
float                  fl_param_to_normalized(fl_param_id_t id, float plain_value);
float                  fl_param_from_normalized(fl_param_id_t id, float norm_value);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_PARAMS_H */
