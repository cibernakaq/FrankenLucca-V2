/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_params.h"

#include <math.h>
#include <stddef.h>

static const fl_param_desc_t k_fl_param_descs[FL_PARAM_COUNT] = {
    { FL_PARAM_MASTER_GAIN,      0x0001u, "Master Gain",     "gain",  0.0f,    1.0f,     0.66f,  0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_OSC_DETUNE_CENTS, 0x0002u, "Osc Detune",      "cents", -1200.0f,1200.0f,  0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_OSC_WAVEFORM,     0x0003u, "Osc Waveform",    "enum",  0.0f,    2.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_OSC_PULSE_WIDTH,  0x0004u, "Osc Pulse Width", "ratio", 0.05f,   0.95f,    0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_ENV_SMOOTH_MS,    0x0005u, "Env Smooth",      "ms",    0.5f,    50.0f,    2.0f,   2.0f,   FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_ENV_DELAY_MS,     0x0010u, "Env Delay",       "ms",    0.0f,    5000.0f,  0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_ENV_ATTACK_MS,    0x0011u, "Env Attack",      "ms",    0.5f,    10000.0f, 2.0f,   2.0f,   FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_ENV_DECAY_MS,     0x0012u, "Env Decay",       "ms",    1.0f,    10000.0f, 150.0f, 150.0f, FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_ENV_SUSTAIN,      0x0013u, "Env Sustain",     "level", 0.0f,    1.0f,     1.0f,   1.0f,   FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_ENV_RELEASE_MS,   0x0014u, "Env Release",     "ms",    1.0f,    10000.0f, 15.0f,  15.0f,  FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_PORTAMENTO_MS,    0x0015u, "Portamento",      "ms",    0.0f,    5000.0f,  0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_LFO1_RATE_HZ,     0x0020u, "LFO1 Rate",       "Hz",    0.01f,   40.0f,    2.0f,   2.0f,   FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_LFO1_SHAPE,       0x0021u, "LFO1 Shape",      "enum",  0.0f,    5.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_LFO2_RATE_HZ,     0x0022u, "LFO2 Rate",       "Hz",    0.01f,   40.0f,    0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_LFO2_SHAPE,       0x0023u, "LFO2 Shape",      "enum",  0.0f,    5.0f,     1.0f,   1.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_MPE_PITCH_RANGE,  0x0030u, "MPE Pitch Range", "semi",  1.0f,    48.0f,    48.0f,  48.0f,  FL_PARAM_FLAG_AUTOMATABLE },
    { FL_PARAM_ENGINE_ID,        0x0040u, "Engine",          "enum",  0.0f,    77.0f,    0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_MACRO_0,          0x0041u, "Macro 1",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_MACRO_1,          0x0042u, "Macro 2",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_MACRO_2,          0x0043u, "Macro 3",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_MACRO_3,          0x0044u, "Macro 4",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_MACRO_4,          0x0045u, "Macro 5",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_MACRO_5,          0x0046u, "Macro 6",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_MACRO_6,          0x0047u, "Macro 7",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_MACRO_7,          0x0048u, "Macro 8",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX_TYPE,          0x0050u, "FX Type",         "enum",  0.0f,   60.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_FX_MIX,           0x0051u, "FX Mix",          "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX_P0,            0x0052u, "FX Param 1",      "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX_P1,            0x0053u, "FX Param 2",      "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX_P2,            0x0054u, "FX Param 3",      "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FILTER_ENABLED,   0x0060u, "ZDF Active",      "bool",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_FILTER_MODE,      0x0061u, "ZDF Mode",        "enum",  0.0f,    8.0f,     4.0f,   4.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_FILTER_CUTOFF,    0x0062u, "ZDF Cutoff",      "Hz",    20.0f,   20000.0f, 8000.0f,8000.0f,FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FILTER_RESO,      0x0063u, "ZDF Resonance",   "norm",  0.0f,    1.0f,     0.15f,  0.15f,  FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FILTER_DRIVE,     0x0064u, "ZDF Drive",       "x",     1.0f,    4.0f,     1.0f,   1.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FILTER_MORPH,     0x0065u, "ZDF Morph",       "norm",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_ENGINE_B_ID,      0x0070u, "Engine B",        "enum",  0.0f,    77.0f,    0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_ENGINE_MORPH,     0x0071u, "Engine Morph",    "norm",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FILTER2_ENABLED,  0x0072u, "ZDF2 Active",     "bool",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_FILTER2_MODE,     0x0073u, "ZDF2 Mode",       "enum",  0.0f,    8.0f,     4.0f,   4.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_FILTER2_CUTOFF,   0x0074u, "ZDF2 Cutoff",     "Hz",    20.0f,   20000.0f, 12000.0f,12000.0f,FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FILTER2_RESO,     0x0075u, "ZDF2 Resonance",  "norm",  0.0f,    1.0f,     0.15f,  0.15f,  FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FILTER2_DRIVE,    0x0076u, "ZDF2 Drive",      "x",     1.0f,    4.0f,     1.0f,   1.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FILTER_ROUTING,   0x0077u, "Filter Route",    "enum",  0.0f,    3.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_VOICE_FLAVOUR,    0x0078u, "Voice Flavour",   "norm",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX2_TYPE,         0x0080u, "FX2 Type",        "enum",  0.0f,   60.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_FX2_MIX,          0x0081u, "FX2 Mix",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX2_P0,           0x0082u, "FX2 Param 1",     "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX2_P1,           0x0083u, "FX2 Param 2",     "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX2_P2,           0x0084u, "FX2 Param 3",     "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX3_TYPE,         0x0085u, "FX3 Type",        "enum",  0.0f,   60.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_FX3_MIX,          0x0086u, "FX3 Mix",         "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX3_P0,           0x0087u, "FX3 Param 1",     "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX3_P1,           0x0088u, "FX3 Param 2",     "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX3_P2,           0x0089u, "FX3 Param 3",     "norm",  0.0f,    1.0f,     0.5f,   0.5f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_PRESET_FX_MODE,   0x0090u, "Preset FX Mode",  "enum",  0.0f,    2.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_MASTER_LIMITER,   0x0091u, "Master Limiter",  "bool",  0.0f,    1.0f,     1.0f,   1.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_BPM,              0x0092u, "BPM",             "BPM",   40.0f,   240.0f,   120.0f, 120.0f, FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_DS_SCENE_MODE,    0x00A0u, "DS Scene Mode",   "enum",  0.0f,    3.0f,     2.0f,   2.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_DS_OSC1_TYPE,     0x00A1u, "DS Osc1 Type",    "enum",  0.0f,    11.0f,    0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_DS_OSC2_TYPE,     0x00A2u, "DS Osc2 Type",    "enum",  0.0f,    11.0f,    1.0f,   1.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_DS_OSC3_TYPE,     0x00A3u, "DS Osc3 Type",    "enum",  0.0f,    11.0f,    4.0f,   4.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_DS_FLT_ROUTE,     0x00A4u, "DS Flt Route",    "enum",  0.0f,    7.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_DS_FLT1_TYPE,     0x00A5u, "DS Flt1 Type",    "enum",  0.0f,    10.0f,    0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_DS_FLT2_TYPE,     0x00A6u, "DS Flt2 Type",    "enum",  0.0f,    10.0f,    5.0f,   5.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_DS_WS_TYPE,       0x00A7u, "DS Waveshaper",   "enum",  0.0f,    7.0f,     1.0f,   1.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_DS_CROSS_MOD,     0x00A8u, "DS Cross Mod",    "norm",  0.0f,    1.0f,     0.15f,  0.15f,  FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_DUAL_ROUTE,       0x00B0u, "Dual Route",      "enum",  0.0f,    3.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  },
    { FL_PARAM_VOICE_BINAURAL,   0x00B1u, "Voice Binaural",  "norm",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_ARP_ENTROPY,      0x00B2u, "Arp Entropy",     "norm",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FM_ALG_MORPH,     0x00B3u, "FM Alg Morph",    "norm",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_SMOOTHED },
    { FL_PARAM_FX_ROUTING,       0x00B4u, "FX Routing",      "enum",  0.0f,    1.0f,     0.0f,   0.0f,   FL_PARAM_FLAG_AUTOMATABLE | FL_PARAM_FLAG_STEPPED  }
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

int fl_param_find_by_tag(uint32_t stable_tag, fl_param_id_t *out_id)
{
    uint32_t i;
    if (out_id == NULL) {
        return 0;
    }
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        if (k_fl_param_descs[i].stable_tag == stable_tag) {
            *out_id = k_fl_param_descs[i].id;
            return 1;
        }
    }
    return 0;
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
