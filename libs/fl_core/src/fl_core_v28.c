/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.8.0 Core API: Deep Engine Parity (WSEQ/SLICE/B3/SUBH/SEEDS/VEC),
 * Organic Modulation Bank (TIDE 1..3 & SWARM 1..8), Labyrinth UI shadow,
 * and bounded SYNTH-DSL live-coding graph VM control surface.
 * Zero mutable globals, zero heap allocation in RT callbacks. */

#include "fl_core_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static float v28_clampf(float v, float lo, float hi, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

static void v28_sanitize_deep_parity(fl_deep_parity_state_t *st)
{
    uint32_t s, i;
    st->wseq_active_slot = (uint8_t)(st->wseq_active_slot % FL_DEEP_WSEQ_SLOTS);
    for (s = 0u; s < FL_DEEP_WSEQ_SLOTS; ++s) {
        fl_wseq_user_cfg_t *w = &st->wseq[s];
        fl_wseq_lane_cfg_t *lanes[5] = { &w->wave, &w->timing, &w->pitch, &w->shape, &w->prob };
        uint32_t l;
        w->sync_div = (uint8_t)(w->sync_div & 7u);
        for (l = 0u; l < 5u; ++l) {
            if (lanes[l]->length < 1u || lanes[l]->length > FL_DEEP_WSEQ_STEPS) {
                lanes[l]->length = FL_DEEP_WSEQ_STEPS;
            }
            lanes[l]->loop_start = (uint8_t)(lanes[l]->loop_start & 15u);
            lanes[l]->dir = (uint8_t)(lanes[l]->dir & 3u);
            lanes[l]->fit_scale = lanes[l]->fit_scale ? 1u : 0u;
        }
    }
    st->slice.time_lock = st->slice.time_lock ? 1u : 0u;
    st->slice.lazy_chop = st->slice.lazy_chop ? 1u : 0u;
    if (st->slice.active_slices < 1u || st->slice.active_slices > FL_DEEP_SLICE_COUNT) {
        st->slice.active_slices = FL_DEEP_SLICE_COUNT;
    }
    for (i = 0u; i < FL_DEEP_SLICE_COUNT; ++i) {
        fl_slice_item_t *it = &st->slice.slices[i];
        if (it->pitch_st < -24) { it->pitch_st = -24; }
        if (it->pitch_st > 24) { it->pitch_st = 24; }
        if (it->gain_q7 > 127u) { it->gain_q7 = 127u; }
        it->reverse = it->reverse ? 1u : 0u;
        if (it->choke_grp > 4u) { it->choke_grp = 4u; }
        if (it->start_pct > 99u) { it->start_pct = 99u; }
    }
    st->b3.custom_en = st->b3.custom_en ? 1u : 0u;
    for (i = 0u; i < FL_DEEP_B3_BARS; ++i) {
        if (st->b3.bars[i] > 8u) { st->b3.bars[i] = 8u; }
    }
    st->b3.cv_mode = (uint8_t)(st->b3.cv_mode & 7u);
    st->b3.leslie_mic = (uint8_t)(st->b3.leslie_mic & 3u);
    st->subh.custom_en = st->subh.custom_en ? 1u : 0u;
    for (i = 0u; i < FL_DEEP_SUBH_DIVS; ++i) {
        if (st->subh.div[i] < 1u) { st->subh.div[i] = 1u; }
        if (st->subh.div[i] > 16u) { st->subh.div[i] = 16u; }
        if (st->subh.lvl[i] > 127u) { st->subh.lvl[i] = 127u; }
    }
    st->seeds.traj_mode = (uint8_t)(st->seeds.traj_mode % 3u);
    st->seeds.env_mode = (uint8_t)(st->seeds.env_mode & 3u);
    for (i = 0u; i < FL_DEEP_SEED_WPS; ++i) {
        st->seeds.wp_x[i] = v28_clampf(st->seeds.wp_x[i], 0.0f, 1.0f, 0.5f);
        st->seeds.wp_y[i] = v28_clampf(st->seeds.wp_y[i], 0.0f, 1.0f, 0.5f);
    }
    st->vec.loop_mode = (uint8_t)(st->vec.loop_mode % 3u);
    for (i = 0u; i < FL_DEEP_VEC_STAGES; ++i) {
        st->vec.stage_x[i] = v28_clampf(st->vec.stage_x[i], -1.0f, 1.0f, 0.0f);
        st->vec.stage_y[i] = v28_clampf(st->vec.stage_y[i], -1.0f, 1.0f, 0.0f);
        if (st->vec.stage_ms[i] < 10u) { st->vec.stage_ms[i] = 10u; }
        if (st->vec.stage_ms[i] > 4000u) { st->vec.stage_ms[i] = 4000u; }
    }
}

void fl_core_v28_init(fl_core_t *core, double sample_rate)
{
    uint32_t t, k;
    if (core == NULL) { return; }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_deep_parity_init(&core->deep_parity_shadow[t]);
        core->voice_mgr.tracks[t].deep_parity = core->deep_parity_shadow[t];
        FL_ATOMIC_INIT(&core->deep_parity_dirty[t], 0u);
        for (k = 0u; k < FL_TIDE_COUNT; ++k) {
            core->organic_rates_shadow[t][k] = 0.45f + 0.35f * (float)k;
        }
        FL_ATOMIC_INIT(&core->organic_rates_dirty[t], 0u);
        core->organic_mod_tel[t] = core->voice_mgr.tracks[t].organic_mod;
        FL_ATOMIC_INIT(&core->organic_tel_seq[t], 0u);
        fl_dsl_init(&core->dsl_vm[t], (float)sample_rate, 0x51A7C0DEu + t * 0x9E37u);
        core->dsl_last_script[t][0] = '\0';
        FL_ATOMIC_INIT(&core->dsl_node_count[t], 0u);
        core->lab_reg_a[t] = 0x5AA5u;
        core->lab_reg_b[t] = 0x33CCu;
        core->lab_bits_a[t] = 8u;
        core->lab_bits_b[t] = 8u;
        core->lab_chained[t] = 0u;
        core->lab_freeze[t] = 0u;
        core->lab_corrupt[t] = 0.0f;
    }
}

void fl_core_v28_sync_pre_render(fl_core_t *core)
{
    uint32_t t, k;
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        if (FL_ATOMIC_LOAD(&core->deep_parity_dirty[t], FL_MO_ACQUIRE) != 0u) {
            core->voice_mgr.tracks[t].deep_parity = core->deep_parity_shadow[t];
            FL_ATOMIC_STORE(&core->deep_parity_dirty[t], 0u, FL_MO_RELEASE);
        }
        if (FL_ATOMIC_LOAD(&core->organic_rates_dirty[t], FL_MO_ACQUIRE) != 0u) {
            for (k = 0u; k < FL_TIDE_COUNT; ++k) {
                core->voice_mgr.tracks[t].organic_mod.tide[k].rate = core->organic_rates_shadow[t][k];
            }
            FL_ATOMIC_STORE(&core->organic_rates_dirty[t], 0u, FL_MO_RELEASE);
        }
    }
}

void fl_core_v28_publish_tel(fl_core_t *core)
{
    uint32_t t, v;
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        const fl_voice_t *best = NULL;
        const fl_voice_t *fallback = NULL;
        uint64_t best_age = 0u;
        uint32_t seq = FL_ATOMIC_LOAD(&core->organic_tel_seq[t], FL_MO_RELAXED);
        FL_ATOMIC_STORE(&core->organic_tel_seq[t], seq + 1u, FL_MO_RELEASE);
        core->organic_mod_tel[t] = core->voice_mgr.tracks[t].organic_mod;
        FL_ATOMIC_STORE(&core->organic_tel_seq[t], seq + 2u, FL_MO_RELEASE);

        /* Publish real DSP envelope/MSEG/slope/LFO/TIDE visual telemetry (zero locks). */
        for (v = 0u; v < FL_MAX_VOICES; ++v) {
            const fl_voice_t *vc = &core->voice_mgr.voices[v];
            if (vc->track_idx != (uint8_t)t) { continue; }
            if (fallback == NULL) { fallback = vc; }
            if (vc->state != FL_VOICE_IDLE && (best == NULL || vc->age >= best_age)) {
                best = vc;
                best_age = vc->age;
            }
        }
        {
            const fl_voice_t *src = (best != NULL) ? best : fallback;
            fl_track_shadow_t *sh = &core->trk_shadow[t];
            const fl_organic_mod_t *om = &core->voice_mgr.tracks[t].organic_mod;
            float env_amp = 0.0f, env_mod = 0.0f, env_aux = 0.0f;
            float mseg_ph = 0.0f, mseg_lvl = 0.0f, slope_ph = 0.0f;
            float lfo1_ph = 0.0f, lfo2_ph = 0.0f, lfo3_ph = 0.0f;
            uint32_t flags = 0u;
            if (src != NULL) {
                uint32_t mc = (src->mseg.node_count > 1u) ? (src->mseg.node_count - 1u) : 1u;
                env_amp = src->env_amp.level;
                env_mod = src->env_mod.level;
                env_aux = src->env_aux.level;
                mseg_ph = ((float)src->mseg.seg_idx + src->mseg.seg_pos) / (float)mc;
                if (mseg_ph < 0.0f) { mseg_ph = 0.0f; } else if (mseg_ph > 1.0f) { mseg_ph = 1.0f; }
                mseg_lvl = src->mseg.level;
                slope_ph = (float)src->slope_gen.phase;
                lfo1_ph = (float)src->lfo1.phase;
                lfo2_ph = (float)src->lfo2.phase;
                lfo3_ph = (float)src->lfo3.phase;
                flags = ((uint32_t)src->env_amp.stage & 0x0Fu) | ((best != NULL ? 1u : 0u) << 8u);
            }
            FL_ATOMIC_STORE(&sh->mod_vis_bits[0],  fl_f2u(env_amp),         FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[1],  fl_f2u(env_mod),         FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[2],  fl_f2u(env_aux),         FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[3],  fl_f2u(mseg_ph),         FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[4],  fl_f2u(mseg_lvl),        FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[5],  fl_f2u(slope_ph),        FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[6],  fl_f2u(lfo1_ph),         FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[7],  fl_f2u(lfo2_ph),         FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[8],  fl_f2u(lfo3_ph),         FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[9],  fl_f2u(om->tide_out[0]), FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[10], fl_f2u(om->tide_out[1]), FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_bits[11], fl_f2u(om->tide_out[2]), FL_MO_RELEASE);
            FL_ATOMIC_STORE(&sh->mod_vis_flags,    flags,                   FL_MO_RELEASE);
        }
    }
}

int fl_core_get_deep_parity(const fl_core_t *core, uint32_t track, fl_deep_parity_state_t *out)
{
    if (core == NULL || out == NULL || track >= FL_MAX_TRACKS) { return -1; }
    *out = core->deep_parity_shadow[track];
    return 0;
}

int fl_core_set_deep_parity(fl_core_t *core, uint32_t track, const fl_deep_parity_state_t *in)
{
    fl_deep_parity_state_t san;
    if (core == NULL || in == NULL || track >= FL_MAX_TRACKS) { return -1; }
    san = *in;
    v28_sanitize_deep_parity(&san);
    core->deep_parity_shadow[track] = san;
    FL_ATOMIC_STORE(&core->deep_parity_dirty[track], 1u, FL_MO_RELEASE);
    return 0;
}

int fl_core_set_wseq_lane_step(fl_core_t *core, uint32_t track, uint32_t slot,
                               uint32_t lane, uint32_t step, uint8_t val)
{
    fl_wseq_user_cfg_t *w;
    if (core == NULL || track >= FL_MAX_TRACKS || slot >= FL_DEEP_WSEQ_SLOTS ||
        lane >= 5u || step >= FL_DEEP_WSEQ_STEPS) {
        return -1;
    }
    w = &core->deep_parity_shadow[track].wseq[slot];
    switch (lane) {
    case 0u: w->wave.val[step] = (uint8_t)(val & 31u); break;
    case 1u: w->timing.val[step] = (uint8_t)((val < 1u) ? 1u : (val > 8u ? 8u : val)); break;
    case 2u: w->pitch.val[step] = (uint8_t)((val > 48u) ? 48u : val); break;
    case 3u: w->shape.val[step] = (uint8_t)(val & 3u); break;
    case 4u: w->prob.val[step] = (uint8_t)((val > 100u) ? 100u : val); break;
    default: return -1;
    }
    FL_ATOMIC_STORE(&core->deep_parity_dirty[track], 1u, FL_MO_RELEASE);
    return 0;
}

int fl_core_set_wseq_meta(fl_core_t *core, uint32_t track, uint32_t active_slot,
                          uint8_t dir, uint8_t sync_div)
{
    fl_deep_parity_state_t *dp;
    fl_wseq_user_cfg_t *w;
    uint8_t d;
    if (core == NULL || track >= FL_MAX_TRACKS || active_slot >= FL_DEEP_WSEQ_SLOTS) {
        return -1;
    }
    dp = &core->deep_parity_shadow[track];
    dp->wseq_active_slot = (uint8_t)active_slot;
    w = &dp->wseq[active_slot];
    d = (uint8_t)(dir & 3u);
    w->sync_div = (uint8_t)(sync_div & 7u);
    w->wave.dir = d;
    w->timing.dir = d;
    w->pitch.dir = d;
    w->shape.dir = d;
    w->prob.dir = d;
    FL_ATOMIC_STORE(&core->deep_parity_dirty[track], 1u, FL_MO_RELEASE);
    return 0;
}

int fl_core_set_slice_pro(fl_core_t *core, uint32_t track, uint8_t active_slices,
                          uint8_t time_lock, uint8_t lazy_chop)
{
    fl_slice_pro_cfg_t *sl;
    if (core == NULL || track >= FL_MAX_TRACKS) { return -1; }
    sl = &core->deep_parity_shadow[track].slice;
    if (active_slices < 1u) { active_slices = 1u; }
    if (active_slices > FL_DEEP_SLICE_COUNT) { active_slices = FL_DEEP_SLICE_COUNT; }
    sl->active_slices = active_slices;
    sl->time_lock = time_lock ? 1u : 0u;
    sl->lazy_chop = lazy_chop ? 1u : 0u;
    FL_ATOMIC_STORE(&core->deep_parity_dirty[track], 1u, FL_MO_RELEASE);
    return 0;
}

int fl_core_set_labyrinth_cfg(fl_core_t *core, uint32_t track,
                              uint16_t reg_a, uint16_t reg_b,
                              uint8_t bits_a, uint8_t bits_b,
                              uint8_t chained, uint8_t freeze, float corrupt)
{
    if (core == NULL || track >= FL_MAX_TRACKS || !isfinite(corrupt)) { return -1; }
    if (bits_a < 2u) { bits_a = 2u; }
    if (bits_a > 16u) { bits_a = 16u; }
    if (bits_b < 2u) { bits_b = 2u; }
    if (bits_b > 16u) { bits_b = 16u; }
    core->lab_reg_a[track] = reg_a;
    core->lab_reg_b[track] = reg_b;
    core->lab_bits_a[track] = bits_a;
    core->lab_bits_b[track] = bits_b;
    core->lab_chained[track] = chained ? 1u : 0u;
    core->lab_freeze[track] = freeze ? 1u : 0u;
    core->lab_corrupt[track] = v28_clampf(corrupt, 0.0f, 1.0f, 0.0f);
    return 0;
}

int fl_core_get_organic_mod(const fl_core_t *core, uint32_t track, fl_organic_mod_t *out)
{
    fl_core_t *m = (fl_core_t *)core;
    uint32_t s0, s1, tries, k;
    if (m == NULL || out == NULL || track >= FL_MAX_TRACKS) { return -1; }
    for (tries = 0u; tries < 4u; ++tries) {
        s0 = FL_ATOMIC_LOAD(&m->organic_tel_seq[track], FL_MO_ACQUIRE);
        if ((s0 & 1u) != 0u) { continue; }
        *out = m->organic_mod_tel[track];
        s1 = FL_ATOMIC_LOAD(&m->organic_tel_seq[track], FL_MO_ACQUIRE);
        if (s0 == s1) {
            for (k = 0u; k < FL_TIDE_COUNT; ++k) {
                out->tide[k].rate = m->organic_rates_shadow[track][k];
            }
            return 0;
        }
    }
    *out = m->organic_mod_tel[track];
    for (k = 0u; k < FL_TIDE_COUNT; ++k) {
        out->tide[k].rate = m->organic_rates_shadow[track][k];
    }
    return 0;
}

int fl_core_set_organic_mod_rates(fl_core_t *core, uint32_t track, float r0, float r1, float r2)
{
    if (core == NULL || track >= FL_MAX_TRACKS) { return -1; }
    if (!isfinite(r0) || !isfinite(r1) || !isfinite(r2)) { return -1; }
    core->organic_rates_shadow[track][0] = v28_clampf(r0, 0.01f, 10.0f, 0.45f);
    core->organic_rates_shadow[track][1] = v28_clampf(r1, 0.01f, 10.0f, 0.80f);
    core->organic_rates_shadow[track][2] = v28_clampf(r2, 0.01f, 10.0f, 1.15f);
    FL_ATOMIC_STORE(&core->organic_rates_dirty[track], 1u, FL_MO_RELEASE);
    return 0;
}

int fl_core_eval_synth_dsl(fl_core_t *core, uint32_t track, const char *script,
                           char *err_buf, size_t err_cap)
{
    fl_dsl_vm_t tmp;
    int nodes;
    size_t slen;
    if (err_buf != NULL && err_cap > 0u) { err_buf[0] = '\0'; }
    if (core == NULL || track >= FL_MAX_TRACKS) {
        if (err_buf != NULL && err_cap > 0u) {
            (void)snprintf(err_buf, err_cap, "invalid core/track");
        }
        return -1;
    }
    if (script == NULL || script[0] == '\0') {
        if (err_buf != NULL && err_cap > 0u) {
            (void)snprintf(err_buf, err_cap, "empty DSL script");
        }
        return -2;
    }
    fl_dsl_init(&tmp, (float)core->sample_rate, 0x51A7C0DEu + track * 0x9E37u);
    nodes = fl_dsl_compile_text(&tmp, script);
    if (nodes <= 0) {
        if (err_buf != NULL && err_cap > 0u) {
            (void)snprintf(err_buf, err_cap, "no valid DSL opcodes found");
        }
        return -3;
    }
    core->dsl_vm[track] = tmp;
    slen = strlen(script);
    if (slen >= sizeof(core->dsl_last_script[track])) {
        slen = sizeof(core->dsl_last_script[track]) - 1u;
    }
    memcpy(core->dsl_last_script[track], script, slen);
    core->dsl_last_script[track][slen] = '\0';
    FL_ATOMIC_STORE(&core->dsl_node_count[track], (uint32_t)nodes, FL_MO_RELEASE);
    return 0;
}

int fl_core_get_synth_dsl_status(const fl_core_t *core, uint32_t track,
                                 uint32_t *out_nodes, char *out_last_script, size_t cap)
{
    fl_core_t *m = (fl_core_t *)core;
    if (m == NULL || track >= FL_MAX_TRACKS) { return -1; }
    if (out_nodes != NULL) {
        *out_nodes = FL_ATOMIC_LOAD(&m->dsl_node_count[track], FL_MO_ACQUIRE);
    }
    if (out_last_script != NULL && cap > 0u) {
        size_t slen = strlen(m->dsl_last_script[track]);
        if (slen >= cap) { slen = cap - 1u; }
        memcpy(out_last_script, m->dsl_last_script[track], slen);
        out_last_script[slen] = '\0';
    }
    return 0;
}
