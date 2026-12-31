/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_params.h"

#include <math.h>
#include <stddef.h>

static const fl_param_desc_t k_fl_param_descs[FL_PARAM_COUNT] = {
    {
        FL_PARAM_MASTER_GAIN,
        0x0001u,
        "Master Gain",
        "gain",
        0.0f,
        1.0f,
        0.5f,
        0.0f,
        FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED
    },
    {
        FL_PARAM_OSC_DETUNE_CENTS,
        0x0002u,
        "Osc Detune",
        "cents",
        -1200.0f,
        1200.0f,
        0.0f,
        0.0f,
        FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED
    },
    {
        FL_PARAM_OSC_WAVEFORM,
        0x0003u,
        "Osc Waveform",
        "enum",
        0.0f,
        2.0f,
        0.0f,
        0.0f,
        FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED
    },
    {
        FL_PARAM_OSC_PULSE_WIDTH,
        0x0004u,
        "Osc Pulse Width",
        "ratio",
        0.05f,
        0.95f,
        0.5f,
        0.5f,
        FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED
    },
    {
        FL_PARAM_ENV_SMOOTH_MS,
        0x0005u,
        "Env Smooth",
        "ms",
        0.5f,
        50.0f,
        2.0f,
        2.0f,
        FL_PARAM_FLAG_AUTOMATABLE
    }
};

uint32_t fl_param_count(void)
{
    return (uint32_t)FL_PARAM_COUNT;
}

const fl_param_desc_t *fl_param_get_desc(fl_param_id_t id)
{
    if ((int)id < 0 || id >= FL_PARAM_COUNT) {
        return NULL;
    }
    return &k_fl_param_descs[id];
}

float fl_param_sanitize(fl_param_id_t id, float value)
{
    const fl_param_desc_t *desc = fl_param_get_desc(id);
    float v;

    if (desc == NULL) {
        return 0.0f;
    }
    if (!isfinite(value)) {
        return desc->safe_nan_val;
    }
    v = value;
    if (v < desc->min_val) {
        v = desc->min_val;
    } else if (v > desc->max_val) {
        v = desc->max_val;
    }
    if ((desc->flags & FL_PARAM_FLAG_STEPPED) != 0u) {
        v = floorf(v + 0.5f);
        if (v < desc->min_val) {
            v = desc->min_val;
        } else if (v > desc->max_val) {
            v = desc->max_val;
        }
    }
    return v;
}

float fl_param_to_normalized(fl_param_id_t id, float plain_value)
{
    const fl_param_desc_t *desc = fl_param_get_desc(id);
    float clamped;
    float span;

    if (desc == NULL) {
        return 0.0f;
    }
    span = desc->max_val - desc->min_val;
    if (span <= 0.0f) {
        return 0.0f;
    }
    clamped = fl_param_sanitize(id, plain_value);
    return (clamped - desc->min_val) / span;
}

float fl_param_from_normalized(fl_param_id_t id, float norm_value)
{
    const fl_param_desc_t *desc = fl_param_get_desc(id);
    float n;

    if (desc == NULL) {
        return 0.0f;
    }
    if (!isfinite(norm_value)) {
        return desc->safe_nan_val;
    }
    n = norm_value;
    if (n < 0.0f) {
        n = 0.0f;
    } else if (n > 1.0f) {
        n = 1.0f;
    }
    return fl_param_sanitize(id, desc->min_val + n * (desc->max_val - desc->min_val));
}
