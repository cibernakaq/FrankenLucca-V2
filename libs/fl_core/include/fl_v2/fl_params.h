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
float                  fl_param_sanitize(fl_param_id_t id, float value);
float                  fl_param_to_normalized(fl_param_id_t id, float plain_value);
float                  fl_param_from_normalized(fl_param_id_t id, float norm_value);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_PARAMS_H */
