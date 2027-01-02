/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Lock-free UI->RT atomic staging bridge implementation (zero globals, zero heap). */

#include "fl_v2/fl_core_mod_sync.h"

#include <math.h>
#include <string.h>

static float ms_clampf(float v, float lo, float hi)
{
    if (!isfinite(v)) { return lo; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

static uint32_t ms_f2u(float v)
{
    uint32_t b = 0u;
    memcpy(&b, &v, sizeof(b));
    return b;
}

static float ms_u2f(uint32_t b)
{
    float v = 0.0f;
    memcpy(&v, &b, sizeof(v));
    return v;
}

static uint32_t ms_seq_begin(FL_ATOMIC(uint32_t) *seq)
{
    uint32_t s = FL_ATOMIC_LOAD(seq, FL_MO_RELAXED);
    if ((s & 1u) != 0u) { s += 1u; }
    FL_ATOMIC_STORE(seq, s + 1u, FL_MO_RELEASE);
    return s + 1u;
}

static void ms_seq_end(FL_ATOMIC(uint32_t) *seq, uint32_t odd_seq)
{
    FL_ATOMIC_STORE(seq, odd_seq + 1u, FL_MO_RELEASE);
}

void fl_mod_sync_init(fl_mod_sync_t *sync, double sample_rate)
{
    uint32_t i, t, l, s;
    if (sync == NULL) { return; }
    memset(sync, 0, sizeof(*sync));
    sync->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0) ? sample_rate : 48000.0;

    for (i = 0u; i < FL_MSEG_MAX_NODES; ++i) {
        FL_ATOMIC_INIT(&sync->mseg_node_dirty[i], 0u);
        FL_ATOMIC_INIT(&sync->mseg_nodes[i].seq, 0u);
    }
    FL_ATOMIC_INIT(&sync->mseg_node_count, 0u);

    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        FL_ATOMIC_INIT(&sync->mseg_sync[t].dirty, 0u);
        FL_ATOMIC_INIT(&sync->mseg_sync[t].seq, 0u);
        sync->mseg_sync[t].div_beats = 4.0f;

        for (l = 0u; l < 2u; ++l) {
            FL_ATOMIC_INIT(&sync->lfo_adv[t][l].dirty, 0u);
            FL_ATOMIC_INIT(&sync->lfo_adv[t][l].seq, 0u);
        }

        FL_ATOMIC_INIT(&sync->slope[t].dirty, 0u);
        FL_ATOMIC_INIT(&sync->slope[t].seq, 0u);
        sync->slope[t].mode = (uint8_t)FL_SLOPE_MODE_AD_ONESHOT;
        sync->slope[t].rate_hz = 2.0f;
        sync->slope[t].shape = 0.5f;

        FL_ATOMIC_INIT(&sync->smat_slew_any_dirty[t], 0u);
        for (s = 0u; s < FL_SMAT_MAX_SLOTS; ++s) {
            FL_ATOMIC_INIT(&sync->smat_slew[t][s].dirty, 0u);
            FL_ATOMIC_INIT(&sync->smat_slew[t][s].seq, 0u);
        }

        for (l = 0u; l < FL_MOTION_LANE_COUNT; ++l) {
            FL_ATOMIC_INIT(&sync->motion_step_dirty[t][l], 0u);
            FL_ATOMIC_INIT(&sync->motion_cfg[t][l].dirty, 0u);
            FL_ATOMIC_INIT(&sync->motion_cfg[t][l].seq, 0u);
            sync->motion_cfg[t][l].length = FL_MOTION_STEPS;
            sync->motion_cfg[t][l].div_beats = 0.25f;
            for (s = 0u; s < FL_MOTION_STEPS; ++s) {
                FL_ATOMIC_INIT(&sync->motion_step_bits[t][l][s], ms_f2u(0.0f));
            }
        }

        FL_ATOMIC_INIT(&sync->auto_pt_dirty[t], 0u);
        FL_ATOMIC_INIT(&sync->auto_clear_req[t], 0u);
        FL_ATOMIC_INIT(&sync->auto_cfg[t].dirty, 0u);
        FL_ATOMIC_INIT(&sync->auto_cfg[t].seq, 0u);
        sync->auto_cfg[t].rate_bars = 2.0f;
        for (s = 0u; s < FL_AUTO_LANE_POINTS; ++s) {
            FL_ATOMIC_INIT(&sync->auto_pt_bits[t][s], ms_f2u(0.5f));
        }
    }
}

void fl_mod_sync_stage_mseg_node(fl_mod_sync_t *sync, uint32_t idx,
                                 const fl_mseg_node_t *node)
{
    uint32_t odd, cnt;
    if (sync == NULL || node == NULL || idx >= FL_MSEG_MAX_NODES) { return; }
    odd = ms_seq_begin(&sync->mseg_nodes[idx].seq);
    sync->mseg_nodes[idx].node.time_s = ms_clampf(node->time_s, 0.001f, 30.0f);
    sync->mseg_nodes[idx].node.level  = ms_clampf(node->level, 0.0f, 1.0f);
    sync->mseg_nodes[idx].node.curve  = ms_clampf(node->curve, -4.0f, 4.0f);
    sync->mseg_nodes[idx].node.flags  = (uint8_t)(node->flags & 0x07u);
    ms_seq_end(&sync->mseg_nodes[idx].seq, odd);
    cnt = FL_ATOMIC_LOAD(&sync->mseg_node_count, FL_MO_RELAXED);
    if (idx + 1u > cnt) {
        FL_ATOMIC_STORE(&sync->mseg_node_count, idx + 1u, FL_MO_RELEASE);
    }
    FL_ATOMIC_STORE(&sync->mseg_node_dirty[idx], 1u, FL_MO_RELEASE);
}

void fl_mod_sync_stage_mseg_bpm_sync(fl_mod_sync_t *sync, uint32_t track_idx,
                                     int bpm_sync, float div_beats)
{
    uint32_t odd;
    fl_mod_sync_mseg_sync_t *ms;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    ms = &sync->mseg_sync[track_idx];
    odd = ms_seq_begin(&ms->seq);
    ms->sync = bpm_sync ? 1u : 0u;
    ms->div_beats = ms_clampf(div_beats, 0.125f, 32.0f);
    ms_seq_end(&ms->seq, odd);
    FL_ATOMIC_STORE(&ms->dirty, 1u, FL_MO_RELEASE);
}

void fl_mod_sync_stage_lfo_advanced(fl_mod_sync_t *sync, uint32_t track_idx,
                                    uint32_t lfo_idx, float delay_ms,
                                    float fade_ms, float phase_offset,
                                    int one_shot, float sh_slew_ms)
{
    uint32_t li = (lfo_idx != 0u) ? 1u : 0u;
    uint32_t odd;
    fl_mod_sync_lfo_adv_t *la;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    la = &sync->lfo_adv[track_idx][li];
    odd = ms_seq_begin(&la->seq);
    la->delay_ms     = ms_clampf(delay_ms, 0.0f, 10000.0f);
    la->fade_ms      = ms_clampf(fade_ms, 0.0f, 10000.0f);
    la->phase_offset = ms_clampf(phase_offset, 0.0f, 1.0f);
    la->one_shot     = one_shot ? 1u : 0u;
    la->sh_slew_ms   = ms_clampf(sh_slew_ms, 0.0f, 500.0f);
    ms_seq_end(&la->seq, odd);
    FL_ATOMIC_STORE(&la->dirty, 1u, FL_MO_RELEASE);
}

void fl_mod_sync_stage_slope_gen(fl_mod_sync_t *sync, uint32_t track_idx,
                                 uint32_t mode, float rate_hz, float shape,
                                 float slope, float smooth, float shift)
{
    uint32_t odd;
    fl_mod_sync_slope_t *sg;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    sg = &sync->slope[track_idx];
    odd = ms_seq_begin(&sg->seq);
    sg->mode    = (uint8_t)(mode % (uint32_t)FL_SLOPE_MODE_COUNT);
    sg->rate_hz = ms_clampf(rate_hz, 0.05f, 40.0f);
    sg->shape   = ms_clampf(shape, 0.0f, 1.0f);
    sg->curve   = ms_clampf(slope, -1.0f, 1.0f);
    sg->smooth  = ms_clampf(smooth, 0.0f, 1.0f);
    sg->shift   = ms_clampf(shift, 0.0f, 1.0f);
    ms_seq_end(&sg->seq, odd);
    FL_ATOMIC_STORE(&sg->dirty, 1u, FL_MO_RELEASE);
}

int fl_mod_sync_stage_smat_slew(fl_mod_sync_t *sync, uint32_t track_idx,
                                uint32_t slot, float rise_ms, float fall_ms)
{
    uint32_t odd;
    fl_mod_sync_smat_slew_t *ss;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS || slot >= FL_SMAT_MAX_SLOTS) { return 0; }
    ss = &sync->smat_slew[track_idx][slot];
    odd = ms_seq_begin(&ss->seq);
    ss->rise_ms = ms_clampf(rise_ms, 0.0f, 2000.0f);
    ss->fall_ms = ms_clampf(fall_ms, 0.0f, 2000.0f);
    ms_seq_end(&ss->seq, odd);
    FL_ATOMIC_STORE(&ss->dirty, 1u, FL_MO_RELEASE);
    FL_ATOMIC_STORE(&sync->smat_slew_any_dirty[track_idx], 1u, FL_MO_RELEASE);
    return 1;
}

void fl_mod_sync_stage_motion_step(fl_mod_sync_t *sync, uint32_t track_idx,
                                   uint32_t lane_idx, uint32_t step_idx,
                                   float val_bipolar)
{
    float v;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS ||
        lane_idx >= FL_MOTION_LANE_COUNT || step_idx >= FL_MOTION_STEPS) {
        return;
    }
    v = ms_clampf(val_bipolar, -1.0f, 1.0f);
    FL_ATOMIC_STORE(&sync->motion_step_bits[track_idx][lane_idx][step_idx], ms_f2u(v), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&sync->motion_step_dirty[track_idx][lane_idx], 1u, FL_MO_RELEASE);
}

float fl_mod_sync_read_motion_step(const fl_mod_sync_t *sync, uint32_t track_idx,
                                   uint32_t lane_idx, uint32_t step_idx)
{
    if (sync == NULL || track_idx >= FL_MAX_TRACKS ||
        lane_idx >= FL_MOTION_LANE_COUNT || step_idx >= FL_MOTION_STEPS) {
        return 0.0f;
    }
    return ms_u2f(FL_ATOMIC_LOAD(&((fl_mod_sync_t *)sync)->motion_step_bits[track_idx][lane_idx][step_idx],
                                 FL_MO_ACQUIRE));
}

void fl_mod_sync_stage_motion_config(fl_mod_sync_t *sync, uint32_t track_idx,
                                     uint32_t lane_idx, int enabled,
                                     uint32_t length, float div_beats,
                                     float smooth)
{
    uint32_t odd;
    fl_mod_sync_motion_cfg_t *mc;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS || lane_idx >= FL_MOTION_LANE_COUNT) { return; }
    mc = &sync->motion_cfg[track_idx][lane_idx];
    if (length < 1u) { length = 1u; }
    if (length > FL_MOTION_STEPS) { length = FL_MOTION_STEPS; }
    odd = ms_seq_begin(&mc->seq);
    mc->enabled   = enabled ? 1u : 0u;
    mc->length    = (uint8_t)length;
    mc->div_beats = ms_clampf(div_beats, 0.0625f, 8.0f);
    mc->smooth    = ms_clampf(smooth, 0.0f, 0.96f);
    ms_seq_end(&mc->seq, odd);
    FL_ATOMIC_STORE(&mc->dirty, 1u, FL_MO_RELEASE);
}

void fl_mod_sync_stage_auto_config(fl_mod_sync_t *sync, uint32_t track_idx,
                                   int enabled, uint32_t target_param_id,
                                   float rate_bars)
{
    uint32_t odd;
    fl_mod_sync_auto_cfg_t *ac;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    ac = &sync->auto_cfg[track_idx];
    odd = ms_seq_begin(&ac->seq);
    ac->enabled = enabled ? 1u : 0u;
    if (target_param_id < (uint32_t)FL_PARAM_COUNT) {
        ac->target_param_id = (uint8_t)target_param_id;
    }
    ac->rate_bars = ms_clampf(rate_bars, 0.25f, 16.0f);
    ms_seq_end(&ac->seq, odd);
    FL_ATOMIC_STORE(&ac->dirty, 1u, FL_MO_RELEASE);
}

void fl_mod_sync_stage_auto_point(fl_mod_sync_t *sync, uint32_t track_idx,
                                  uint32_t pt_idx, float val_01)
{
    float v;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS || pt_idx >= FL_AUTO_LANE_POINTS) { return; }
    v = ms_clampf(val_01, 0.0f, 1.0f);
    FL_ATOMIC_STORE(&sync->auto_pt_bits[track_idx][pt_idx], ms_f2u(v), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&sync->auto_pt_dirty[track_idx], 1u, FL_MO_RELEASE);
}

float fl_mod_sync_read_auto_point(const fl_mod_sync_t *sync, uint32_t track_idx,
                                  uint32_t pt_idx)
{
    if (sync == NULL || track_idx >= FL_MAX_TRACKS || pt_idx >= FL_AUTO_LANE_POINTS) { return 0.5f; }
    return ms_u2f(FL_ATOMIC_LOAD(&((fl_mod_sync_t *)sync)->auto_pt_bits[track_idx][pt_idx],
                                 FL_MO_ACQUIRE));
}

void fl_mod_sync_stage_auto_clear(fl_mod_sync_t *sync, uint32_t track_idx)
{
    uint32_t s;
    if (sync == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    for (s = 0u; s < FL_AUTO_LANE_POINTS; ++s) {
        FL_ATOMIC_STORE(&sync->auto_pt_bits[track_idx][s], ms_f2u(0.5f), FL_MO_RELEASE);
    }
    FL_ATOMIC_STORE(&sync->auto_clear_req[track_idx], 1u, FL_MO_RELEASE);
    FL_ATOMIC_STORE(&sync->auto_pt_dirty[track_idx], 0u, FL_MO_RELEASE);
}

/* ------------------------------------------- RT Drain (Zero Alloc/Locks) -- */
void fl_mod_sync_apply_rt(fl_mod_sync_t *sync, fl_voice_mgr_t *vm)
{
    uint32_t i, t, l, s, v;
    if (sync == NULL || vm == NULL) { return; }

    /* 1. MSEG template nodes */
    for (i = 0u; i < FL_MSEG_MAX_NODES; ++i) {
        if (FL_ATOMIC_LOAD(&sync->mseg_node_dirty[i], FL_MO_ACQUIRE) != 0u) {
            uint32_t s0 = FL_ATOMIC_LOAD(&sync->mseg_nodes[i].seq, FL_MO_ACQUIRE);
            if ((s0 & 1u) == 0u) {
                fl_mseg_node_t nd = sync->mseg_nodes[i].node;
                if (s0 == FL_ATOMIC_LOAD(&sync->mseg_nodes[i].seq, FL_MO_ACQUIRE)) {
                    FL_ATOMIC_STORE(&sync->mseg_node_dirty[i], 0u, FL_MO_RELEASE);
                    fl_voice_mgr_set_mseg_node(vm, i, &nd);
                }
            }
        }
    }

    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_track_cfg_t *trk = &vm->tracks[t];

        /* 2. MSEG BPM sync (respects sync == 0 by restoring free-running template times) */
        if (FL_ATOMIC_LOAD(&sync->mseg_sync[t].dirty, FL_MO_ACQUIRE) != 0u) {
            fl_mod_sync_mseg_sync_t *ms = &sync->mseg_sync[t];
            uint32_t s0 = FL_ATOMIC_LOAD(&ms->seq, FL_MO_ACQUIRE);
            if ((s0 & 1u) == 0u) {
                uint8_t en = ms->sync;
                float div_b = ms->div_beats;
                if (s0 == FL_ATOMIC_LOAD(&ms->seq, FL_MO_ACQUIRE)) {
                    FL_ATOMIC_STORE(&ms->dirty, 0u, FL_MO_RELEASE);
                    trk->mseg_bpm_sync = en;
                    trk->mseg_div_beats = div_b;
                    if (en != 0u) {
                        double bpm = (double)ms_clampf(trk->params[FL_PARAM_BPM], 40.0f, 240.0f);
                        for (v = 0u; v < FL_MAX_VOICES; ++v) {
                            if (vm->voices[v].track_idx == (uint8_t)t) {
                                fl_env_mseg_set_bpm_sync(&vm->voices[v].mseg, bpm, (double)div_b);
                            }
                        }
                    } else if (vm->mseg_node_count > 0u) {
                        for (v = 0u; v < FL_MAX_VOICES; ++v) {
                            if (vm->voices[v].track_idx == (uint8_t)t) {
                                for (i = 0u; i < vm->mseg_node_count && i < FL_MSEG_MAX_NODES; ++i) {
                                    fl_env_mseg_set_node(&vm->voices[v].mseg, i, &vm->mseg_template[i]);
                                }
                            }
                        }
                    }
                }
            }
        }

        /* 3. Advanced LFO1/LFO2 */
        for (l = 0u; l < 2u; ++l) {
            fl_mod_sync_lfo_adv_t *la = &sync->lfo_adv[t][l];
            if (FL_ATOMIC_LOAD(&la->dirty, FL_MO_ACQUIRE) != 0u) {
                uint32_t s0 = FL_ATOMIC_LOAD(&la->seq, FL_MO_ACQUIRE);
                if ((s0 & 1u) == 0u) {
                    float dly = la->delay_ms, fade = la->fade_ms, poff = la->phase_offset;
                    float slew = la->sh_slew_ms;
                    uint8_t one = la->one_shot;
                    if (s0 == FL_ATOMIC_LOAD(&la->seq, FL_MO_ACQUIRE)) {
                        FL_ATOMIC_STORE(&la->dirty, 0u, FL_MO_RELEASE);
                        trk->lfo_delay_ms[l]   = dly;
                        trk->lfo_fade_ms[l]    = fade;
                        trk->lfo_phase_off[l]  = poff;
                        trk->lfo_one_shot[l]   = one;
                        trk->lfo_sh_slew_ms[l] = slew;
                        for (v = 0u; v < FL_MAX_VOICES; ++v) {
                            if (vm->voices[v].track_idx == (uint8_t)t) {
                                fl_lfo_t *lfo = (l == 0u) ? &vm->voices[v].lfo1 : &vm->voices[v].lfo2;
                                fl_lfo_set_advanced(lfo, dly, fade, poff, one, slew);
                            }
                        }
                    }
                }
            }
        }

        /* 4. 4-phase SlopeGen */
        if (FL_ATOMIC_LOAD(&sync->slope[t].dirty, FL_MO_ACQUIRE) != 0u) {
            fl_mod_sync_slope_t *sg = &sync->slope[t];
            uint32_t s0 = FL_ATOMIC_LOAD(&sg->seq, FL_MO_ACQUIRE);
            if ((s0 & 1u) == 0u) {
                uint8_t mode = sg->mode;
                float rate = sg->rate_hz, shape = sg->shape, curve = sg->curve;
                float smooth = sg->smooth, shift = sg->shift;
                if (s0 == FL_ATOMIC_LOAD(&sg->seq, FL_MO_ACQUIRE)) {
                    FL_ATOMIC_STORE(&sg->dirty, 0u, FL_MO_RELEASE);
                    trk->slope_mode    = mode;
                    trk->slope_rate_hz = rate;
                    trk->slope_shape   = shape;
                    trk->slope_curve   = curve;
                    trk->slope_smooth  = smooth;
                    trk->slope_shift   = shift;
                    for (v = 0u; v < FL_MAX_VOICES; ++v) {
                        if (vm->voices[v].track_idx == (uint8_t)t) {
                            fl_slope_gen_t *g = &vm->voices[v].slope_gen;
                            if (g->sample_rate <= 0.0) { fl_slope_gen_init(g, sync->sample_rate); }
                            fl_slope_gen_set_mode(g, (fl_slope_mode_t)mode);
                            fl_slope_gen_set_params(g, rate, shape, curve, smooth, shift);
                        }
                    }
                }
            }
        }

        /* 5. SMAT 40-slot rise/fall slew */
        if (FL_ATOMIC_LOAD(&sync->smat_slew_any_dirty[t], FL_MO_ACQUIRE) != 0u) {
            uint32_t pending = 0u;
            for (s = 0u; s < FL_SMAT_MAX_SLOTS; ++s) {
                fl_mod_sync_smat_slew_t *ss = &sync->smat_slew[t][s];
                if (FL_ATOMIC_LOAD(&ss->dirty, FL_MO_ACQUIRE) != 0u) {
                    uint32_t s0 = FL_ATOMIC_LOAD(&ss->seq, FL_MO_ACQUIRE);
                    if ((s0 & 1u) == 0u) {
                        float r = ss->rise_ms, f = ss->fall_ms;
                        if (s0 == FL_ATOMIC_LOAD(&ss->seq, FL_MO_ACQUIRE)) {
                            FL_ATOMIC_STORE(&ss->dirty, 0u, FL_MO_RELEASE);
                            (void)fl_smat_set_slot_slew(&trk->smat, s, r, f);
                        } else {
                            pending = 1u;
                        }
                    } else {
                        pending = 1u;
                    }
                }
            }
            if (!pending) {
                FL_ATOMIC_STORE(&sync->smat_slew_any_dirty[t], 0u, FL_MO_RELEASE);
            }
        }

        /* 6. Motion Lanes 1..4 */
        for (l = 0u; l < FL_MOTION_LANE_COUNT; ++l) {
            if (FL_ATOMIC_LOAD(&sync->motion_step_dirty[t][l], FL_MO_ACQUIRE) != 0u) {
                FL_ATOMIC_STORE(&sync->motion_step_dirty[t][l], 0u, FL_MO_RELEASE);
                for (s = 0u; s < FL_MOTION_STEPS; ++s) {
                    trk->motion[l].steps[s] = ms_u2f(
                        FL_ATOMIC_LOAD(&sync->motion_step_bits[t][l][s], FL_MO_ACQUIRE));
                }
            }
            if (FL_ATOMIC_LOAD(&sync->motion_cfg[t][l].dirty, FL_MO_ACQUIRE) != 0u) {
                fl_mod_sync_motion_cfg_t *mc = &sync->motion_cfg[t][l];
                uint32_t s0 = FL_ATOMIC_LOAD(&mc->seq, FL_MO_ACQUIRE);
                if ((s0 & 1u) == 0u) {
                    uint8_t en = mc->enabled, len = mc->length;
                    float div_b = mc->div_beats, sm = mc->smooth;
                    if (s0 == FL_ATOMIC_LOAD(&mc->seq, FL_MO_ACQUIRE)) {
                        FL_ATOMIC_STORE(&mc->dirty, 0u, FL_MO_RELEASE);
                        trk->motion[l].enabled   = en;
                        trk->motion[l].length    = len;
                        trk->motion[l].div_beats = div_b;
                        trk->motion[l].smooth    = sm;
                    }
                }
            }
        }

        /* 7. FL-AUTO 64-point automation lane */
        if (FL_ATOMIC_LOAD(&sync->auto_clear_req[t], FL_MO_ACQUIRE) != 0u) {
            FL_ATOMIC_STORE(&sync->auto_clear_req[t], 0u, FL_MO_RELEASE);
            fl_auto_lane_clear(&trk->auto_lane);
        } else if (FL_ATOMIC_LOAD(&sync->auto_pt_dirty[t], FL_MO_ACQUIRE) != 0u) {
            FL_ATOMIC_STORE(&sync->auto_pt_dirty[t], 0u, FL_MO_RELEASE);
            for (s = 0u; s < FL_AUTO_LANE_POINTS; ++s) {
                trk->auto_lane.points[s] = ms_u2f(
                    FL_ATOMIC_LOAD(&sync->auto_pt_bits[t][s], FL_MO_ACQUIRE));
            }
        }
        if (FL_ATOMIC_LOAD(&sync->auto_cfg[t].dirty, FL_MO_ACQUIRE) != 0u) {
            fl_mod_sync_auto_cfg_t *ac = &sync->auto_cfg[t];
            uint32_t s0 = FL_ATOMIC_LOAD(&ac->seq, FL_MO_ACQUIRE);
            if ((s0 & 1u) == 0u) {
                uint8_t en = ac->enabled, pid = ac->target_param_id;
                float rb = ac->rate_bars;
                if (s0 == FL_ATOMIC_LOAD(&ac->seq, FL_MO_ACQUIRE)) {
                    FL_ATOMIC_STORE(&ac->dirty, 0u, FL_MO_RELEASE);
                    trk->auto_lane.enabled         = en;
                    trk->auto_lane.target_param_id = pid;
                    trk->auto_lane.rate_bars       = rb;
                }
            }
        }
    }
}
