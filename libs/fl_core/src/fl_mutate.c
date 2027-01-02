/* SPDX-License-Identifier: Apache-2.0 */
/* Smart Mutate engine with 8-group mask, guardrails, 4-step Undo & A/B Compare. */

#include "fl_core_internal.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static uint32_t fl_mut_xorshift(uint32_t *state)
{
    uint32_t x = (*state != 0u) ? *state : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static float fl_mut_bipolar(uint32_t *state)
{
    uint32_t r = fl_mut_xorshift(state) & 0x00FFFFFFu;
    return ((float)r / 8388607.5f) - 1.0f;
}

static void fl_mut_nudge(fl_core_t *core, uint32_t track_idx, fl_param_id_t id,
                         float amt, uint32_t *rng)
{
    const fl_param_desc_t *d = fl_param_get_desc(id);
    float cur, span, nxt;
    if (d == NULL) {
        return;
    }
    cur = fl_core_get_track_param(core, track_idx, id);
    span = d->max_val - d->min_val;
    nxt = cur + fl_mut_bipolar(rng) * span * amt;
    if (nxt < d->min_val) { nxt = d->min_val; }
    if (nxt > d->max_val) { nxt = d->max_val; }
    fl_core_set_track_param(core, track_idx, id, nxt);
}

void fl_mutate_config_default(fl_mutate_config_t *cfg)
{
    if (cfg == NULL) {
        return;
    }
    cfg->group_mask = FL_MUT_OSC | FL_MUT_FLT | FL_MUT_ENV | FL_MUT_MOD;
    cfg->intensity = 0.35f;
    cfg->guardrails = FL_MUT_KEEP_PLAYABLE;
    cfg->seed = 0x51A7F00Du;
}

void fl_mutate_apply_params(fl_core_t *core, uint32_t track_idx,
                            const fl_mutate_config_t *cfg, uint32_t *rng_state)
{
    float amt;
    uint32_t gmask, guard;
    int keep_play, lock_pitch, lock_fx;
    uint32_t m;

    if (core == NULL || cfg == NULL || rng_state == NULL) {
        return;
    }
    amt = isfinite(cfg->intensity) ? cfg->intensity : 0.35f;
    if (amt < 0.05f) { amt = 0.05f; }
    if (amt > 1.0f) { amt = 1.0f; }
    gmask = cfg->group_mask;
    guard = cfg->guardrails;
    keep_play = (guard & FL_MUT_KEEP_PLAYABLE) != 0u;
    lock_pitch = (guard & FL_MUT_LOCK_PITCH) != 0u;
    lock_fx = (guard & FL_MUT_LOCK_FX) != 0u;

    if ((gmask & FL_MUT_OSC) != 0u) {
        float osc_amt = keep_play ? (amt * 0.65f) : amt;
        if (!lock_pitch) {
            fl_mut_nudge(core, track_idx, FL_PARAM_OSC_DETUNE_CENTS, osc_amt * 0.08f, rng_state);
        }
        fl_mut_nudge(core, track_idx, FL_PARAM_OSC_PULSE_WIDTH, osc_amt * 0.5f, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_ENGINE_MORPH, osc_amt * 0.45f, rng_state);
        for (m = 0u; m < 4u; ++m) {
            fl_mut_nudge(core, track_idx, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + m),
                         osc_amt, rng_state);
        }
    }

    if ((gmask & FL_MUT_DEEP) != 0u) {
        for (m = 4u; m < 8u; ++m) {
            fl_mut_nudge(core, track_idx, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + m),
                         amt, rng_state);
        }
        fl_mut_nudge(core, track_idx, FL_PARAM_VOICE_FLAVOUR, amt * 0.4f, rng_state);
    }

    if ((gmask & FL_MUT_FLT) != 0u) {
        float cut_amt = keep_play ? (amt * 0.55f) : amt;
        fl_mut_nudge(core, track_idx, FL_PARAM_FILTER_CUTOFF, cut_amt, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_FILTER_RESO, keep_play ? (amt * 0.35f) : amt, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_FILTER_DRIVE, amt * 0.4f, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_FILTER_MORPH, amt * 0.5f, rng_state);
        if (keep_play) {
            float c = fl_core_get_track_param(core, track_idx, FL_PARAM_FILTER_CUTOFF);
            if (c < 180.0f) {
                fl_core_set_track_param(core, track_idx, FL_PARAM_FILTER_CUTOFF, 180.0f);
            }
        }
    }

    if ((gmask & FL_MUT_ENV) != 0u) {
        fl_mut_nudge(core, track_idx, FL_PARAM_ENV_ATTACK_MS, amt * 0.12f, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_ENV_DECAY_MS, amt * 0.18f, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_ENV_SUSTAIN, keep_play ? (amt * 0.4f) : amt, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_ENV_RELEASE_MS, amt * 0.15f, rng_state);
        if (keep_play) {
            float sus = fl_core_get_track_param(core, track_idx, FL_PARAM_ENV_SUSTAIN);
            float rel = fl_core_get_track_param(core, track_idx, FL_PARAM_ENV_RELEASE_MS);
            if (sus < 0.15f) {
                fl_core_set_track_param(core, track_idx, FL_PARAM_ENV_SUSTAIN, 0.15f);
            }
            if (rel > 2500.0f) {
                fl_core_set_track_param(core, track_idx, FL_PARAM_ENV_RELEASE_MS, 2500.0f);
            }
        }
    }

    if ((gmask & FL_MUT_MOD) != 0u) {
        fl_mut_nudge(core, track_idx, FL_PARAM_LFO1_RATE_HZ, amt * 0.25f, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_LFO2_RATE_HZ, amt * 0.25f, rng_state);
        if (!lock_pitch) {
            fl_mut_nudge(core, track_idx, FL_PARAM_PORTAMENTO_MS, amt * 0.08f, rng_state);
        }
    }

    if ((gmask & (FL_MUT_FX | FL_MUT_SPACE)) != 0u && !lock_fx) {
        float fx_amt = keep_play ? (amt * 0.5f) : amt;
        fl_mut_nudge(core, track_idx, FL_PARAM_FX_MIX, fx_amt * 0.5f, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_FX_P0, fx_amt, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_FX_P1, fx_amt, rng_state);
        fl_mut_nudge(core, track_idx, FL_PARAM_FX_P2, fx_amt, rng_state);
    }
}

static void fl_snap_track_shadow(fl_track_shadow_t *sh, fl_track_undo_slot_t *out)
{
    uint32_t i;
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        out->params[i] = fl_u2f(FL_ATOMIC_LOAD(&sh->params[i], FL_MO_ACQUIRE));
    }
    out->smat = sh->smat;
}

static void fl_restore_track_shadow(fl_core_t *core, uint32_t t, const fl_track_undo_slot_t *in)
{
    uint32_t i;
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        fl_core_set_track_param(core, t, (fl_param_id_t)i, in->params[i]);
    }
    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        const fl_smat_slot_t *sl = &in->smat.slots[i];
        (void)fl_core_set_smat_slot_ex(core, t, i, (fl_mod_src_t)sl->src,
                                       (fl_mod_dst_t)sl->dst, (fl_mod_src_t)sl->via_src,
                                       sl->amount, (fl_mod_curve_t)sl->curve,
                                       (fl_mod_polarity_t)sl->polarity, (int)sl->bypass);
    }
}

void fl_core_mutate(fl_core_t *core, uint32_t track_idx, const fl_mutate_config_t *cfg)
{
    fl_track_shadow_t *sh;
    fl_mutate_config_t def;
    const fl_mutate_config_t *use_cfg;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    sh = &core->trk_shadow[track_idx];
    fl_snap_track_shadow(sh, &sh->undo[sh->undo_head]);
    sh->undo_head = (uint8_t)((sh->undo_head + 1u) % FL_MUTATE_UNDO_MAX);
    if (sh->undo_count < FL_MUTATE_UNDO_MAX) { sh->undo_count++; }
    if (cfg != NULL) {
        use_cfg = cfg;
    } else if (core->perf.active_mutate_cfg.group_mask != 0u || core->perf.active_mutate_cfg.intensity >= 0.05f) {
        use_cfg = &core->perf.active_mutate_cfg;
    } else {
        fl_mutate_config_default(&def);
        use_cfg = &def;
    }
    if (use_cfg->seed != 0u) { sh->mutate_rng ^= use_cfg->seed; }
    fl_mutate_apply_params(core, track_idx, use_cfg, &sh->mutate_rng);
}

int fl_core_undo_mutate(fl_core_t *core, uint32_t track_idx)
{
    fl_track_shadow_t *sh;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    sh = &core->trk_shadow[track_idx];
    if (sh->undo_count == 0u) { return 0; }
    sh->undo_head = (uint8_t)((sh->undo_head + FL_MUTATE_UNDO_MAX - 1u) % FL_MUTATE_UNDO_MAX);
    sh->undo_count--;
    fl_restore_track_shadow(core, track_idx, &sh->undo[sh->undo_head]);
    return 1;
}

uint32_t fl_core_undo_depth(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0u; }
    return (uint32_t)core->trk_shadow[track_idx].undo_count;
}

void fl_core_compare_capture_a(fl_core_t *core, uint32_t track_idx)
{
    fl_track_shadow_t *sh;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    sh = &core->trk_shadow[track_idx];
    fl_snap_track_shadow(sh, &sh->cmp_a);
    sh->has_compare_a = 1u;
    sh->compare_is_b = 0u;
}

int fl_core_compare_toggle_ab(fl_core_t *core, uint32_t track_idx)
{
    fl_track_shadow_t *sh;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    sh = &core->trk_shadow[track_idx];
    if (!sh->has_compare_a) { fl_core_compare_capture_a(core, track_idx); return 0; }
    if (!sh->compare_is_b) {
        fl_snap_track_shadow(sh, &sh->cmp_b);
        fl_restore_track_shadow(core, track_idx, &sh->cmp_a);
        sh->compare_is_b = 1u;
    } else {
        fl_restore_track_shadow(core, track_idx, &sh->cmp_b);
        sh->compare_is_b = 0u;
    }
    return (int)sh->compare_is_b;
}

int fl_core_compare_is_b(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    return (int)core->trk_shadow[track_idx].compare_is_b;
}

int fl_core_set_tuning_table(fl_core_t *core, const fl_tuning_table_t *table)
{
    uint32_t seq, i;
    if (core == NULL || table == NULL) { return 0; }
    for (i = 0u; i < 128u; ++i) {
        if (!isfinite(table->freq_hz[i]) || table->freq_hz[i] <= 0.0f || table->freq_hz[i] > 24000.0f) { return 0; }
    }
    seq = FL_ATOMIC_LOAD(&core->tuning_seq, FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->tuning_seq, seq + 1u, FL_MO_RELEASE);
    core->shadow_tuning = *table;
    FL_ATOMIC_STORE(&core->tuning_seq, seq + 2u, FL_MO_RELEASE);
    return 1;
}

int fl_core_set_tuning_preset(fl_core_t *core, fl_tuning_preset_t preset, uint8_t root_note, float ref_a4_hz)
{
    fl_tuning_table_t tbl;
    if (core == NULL) { return 0; }
    fl_tuning_load_preset(&tbl, preset, root_note, ref_a4_hz);
    return fl_core_set_tuning_table(core, &tbl);
}

int fl_core_load_tuning_scl(fl_core_t *core, const char *scl_text, size_t len, uint8_t root_note, float ref_a4_hz)
{
    fl_tuning_table_t tbl;
    if (core == NULL || !fl_tuning_parse_scl(&tbl, scl_text, len, root_note, ref_a4_hz)) { return 0; }
    return fl_core_set_tuning_table(core, &tbl);
}

void fl_core_get_tuning_table(const fl_core_t *core, fl_tuning_table_t *out_table)
{
    fl_core_t *mut = (fl_core_t *)core;
    uint32_t s0, s1;
    if (out_table == NULL) { return; }
    if (mut == NULL) { fl_tuning_init_12tet(out_table, 440.0f); return; }
    do {
        s0 = FL_ATOMIC_LOAD(&mut->tuning_seq, FL_MO_ACQUIRE);
        *out_table = mut->shadow_tuning;
        s1 = FL_ATOMIC_LOAD(&mut->tuning_seq, FL_MO_ACQUIRE);
    } while ((s0 & 1u) != 0u || s0 != s1);
}

size_t fl_core_save_state(const fl_core_t *core, uint8_t *buf, size_t capacity)
{
    fl_tlv_snapshot_t snap;
    uint32_t t, i;
    if (core == NULL) { return 0u; }
    t = fl_core_get_active_track(core);
    memset(&snap, 0, sizeof(snap));
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) { snap.params[i] = fl_core_get_track_param(core, t, (fl_param_id_t)i); }
    snap.smat = core->trk_shadow[t].smat;
    snap.mseg_node_count = core->shadow_mseg_count;
    for (i = 0u; i < snap.mseg_node_count && i < FL_MSEG_MAX_NODES; ++i) { snap.mseg_nodes[i] = core->shadow_mseg[i]; }
    snap.has_ext = 1u;
    for (i = 0u; i < FL_SEND_BUS_COUNT; ++i) { snap.send_lvl[i] = fl_core_get_track_send(core, t, i); }
    snap.arp_enabled = core->arp_shadow[t].enabled;
    snap.arp_mode = core->arp_shadow[t].mode;
    snap.arp_octaves = core->arp_shadow[t].octaves;
    snap.arp_latch = core->arp_shadow[t].latch;
    snap.arp_div_idx = core->arp_shadow[t].div_idx;
    snap.arp_ratchet = core->arp_shadow[t].ratchet;
    snap.arp_euclid_k = core->arp_shadow[t].euclid_k;
    snap.arp_euclid_n = core->arp_shadow[t].euclid_n;
    snap.arp_bpm = core->arp_shadow[t].bpm;
    snap.arp_gate_pct = core->arp_shadow[t].gate_pct;
    snap.arp_swing = core->arp_shadow[t].swing;
    snap.slope_mode = core->voice_mgr.tracks[t].slope_mode;
    snap.slope_rate_hz = core->voice_mgr.tracks[t].slope_rate_hz;
    snap.slope_shape = core->voice_mgr.tracks[t].slope_shape;
    snap.slope_curve = core->voice_mgr.tracks[t].slope_curve;
    snap.slope_smooth = core->voice_mgr.tracks[t].slope_smooth;
    snap.slope_shift = core->voice_mgr.tracks[t].slope_shift;
    snap.has_motion = 1u;
    for (i = 0u; i < 2u; ++i) {
        uint32_t s;
        const fl_motion_lane_t *ln = &core->voice_mgr.tracks[t].motion[i];
        snap.motion_enabled[i] = ln->enabled;
        snap.motion_length[i] = (ln->length >= 1u && ln->length <= 16u) ? ln->length : 16u;
        snap.motion_div_beats[i] = (ln->div_beats >= 0.0625f && ln->div_beats <= 8.0f) ? ln->div_beats : 0.25f;
        snap.motion_smooth[i] = (ln->smooth >= 0.0f && ln->smooth <= 0.96f) ? ln->smooth : 0.25f;
        for (s = 0u; s < 16u; ++s) { snap.motion_steps[i][s] = ln->steps[s]; }
    }
    snap.has_auto_lane = 1u;
    snap.auto_enabled = core->voice_mgr.tracks[t].auto_lane.enabled;
    snap.auto_target_param_id = core->voice_mgr.tracks[t].auto_lane.target_param_id;
    snap.auto_rate_bars = core->voice_mgr.tracks[t].auto_lane.rate_bars;
    for (i = 0u; i < FL_AUTO_LANE_POINTS; ++i) {
        snap.auto_points[i] = core->voice_mgr.tracks[t].auto_lane.points[i];
    }
    snap.has_play_artic = 1u;
    {
        const fl_play_artic_cfg_t *pa = &core->play_artic_shadow[t];
        snap.pa_bytes[0] = pa->string_art;
        snap.pa_bytes[1] = pa->keyswitch_en;
        snap.pa_bytes[2] = pa->at_palm_mute;
        snap.pa_bytes[3] = pa->mw_pinch_hrm;
        snap.pa_bytes[4] = pa->note_repeat_div;
        snap.pa_bytes[5] = pa->flam_en;
        snap.pa_bytes[6] = pa->hh_choke_en;
        snap.pa_bytes[7] = pa->pad_16lvl_en;
        snap.pa_bytes[8] = pa->choke_group;
        snap.pa_strike_pos = pa->strike_pos;
    }
    {
        uint32_t mn;
        for (mn = 0u; mn < 128u && snap.flav_lock_count < 16u; ++mn) {
            const fl_flav_lock_entry_t *fe = &core->voice_mgr.tracks[t].flav_lock.entries[mn];
            if (!fe->active) { continue; }
            uint32_t s = snap.flav_lock_count++;
            snap.flav_lock_notes[s] = (uint8_t)mn;
            snap.flav_lock_vals[s][0] = fe->cutoff_off_oct;
            snap.flav_lock_vals[s][1] = fe->detune_cents;
            snap.flav_lock_vals[s][2] = fe->macro0_off;
            snap.flav_lock_vals[s][3] = fe->pan_off;
            snap.flav_lock_vals[s][4] = fe->gain_db;
        }
    }
    snap.has_deep_parity = 1u;
    snap.deep_parity = core->deep_parity_shadow[t];
    snap.has_organic_mod = 1u;
    for (i = 0u; i < FL_TIDE_COUNT; ++i) {
        snap.organic_tide_rates[i] = core->organic_rates_shadow[t][i];
    }
    return fl_tlv_encode_snapshot(&snap, buf, capacity);
}

fl_tlv_status_t fl_core_load_state(fl_core_t *core, const uint8_t *buf, size_t len)
{
    fl_tlv_snapshot_t snap;
    fl_tlv_status_t st;
    uint32_t t, i;
    if (core == NULL || buf == NULL) { return FL_TLV_ERR_NULL; }
    st = fl_tlv_decode_snapshot(buf, len, &snap);
    if (st != FL_TLV_OK) { return st; }
    t = fl_core_get_active_track(core);
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) { fl_core_set_track_param(core, t, (fl_param_id_t)i, snap.params[i]); }
    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        const fl_smat_slot_t *sl = &snap.smat.slots[i];
        (void)fl_core_set_smat_slot_ex(core, t, i, (fl_mod_src_t)sl->src, (fl_mod_dst_t)sl->dst,
                                       (fl_mod_src_t)sl->via_src, sl->amount,
                                       (fl_mod_curve_t)sl->curve, (fl_mod_polarity_t)sl->polarity, (int)sl->bypass);
        if (sl->slew_rise_ms > 0.0f || sl->slew_fall_ms > 0.0f) {
            (void)fl_core_set_smat_slew(core, t, i, sl->slew_rise_ms, sl->slew_fall_ms);
        }
    }
    if (snap.has_ext) {
        fl_arp_config_t ac;
        for (i = 0u; i < FL_SEND_BUS_COUNT; ++i) {
            fl_core_set_track_send(core, t, i, snap.send_lvl[i]);
        }
        ac.enabled = snap.arp_enabled;
        ac.mode = snap.arp_mode;
        ac.octaves = snap.arp_octaves;
        ac.latch = snap.arp_latch;
        ac.div_idx = snap.arp_div_idx;
        ac.ratchet = snap.arp_ratchet;
        ac.euclid_k = snap.arp_euclid_k;
        ac.euclid_n = snap.arp_euclid_n;
        ac.bpm = snap.arp_bpm;
        ac.gate_pct = snap.arp_gate_pct;
        ac.swing = snap.arp_swing;
        fl_core_set_arp_config(core, t, &ac);
        fl_core_set_slope_gen(core, t, snap.slope_mode, snap.slope_rate_hz,
                              snap.slope_shape, snap.slope_curve,
                              snap.slope_smooth, snap.slope_shift);
    }
    if (snap.mseg_node_count > 0u) {
        core->shadow_mseg_count = snap.mseg_node_count;
        for (i = 0u; i < snap.mseg_node_count && i < FL_MSEG_MAX_NODES; ++i) { core->shadow_mseg[i] = snap.mseg_nodes[i]; }
    }
    if (snap.has_motion) {
        for (i = 0u; i < 2u; ++i) {
            uint32_t s;
            fl_core_set_motion_config(core, t, i, (int)snap.motion_enabled[i],
                                      (uint32_t)snap.motion_length[i],
                                      snap.motion_div_beats[i], snap.motion_smooth[i]);
            for (s = 0u; s < 16u; ++s) {
                fl_core_set_motion_step(core, t, i, s, snap.motion_steps[i][s]);
            }
        }
    }
    if (snap.has_auto_lane) {
        fl_core_set_auto_lane_config(core, t, (int)snap.auto_enabled,
                                     (uint32_t)snap.auto_target_param_id, snap.auto_rate_bars);
        for (i = 0u; i < FL_AUTO_LANE_POINTS; ++i) {
            fl_core_set_auto_lane_point(core, t, i, snap.auto_points[i]);
        }
    }
    if (snap.has_play_artic) {
        fl_play_artic_cfg_t pa;
        fl_play_artic_default(&pa);
        pa.string_art      = snap.pa_bytes[0];
        pa.keyswitch_en    = snap.pa_bytes[1];
        pa.at_palm_mute    = snap.pa_bytes[2];
        pa.mw_pinch_hrm    = snap.pa_bytes[3];
        pa.note_repeat_div = snap.pa_bytes[4];
        pa.flam_en         = snap.pa_bytes[5];
        pa.hh_choke_en     = snap.pa_bytes[6];
        pa.pad_16lvl_en    = snap.pa_bytes[7];
        pa.choke_group     = snap.pa_bytes[8];
        pa.strike_pos      = snap.pa_strike_pos;
        (void)fl_core_set_play_artic(core, t, &pa);
    }
    {
        uint32_t fi;
        for (fi = 0u; fi < snap.flav_lock_count && fi < 16u; ++fi) {
            fl_core_flav_lock_set_note(
                core, snap.flav_lock_notes[fi],
                snap.flav_lock_vals[fi][0], snap.flav_lock_vals[fi][1],
                snap.flav_lock_vals[fi][3], snap.flav_lock_vals[fi][4]);
        }
    }
    if (snap.has_deep_parity) {
        (void)fl_core_set_deep_parity(core, t, &snap.deep_parity);
    }
    if (snap.has_organic_mod) {
        (void)fl_core_set_organic_mod_rates(core, t,
                                            snap.organic_tide_rates[0],
                                            snap.organic_tide_rates[1],
                                            snap.organic_tide_rates[2]);
    }
    return FL_TLV_OK;
}
