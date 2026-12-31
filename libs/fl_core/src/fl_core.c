/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_polyblep.h"
#include "fl_v2/fl_simd.h"
#include "fl_v2/fl_spsc.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FL_V2_VERSION_STR     "2.0.0-sprint0.1"
#define FL_V2_MIN_SAMPLE_RATE 8000.0
#define FL_V2_MAX_SAMPLE_RATE 384000.0

struct fl_core {
    double                sample_rate;
    uint32_t              max_block_frames;
    fl_hal_host_t         hal;

    /* Control-thread -> Audio-thread lock-free SPSC queue. */
    fl_spsc_event_queue_t event_q;

    /* Bit-packed IEEE-754 float shadow mirror for wait-free control reads. */
    FL_ATOMIC(uint32_t)   shadow_params[FL_PARAM_COUNT];

    /* Audio-thread-owned state (only mutated inside fl_core_process). */
    float                 rt_params[FL_PARAM_COUNT];
    fl_polyblep_osc_t     osc;
    float                 current_amp;
    float                 target_amp;
    float                 velocity_amp;
    uint8_t               active_note;
    uint8_t               note_active;
};

static uint32_t fl_float_to_bits(float v)
{
    uint32_t bits = 0u;
    memcpy(&bits, &v, sizeof(bits));
    return bits;
}

static float fl_bits_to_float(uint32_t bits)
{
    float v = 0.0f;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

static void fl_core_update_osc_pitch(fl_core_t *core)
{
    double detune_semitones = (double)core->rt_params[FL_PARAM_OSC_DETUNE_CENTS] / 100.0;
    double midi_pitch = (double)core->active_note + detune_semitones;
    double freq_hz = 440.0 * pow(2.0, (midi_pitch - 69.0) / 12.0);
    fl_polyblep_set_freq(&core->osc, freq_hz);
}

static void fl_core_apply_rt_param(fl_core_t *core, fl_param_id_t id, float raw_value)
{
    float value = fl_param_sanitize(id, raw_value);
    if ((int)id < 0 || id >= FL_PARAM_COUNT) {
        return;
    }
    core->rt_params[id] = value;

    switch (id) {
    case FL_PARAM_OSC_DETUNE_CENTS:
        fl_core_update_osc_pitch(core);
        break;
    case FL_PARAM_OSC_WAVEFORM: {
        int wave_idx = (int)value;
        fl_polyblep_set_wave(&core->osc, (fl_polyblep_wave_t)wave_idx);
        break;
    }
    case FL_PARAM_OSC_PULSE_WIDTH:
        fl_polyblep_set_pulse_width(&core->osc, value);
        break;
    case FL_PARAM_MASTER_GAIN:
    case FL_PARAM_ENV_SMOOTH_MS:
    case FL_PARAM_COUNT:
    default:
        break;
    }
}

static void fl_core_drain_events(fl_core_t *core)
{
    fl_rt_event_t ev;
    while (fl_spsc_pop(&core->event_q, &ev)) {
        switch ((fl_rt_event_type_t)ev.type) {
        case FL_RT_EVENT_PARAM:
            fl_core_apply_rt_param(core, (fl_param_id_t)ev.id, ev.value);
            break;
        case FL_RT_EVENT_NOTE_ON: {
            uint8_t note = (uint8_t)(ev.id & 0x7Fu);
            float vel_amp = ev.value;
            if (!isfinite(vel_amp) || vel_amp <= 0.0f) {
                if (core->note_active && core->active_note == note) {
                    core->note_active = 0u;
                    core->target_amp = 0.0f;
                }
            } else {
                if (vel_amp > 1.0f) {
                    vel_amp = 1.0f;
                }
                core->active_note = note;
                core->velocity_amp = vel_amp;
                core->target_amp = vel_amp;
                core->note_active = 1u;
                fl_core_update_osc_pitch(core);
            }
            break;
        }
        case FL_RT_EVENT_NOTE_OFF: {
            uint8_t note = (uint8_t)(ev.id & 0x7Fu);
            if (core->note_active && core->active_note == note) {
                core->note_active = 0u;
                core->target_amp = 0.0f;
            }
            break;
        }
        case FL_RT_EVENT_ALL_NOTES_OFF:
            core->note_active = 0u;
            core->target_amp = 0.0f;
            break;
        case FL_RT_EVENT_NONE:
        default:
            break;
        }
    }
}

const char *fl_core_version_string(void)
{
    return FL_V2_VERSION_STR;
}

fl_core_config_t fl_core_default_config(double sample_rate, uint32_t max_block_frames)
{
    fl_core_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.sample_rate = sample_rate;
    cfg.max_block_frames = max_block_frames;
    cfg.hal.abi_version = FL_HAL_ABI_VERSION;
    return cfg;
}

fl_core_t *fl_core_create(const fl_core_config_t *config)
{
    fl_core_t *core;
    double sr = 48000.0;
    uint32_t max_frames = 512u;
    uint32_t i;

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
    } else {
        core->hal.abi_version = FL_HAL_ABI_VERSION;
    }

    fl_spsc_init(&core->event_q);
    fl_polyblep_init(&core->osc, sr);

    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)i);
        float def = (desc != NULL) ? desc->default_val : 0.0f;
        FL_ATOMIC_INIT(&core->shadow_params[i], fl_float_to_bits(def));
        core->rt_params[i] = def;
    }

    core->active_note = 60u;
    core->note_active = 0u;
    core->current_amp = 0.0f;
    core->target_amp = 0.0f;
    core->velocity_amp = 0.0f;
    fl_core_update_osc_pitch(core);
    fl_polyblep_set_wave(&core->osc, (fl_polyblep_wave_t)(int)core->rt_params[FL_PARAM_OSC_WAVEFORM]);
    fl_polyblep_set_pulse_width(&core->osc, core->rt_params[FL_PARAM_OSC_PULSE_WIDTH]);

    if (core->hal.log.log_msg != NULL) {
        void *log_ctx = (core->hal.log.ctx != NULL) ? core->hal.log.ctx : core->hal.ctx;
        core->hal.log.log_msg(log_ctx, (int)FL_LOG_INFO, "fl_core_create: initialized instance");
    }

    return core;
}

void fl_core_destroy(fl_core_t *core)
{
    free(core);
}

void fl_core_set_param(fl_core_t *core, fl_param_id_t id, float value)
{
    float sanitized;
    fl_rt_event_t ev;

    if (core == NULL || (int)id < 0 || id >= FL_PARAM_COUNT) {
        return;
    }
    sanitized = fl_param_sanitize(id, value);
    FL_ATOMIC_STORE(&core->shadow_params[id], fl_float_to_bits(sanitized), FL_MO_RELEASE);

    ev.type = (uint32_t)FL_RT_EVENT_PARAM;
    ev.sample_offset = 0u;
    ev.id = (uint32_t)id;
    ev.value = sanitized;
    (void)fl_spsc_push(&core->event_q, &ev);
}

float fl_core_get_param(const fl_core_t *core, fl_param_id_t id)
{
    uint32_t bits;
    if (core == NULL || (int)id < 0 || id >= FL_PARAM_COUNT) {
        return 0.0f;
    }
    bits = FL_ATOMIC_LOAD(&((fl_core_t *)core)->shadow_params[id], FL_MO_ACQUIRE);
    return fl_bits_to_float(bits);
}

void fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity)
{
    fl_rt_event_t ev;
    if (core == NULL) {
        return;
    }
    if (velocity == 0u) {
        fl_core_note_off(core, note);
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_NOTE_ON;
    ev.sample_offset = 0u;
    ev.id = (uint32_t)(note & 0x7Fu);
    ev.value = (float)velocity / 127.0f;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_note_off(fl_core_t *core, uint8_t note)
{
    fl_rt_event_t ev;
    if (core == NULL) {
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_NOTE_OFF;
    ev.sample_offset = 0u;
    ev.id = (uint32_t)(note & 0x7Fu);
    ev.value = 0.0f;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_all_notes_off(fl_core_t *core)
{
    fl_rt_event_t ev;
    if (core == NULL) {
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_ALL_NOTES_OFF;
    ev.sample_offset = 0u;
    ev.id = 0u;
    ev.value = 0.0f;
    (void)fl_spsc_push(&core->event_q, &ev);
}

uint64_t fl_core_get_dropped_events(const fl_core_t *core)
{
    if (core == NULL) {
        return 0u;
    }
    return fl_spsc_dropped_count(&((fl_core_t *)core)->event_q);
}

void fl_core_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames)
{
    fl_audio_ftz_state_t ftz;
    uint32_t i;
    float master_gain;
    float smooth_ms;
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

    ftz = fl_audio_ftz_enter();
    fl_core_drain_events(core);

    master_gain = fl_param_sanitize(FL_PARAM_MASTER_GAIN, core->rt_params[FL_PARAM_MASTER_GAIN]);
    smooth_ms = fl_param_sanitize(FL_PARAM_ENV_SMOOTH_MS, core->rt_params[FL_PARAM_ENV_SMOOTH_MS]);
    amp_coeff = (float)(1.0 - exp(-1.0 / (core->sample_rate * ((double)smooth_ms * 0.001))));

    for (i = 0u; i < frames; ++i) {
        float s;
        core->current_amp += (core->target_amp - core->current_amp) * amp_coeff;
        if (fabsf(core->current_amp) < 1.0e-7f && core->target_amp == 0.0f) {
            core->current_amp = 0.0f;
        }

        s = fl_polyblep_next(&core->osc) * core->current_amp * master_gain;
        if (!isfinite(s)) {
            s = 0.0f;
        }

        out_l[i] = s;
        out_r[i] = s;
    }

    fl_audio_ftz_leave(ftz);
}
