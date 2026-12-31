/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_voice_mgr.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define FL_HALF_PI_HALF  0.78539816339744830962 /* pi / 4 */
#define FL_STEAL_TAIL_MS 3.0f

static size_t fl_align16_sz(size_t sz)
{
    size_t out = (sz + 15u) & ~((size_t)15u);
    return (out < 16u) ? 16u : out;
}

static uint8_t *fl_vm_voice_state(fl_voice_mgr_t *mgr, uint32_t vi)
{
    return mgr->voice_slab + ((size_t)vi * mgr->voice_stride);
}

static float fl_vm_clampf(float x, float lo, float hi)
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

static void fl_vm_fill_macros(const fl_voice_mgr_t *mgr, fl_engine_render_ctx_t *ctx)
{
    uint32_t m;
    for (m = 0u; m < FL_ENGINE_MACRO_COUNT; ++m) {
        ctx->macro[m] = mgr->params[(uint32_t)FL_PARAM_MACRO_0 + m];
    }
}

static void fl_vm_sync_envelopes(fl_voice_mgr_t *mgr)
{
    fl_env_dadsr_params_t p;
    uint32_t i;

    p.delay_ms = mgr->params[FL_PARAM_ENV_DELAY_MS];
    p.attack_ms = mgr->params[FL_PARAM_ENV_ATTACK_MS];
    p.decay_ms = mgr->params[FL_PARAM_ENV_DECAY_MS];
    p.sustain = mgr->params[FL_PARAM_ENV_SUSTAIN];
    p.release_ms = mgr->params[FL_PARAM_ENV_RELEASE_MS];

    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_env_dadsr_set_params(&mgr->voices[i].env_amp, &p);
        fl_env_dadsr_set_params(&mgr->voices[i].env_mod, &p);
    }
}

static void fl_vm_sync_lfos(fl_voice_mgr_t *mgr)
{
    uint32_t i;
    double r1 = (double)mgr->params[FL_PARAM_LFO1_RATE_HZ];
    double r2 = (double)mgr->params[FL_PARAM_LFO2_RATE_HZ];
    fl_lfo_shape_t s1 = (fl_lfo_shape_t)(int)mgr->params[FL_PARAM_LFO1_SHAPE];
    fl_lfo_shape_t s2 = (fl_lfo_shape_t)(int)mgr->params[FL_PARAM_LFO2_SHAPE];

    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_lfo_set_rate(&mgr->voices[i].lfo1, r1);
        fl_lfo_set_shape(&mgr->voices[i].lfo1, s1);
        fl_lfo_set_rate(&mgr->voices[i].lfo2, r2);
        fl_lfo_set_shape(&mgr->voices[i].lfo2, s2);
    }
}

static void fl_vm_switch_engine_rt(fl_voice_mgr_t *mgr, uint32_t new_idx)
{
    uint32_t i;
    const void *shared;
    if (new_idx >= mgr->engine_count || new_idx == mgr->active_engine_idx) {
        return;
    }

    mgr->active_engine_idx = new_idx;
    mgr->engine = mgr->engines[new_idx];
    shared = mgr->engine_shared[new_idx];

    memset(mgr->voice_slab, 0, FL_MAX_VOICES * mgr->voice_stride);
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_voice_t *v = &mgr->voices[i];
        v->state = FL_VOICE_IDLE;
        v->steal_rem = 0u;
        v->last_out_l = 0.0f;
        v->last_out_r = 0.0f;
        v->env_amp.stage = FL_ENV_IDLE;
        v->env_amp.level = 0.0f;
        v->env_mod.stage = FL_ENV_IDLE;
        v->env_mod.level = 0.0f;
        if (mgr->engine->voice_init != NULL) {
            mgr->engine->voice_init(fl_vm_voice_state(mgr, i), shared, mgr->sample_rate);
        }
    }
    mgr->active_count = 0u;
}

int fl_voice_mgr_init(fl_voice_mgr_t *mgr, double sample_rate,
                      const fl_engine_vtable_t *const *engines,
                      uint32_t engine_count)
{
    const fl_engine_vtable_t *default_list[1];
    const fl_engine_vtable_t *const *src_list = engines;
    uint32_t src_count = engine_count;
    size_t max_voice_sz = 16u;
    size_t raw_bytes;
    uintptr_t addr;
    uintptr_t aligned;
    uint32_t i;
    uint32_t n;

    if (mgr == NULL) {
        return 0;
    }

    memset(mgr, 0, sizeof(*mgr));
    mgr->sample_rate = (isfinite(sample_rate) && sample_rate > 0.0) ? sample_rate : 48000.0;

    if (src_list == NULL || src_count == 0u) {
        default_list[0] = fl_engine_polyblep_vtable();
        src_list = default_list;
        src_count = 1u;
    }
    if (src_count > FL_MAX_ENGINES) {
        src_count = FL_MAX_ENGINES;
    }

    for (i = 0u; i < src_count; ++i) {
        const fl_engine_vtable_t *vt = src_list[i];
        if (vt == NULL || vt->abi_version != FL_ENGINE_ABI_VERSION) {
            continue;
        }
        mgr->engines[mgr->engine_count] = vt;
        if (vt->voice_state_size > max_voice_sz) {
            max_voice_sz = vt->voice_state_size;
        }
        if (vt->shared_state_size > 0u) {
            void *sh = calloc(1u, vt->shared_state_size);
            if (sh == NULL) {
                fl_voice_mgr_destroy(mgr);
                return 0;
            }
            if (vt->shared_init != NULL) {
                vt->shared_init(sh, mgr->sample_rate);
            }
            mgr->engine_shared[mgr->engine_count] = sh;
        }
        mgr->engine_count++;
    }

    if (mgr->engine_count == 0u) {
        mgr->engines[0] = fl_engine_polyblep_vtable();
        mgr->engine_count = 1u;
        max_voice_sz = mgr->engines[0]->voice_state_size;
    }

    mgr->voice_stride = fl_align16_sz(max_voice_sz);
    raw_bytes = FL_MAX_VOICES * mgr->voice_stride + 16u;
    mgr->voice_slab_raw = (uint8_t *)calloc(1u, raw_bytes);
    if (mgr->voice_slab_raw == NULL) {
        fl_voice_mgr_destroy(mgr);
        return 0;
    }
    addr = (uintptr_t)mgr->voice_slab_raw;
    aligned = (addr + 15u) & ~((uintptr_t)15u);
    mgr->voice_slab = (uint8_t *)aligned;

    mgr->active_engine_idx = 0u;
    mgr->engine = mgr->engines[0];
    fl_smat_init(&mgr->smat);
    fl_tuning_init_12tet(&mgr->tuning, 440.0f);

    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)i);
        mgr->params[i] = (desc != NULL) ? desc->default_val : 0.0f;
    }

    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_voice_t *v = &mgr->voices[i];
        fl_env_dadsr_init(&v->env_amp, mgr->sample_rate);
        fl_env_dadsr_init(&v->env_mod, mgr->sample_rate);
        fl_env_mseg_init(&v->mseg, mgr->sample_rate);
        fl_lfo_init(&v->lfo1, mgr->sample_rate, 0xA341316Cu + i * 0x9E3779B9u);
        fl_lfo_init(&v->lfo2, mgr->sample_rate, 0xC8013EA4u + i * 0x7F4A7C15u);
        if (mgr->engine->voice_init != NULL) {
            mgr->engine->voice_init(fl_vm_voice_state(mgr, i), mgr->engine_shared[0], mgr->sample_rate);
        }
        v->current_midi = 60.0f;
        v->target_midi = 60.0f;
        v->state = FL_VOICE_IDLE;
    }

    mgr->mseg_node_count = mgr->voices[0].mseg.node_count;
    for (n = 0u; n < mgr->mseg_node_count && n < FL_MSEG_MAX_NODES; ++n) {
        mgr->mseg_template[n] = mgr->voices[0].mseg.nodes[n];
    }

    fl_vm_sync_envelopes(mgr);
    fl_vm_sync_lfos(mgr);
    return 1;
}

void fl_voice_mgr_destroy(fl_voice_mgr_t *mgr)
{
    uint32_t i;
    if (mgr == NULL) {
        return;
    }
    for (i = 0u; i < FL_MAX_ENGINES; ++i) {
        free(mgr->engine_shared[i]);
        mgr->engine_shared[i] = NULL;
    }
    free(mgr->voice_slab_raw);
    mgr->voice_slab_raw = NULL;
    mgr->voice_slab = NULL;
    mgr->engine_count = 0u;
    mgr->engine = NULL;
}

void fl_voice_mgr_set_param(fl_voice_mgr_t *mgr, fl_param_id_t id, float value)
{
    if (mgr == NULL || (int)id < 0 || id >= FL_PARAM_COUNT) {
        return;
    }
    mgr->params[id] = fl_param_sanitize(id, value);

    switch (id) {
    case FL_PARAM_ENGINE_ID: {
        uint32_t idx = (uint32_t)mgr->params[id];
        if (idx >= mgr->engine_count) {
            idx = (mgr->engine_count > 0u) ? (mgr->engine_count - 1u) : 0u;
        }
        fl_vm_switch_engine_rt(mgr, idx);
        break;
    }
    case FL_PARAM_ENV_DELAY_MS:
    case FL_PARAM_ENV_ATTACK_MS:
    case FL_PARAM_ENV_DECAY_MS:
    case FL_PARAM_ENV_SUSTAIN:
    case FL_PARAM_ENV_RELEASE_MS:
        fl_vm_sync_envelopes(mgr);
        break;
    case FL_PARAM_LFO1_RATE_HZ:
    case FL_PARAM_LFO1_SHAPE:
    case FL_PARAM_LFO2_RATE_HZ:
    case FL_PARAM_LFO2_SHAPE:
        fl_vm_sync_lfos(mgr);
        break;
    default:
        break;
    }
}

void fl_voice_mgr_set_smat_slot(fl_voice_mgr_t *mgr, uint32_t slot,
                                fl_mod_src_t src, fl_mod_dst_t dst,
                                fl_mod_src_t via_src, float amount)
{
    if (mgr == NULL) {
        return;
    }
    (void)fl_smat_set_slot(&mgr->smat, slot, src, dst, via_src, amount);
}

void fl_voice_mgr_set_mseg_node(fl_voice_mgr_t *mgr, uint32_t idx, const fl_mseg_node_t *node)
{
    uint32_t i;
    if (mgr == NULL || node == NULL || idx >= FL_MSEG_MAX_NODES) {
        return;
    }
    mgr->mseg_template[idx] = *node;
    if (idx + 1u > mgr->mseg_node_count) {
        mgr->mseg_node_count = idx + 1u;
    }
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_env_mseg_set_count(&mgr->voices[i].mseg, mgr->mseg_node_count);
        fl_env_mseg_set_node(&mgr->voices[i].mseg, idx, node);
    }
}

static uint32_t fl_vm_alloc_voice(fl_voice_mgr_t *mgr)
{
    uint32_t i;
    uint32_t victim_rel = FL_MAX_VOICES;
    uint64_t oldest_rel_age = UINT64_MAX;
    uint32_t victim_act = 0u;
    float quietest_lvl = 100.0f;
    uint64_t oldest_act_age = UINT64_MAX;

    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        if (mgr->voices[i].state == FL_VOICE_IDLE) {
            return i;
        }
    }

    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_voice_t *v = &mgr->voices[i];
        if (v->state == FL_VOICE_RELEASING) {
            if (v->age < oldest_rel_age) {
                oldest_rel_age = v->age;
                victim_rel = i;
            }
        } else {
            if (v->env_amp.level < quietest_lvl ||
                (fabsf(v->env_amp.level - quietest_lvl) < 1.0e-4f && v->age < oldest_act_age)) {
                quietest_lvl = v->env_amp.level;
                oldest_act_age = v->age;
                victim_act = i;
            }
        }
    }

    return (victim_rel < FL_MAX_VOICES) ? victim_rel : victim_act;
}

void fl_voice_mgr_note_on(fl_voice_mgr_t *mgr, uint8_t channel, uint8_t note, float velocity_01)
{
    uint32_t idx;
    fl_voice_t *v;
    fl_mpe_channel_t *ch;
    fl_engine_render_ctx_t rctx;
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    uint8_t n = (uint8_t)(note & 0x7Fu);
    float vel = fl_vm_clampf(velocity_01, 0.0f, 1.0f);

    if (mgr == NULL || mgr->engine == NULL) {
        return;
    }
    if (vel <= 0.0f) {
        fl_voice_mgr_note_off(mgr, ch_idx, n);
        return;
    }

    idx = fl_vm_alloc_voice(mgr);
    v = &mgr->voices[idx];
    ch = &mgr->channels[ch_idx];

    if (v->state != FL_VOICE_IDLE) {
        uint32_t tail_len = (uint32_t)(mgr->sample_rate * ((double)FL_STEAL_TAIL_MS * 0.001));
        if (tail_len < 16u) {
            tail_len = 16u;
        }
        v->steal_tail_l = v->last_out_l;
        v->steal_tail_r = v->last_out_r;
        v->steal_decay_l = v->steal_tail_l / (float)tail_len;
        v->steal_decay_r = v->steal_tail_r / (float)tail_len;
        v->steal_rem = tail_len;
        v->env_amp.level = 0.0f;
        v->env_mod.level = 0.0f;
    } else {
        v->steal_rem = 0u;
        v->steal_tail_l = 0.0f;
        v->steal_tail_r = 0.0f;
    }

    v->channel = ch_idx;
    v->note = n;
    v->velocity = vel;
    v->bend_semitones = ch->bend_semitones;
    v->pressure = ch->pressure;
    v->slide = ch->slide;
    v->mod_wheel = ch->mod_wheel;
    v->target_midi = (float)n;
    if (mgr->has_last_note && mgr->params[FL_PARAM_PORTAMENTO_MS] > 0.0f) {
        v->current_midi = mgr->last_note_midi;
    } else {
        v->current_midi = (float)n;
    }
    mgr->last_note_midi = (float)n;
    mgr->has_last_note = 1u;

    v->age = ++mgr->note_counter;
    v->state = FL_VOICE_ACTIVE;
    v->pan = 0.0f;

    memset(&rctx, 0, sizeof(rctx));
    rctx.freq_hz = fl_tuning_midi_to_hz(&mgr->tuning, v->current_midi);
    rctx.detune_cents = mgr->params[FL_PARAM_OSC_DETUNE_CENTS];
    rctx.waveform = mgr->params[FL_PARAM_OSC_WAVEFORM];
    rctx.pulse_width = mgr->params[FL_PARAM_OSC_PULSE_WIDTH];
    rctx.mod_timbre = v->slide;
    rctx.aftertouch = v->pressure;
    rctx.velocity = vel;
    rctx.sample_rate = mgr->sample_rate;
    rctx.voice_index = idx;
    rctx.active_voices = mgr->active_count + 1u;
    rctx.note = n;
    rctx.gate = 1u;
    fl_vm_fill_macros(mgr, &rctx);

    if (mgr->engine->voice_note_on != NULL) {
        mgr->engine->voice_note_on(fl_vm_voice_state(mgr, idx),
                                   mgr->engine_shared[mgr->active_engine_idx],
                                   &rctx, (uint32_t)v->age);
    }
    fl_env_dadsr_gate_on(&v->env_amp);
    fl_env_dadsr_gate_on(&v->env_mod);
    fl_env_mseg_gate_on(&v->mseg);
}

void fl_voice_mgr_note_off(fl_voice_mgr_t *mgr, uint8_t channel, uint8_t note)
{
    uint32_t i;
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    uint8_t n = (uint8_t)(note & 0x7Fu);

    if (mgr == NULL) {
        return;
    }
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_voice_t *v = &mgr->voices[i];
        if (v->state == FL_VOICE_ACTIVE && v->channel == ch_idx && v->note == n) {
            v->state = FL_VOICE_RELEASING;
            fl_env_dadsr_gate_off(&v->env_amp);
            fl_env_dadsr_gate_off(&v->env_mod);
            fl_env_mseg_gate_off(&v->mseg);
        }
    }
}

void fl_voice_mgr_all_notes_off(fl_voice_mgr_t *mgr)
{
    uint32_t i;
    if (mgr == NULL) {
        return;
    }
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_voice_t *v = &mgr->voices[i];
        if (v->state == FL_VOICE_ACTIVE) {
            v->state = FL_VOICE_RELEASING;
            fl_env_dadsr_gate_off(&v->env_amp);
            fl_env_dadsr_gate_off(&v->env_mod);
            fl_env_mseg_gate_off(&v->mseg);
        }
    }
}

void fl_voice_mgr_mpe_pitch(fl_voice_mgr_t *mgr, uint8_t channel, float semitones)
{
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    float range;
    float clamped;
    uint32_t i;
    if (mgr == NULL || !isfinite(semitones)) {
        return;
    }
    range = mgr->params[FL_PARAM_MPE_PITCH_RANGE];
    clamped = fl_vm_clampf(semitones, -range, range);
    mgr->channels[ch_idx].bend_semitones = clamped;
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        if (mgr->voices[i].state != FL_VOICE_IDLE && mgr->voices[i].channel == ch_idx) {
            mgr->voices[i].bend_semitones = clamped;
        }
    }
}

void fl_voice_mgr_mpe_pressure(fl_voice_mgr_t *mgr, uint8_t channel, float pressure_01)
{
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    float clamped = fl_vm_clampf(pressure_01, 0.0f, 1.0f);
    uint32_t i;
    if (mgr == NULL) {
        return;
    }
    mgr->channels[ch_idx].pressure = clamped;
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        if (mgr->voices[i].state != FL_VOICE_IDLE && mgr->voices[i].channel == ch_idx) {
            mgr->voices[i].pressure = clamped;
        }
    }
}

void fl_voice_mgr_mpe_slide(fl_voice_mgr_t *mgr, uint8_t channel, float slide_01)
{
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    float clamped = fl_vm_clampf(slide_01, 0.0f, 1.0f);
    uint32_t i;
    if (mgr == NULL) {
        return;
    }
    mgr->channels[ch_idx].slide = clamped;
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        if (mgr->voices[i].state != FL_VOICE_IDLE && mgr->voices[i].channel == ch_idx) {
            mgr->voices[i].slide = clamped;
        }
    }
}

void fl_voice_mgr_mod_wheel(fl_voice_mgr_t *mgr, uint8_t channel, float mod_01)
{
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    float clamped = fl_vm_clampf(mod_01, 0.0f, 1.0f);
    uint32_t i;
    if (mgr == NULL) {
        return;
    }
    mgr->channels[ch_idx].mod_wheel = clamped;
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        if (mgr->voices[i].state != FL_VOICE_IDLE && mgr->voices[i].channel == ch_idx) {
            mgr->voices[i].mod_wheel = clamped;
        }
    }
}

uint32_t fl_voice_mgr_active_count(const fl_voice_mgr_t *mgr)
{
    return (mgr != NULL) ? mgr->active_count : 0u;
}

void fl_voice_mgr_render(fl_voice_mgr_t *mgr, float *out_l, float *out_r, uint32_t frames)
{
    uint32_t pos = 0u;
    float master_gain;
    float porta_ms;
    float porta_coeff;
    const void *shared;
    uint32_t i;
    uint32_t active = 0u;
    uint32_t cur_active = 0u;

    if (mgr == NULL || mgr->engine == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        if (mgr->voices[i].state != FL_VOICE_IDLE) {
            cur_active++;
        }
    }
    if (cur_active == 0u) {
        cur_active = 1u;
    }

    shared = mgr->engine_shared[mgr->active_engine_idx];
    master_gain = fl_param_sanitize(FL_PARAM_MASTER_GAIN, mgr->params[FL_PARAM_MASTER_GAIN]);
    porta_ms = mgr->params[FL_PARAM_PORTAMENTO_MS];
    porta_coeff = (porta_ms > 0.0f)
        ? (float)(1.0 - exp(-1.0 / (mgr->sample_rate * ((double)porta_ms * 0.001))))
        : 1.0f;

    while (pos < frames) {
        uint32_t chunk = frames - pos;
        float mix_l[FL_VOICE_SUBBLOCK];
        float mix_r[FL_VOICE_SUBBLOCK];
        uint32_t s;
        uint32_t vi;

        if (chunk > FL_VOICE_SUBBLOCK) {
            chunk = FL_VOICE_SUBBLOCK;
        }
        memset(mix_l, 0, chunk * sizeof(float));
        memset(mix_r, 0, chunk * sizeof(float));

        for (vi = 0u; vi < FL_MAX_VOICES; ++vi) {
            fl_voice_t *v = &mgr->voices[vi];
            float v_l[FL_VOICE_SUBBLOCK];
            float v_r[FL_VOICE_SUBBLOCK];
            float amp_env[FL_VOICE_SUBBLOCK];
            float srcs[FL_MOD_SRC_COUNT];
            float dsts[FL_MOD_DST_COUNT];
            fl_engine_render_ctx_t rctx;
            float lfo1_val = 0.0f;
            float lfo2_val = 0.0f;
            float env_mod_val = 0.0f;
            float mseg_val = 0.0f;
            float pitch_midi;
            float pan;
            float theta;
            float gain_l;
            float gain_r;
            float amp_mod;

            if (v->state == FL_VOICE_IDLE && v->steal_rem == 0u) {
                continue;
            }
            if (v->state == FL_VOICE_IDLE) {
                continue;
            }

            for (s = 0u; s < chunk; ++s) {
                amp_env[s] = fl_env_dadsr_next(&v->env_amp);
                env_mod_val = fl_env_dadsr_next(&v->env_mod);
                mseg_val = fl_env_mseg_next(&v->mseg);
                lfo1_val = fl_lfo_next(&v->lfo1);
                lfo2_val = fl_lfo_next(&v->lfo2);
                v->current_midi += (v->target_midi - v->current_midi) * porta_coeff;
            }

            srcs[FL_MOD_SRC_NONE] = 0.0f;
            srcs[FL_MOD_SRC_ENV_AMP] = amp_env[chunk - 1u];
            srcs[FL_MOD_SRC_ENV_MOD] = env_mod_val;
            srcs[FL_MOD_SRC_MSEG] = mseg_val;
            srcs[FL_MOD_SRC_LFO1] = lfo1_val;
            srcs[FL_MOD_SRC_LFO2] = lfo2_val;
            srcs[FL_MOD_SRC_VELOCITY] = v->velocity;
            srcs[FL_MOD_SRC_MPE_PRESSURE] = v->pressure;
            srcs[FL_MOD_SRC_MPE_SLIDE] = v->slide;
            srcs[FL_MOD_SRC_MPE_PITCH] = v->bend_semitones / mgr->params[FL_PARAM_MPE_PITCH_RANGE];
            srcs[FL_MOD_SRC_KEYTRACK] = ((float)v->note - 60.0f) / 60.0f;
            srcs[FL_MOD_SRC_MOD_WHEEL] = v->mod_wheel;
            fl_smat_eval(&mgr->smat, srcs, dsts);

            if (dsts[FL_MOD_DST_LFO1_RATE] != 0.0f) {
                double mod_rate = (double)mgr->params[FL_PARAM_LFO1_RATE_HZ] *
                                  pow(2.0, (double)dsts[FL_MOD_DST_LFO1_RATE] * 2.0);
                fl_lfo_set_rate(&v->lfo1, mod_rate);
            }

            memset(&rctx, 0, sizeof(rctx));
            pitch_midi = v->current_midi + v->bend_semitones + dsts[FL_MOD_DST_PITCH_SEMITONES] * 12.0f;
            rctx.freq_hz = fl_tuning_midi_to_hz(&mgr->tuning, pitch_midi);
            rctx.detune_cents = mgr->params[FL_PARAM_OSC_DETUNE_CENTS] + dsts[FL_MOD_DST_DETUNE_CENTS] * 100.0f;
            rctx.waveform = mgr->params[FL_PARAM_OSC_WAVEFORM];
            rctx.pulse_width = fl_vm_clampf(mgr->params[FL_PARAM_OSC_PULSE_WIDTH] + dsts[FL_MOD_DST_PULSE_WIDTH] * 0.4f, 0.05f, 0.95f);
            rctx.mod_cutoff = env_mod_val * 0.5f;
            rctx.mod_timbre = fl_vm_clampf(v->slide, 0.0f, 1.0f);
            rctx.aftertouch = fl_vm_clampf(v->pressure, 0.0f, 1.0f);
            rctx.velocity = v->velocity;
            rctx.sample_rate = mgr->sample_rate;
            rctx.voice_index = vi;
            rctx.active_voices = cur_active;
            rctx.note = v->note;
            rctx.gate = (v->state == FL_VOICE_ACTIVE) ? 1u : 0u;
            fl_vm_fill_macros(mgr, &rctx);

            memset(v_l, 0, chunk * sizeof(float));
            memset(v_r, 0, chunk * sizeof(float));
            if (mgr->engine->voice_render != NULL) {
                mgr->engine->voice_render(fl_vm_voice_state(mgr, vi), shared, &rctx, v_l, v_r, chunk);
            }

            pan = fl_vm_clampf(v->pan + dsts[FL_MOD_DST_PAN], -1.0f, 1.0f);
            theta = (float)FL_HALF_PI_HALF * (pan + 1.0f);
            gain_l = cosf(theta);
            gain_r = sinf(theta);
            amp_mod = fl_vm_clampf(1.0f + dsts[FL_MOD_DST_AMP_GAIN], 0.0f, 2.0f);

            for (s = 0u; s < chunk; ++s) {
                float g = amp_env[s] * v->velocity * amp_mod * master_gain;
                float sl = v_l[s] * g * gain_l;
                float sr_val = v_r[s] * g * gain_r;
                if (v->steal_rem > 0u) {
                    sl += v->steal_tail_l;
                    sr_val += v->steal_tail_r;
                    v->steal_tail_l -= v->steal_decay_l;
                    v->steal_tail_r -= v->steal_decay_r;
                    v->steal_rem--;
                }
                if (!isfinite(sl)) { sl = 0.0f; }
                if (!isfinite(sr_val)) { sr_val = 0.0f; }
                v->last_out_l = sl;
                v->last_out_r = sr_val;
                mix_l[s] += sl;
                mix_r[s] += sr_val;
            }

            if (!fl_env_dadsr_is_active(&v->env_amp)) {
                v->state = FL_VOICE_IDLE;
                v->last_out_l = 0.0f;
                v->last_out_r = 0.0f;
            }
        }

        for (s = 0u; s < chunk; ++s) {
            out_l[pos + s] = isfinite(mix_l[s]) ? mix_l[s] : 0.0f;
            out_r[pos + s] = isfinite(mix_r[s]) ? mix_r[s] : 0.0f;
        }
        pos += chunk;
    }

    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        if (mgr->voices[i].state != FL_VOICE_IDLE) {
            active++;
        }
    }
    mgr->active_count = active;
}
