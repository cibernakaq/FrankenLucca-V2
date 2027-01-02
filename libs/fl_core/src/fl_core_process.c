/* SPDX-License-Identifier: Apache-2.0 */
/* Real-time audio processing block extracted from fl_core.c (zero mutable globals,
 * zero malloc/locks/IO, FTZ/DAZ enabled once per entry). */

#include "fl_core_internal.h"

#include <math.h>
#include <string.h>

void fl_core_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames)
{
    fl_core_process_with_input(core, NULL, NULL, out_l, out_r, frames);
}

void fl_core_process_with_input(fl_core_t *core,
                                const float *in_l, const float *in_r,
                                float *out_l, float *out_r, uint32_t frames)
{
    fl_audio_ftz_state_t ftz;
    uint32_t pos = 0u, t, i, d;
    uint8_t preset_fx_mode, any_solo = 0u;
    float trk_peak_l[FL_MAX_TRACKS], trk_peak_r[FL_MAX_TRACKS];
    uint32_t trk_voices_tot[FL_MAX_TRACKS];
    float lim_gr_min = 0.0f;

    if (out_l == NULL || out_r == NULL || frames == 0u) { return; }
    if (core == NULL) {
        memset(out_l, 0, frames * sizeof(float));
        memset(out_r, 0, frames * sizeof(float));
        return;
    }

    ftz = fl_audio_ftz_enter();
    core->voice_mgr.ext_in_l = in_l;
    core->voice_mgr.ext_in_r = in_r;
    core->voice_mgr.ext_in_offset = 0u;
    {
        uint32_t s0 = FL_ATOMIC_LOAD(&core->tuning_seq, FL_MO_ACQUIRE);
        if ((s0 & 1u) == 0u && s0 != core->audio_tuning_seq) {
            fl_tuning_table_t cand = core->shadow_tuning;
            if (s0 == FL_ATOMIC_LOAD(&core->tuning_seq, FL_MO_ACQUIRE)) {
                core->voice_mgr.tuning = cand;
                core->audio_tuning_seq = s0;
            }
        }
    }
    fl_core_ext_sync_pre_render(core);
    fl_core_v28_sync_pre_render(core);
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        if (FL_ATOMIC_LOAD(&core->play_artic_dirty[t], FL_MO_ACQUIRE) != 0u) {
            core->play_artic_cfg[t] = core->play_artic_shadow[t];
            core->voice_mgr.tracks[t].play_artic = core->play_artic_cfg[t];
            FL_ATOMIC_STORE(&core->play_artic_dirty[t], 0u, FL_MO_RELEASE);
        }
    }
    fl_core_drain_events(core);
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_play_artic_rt_t *prt = &core->play_artic_rt[t];
        const fl_play_artic_cfg_t *pa = &core->play_artic_cfg[t];
        if (prt->flam_pending) {
            if (prt->flam_countdown <= frames) {
                prt->flam_pending = 0u;
                fl_voice_mgr_note_on_track(&core->voice_mgr, t, prt->flam_channel,
                                           prt->flam_note, prt->flam_vel);
            } else {
                prt->flam_countdown -= frames;
            }
        }
        if (prt->nr_held && pa->note_repeat_div != 0u) {
            if (prt->nr_countdown <= frames) {
                uint32_t per = fl_note_repeat_period_samples(
                    pa->note_repeat_div, core->voice_mgr.tracks[t].params[FL_PARAM_BPM],
                    core->sample_rate);
                fl_voice_mgr_note_on_track(&core->voice_mgr, t, prt->nr_channel,
                                           prt->nr_note, prt->nr_vel);
                prt->nr_countdown = (per > 0u) ? per : 6000u;
            } else {
                prt->nr_countdown -= frames;
            }
        }
        if (core->arp[t].cfg.enabled != 0u) {
            fl_arp_process_block_rt(&core->arp[t], &core->voice_mgr, t, frames);
        }
    }

    preset_fx_mode = (uint8_t)floorf(core->voice_mgr.tracks[0].params[FL_PARAM_PRESET_FX_MODE] + 0.5f);
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        trk_peak_l[t] = 0.0f; trk_peak_r[t] = 0.0f; trk_voices_tot[t] = 0u;
        if (core->voice_mgr.tracks[t].enabled && core->voice_mgr.tracks[t].solo) { any_solo = 1u; }
    }

    while (pos < frames) {
        uint32_t chunk = frames - pos;
        float buf_l[FL_MAX_TRACKS][FL_VOICE_SUBBLOCK];
        float buf_r[FL_MAX_TRACKS][FL_VOICE_SUBBLOCK];
        float send_l[FL_SEND_BUS_COUNT][FL_VOICE_SUBBLOCK];
        float send_r[FL_SEND_BUS_COUNT][FL_VOICE_SUBBLOCK];
        float *ptrs_l[FL_MAX_TRACKS], *ptrs_r[FL_MAX_TRACKS];
        uint8_t active[FL_MAX_TRACKS];
        uint32_t voices[FL_MAX_TRACKS];

        if (chunk > FL_VOICE_SUBBLOCK) { chunk = FL_VOICE_SUBBLOCK; }
        for (t = 0u; t < FL_MAX_TRACKS; ++t) { ptrs_l[t] = buf_l[t]; ptrs_r[t] = buf_r[t]; }
        core->voice_mgr.ext_in_offset = pos;
        fl_voice_mgr_render_tracks(&core->voice_mgr, ptrs_l, ptrs_r, active, voices, chunk);

        memset(out_l + pos, 0, chunk * sizeof(float));
        memset(out_r + pos, 0, chunk * sizeof(float));
        memset(send_l, 0, sizeof(send_l));
        memset(send_r, 0, sizeof(send_r));

        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            const fl_track_cfg_t *tc = &core->voice_mgr.tracks[t];
            float gl, gr, pl = 0.0f, pr = 0.0f;
            float s_lvl[FL_SEND_BUS_COUNT];
            uint32_t sb;
            if (!active[t]) { continue; }
            if (voices[t] > trk_voices_tot[t]) { trk_voices_tot[t] = voices[t]; }
            fl_track_dsp_process(&core->track_dsp[t], tc->params, tc->last_mod_dsts,
                                 preset_fx_mode, buf_l[t], buf_r[t], chunk);
            if (tc->muted || (any_solo && !tc->solo)) { continue; }
            {
                float tv = tc->volume * fl_core_get_track_preset_trim(core, t);
                gl = tv * ((tc->pan <= 0.0f) ? 1.0f : cosf(tc->pan * 1.57079632679f));
                gr = tv * ((tc->pan >= 0.0f) ? 1.0f : cosf(-tc->pan * 1.57079632679f));
            }
            for (sb = 0u; sb < FL_SEND_BUS_COUNT; ++sb) {
                float sv = fl_u2f(FL_ATOMIC_LOAD(&core->track_send[t][sb], FL_MO_ACQUIRE));
                if (sb == 0u) { sv += tc->last_mod_dsts[FL_MOD_DST_SEND1] * 0.5f; }
                else if (sb == 1u) { sv += tc->last_mod_dsts[FL_MOD_DST_SEND2] * 0.5f; }
                if (!isfinite(sv) || sv < 0.0f) { sv = 0.0f; }
                else if (sv > 1.0f) { sv = 1.0f; }
                s_lvl[sb] = sv;
            }
            for (i = 0u; i < chunk; ++i) {
                float sl = buf_l[t][i] * gl;
                float sr = buf_r[t][i] * gr;
                if (fabsf(sl) > pl) { pl = fabsf(sl); }
                if (fabsf(sr) > pr) { pr = fabsf(sr); }
                out_l[pos + i] += sl;
                out_r[pos + i] += sr;
                for (sb = 0u; sb < FL_SEND_BUS_COUNT; ++sb) {
                    if (s_lvl[sb] > 1e-4f) {
                        send_l[sb][i] += sl * s_lvl[sb];
                        send_r[sb][i] += sr * s_lvl[sb];
                    }
                }
            }
            if (pl > trk_peak_l[t]) { trk_peak_l[t] = pl; }
            if (pr > trk_peak_r[t]) { trk_peak_r[t] = pr; }
        }
        fl_send_bus_process(core, send_l, send_r, out_l + pos, out_r + pos, chunk);
        pos += chunk;
    }
    core->voice_mgr.ext_in_l = NULL;
    core->voice_mgr.ext_in_r = NULL;
    core->voice_mgr.ext_in_offset = 0u;

    fl_gm_bus_process_add(&core->gm_bus, out_l, out_r, frames);
    {
        uint32_t dt;
        float midi = core->voice_mgr.has_last_note ? core->voice_mgr.last_note_midi : 60.0f;
        float hz;
        if (!isfinite(midi) || midi < 24.0f) { midi = 24.0f; }
        else if (midi > 108.0f) { midi = 108.0f; }
        hz = 440.0f * powf(2.0f, (midi - 69.0f) / 12.0f);
        for (dt = 0u; dt < FL_MAX_TRACKS; ++dt) {
            if (trk_voices_tot[dt] > 0u &&
                FL_ATOMIC_LOAD(&core->dsl_node_count[dt], FL_MO_ACQUIRE) > 0u) {
                for (i = 0u; i < frames; ++i) {
                    float s = fl_dsl_tick(&core->dsl_vm[dt], hz) * 0.15f;
                    out_l[i] += s;
                    out_r[i] += s;
                }
            }
        }
    }
    fl_core_ext_rt_tick(core, out_l, out_r, frames);
    fl_perf_rt_process(core, out_l, out_r, frames);

    if (core->voice_mgr.tracks[0].params[FL_PARAM_MASTER_LIMITER] >= 0.5f) {
        fl_tp_limiter_process_stereo(&core->master_limiter, out_l, out_r, frames);
        lim_gr_min = core->master_limiter.gr_db;
    }
    fl_fx_rack_meter_stereo(&core->fx_rack, out_l, out_r, frames);

    FL_ATOMIC_STORE(&core->tel_m_lufs, fl_f2u(core->fx_rack.lufs.momentary_lufs), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_s_lufs, fl_f2u(core->fx_rack.lufs.short_term_lufs), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_i_lufs, fl_f2u(core->fx_rack.lufs.integrated_lufs), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_tp_db, fl_f2u(core->fx_rack.lufs.true_peak_db), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_tp_hold_db, fl_f2u(core->fx_rack.lufs.true_peak_hold_db), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_lim_gr_db, fl_f2u(lim_gr_min), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->active_voices_mirror, fl_voice_mgr_active_count(&core->voice_mgr), FL_MO_RELEASE);

    /* Publish per-track meters, active voices, ARP animation telemetry & Pigments Mod Rings. */
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_track_shadow_t *sh = &core->trk_shadow[t];
        const fl_arp_t *a = &core->arp[t];
        uint32_t packed = (uint32_t)a->last_note |
                          ((uint32_t)a->last_vel << 8u) |
                          ((uint32_t)a->cfg.mode << 16u) |
                          ((uint32_t)(a->cfg.enabled ? 1u : 0u) << 24u);
        FL_ATOMIC_STORE(&core->arp_tel[t][0], a->step_counter, FL_MO_RELEASE);
        FL_ATOMIC_STORE(&core->arp_tel[t][1], a->euclid_step, FL_MO_RELEASE);
        FL_ATOMIC_STORE(&core->arp_tel[t][2], a->pattern_idx, FL_MO_RELEASE);
        FL_ATOMIC_STORE(&core->arp_tel[t][3], a->held_count, FL_MO_RELEASE);
        FL_ATOMIC_STORE(&core->arp_tel[t][4], a->triggers_fired, FL_MO_RELEASE);
        FL_ATOMIC_STORE(&core->arp_tel[t][5], packed, FL_MO_RELEASE);
        FL_ATOMIC_STORE(&sh->active_voices, trk_voices_tot[t], FL_MO_RELEASE);
        FL_ATOMIC_STORE(&sh->peak_l, fl_f2u(trk_peak_l[t]), FL_MO_RELEASE);
        FL_ATOMIC_STORE(&sh->peak_r, fl_f2u(trk_peak_r[t]), FL_MO_RELEASE);
        for (d = 0u; d < (uint32_t)FL_MOD_DST_COUNT; ++d) {
            FL_ATOMIC_STORE(&sh->mod_dsts[d], fl_f2u(core->voice_mgr.tracks[t].last_mod_dsts[d]), FL_MO_RELEASE);
        }
    }

    /* Publish #61 DYNEQ & #60 DISPR analytical telemetry from the active track. */
    {
        uint32_t at = core->voice_mgr.active_track;
        const float *ap = core->voice_mgr.tracks[at].params;
        static const fl_param_id_t k_fx_b[3] = { FL_PARAM_FX_TYPE, FL_PARAM_FX2_TYPE, FL_PARAM_FX3_TYPE };
        uint32_t dyneq_slot = 0u, dispr_slot = 0u, s;
        float gr[FL_DYNEQ_BANDS], fc = 1000.0f, r = 0.0f;
        uint8_t mask = 0u;
        uint32_t stg = 0u;
        for (s = 0u; s < 3u; ++s) {
            if ((int)floorf(ap[k_fx_b[s]] + 0.5f) == (int)FL_FX_DYNEQ) { dyneq_slot = s; break; }
        }
        for (s = 0u; s < 3u; ++s) {
            if ((int)floorf(ap[k_fx_b[s]] + 0.5f) == (int)FL_FX_DISPR) { dispr_slot = s; break; }
        }
        fl_dyneq_get_telemetry(&core->track_dsp[at].ins[dyneq_slot].dyneq[0], gr, &mask);
        for (i = 0u; i < FL_DYNEQ_BANDS; ++i) {
            FL_ATOMIC_STORE(&core->tel_dyneq_gr[i], fl_f2u(gr[i]), FL_MO_RELEASE);
        }
        FL_ATOMIC_STORE(&core->tel_dyneq_mask, (uint32_t)mask, FL_MO_RELEASE);
        fl_dispr_params_from_abc(
            (int32_t)(ap[(uint32_t)k_fx_b[dispr_slot] + 2u] * 127.0f + 0.5f),
            (int32_t)(ap[(uint32_t)k_fx_b[dispr_slot] + 3u] * 127.0f + 0.5f),
            (int32_t)(ap[(uint32_t)k_fx_b[dispr_slot] + 4u] * 127.0f + 0.5f),
            (float)core->sample_rate, &fc, &r, &stg);
        FL_ATOMIC_STORE(&core->tel_dispr_fc, fl_f2u(fc), FL_MO_RELEASE);
        FL_ATOMIC_STORE(&core->tel_dispr_r, fl_f2u(r), FL_MO_RELEASE);
        FL_ATOMIC_STORE(&core->tel_dispr_stages, stg, FL_MO_RELEASE);
    }

    {
        uint32_t wpos = FL_ATOMIC_LOAD(&core->scope_wpos, FL_MO_RELAXED);
        uint32_t step = (frames > FL_SCOPE_RING_SIZE) ? (frames - FL_SCOPE_RING_SIZE) : 0u;
        for (i = step; i < frames; ++i) {
            uint32_t idx = (wpos + (i - step)) & (FL_SCOPE_RING_SIZE - 1u);
            FL_ATOMIC_STORE(&core->scope_l[idx], fl_f2u(out_l[i]), FL_MO_RELAXED);
            FL_ATOMIC_STORE(&core->scope_r[idx], fl_f2u(out_r[i]), FL_MO_RELAXED);
        }
        FL_ATOMIC_STORE(&core->scope_wpos, (wpos + (frames - step)) & (FL_SCOPE_RING_SIZE - 1u), FL_MO_RELEASE);
    }
    fl_core_v28_publish_tel(core);
    fl_audio_ftz_leave(ftz);
}
