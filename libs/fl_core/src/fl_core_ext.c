/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Extended INT-2 Core wiring: per-track RT arpeggiator, SlopeGen/MSEG/LFO-adv,
 * SMAT slew, NPU XY, control-thread SF2/WAV/IR/SYX/UserDSP WASM loaders. */

#include "fl_core_internal.h"
#include "fl_v2/fl_audio_io.h"
#include "fl_v2/fl_sf2_sfz.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float ext_clampf(float v, float lo, float hi)
{
    if (!isfinite(v)) { return lo; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

void fl_core_ext_init(fl_core_t *core, double sample_rate)
{
    uint32_t t;
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_arp_init(&core->arp[t], sample_rate, 0x41525030u + t * 0x9E37u);
        core->arp_shadow[t] = core->arp[t].cfg;
        FL_ATOMIC_INIT(&core->arp_dirty[t], 0u);
        core->user_wasm[t].dsp = NULL;
        FL_ATOMIC_INIT(&core->user_wasm[t].active, 0u);
        FL_ATOMIC_INIT(&core->user_wasm[t].in_use, 0u);
        core->voice_mgr.tracks[t].slope_rate_hz = 2.0f;
        core->voice_mgr.tracks[t].slope_shape = 0.5f;
        core->voice_mgr.tracks[t].slope_mode = (uint8_t)FL_SLOPE_MODE_AD_ONESHOT;
        core->voice_mgr.tracks[t].mseg_div_beats = 4.0f;
    }
    FL_ATOMIC_INIT(&core->rompler_zone_count, 0u);
    FL_ATOMIC_INIT(&core->custom_conv_ir_dirty, 0u);
    core->custom_conv_ir_len = 0u;
    core->rompler_bank_owned = NULL;
}

void fl_core_ext_destroy(fl_core_t *core)
{
    uint32_t t;
    if (core == NULL) { return; }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        FL_ATOMIC_STORE(&core->user_wasm[t].active, 0u, FL_MO_RELEASE);
        if (core->user_wasm[t].dsp != NULL) {
            fl_wasm_destroy(core->user_wasm[t].dsp);
            core->user_wasm[t].dsp = NULL;
        }
    }
    if (core->rompler_bank_owned != NULL) {
        fl_sample_bank_t *bk = (fl_sample_bank_t *)core->rompler_bank_owned;
        fl_sample_bank_free(bk);
        free(bk);
        core->rompler_bank_owned = NULL;
    }
}

void fl_core_set_npu_xy(fl_core_t *core, float x_01, float y_01)
{
    fl_core_set_npu_latent(core, x_01, y_01, 1.0f);
}

/* ------------------------------------------------------ Arpeggiator API -- */
void fl_core_set_arp_config(fl_core_t *core, uint32_t track_idx, const fl_arp_config_t *cfg)
{
    if (core == NULL || cfg == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->arp_shadow[track_idx] = *cfg;
    FL_ATOMIC_STORE(&core->arp_dirty[track_idx], 1u, FL_MO_RELEASE);
}

int fl_core_get_arp_config(const fl_core_t *core, uint32_t track_idx, fl_arp_config_t *out_cfg)
{
    if (core == NULL || out_cfg == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    *out_cfg = core->arp_shadow[track_idx];
    return 1;
}

void fl_core_set_arp_enabled(fl_core_t *core, uint32_t track_idx, int enabled)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->arp_shadow[track_idx].enabled = enabled ? 1u : 0u;
    FL_ATOMIC_STORE(&core->arp_dirty[track_idx], 1u, FL_MO_RELEASE);
}

void fl_core_set_arp_latch(fl_core_t *core, uint32_t track_idx, int latch)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->arp_shadow[track_idx].latch = latch ? 1u : 0u;
    FL_ATOMIC_STORE(&core->arp_dirty[track_idx], 1u, FL_MO_RELEASE);
}

/* ------------------------------------------ Extended Modulation Controls -- */
void fl_core_set_mseg_node(fl_core_t *core, uint32_t idx, const fl_mseg_node_t *node)
{
    if (core == NULL || node == NULL || idx >= FL_MSEG_MAX_NODES) { return; }
    core->shadow_mseg[idx] = *node;
    if (idx + 1u > core->shadow_mseg_count) { core->shadow_mseg_count = idx + 1u; }
    fl_voice_mgr_set_mseg_node(&core->voice_mgr, idx, node);
}

void fl_core_set_mseg_bpm_sync(fl_core_t *core, uint32_t track_idx, int sync, float div_beats)
{
    fl_track_cfg_t *trk;
    double bpm, rate_hz;
    uint32_t i;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    trk = &core->voice_mgr.tracks[track_idx];
    trk->mseg_bpm_sync = sync ? 1u : 0u;
    trk->mseg_div_beats = ext_clampf(div_beats, 0.125f, 32.0f);
    bpm = (double)ext_clampf(trk->params[FL_PARAM_BPM], 40.0f, 240.0f);
    rate_hz = sync ? (bpm / (60.0 * (double)trk->mseg_div_beats)) : 1.0;
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_env_mseg_set_bpm_sync(&core->voice_mgr.voices[i].mseg, bpm, (double)trk->mseg_div_beats);
        (void)rate_hz;
    }
}

void fl_core_set_lfo_advanced(fl_core_t *core, uint32_t track_idx, uint32_t lfo_idx,
                              float delay_ms, float fade_ms, float phase_offset,
                              int one_shot, float sh_slew_ms)
{
    fl_track_cfg_t *trk;
    uint32_t li = (lfo_idx != 0u) ? 1u : 0u;
    uint32_t i;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    trk = &core->voice_mgr.tracks[track_idx];
    trk->lfo_delay_ms[li] = ext_clampf(delay_ms, 0.0f, 10000.0f);
    trk->lfo_fade_ms[li] = ext_clampf(fade_ms, 0.0f, 10000.0f);
    trk->lfo_phase_off[li] = ext_clampf(phase_offset, 0.0f, 1.0f);
    trk->lfo_one_shot[li] = one_shot ? 1u : 0u;
    trk->lfo_sh_slew_ms[li] = ext_clampf(sh_slew_ms, 0.0f, 500.0f);
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_lfo_t *lfo = (li == 0u) ? &core->voice_mgr.voices[i].lfo1 : &core->voice_mgr.voices[i].lfo2;
        fl_lfo_set_advanced(lfo, trk->lfo_delay_ms[li], trk->lfo_fade_ms[li],
                            trk->lfo_phase_off[li], trk->lfo_one_shot[li], trk->lfo_sh_slew_ms[li]);
    }
}

void fl_core_set_slope_gen(fl_core_t *core, uint32_t track_idx, uint32_t mode,
                           float rate_hz, float shape, float slope, float smooth, float shift)
{
    fl_track_cfg_t *trk;
    uint32_t i;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    trk = &core->voice_mgr.tracks[track_idx];
    trk->slope_mode = (uint8_t)(mode % (uint32_t)FL_SLOPE_MODE_COUNT);
    trk->slope_rate_hz = ext_clampf(rate_hz, 0.05f, 40.0f);
    trk->slope_shape = ext_clampf(shape, 0.0f, 1.0f);
    trk->slope_curve = ext_clampf(slope, -1.0f, 1.0f);
    trk->slope_smooth = ext_clampf(smooth, 0.0f, 1.0f);
    trk->slope_shift = ext_clampf(shift, 0.0f, 1.0f);
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_slope_gen_t *g = &core->voice_mgr.voices[i].slope_gen;
        if (g->sample_rate <= 0.0) { fl_slope_gen_init(g, core->sample_rate); }
        fl_slope_gen_set_mode(g, (fl_slope_mode_t)trk->slope_mode);
        fl_slope_gen_set_params(g, trk->slope_rate_hz, trk->slope_shape,
                                trk->slope_curve, trk->slope_smooth, trk->slope_shift);
    }
}

int fl_core_set_smat_slew(fl_core_t *core, uint32_t track_idx, uint32_t slot,
                          float rise_ms, float fall_ms)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || slot >= FL_SMAT_MAX_SLOTS) { return 0; }
    (void)fl_smat_set_slot_slew(&core->trk_shadow[track_idx].smat, slot, rise_ms, fall_ms);
    return fl_smat_set_slot_slew(&core->voice_mgr.tracks[track_idx].smat, slot, rise_ms, fall_ms);
}

/* ------------------------------------ Motion Lanes 1-4 & FL-AUTO Lane -- */
void fl_core_set_motion_step(fl_core_t *core, uint32_t track_idx, uint32_t lane_idx,
                             uint32_t step_idx, float val_bipolar)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || lane_idx >= FL_MOTION_LANE_COUNT || step_idx >= FL_MOTION_STEPS) {
        return;
    }
    core->voice_mgr.tracks[track_idx].motion[lane_idx].steps[step_idx] =
        ext_clampf(val_bipolar, -1.0f, 1.0f);
}

float fl_core_get_motion_step(const fl_core_t *core, uint32_t track_idx, uint32_t lane_idx,
                              uint32_t step_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || lane_idx >= FL_MOTION_LANE_COUNT || step_idx >= FL_MOTION_STEPS) {
        return 0.0f;
    }
    return core->voice_mgr.tracks[track_idx].motion[lane_idx].steps[step_idx];
}

void fl_core_set_motion_config(fl_core_t *core, uint32_t track_idx, uint32_t lane_idx,
                               int enabled, uint32_t length, float div_beats, float smooth)
{
    fl_motion_lane_t *ln;
    if (core == NULL || track_idx >= FL_MAX_TRACKS || lane_idx >= FL_MOTION_LANE_COUNT) { return; }
    ln = &core->voice_mgr.tracks[track_idx].motion[lane_idx];
    ln->enabled = enabled ? 1u : 0u;
    if (length < 1u) { length = 1u; }
    if (length > FL_MOTION_STEPS) { length = FL_MOTION_STEPS; }
    ln->length = (uint8_t)length;
    ln->div_beats = ext_clampf(div_beats, 0.0625f, 8.0f);
    ln->smooth = ext_clampf(smooth, 0.0f, 0.96f);
}

void fl_core_set_auto_lane_config(fl_core_t *core, uint32_t track_idx, int enabled,
                                  uint32_t target_param_id, float rate_bars)
{
    fl_auto_lane_t *al;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    al = &core->voice_mgr.tracks[track_idx].auto_lane;
    al->enabled = enabled ? 1u : 0u;
    if (target_param_id < (uint32_t)FL_PARAM_COUNT) {
        al->target_param_id = (uint8_t)target_param_id;
    }
    al->rate_bars = ext_clampf(rate_bars, 0.25f, 16.0f);
}

void fl_core_set_auto_lane_point(fl_core_t *core, uint32_t track_idx, uint32_t pt_idx,
                                 float val_01)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || pt_idx >= FL_AUTO_LANE_POINTS) { return; }
    core->voice_mgr.tracks[track_idx].auto_lane.points[pt_idx] = ext_clampf(val_01, 0.0f, 1.0f);
}

float fl_core_get_auto_lane_point(const fl_core_t *core, uint32_t track_idx, uint32_t pt_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || pt_idx >= FL_AUTO_LANE_POINTS) { return 0.5f; }
    return core->voice_mgr.tracks[track_idx].auto_lane.points[pt_idx];
}

void fl_core_clear_auto_lane(fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    fl_auto_lane_clear(&core->voice_mgr.tracks[track_idx].auto_lane);
}

/* ------------------------------------------- Live Asset & WASM Loaders -- */
int fl_core_load_sf2_bank(fl_core_t *core, const uint8_t *data, size_t len)
{
    fl_sample_bank_t *bk;
    fl_sample_bank_t *old_bk;
    fl_sf_status_t st;
    if (core == NULL || data == NULL || len == 0u) { return 0; }
    bk = (fl_sample_bank_t *)calloc(1u, sizeof(*bk));
    if (bk == NULL) { return 0; }
    st = fl_sf2_load_memory(data, len, bk);
    if (st != FL_SF_OK || bk->zone_count == 0u) {
        fl_sample_bank_free(bk);
        free(bk);
        return 0;
    }
    old_bk = (fl_sample_bank_t *)core->rompler_bank_owned;
    core->rompler_bank_owned = bk;
    FL_ATOMIC_STORE(&core->rompler_zone_count, bk->zone_count, FL_MO_RELEASE);
    if (old_bk != NULL) {
        fl_sample_bank_free(old_bk);
        free(old_bk);
    }
    return (int)bk->zone_count;
}

int fl_core_load_rompler_wav(fl_core_t *core, const uint8_t *data, size_t len)
{
    fl_audio_buffer_t wav;
    fl_sample_bank_t *bk;
    fl_sample_bank_t *old_bk;
    float *mono;
    uint32_t i;
    if (core == NULL || data == NULL || len == 0u) { return 0; }
    memset(&wav, 0, sizeof(wav));
    if (fl_audio_decode_memory(data, len, &wav) != FL_AUDIO_IO_OK || wav.frames == 0u || wav.samples == NULL) {
        fl_audio_buffer_free(&wav);
        return 0;
    }
    bk = (fl_sample_bank_t *)calloc(1u, sizeof(*bk));
    if (bk == NULL) { fl_audio_buffer_free(&wav); return 0; }
    bk->zones = (fl_sample_zone_t *)calloc(1u, sizeof(fl_sample_zone_t));
    mono = (float *)calloc((size_t)wav.frames, sizeof(float));
    if (bk->zones == NULL || mono == NULL) {
        free(mono); fl_sample_bank_free(bk); free(bk); fl_audio_buffer_free(&wav); return 0;
    }
    for (i = 0u; i < wav.frames; ++i) {
        if (wav.channels >= 2u) {
            mono[i] = 0.5f * (wav.samples[i * wav.channels] + wav.samples[i * wav.channels + 1u]);
        } else {
            mono[i] = wav.samples[i];
        }
    }
    bk->zones[0].pcm = mono;
    bk->zones[0].frames = wav.frames;
    bk->zones[0].sample_rate = wav.sample_rate;
    bk->zones[0].lo_key = 0u;
    bk->zones[0].hi_key = 127u;
    bk->zones[0].root_key = 60u;
    bk->zones[0].lo_vel = 0u;
    bk->zones[0].hi_vel = 127u;
    bk->zone_count = 1u;
    fl_audio_buffer_free(&wav);
    old_bk = (fl_sample_bank_t *)core->rompler_bank_owned;
    core->rompler_bank_owned = bk;
    FL_ATOMIC_STORE(&core->rompler_zone_count, 1u, FL_MO_RELEASE);
    if (old_bk != NULL) { fl_sample_bank_free(old_bk); free(old_bk); }
    return 1;
}

uint32_t fl_core_get_rompler_zone_count(const fl_core_t *core)
{
    if (core == NULL) { return 0u; }
    return FL_ATOMIC_LOAD(&((fl_core_t *)core)->rompler_zone_count, FL_MO_ACQUIRE);
}

int fl_core_load_conv_ir(fl_core_t *core, const float *ir_data,
                         uint32_t frames, uint32_t channels, uint32_t sample_rate)
{
    uint32_t k, n;
    (void)sample_rate;
    if (core == NULL || ir_data == NULL || frames == 0u || channels == 0u) { return 0; }
    n = (frames > FL_CONV_IR_TAPS) ? FL_CONV_IR_TAPS : frames;
    for (k = 0u; k < n; ++k) {
        if (channels >= 2u) {
            core->custom_conv_ir[k] = 0.5f * (ir_data[k * channels] + ir_data[k * channels + 1u]);
        } else {
            core->custom_conv_ir[k] = ir_data[k];
        }
    }
    core->custom_conv_ir_len = n;
    FL_ATOMIC_STORE(&core->custom_conv_ir_dirty, 1u, FL_MO_RELEASE);
    return 1;
}

int fl_core_load_fm6_syx(fl_core_t *core, uint32_t track_idx,
                         const uint8_t *syx, size_t len, uint32_t voice_idx)
{
    const uint8_t *v;
    uint8_t alg, fb;
    uint32_t op;
    float avg_lvl = 0.0f, avg_ratio = 0.0f, avg_dec = 0.0f;
    if (core == NULL || syx == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    if (len == 128u) {
        v = syx;
    } else if (len == 155u && syx[0] == 0xF0u) {
        v = syx + 6u;
    } else if (len >= 4104u && syx[0] == 0xF0u) {
        v = syx + 6u + (size_t)(voice_idx & 31u) * 128u;
    } else {
        return 0;
    }
    alg = (uint8_t)(v[110] & 31u);
    fb = (uint8_t)(v[111] & 7u);
    for (op = 0u; op < 6u; ++op) {
        const uint8_t *po = v + op * 17u;
        float lvl = ext_clampf((float)(po[16] & 127u) / 99.0f, 0.0f, 1.0f);
        float coarse = (float)(po[15] & 31u);
        float dec = ext_clampf(1.0f - (float)(po[2] & 127u) / 99.0f, 0.0f, 1.0f);
        avg_lvl += lvl;
        avg_ratio += (coarse > 0.0f) ? coarse : 0.5f;
        avg_dec += dec;
    }
    avg_lvl /= 6.0f;
    avg_ratio = ext_clampf((avg_ratio / 6.0f) / 16.0f, 0.0f, 1.0f);
    avg_dec /= 6.0f;
    fl_core_set_track_param(core, track_idx, FL_PARAM_ENGINE_ID, 61.0f);
    fl_core_set_track_param(core, track_idx, FL_PARAM_MACRO_0, (float)alg / 31.0f);
    fl_core_set_track_param(core, track_idx, FL_PARAM_MACRO_1, (float)fb / 7.0f);
    fl_core_set_track_param(core, track_idx, FL_PARAM_MACRO_2, avg_lvl);
    fl_core_set_track_param(core, track_idx, FL_PARAM_MACRO_3, avg_ratio);
    fl_core_set_track_param(core, track_idx, FL_PARAM_MACRO_4, avg_dec);
    return 1;
}

int fl_core_load_user_wasm(fl_core_t *core, uint32_t track_idx,
                           const uint8_t *wasm, size_t len)
{
    fl_wasm_config_t cfg;
    fl_wasm_dsp_t *dsp;
    fl_wasm_dsp_t *old_dsp;
    if (core == NULL || wasm == NULL || len == 0u || track_idx >= FL_MAX_TRACKS) { return 0; }
    cfg = fl_wasm_default_config(core->sample_rate, core->max_block_frames);
    dsp = fl_wasm_create(&cfg);
    if (dsp == NULL) { return 0; }
    if (fl_wasm_load(dsp, wasm, len) != FL_WASM_OK) {
        fl_wasm_destroy(dsp);
        return 0;
    }
    FL_ATOMIC_STORE(&core->user_wasm[track_idx].active, 0u, FL_MO_RELEASE);
    old_dsp = core->user_wasm[track_idx].dsp;
    core->user_wasm[track_idx].dsp = dsp;
    FL_ATOMIC_STORE(&core->user_wasm[track_idx].active, 1u, FL_MO_RELEASE);
    if (old_dsp != NULL && FL_ATOMIC_LOAD(&core->user_wasm[track_idx].in_use, FL_MO_ACQUIRE) == 0u) {
        fl_wasm_destroy(old_dsp);
    }
    return 1;
}

void fl_core_unload_user_wasm(fl_core_t *core, uint32_t track_idx)
{
    fl_wasm_dsp_t *old_dsp;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    FL_ATOMIC_STORE(&core->user_wasm[track_idx].active, 0u, FL_MO_RELEASE);
    old_dsp = core->user_wasm[track_idx].dsp;
    core->user_wasm[track_idx].dsp = NULL;
    if (old_dsp != NULL && FL_ATOMIC_LOAD(&core->user_wasm[track_idx].in_use, FL_MO_ACQUIRE) == 0u) {
        fl_wasm_destroy(old_dsp);
    }
}

int fl_core_is_user_wasm_loaded(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    return (int)FL_ATOMIC_LOAD(&((fl_core_t *)core)->user_wasm[track_idx].active, FL_MO_ACQUIRE);
}

/* ------------------------------------------- Real-Time Tick (Zero Alloc) -- */
void fl_core_ext_sync_pre_render(fl_core_t *core)
{
    float lx = 0.0f, ly = 0.0f, conf = 0.0f;
    uint32_t t, s;
    if (fl_core_get_npu_latent(core, &lx, &ly, &conf)) {
        core->voice_mgr.npu_x = lx;
        core->voice_mgr.npu_y = ly;
    }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        if (FL_ATOMIC_LOAD(&core->arp_dirty[t], FL_MO_ACQUIRE) != 0u) {
            fl_arp_set_config(&core->arp[t], &core->arp_shadow[t]);
            FL_ATOMIC_STORE(&core->arp_dirty[t], 0u, FL_MO_RELEASE);
        }
    }
    if (FL_ATOMIC_LOAD(&core->custom_conv_ir_dirty, FL_MO_ACQUIRE) != 0u && core->custom_conv_ir_len > 0u) {
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            for (s = 0u; s < FL_TRACK_INSERT_SLOTS; ++s) {
                if (core->track_dsp[t].ins[s].active_type == (uint32_t)FL_FX_UPOLS_CONV) {
                    fl_upols_conv_set_custom_ir(&core->track_dsp[t].ins[s].studio.conv,
                                                core->custom_conv_ir, core->custom_conv_ir_len);
                }
            }
        }
        for (s = 0u; s < FL_SEND_BUS_COUNT; ++s) {
            if (core->send_fx[s].active_type == (uint32_t)FL_FX_UPOLS_CONV) {
                fl_upols_conv_set_custom_ir(&core->send_fx[s].studio.conv,
                                            core->custom_conv_ir, core->custom_conv_ir_len);
            }
        }
        FL_ATOMIC_STORE(&core->custom_conv_ir_dirty, 0u, FL_MO_RELEASE);
    }
}

void fl_core_ext_rt_tick(fl_core_t *core, float *out_l, float *out_r, uint32_t frames)
{
    uint32_t t, i;
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_user_wasm_slot_t *ws = &core->user_wasm[t];
        if (FL_ATOMIC_LOAD(&ws->active, FL_MO_ACQUIRE) != 0u && ws->dsp != NULL) {
            float wl[FL_VOICE_SUBBLOCK], wr[FL_VOICE_SUBBLOCK];
            uint32_t pos = 0u;
            FL_ATOMIC_STORE(&ws->in_use, 1u, FL_MO_RELEASE);
            while (pos < frames) {
                uint32_t chunk = frames - pos;
                if (chunk > FL_VOICE_SUBBLOCK) { chunk = FL_VOICE_SUBBLOCK; }
                memset(wl, 0, chunk * sizeof(float));
                memset(wr, 0, chunk * sizeof(float));
                if (fl_wasm_process(ws->dsp, wl, wr, chunk) == FL_WASM_OK) {
                    for (i = 0u; i < chunk; ++i) {
                        if (isfinite(wl[i])) { out_l[pos + i] += wl[i] * 0.35f; }
                        if (isfinite(wr[i])) { out_r[pos + i] += wr[i] * 0.35f; }
                    }
                }
                pos += chunk;
            }
            FL_ATOMIC_STORE(&ws->in_use, 0u, FL_MO_RELEASE);
        }
    }
}
