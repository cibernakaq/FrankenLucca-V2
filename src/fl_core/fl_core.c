/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"

#include <math.h>
#include <stdlib.h>

#define FL_V2_VERSION_STR "2.0.0-day0"
#define FL_V2_TAU 6.28318530717958647692
#define FL_V2_MIN_SAMPLE_RATE 8000.0
#define FL_V2_MAX_SAMPLE_RATE 384000.0

struct fl_core {
    double sample_rate;
    uint32_t max_block_frames;
    fl_hal_host_t hal;

    float params[FL_PARAM_COUNT];

    /* Minimal single-voice smoke oscillator (replaced by 32v manager in Sprint 0.2). */
    double phase;
    double phase_inc;
    float current_amp;
    float target_amp;
    float velocity_amp;
    uint8_t active_note;
    uint8_t note_active;
};

static float fl_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) {
        return lo;
    }
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static void fl_update_phase_inc(fl_core_t *core)
{
    double detune_semitones = (double)core->params[FL_PARAM_OSC_DETUNE_CENTS] / 100.0;
    double midi_pitch = (double)core->active_note + detune_semitones;
    double freq_hz = 440.0 * pow(2.0, (midi_pitch - 69.0) / 12.0);
    core->phase_inc = freq_hz / core->sample_rate;
}

const char *fl_core_version_string(void)
{
    return FL_V2_VERSION_STR;
}

fl_core_config_t fl_core_default_config(double sample_rate, uint32_t max_block_frames)
{
    fl_core_config_t cfg;
    cfg.sample_rate = sample_rate;
    cfg.max_block_frames = max_block_frames;
    cfg.hal.ctx = NULL;
    cfg.hal.monotonic_ns = NULL;
    cfg.hal.log_msg = NULL;
    return cfg;
}

fl_core_t *fl_core_create(const fl_core_config_t *config)
{
    fl_core_t *core;
    double sr = 48000.0;
    uint32_t max_frames = 512u;

    if (config != NULL) {
        if (isfinite(config->sample_rate) &&
            config->sample_rate >= FL_V2_MIN_SAMPLE_RATE &&
            config->sample_rate <= FL_V2_MAX_SAMPLE_RATE) {
            sr = config->sample_rate;
        } else {
            return NULL;
        }
        if (config->max_block_frames > 0u) {
            max_frames = config->max_block_frames;
        }
    }

    core = (fl_core_t *)calloc(1u, sizeof(*core));
    if (core == NULL) {
        return NULL;
    }

    core->sample_rate = sr;
    core->max_block_frames = max_frames;
    if (config != NULL) {
        core->hal = config->hal;
    }

    core->params[FL_PARAM_MASTER_GAIN] = 0.5f;
    core->params[FL_PARAM_OSC_DETUNE_CENTS] = 0.0f;
    core->active_note = 60u;
    core->note_active = 0u;
    core->phase = 0.0;
    core->current_amp = 0.0f;
    core->target_amp = 0.0f;
    core->velocity_amp = 0.0f;
    fl_update_phase_inc(core);

    if (core->hal.log_msg != NULL) {
        core->hal.log_msg(core->hal.ctx, 0, "fl_core_create: initialized instance");
    }

    return core;
}

void fl_core_destroy(fl_core_t *core)
{
    free(core);
}

void fl_core_set_param(fl_core_t *core, fl_param_id_t id, float value)
{
    if (core == NULL) {
        return;
    }
    switch (id) {
    case FL_PARAM_MASTER_GAIN:
        core->params[FL_PARAM_MASTER_GAIN] = fl_clampf(value, 0.0f, 1.0f);
        break;
    case FL_PARAM_OSC_DETUNE_CENTS:
        core->params[FL_PARAM_OSC_DETUNE_CENTS] = fl_clampf(value, -1200.0f, 1200.0f);
        fl_update_phase_inc(core);
        break;
    case FL_PARAM_COUNT:
    default:
        break;
    }
}

float fl_core_get_param(const fl_core_t *core, fl_param_id_t id)
{
    if (core == NULL) {
        return 0.0f;
    }
    if ((int)id < 0 || id >= FL_PARAM_COUNT) {
        return 0.0f;
    }
    return core->params[id];
}

void fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity)
{
    if (core == NULL) {
        return;
    }
    if (velocity == 0u) {
        fl_core_note_off(core, note);
        return;
    }
    core->active_note = (uint8_t)(note & 0x7Fu);
    core->velocity_amp = (float)velocity / 127.0f;
    core->target_amp = core->velocity_amp;
    core->note_active = 1u;
    fl_update_phase_inc(core);
}

void fl_core_note_off(fl_core_t *core, uint8_t note)
{
    if (core == NULL) {
        return;
    }
    if (core->note_active && core->active_note == (uint8_t)(note & 0x7Fu)) {
        core->note_active = 0u;
        core->target_amp = 0.0f;
    }
}

void fl_core_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames)
{
    uint32_t i;
    float master_gain;
    float amp_coeff;

    if (out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    if (core == NULL) {
        for (i = 0u; i < frames; ++i) {
            out_l[i] = 0.0f;
            out_r[i] = 0.0f;
        }
        return;
    }

    master_gain = fl_clampf(core->params[FL_PARAM_MASTER_GAIN], 0.0f, 1.0f);
    /* Simple click-free per-sample smoothing (~2 ms time constant). */
    amp_coeff = (float)(1.0 - exp(-1.0 / (core->sample_rate * 0.002)));

    for (i = 0u; i < frames; ++i) {
        float s;
        core->current_amp += (core->target_amp - core->current_amp) * amp_coeff;
        if (fabsf(core->current_amp) < 1.0e-7f && core->target_amp == 0.0f) {
            core->current_amp = 0.0f;
        }

        s = (float)sin(core->phase * FL_V2_TAU) * core->current_amp * master_gain;
        if (!isfinite(s)) {
            s = 0.0f;
        }

        out_l[i] = s;
        out_r[i] = s;

        core->phase += core->phase_inc;
        if (core->phase >= 1.0) {
            core->phase -= floor(core->phase);
        }
    }
}
