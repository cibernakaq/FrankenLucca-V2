/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_voice_mgr.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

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

static uint8_t *fl_vm_voice_state_b(fl_voice_mgr_t *mgr, uint32_t vi)
{
    return mgr->voice_slab_b + ((size_t)vi * mgr->voice_stride);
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

static float fl_vm_hash_bipolar(uint32_t seed)
{
    uint32_t h = seed * 0x27D4EB2Du;
    h ^= h >> 15;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    return ((float)(h & 0x00FFFFFFu) / 8388607.5f) - 1.0f;
}

static void fl_vm_sync_active_mirror(fl_voice_mgr_t *mgr)
{
    const fl_track_cfg_t *t = &mgr->tracks[mgr->active_track];
    memcpy(mgr->params, t->params, sizeof(mgr->params));
    mgr->smat = t->smat;
    mgr->active_engine_idx = t->active_engine_idx;
    if (mgr->active_engine_idx < mgr->engine_count) {
        mgr->engine = mgr->engines[mgr->active_engine_idx];
    }
}

static void fl_vm_fill_macros(const float params[FL_PARAM_COUNT], fl_engine_render_ctx_t *ctx)
{
    uint32_t m;
    for (m = 0u; m < FL_ENGINE_MACRO_COUNT; ++m) {
        ctx->macro[m] = params[(uint32_t)FL_PARAM_MACRO_0 + m];
    }
}

static void fl_vm_sync_voice_env(fl_voice_t *v, const float params[FL_PARAM_COUNT])
{
    fl_env_dadsr_params_t p;
    p.delay_ms = params[FL_PARAM_ENV_DELAY_MS];
    p.attack_ms = params[FL_PARAM_ENV_ATTACK_MS];
    p.decay_ms = params[FL_PARAM_ENV_DECAY_MS];
    p.sustain = params[FL_PARAM_ENV_SUSTAIN];
    p.release_ms = params[FL_PARAM_ENV_RELEASE_MS];
    fl_env_dadsr_set_params(&v->env_amp, &p);
    fl_env_dadsr_set_params(&v->env_mod, &p);
}

static void fl_vm_sync_voice_lfo(fl_voice_t *v, const float params[FL_PARAM_COUNT])
{
    fl_lfo_set_rate(&v->lfo1, (double)params[FL_PARAM_LFO1_RATE_HZ]);
    fl_lfo_set_shape(&v->lfo1, (fl_lfo_shape_t)(int)params[FL_PARAM_LFO1_SHAPE]);
    fl_lfo_set_rate(&v->lfo2, (double)params[FL_PARAM_LFO2_RATE_HZ]);
    fl_lfo_set_shape(&v->lfo2, (fl_lfo_shape_t)(int)params[FL_PARAM_LFO2_SHAPE]);
}

static void fl_vm_sync_voice_adv(fl_voice_t *v, const fl_track_cfg_t *trk)
{
    fl_lfo_set_advanced(&v->lfo1, trk->lfo_delay_ms[0], trk->lfo_fade_ms[0],
                        trk->lfo_phase_off[0], trk->lfo_one_shot[0], trk->lfo_sh_slew_ms[0]);
    fl_lfo_set_advanced(&v->lfo2, trk->lfo_delay_ms[1], trk->lfo_fade_ms[1],
                        trk->lfo_phase_off[1], trk->lfo_one_shot[1], trk->lfo_sh_slew_ms[1]);
    fl_slope_gen_set_mode(&v->slope_gen, (fl_slope_mode_t)trk->slope_mode);
    fl_slope_gen_set_params(&v->slope_gen, trk->slope_rate_hz, trk->slope_shape,
                            trk->slope_curve, trk->slope_smooth, trk->slope_shift);
}

static void fl_vm_sync_track_voices(fl_voice_mgr_t *mgr, uint32_t track_idx, int env_chg, int lfo_chg)
{
    uint32_t i;
    const float *params = mgr->tracks[track_idx].params;
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_voice_t *v = &mgr->voices[i];
        if (v->track_idx != (uint8_t)track_idx && v->state != FL_VOICE_IDLE) {
            continue;
        }
        if (env_chg) { fl_vm_sync_voice_env(v, params); }
        if (lfo_chg) { fl_vm_sync_voice_lfo(v, params); }
    }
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
    uintptr_t addr, aligned;
    uint32_t i, t, n;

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
    mgr->voice_slab_b_raw = (uint8_t *)calloc(1u, raw_bytes);
    if (mgr->voice_slab_raw == NULL || mgr->voice_slab_b_raw == NULL) {
        fl_voice_mgr_destroy(mgr);
        return 0;
    }
    addr = (uintptr_t)mgr->voice_slab_raw;
    aligned = (addr + 15u) & ~((uintptr_t)15u);
    mgr->voice_slab = (uint8_t *)aligned;
    addr = (uintptr_t)mgr->voice_slab_b_raw;
    aligned = (addr + 15u) & ~((uintptr_t)15u);
    mgr->voice_slab_b = (uint8_t *)aligned;

    fl_smat_init(&mgr->smat);
    fl_tuning_init_12tet(&mgr->tuning, 440.0f);

    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_track_cfg_t *trk = &mgr->tracks[t];
        trk->enabled = (t == 0u) ? 1u : 0u;
        trk->muted = 0u;
        trk->solo = 0u;
        trk->midi_channel = (uint8_t)t;
        trk->key_lo = 0u;
        trk->key_hi = 127u;
        trk->part_mode = FL_PART_NORMAL;
        trk->volume = (t == 0u) ? 1.0f : 0.85f;
        trk->pan = 0.0f;
        trk->active_engine_idx = 0u;
        trk->engine_b_idx = 0u;
        trk->lfo3_rate_hz = 1.2f;
        trk->lfo3_shape = (uint8_t)FL_LFO_TRI;
        FL_ATOMIC_STORE(&trk->preset_trim_bits, 0x3F800000u, FL_MO_RELAXED); /* 1.0f */
        trk->motion[0].length = 16u;
        trk->motion[0].div_beats = 0.25f;
        trk->motion[0].smooth = 0.25f;
        trk->motion[1].length = 16u;
        trk->motion[1].div_beats = 0.5f;
        trk->motion[1].smooth = 0.35f;
        trk->motion[2].length = 16u;
        trk->motion[2].div_beats = 0.25f;
        trk->motion[2].smooth = 0.20f;
        trk->motion[3].length = 16u;
        trk->motion[3].div_beats = 1.0f;
        trk->motion[3].smooth = 0.45f;
        fl_auto_lane_init(&trk->auto_lane);
        fl_smat_init(&trk->smat);
        fl_deep_parity_init(&trk->deep_parity);
        fl_organic_mod_init(&trk->organic_mod, 0x71DE0001u + t * 0x9E37u);
        for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
            const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)i);
            trk->params[i] = (desc != NULL) ? desc->default_val : 0.0f;
        }
    }
    mgr->active_track = 0u;
    mgr->route_follow = 0u;
    fl_vm_sync_active_mirror(mgr);

    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_voice_t *v = &mgr->voices[i];
        fl_env_dadsr_init(&v->env_amp, mgr->sample_rate);
        fl_env_dadsr_init(&v->env_mod, mgr->sample_rate);
        fl_env_dadsr_init(&v->env_aux, mgr->sample_rate);
        fl_env_mseg_init(&v->mseg, mgr->sample_rate);
        fl_lfo_init(&v->lfo1, mgr->sample_rate, 0xA341316Cu + i * 0x9E3779B9u);
        fl_lfo_init(&v->lfo2, mgr->sample_rate, 0xC8013EA4u + i * 0x7F4A7C15u);
        fl_lfo_init(&v->lfo3, mgr->sample_rate, 0x6D2B79F5u + i * 0x85EBCA6Bu);
        fl_lfo_set_rate(&v->lfo3, 1.2);
        fl_lfo_set_shape(&v->lfo3, FL_LFO_TRI);
        if (mgr->engine->voice_init != NULL) {
            mgr->engine->voice_init(fl_vm_voice_state(mgr, i), mgr->engine_shared[0], mgr->sample_rate);
        }
        v->current_midi = 60.0f;
        v->target_midi = 60.0f;
        v->track_idx = 0u;
        v->engine_idx = 0u;
        v->state = FL_VOICE_IDLE;
        fl_vm_sync_voice_env(v, mgr->tracks[0].params);
        fl_vm_sync_voice_lfo(v, mgr->tracks[0].params);
    }

    mgr->mseg_node_count = mgr->voices[0].mseg.node_count;
    for (n = 0u; n < mgr->mseg_node_count && n < FL_MSEG_MAX_NODES; ++n) {
        mgr->mseg_template[n] = mgr->voices[0].mseg.nodes[n];
    }
    return 1;
}

void fl_voice_mgr_destroy(fl_voice_mgr_t *mgr)
{
    uint32_t i;
    if (mgr == NULL) {
        return;
    }
    for (i = 0u; i < FL_MAX_ENGINES; ++i) {
        if (mgr->engines[i] != NULL && mgr->engines[i]->shared_destroy != NULL &&
            mgr->engine_shared[i] != NULL) {
            mgr->engines[i]->shared_destroy(mgr->engine_shared[i]);
        }
        free(mgr->engine_shared[i]);
        mgr->engine_shared[i] = NULL;
    }
    free(mgr->voice_slab_raw);
    mgr->voice_slab_raw = NULL;
    mgr->voice_slab = NULL;
    free(mgr->voice_slab_b_raw);
    mgr->voice_slab_b_raw = NULL;
    mgr->voice_slab_b = NULL;
    mgr->engine_count = 0u;
    mgr->engine = NULL;
}

void fl_voice_mgr_set_active_track(fl_voice_mgr_t *mgr, uint32_t track_idx)
{
    if (mgr == NULL || track_idx >= FL_MAX_TRACKS) {
        return;
    }
    mgr->active_track = track_idx;
    fl_vm_sync_active_mirror(mgr);
}

void fl_voice_mgr_set_track_enabled(fl_voice_mgr_t *mgr, uint32_t track_idx, uint8_t enabled)
{
    if (mgr == NULL || track_idx >= FL_MAX_TRACKS) {
        return;
    }
    mgr->tracks[track_idx].enabled = enabled ? 1u : 0u;
}

void fl_voice_mgr_set_track_mix(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                uint32_t field, float value)
{
    fl_track_cfg_t *t;
    if (mgr == NULL || track_idx >= FL_MAX_TRACKS || !isfinite(value)) {
        return;
    }
    t = &mgr->tracks[track_idx];
    switch (field) {
    case 0u: t->volume = fl_vm_clampf(value, 0.0f, 1.5f); break;
    case 1u: t->pan = fl_vm_clampf(value, -1.0f, 1.0f); break;
    case 2u: t->muted = (value >= 0.5f) ? 1u : 0u; break;
    case 3u: t->solo = (value >= 0.5f) ? 1u : 0u; break;
    default: break;
    }
}

void fl_voice_mgr_set_track_part(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                 uint8_t part_mode, uint8_t midi_ch,
                                 uint8_t key_lo, uint8_t key_hi)
{
    fl_track_cfg_t *t;
    if (mgr == NULL || track_idx >= FL_MAX_TRACKS) {
        return;
    }
    t = &mgr->tracks[track_idx];
    t->part_mode = (part_mode <= FL_PART_DUEL) ? part_mode : FL_PART_NORMAL;
    t->midi_channel = (uint8_t)(midi_ch & 0x0Fu);
    t->key_lo = (uint8_t)(key_lo & 0x7Fu);
    t->key_hi = (uint8_t)(key_hi & 0x7Fu);
    if (t->key_hi < t->key_lo) {
        uint8_t tmp = t->key_lo;
        t->key_lo = t->key_hi;
        t->key_hi = tmp;
    }
}

void fl_voice_mgr_set_route_follow(fl_voice_mgr_t *mgr, uint8_t enabled)
{
    if (mgr == NULL) {
        return;
    }
    mgr->route_follow = enabled ? 1u : 0u;
}

void fl_voice_mgr_set_track_param(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                  fl_param_id_t id, float value)
{
    float v;
    fl_track_cfg_t *t;
    if (mgr == NULL || track_idx >= FL_MAX_TRACKS || (int)id < 0 || id >= FL_PARAM_COUNT) {
        return;
    }
    v = fl_param_sanitize(id, value);
    t = &mgr->tracks[track_idx];
    t->params[id] = v;

    /* Seamless Sound Switching (SSS): never kill active/releasing voices on engine switch! */
    if (id == FL_PARAM_ENGINE_ID) {
        uint32_t idx = (uint32_t)v;
        if (idx >= mgr->engine_count) {
            idx = (mgr->engine_count > 0u) ? (mgr->engine_count - 1u) : 0u;
        }
        t->active_engine_idx = idx;
    } else if (id == FL_PARAM_ENGINE_B_ID) {
        uint32_t idx = (uint32_t)v;
        if (idx >= mgr->engine_count) {
            idx = (mgr->engine_count > 0u) ? (mgr->engine_count - 1u) : 0u;
        }
        t->engine_b_idx = idx;
    } else if (id == FL_PARAM_ENV_DELAY_MS || id == FL_PARAM_ENV_ATTACK_MS ||
               id == FL_PARAM_ENV_DECAY_MS || id == FL_PARAM_ENV_SUSTAIN ||
               id == FL_PARAM_ENV_RELEASE_MS) {
        fl_vm_sync_track_voices(mgr, track_idx, 1, 0);
    } else if (id == FL_PARAM_LFO1_RATE_HZ || id == FL_PARAM_LFO1_SHAPE ||
               id == FL_PARAM_LFO2_RATE_HZ || id == FL_PARAM_LFO2_SHAPE) {
        fl_vm_sync_track_voices(mgr, track_idx, 0, 1);
    }

    if (track_idx == mgr->active_track) {
        fl_vm_sync_active_mirror(mgr);
    }
}

void fl_voice_mgr_set_param(fl_voice_mgr_t *mgr, fl_param_id_t id, float value)
{
    uint32_t t;
    if (mgr == NULL || (int)id < 0 || id >= FL_PARAM_COUNT) {
        return;
    }
    if (id == FL_PARAM_MASTER_GAIN || id == FL_PARAM_MASTER_LIMITER ||
        id == FL_PARAM_PRESET_FX_MODE || id == FL_PARAM_BPM) {
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            mgr->tracks[t].params[id] = fl_param_sanitize(id, value);
        }
        fl_vm_sync_active_mirror(mgr);
        return;
    }
    fl_voice_mgr_set_track_param(mgr, mgr->active_track, id, value);
}

void fl_voice_mgr_set_track_smat_slot_ex(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                         uint32_t slot, fl_mod_src_t src,
                                         fl_mod_dst_t dst, fl_mod_src_t via_src,
                                         float amount, fl_mod_curve_t curve,
                                         fl_mod_polarity_t polarity, uint8_t bypass)
{
    if (mgr == NULL || track_idx >= FL_MAX_TRACKS) {
        return;
    }
    (void)fl_smat_set_slot_ex(&mgr->tracks[track_idx].smat, slot, src, dst, via_src,
                              amount, curve, polarity, bypass);
    if (track_idx == mgr->active_track) {
        mgr->smat = mgr->tracks[track_idx].smat;
    }
}

void fl_voice_mgr_set_smat_slot(fl_voice_mgr_t *mgr, uint32_t slot,
                                fl_mod_src_t src, fl_mod_dst_t dst,
                                fl_mod_src_t via_src, float amount)
{
    if (mgr == NULL) {
        return;
    }
    fl_voice_mgr_set_track_smat_slot_ex(mgr, mgr->active_track, slot, src, dst, via_src,
                                        amount, FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 0u);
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
        } else if (v->env_amp.level < quietest_lvl ||
                   (fabsf(v->env_amp.level - quietest_lvl) < 1.0e-4f && v->age < oldest_act_age)) {
            quietest_lvl = v->env_amp.level;
            oldest_act_age = v->age;
            victim_act = i;
        }
    }
    return (victim_rel < FL_MAX_VOICES) ? victim_rel : victim_act;
}

void fl_voice_mgr_note_on_track(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                uint8_t channel, uint8_t note, float velocity_01)
{
    uint32_t idx, eng_a, eng_b;
    fl_voice_t *v;
    fl_track_cfg_t *trk;
    fl_mpe_channel_t *ch;
    fl_engine_render_ctx_t rctx;
    const fl_engine_vtable_t *vt_a, *vt_b;
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    uint8_t n = (uint8_t)(note & 0x7Fu);
    float vel = fl_vm_clampf(velocity_01, 0.0f, 1.0f);
    float morph;

    if (mgr == NULL || track_idx >= FL_MAX_TRACKS || mgr->engine_count == 0u) {
        return;
    }
    trk = &mgr->tracks[track_idx];
    if (!trk->enabled) {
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
        if (tail_len < 16u) { tail_len = 16u; }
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

    eng_a = (trk->active_engine_idx < mgr->engine_count) ? trk->active_engine_idx : 0u;
    eng_b = (trk->engine_b_idx < mgr->engine_count) ? trk->engine_b_idx : 0u;
    morph = trk->params[FL_PARAM_ENGINE_MORPH];

    v->channel = ch_idx;
    v->note = n;
    v->track_idx = (uint8_t)track_idx;
    v->engine_idx = (uint8_t)eng_a;
    v->engine_b_idx = (uint8_t)eng_b;
    v->dual_active = (morph > 0.001f && eng_b != eng_a) ? 1u : 0u;
    v->velocity = vel;
    v->bend_semitones = ch->bend_semitones;
    v->pressure = ch->pressure;
    v->slide = ch->slide;
    v->mod_wheel = ch->mod_wheel;
    {
        int tn = (int)n + (int)trk->transpose;
        float tf = (float)(tn < 0 ? 0 : (tn > 127 ? 127 : tn));
        v->target_midi = tf;
        v->current_midi = (trk->has_last_note && trk->params[FL_PARAM_PORTAMENTO_MS] > 0.0f)
            ? trk->last_note_midi : tf;
        trk->last_note_midi = tf;
        mgr->last_note_midi = tf;
    }
    trk->has_last_note = 1u;
    mgr->has_last_note = 1u;

    v->age = ++mgr->note_counter;
    v->flavour_seed = fl_vm_hash_bipolar(idx * 31u + (uint32_t)v->age * 17u);
    v->rand_seed = fl_vm_hash_bipolar((uint32_t)v->age * 0x9E37u + (uint32_t)n);
    v->state = FL_VOICE_ACTIVE;
    v->pan = (trk->part_mode == FL_PART_DUEL) ? ((track_idx & 1u) ? 0.95f : -0.95f) : 0.0f;

    fl_vm_sync_voice_env(v, trk->params);
    fl_vm_sync_voice_lfo(v, trk->params);
    if (v->slope_gen.sample_rate <= 0.0) {
        fl_slope_gen_init(&v->slope_gen, mgr->sample_rate);
    }
    if (trk->slope_rate_hz <= 0.0f) {
        trk->slope_rate_hz = 2.0f;
        trk->slope_shape = 0.5f;
        trk->slope_mode = (uint8_t)FL_SLOPE_MODE_AD_ONESHOT;
    }
    fl_vm_sync_voice_adv(v, trk);

    memset(&rctx, 0, sizeof(rctx));
    rctx.freq_hz = fl_tuning_midi_to_hz(&mgr->tuning, v->current_midi);
    rctx.detune_cents = trk->params[FL_PARAM_OSC_DETUNE_CENTS];
    rctx.waveform = trk->params[FL_PARAM_OSC_WAVEFORM];
    rctx.pulse_width = trk->params[FL_PARAM_OSC_PULSE_WIDTH];
    rctx.mod_timbre = v->slide;
    rctx.aftertouch = v->pressure;
    rctx.velocity = vel;
    rctx.sample_rate = mgr->sample_rate;
    rctx.voice_index = idx;
    rctx.active_voices = mgr->active_count + 1u;
    rctx.note = n;
    rctx.gate = 1u;
    rctx.track_params = trk->params;
    rctx.track_param_count = (uint32_t)FL_PARAM_COUNT;
    rctx.deep_parity = &trk->deep_parity;
    fl_vm_fill_macros(trk->params, &rctx);

    vt_a = mgr->engines[eng_a];
    if (vt_a != NULL) {
        memset(fl_vm_voice_state(mgr, idx), 0, mgr->voice_stride);
        if (vt_a->voice_init != NULL) {
            vt_a->voice_init(fl_vm_voice_state(mgr, idx), mgr->engine_shared[eng_a], mgr->sample_rate);
        }
        if (vt_a->voice_note_on != NULL) {
            vt_a->voice_note_on(fl_vm_voice_state(mgr, idx), mgr->engine_shared[eng_a], &rctx, (uint32_t)v->age);
        }
    }
    if (v->dual_active) {
        vt_b = mgr->engines[eng_b];
        if (vt_b != NULL) {
            memset(fl_vm_voice_state_b(mgr, idx), 0, mgr->voice_stride);
            if (vt_b->voice_init != NULL) {
                vt_b->voice_init(fl_vm_voice_state_b(mgr, idx), mgr->engine_shared[eng_b], mgr->sample_rate);
            }
            if (vt_b->voice_note_on != NULL) {
                vt_b->voice_note_on(fl_vm_voice_state_b(mgr, idx), mgr->engine_shared[eng_b], &rctx, (uint32_t)v->age);
            }
        }
    }

    fl_env_dadsr_gate_on(&v->env_amp);
    fl_env_dadsr_gate_on(&v->env_mod);
    fl_env_dadsr_gate_on(&v->env_aux);
    fl_env_mseg_gate_on(&v->mseg);
    fl_slope_gen_gate_on(&v->slope_gen);
}

void fl_voice_mgr_note_on(fl_voice_mgr_t *mgr, uint8_t channel, uint8_t note, float velocity_01)
{
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    uint8_t n = (uint8_t)(note & 0x7Fu);
    uint32_t t, triggered = 0u, enabled_count = 0u, only_track = 0u;

    if (mgr == NULL) {
        return;
    }
    if (velocity_01 <= 0.0f) {
        fl_voice_mgr_note_off(mgr, ch_idx, n);
        return;
    }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        if (mgr->tracks[t].enabled) {
            enabled_count++;
            only_track = t;
        }
    }
    if (mgr->route_follow && ch_idx == 0u) {
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            const fl_track_cfg_t *trk = &mgr->tracks[t];
            if (!trk->enabled || n < trk->key_lo || n > trk->key_hi) {
                continue;
            }
            if (t == mgr->active_track || trk->part_mode == FL_PART_LAYER || trk->part_mode == FL_PART_SPLIT) {
                fl_voice_mgr_note_on_track(mgr, t, ch_idx, n, velocity_01);
                triggered++;
            }
        }
        return;
    }

    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        const fl_track_cfg_t *trk = &mgr->tracks[t];
        int in_range = (trk->key_lo <= trk->key_hi) && (n >= trk->key_lo && n <= trk->key_hi);
        int ch_ok = (trk->ch_mode == FL_CH_MODE_OMNI) || (trk->midi_channel == ch_idx) ||
                    (trk->ch_mode == FL_CH_MODE_FOLW && t == mgr->active_track);
        if (!trk->enabled || !in_range) { continue; }
        if (trk->part_mode == FL_PART_LAYER) {
            if (trk->layer_member || t == mgr->active_track || ch_ok) {
                fl_voice_mgr_note_on_track(mgr, t, ch_idx, n, velocity_01);
                triggered++;
            }
        } else if (trk->part_mode == FL_PART_SPLIT || trk->part_mode == FL_PART_DUEL) {
            fl_voice_mgr_note_on_track(mgr, t, ch_idx, n, velocity_01);
            triggered++;
        } else if (trk->part_mode == FL_PART_XFADE) {
            float pos = (float)t / (float)(FL_MAX_TRACKS - 1u);
            float w = 1.0f - fabsf(velocity_01 - pos) * 1.4f;
            if (w > 0.05f) {
                fl_voice_mgr_note_on_track(mgr, t, ch_idx, n, velocity_01 * (w > 1.0f ? 1.0f : w));
                triggered++;
            }
        } else if (ch_ok) {
            fl_voice_mgr_note_on_track(mgr, t, ch_idx, n, velocity_01);
            triggered++;
        }
    }
    /* Round-Robin or Random-Robin across eligible tracks. */
    if (triggered == 0u) {
        uint32_t rr_tracks[FL_MAX_TRACKS], rr_n = 0u;
        uint8_t is_rnd = 0u;
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            const fl_track_cfg_t *trk = &mgr->tracks[t];
            if (trk->enabled && (trk->part_mode == FL_PART_ROUND_ROBIN || trk->part_mode == FL_PART_RND_ROBIN) &&
                trk->key_lo <= trk->key_hi && n >= trk->key_lo && n <= trk->key_hi) {
                rr_tracks[rr_n++] = t;
                if (trk->part_mode == FL_PART_RND_ROBIN) { is_rnd = 1u; }
            }
        }
        if (rr_n > 0u) {
            uint32_t h = (uint32_t)(mgr->note_counter * 0x9E3779B1u + n * 131u);
            uint32_t pick = rr_tracks[(is_rnd ? h : mgr->rr_cursor) % rr_n];
            mgr->rr_cursor = (mgr->rr_cursor + 1u) % rr_n;
            fl_voice_mgr_note_on_track(mgr, pick, ch_idx, n, velocity_01);
            triggered = 1u;
        }
    }
    if (triggered == 0u && enabled_count == 1u) {
        const fl_track_cfg_t *trk = &mgr->tracks[only_track];
        if (n >= trk->key_lo && n <= trk->key_hi) {
            fl_voice_mgr_note_on_track(mgr, only_track, ch_idx, n, velocity_01);
        }
    }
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
            fl_env_dadsr_gate_off(&v->env_aux);
            fl_env_mseg_gate_off(&v->mseg);
            fl_slope_gen_gate_off(&v->slope_gen);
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
            fl_env_dadsr_gate_off(&v->env_aux);
            fl_env_mseg_gate_off(&v->mseg);
            fl_slope_gen_gate_off(&v->slope_gen);
        }
    }
}

void fl_voice_mgr_mpe_pitch(fl_voice_mgr_t *mgr, uint8_t channel, float semitones)
{
    uint8_t ch_idx = (uint8_t)(channel & 0x0Fu);
    float range, clamped;
    uint32_t i;
    if (mgr == NULL || !isfinite(semitones)) { return; }
    range = mgr->tracks[mgr->active_track].params[FL_PARAM_MPE_PITCH_RANGE];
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
    if (mgr == NULL) { return; }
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
    if (mgr == NULL) { return; }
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
    if (mgr == NULL) { return; }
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
