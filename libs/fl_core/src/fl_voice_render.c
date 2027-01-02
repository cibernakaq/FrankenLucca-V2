/* SPDX-License-Identifier: Apache-2.0 */
/* Per-track polyphonic voice rendering (Dual-Engine Cross-Morph, Voice FLAVOUR,
 * SMAT 40 live evaluation, and click-free steal tail). */

#include "fl_v2/fl_voice_mgr.h"
#include "fl_v2/fl_engine_loudness_trim.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_HALF_PI_HALF 0.78539816339744830962 /* pi / 4 */
#define FL_HALF_PI      1.57079632679489661923 /* pi / 2 */

static uint8_t *fl_vr_state_a(fl_voice_mgr_t *mgr, uint32_t vi)
{
    return mgr->voice_slab + ((size_t)vi * mgr->voice_stride);
}

static uint8_t *fl_vr_state_b(fl_voice_mgr_t *mgr, uint32_t vi)
{
    return mgr->voice_slab_b + ((size_t)vi * mgr->voice_stride);
}

static float fl_vr_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) { return lo; }
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

static void fl_vr_fill_macros(const float params[FL_PARAM_COUNT], fl_engine_render_ctx_t *ctx)
{
    uint32_t m;
    for (m = 0u; m < FL_ENGINE_MACRO_COUNT; ++m) {
        ctx->macro[m] = params[(uint32_t)FL_PARAM_MACRO_0 + m];
    }
}

void fl_voice_mgr_render_tracks(fl_voice_mgr_t *mgr,
                                float *trk_l[FL_MAX_TRACKS],
                                float *trk_r[FL_MAX_TRACKS],
                                uint8_t trk_active[FL_MAX_TRACKS],
                                uint32_t trk_voices[FL_MAX_TRACKS],
                                uint32_t frames)
{
    uint32_t t, vi, s, d;
    uint32_t cur_active = 0u, total_active = 0u;
    float master_gain;
    uint32_t chunk = (frames > FL_VOICE_SUBBLOCK) ? FL_VOICE_SUBBLOCK : frames;

    if (mgr == NULL || trk_l == NULL || trk_r == NULL || chunk == 0u) {
        return;
    }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        trk_active[t] = 0u;
        trk_voices[t] = 0u;
        fl_organic_mod_step(&mgr->tracks[t].organic_mod, (float)((double)chunk / mgr->sample_rate));
        for (d = 0u; d < (uint32_t)FL_MOD_DST_COUNT; ++d) {
            mgr->tracks[t].last_mod_dsts[d] *= 0.85f;
        }
    }
    for (vi = 0u; vi < FL_MAX_VOICES; ++vi) {
        if (mgr->voices[vi].state != FL_VOICE_IDLE) {
            cur_active++;
        }
    }
    if (cur_active == 0u) {
        cur_active = 1u;
    }
    master_gain = fl_param_sanitize(FL_PARAM_MASTER_GAIN, mgr->tracks[0].params[FL_PARAM_MASTER_GAIN]);

    for (vi = 0u; vi < FL_MAX_VOICES; ++vi) {
        fl_voice_t *v = &mgr->voices[vi];
        fl_track_cfg_t *trk;
        const fl_engine_vtable_t *vt_a, *vt_b;
        float v_l[FL_VOICE_SUBBLOCK], v_r[FL_VOICE_SUBBLOCK];
        float b_l[FL_VOICE_SUBBLOCK], b_r[FL_VOICE_SUBBLOCK];
        float amp_env[FL_VOICE_SUBBLOCK];
        float srcs[FL_MOD_SRC_COUNT], dsts[FL_MOD_DST_COUNT];
        fl_engine_render_ctx_t rctx;
        float lfo1_val = 0.0f, lfo2_val = 0.0f, lfo3_val = 0.0f;
        float env_mod_val = 0.0f, env_aux_val = 0.0f, mseg_val = 0.0f;
        float slope4[FL_SLOPE_GEN_OUTS] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float porta_ms, porta_coeff, flavour, pitch_midi, pan, theta, gain_l, gain_r, amp_mod, morph;

        if (v->state == FL_VOICE_IDLE) {
            continue;
        }
        t = v->track_idx;
        if (t >= FL_MAX_TRACKS) { t = 0u; }
        trk = &mgr->tracks[t];
        if (!trk_active[t]) {
            memset(trk_l[t], 0, chunk * sizeof(float));
            memset(trk_r[t], 0, chunk * sizeof(float));
            trk_active[t] = 1u;
        }
        trk_voices[t]++;

        porta_ms = trk->params[FL_PARAM_PORTAMENTO_MS];
        porta_coeff = (porta_ms > 0.0f)
            ? (float)(1.0 - exp(-1.0 / (mgr->sample_rate * ((double)porta_ms * 0.001))))
            : 1.0f;

        for (s = 0u; s < chunk; ++s) {
            amp_env[s] = fl_env_dadsr_next(&v->env_amp);
            env_mod_val = fl_env_dadsr_next(&v->env_mod);
            env_aux_val = fl_env_dadsr_next(&v->env_aux);
            mseg_val = fl_env_mseg_next(&v->mseg);
            lfo1_val = fl_lfo_next(&v->lfo1);
            lfo2_val = fl_lfo_next(&v->lfo2);
            lfo3_val = fl_lfo_next(&v->lfo3);
            fl_slope_gen_process(&v->slope_gen, slope4);
            v->current_midi += (v->target_midi - v->current_midi) * porta_coeff;
        }
        /* Advance 16-step Motion Lanes 1-2 (per-track BPM-synced Step-LFO) */
        {
            uint32_t ml;
            double bpm = (double)fl_vr_clampf(trk->params[FL_PARAM_BPM], 40.0f, 240.0f);
            for (ml = 0u; ml < FL_MOTION_LANE_COUNT; ++ml) {
                fl_motion_lane_t *ln = &trk->motion[ml];
                if (ln->enabled && ln->length >= 1u) {
                    uint32_t len = (ln->length <= FL_MOTION_STEPS) ? ln->length : FL_MOTION_STEPS;
                    double beats = (ln->div_beats > 0.05f) ? (double)ln->div_beats : 0.25;
                    double inc = ((double)chunk / mgr->sample_rate) * (bpm / 60.0) / beats;
                    uint32_t idx;
                    float target, sm;
                    ln->phase += inc;
                    if (ln->phase >= (double)len) { ln->phase = fmod(ln->phase, (double)len); }
                    idx = (uint32_t)ln->phase % len;
                    target = fl_vr_clampf(ln->steps[idx], -1.0f, 1.0f);
                    sm = 1.0f - fl_vr_clampf(ln->smooth, 0.0f, 0.96f);
                    ln->cur_val += sm * (target - ln->cur_val);
                } else {
                    ln->cur_val = 0.0f;
                }
            }
            if (trk->auto_lane.enabled) {
                float al_val = fl_auto_lane_process(&trk->auto_lane, mgr->sample_rate, (float)bpm, chunk);
                fl_param_id_t pid = (fl_param_id_t)trk->auto_lane.target_param_id;
                if ((pid >= FL_PARAM_MACRO_0 && pid <= FL_PARAM_MACRO_7) ||
                    pid == FL_PARAM_FILTER_CUTOFF || pid == FL_PARAM_FILTER_RESO ||
                    pid == FL_PARAM_ENGINE_MORPH || pid == FL_PARAM_FX_MIX ||
                    pid == FL_PARAM_FX2_MIX || pid == FL_PARAM_FX3_MIX) {
                    trk->params[pid] = fl_param_from_normalized(pid, al_val);
                }
            }
        }

        flavour = trk->params[FL_PARAM_VOICE_FLAVOUR];
        memset(srcs, 0, sizeof(srcs));
        srcs[FL_MOD_SRC_NONE] = 0.0f;
        srcs[FL_MOD_SRC_ENV_AMP] = amp_env[chunk - 1u];
        srcs[FL_MOD_SRC_ENV_MOD] = env_mod_val;
        srcs[FL_MOD_SRC_MSEG] = mseg_val;
        srcs[FL_MOD_SRC_LFO1] = lfo1_val;
        srcs[FL_MOD_SRC_LFO2] = lfo2_val;
        srcs[FL_MOD_SRC_VELOCITY] = v->velocity;
        srcs[FL_MOD_SRC_MPE_PRESSURE] = v->pressure;
        srcs[FL_MOD_SRC_MPE_SLIDE] = v->slide;
        srcs[FL_MOD_SRC_MPE_PITCH] = v->bend_semitones / trk->params[FL_PARAM_MPE_PITCH_RANGE];
        srcs[FL_MOD_SRC_KEYTRACK] = ((float)v->note - 60.0f) / 60.0f;
        srcs[FL_MOD_SRC_MOD_WHEEL] = v->mod_wheel;
        srcs[FL_MOD_SRC_FLAVOUR] = v->flavour_seed * flavour;
        srcs[FL_MOD_SRC_RANDOM] = v->rand_seed;
        srcs[FL_MOD_SRC_SLOPE_GEN] = slope4[0];
        srcs[FL_MOD_SRC_NPU_X] = mgr->npu_x;
        srcs[FL_MOD_SRC_NPU_Y] = mgr->npu_y;
        srcs[FL_MOD_SRC_LFO3] = lfo3_val;
        srcs[FL_MOD_SRC_ENV_AUX] = env_aux_val;
        srcs[FL_MOD_SRC_MOTION_1] = trk->motion[0].cur_val;
        srcs[FL_MOD_SRC_MOTION_2] = trk->motion[1].cur_val;
        srcs[FL_MOD_SRC_MOTION_3] = trk->motion[2].cur_val;
        srcs[FL_MOD_SRC_MOTION_4] = trk->motion[3].cur_val;
        srcs[FL_MOD_SRC_TIDE1] = trk->organic_mod.tide_out[0];
        srcs[FL_MOD_SRC_TIDE2] = trk->organic_mod.tide_out[1];
        srcs[FL_MOD_SRC_TIDE3] = trk->organic_mod.tide_out[2];
        srcs[FL_MOD_SRC_SWARM] = trk->organic_mod.swarm_out[vi & 7u];
        srcs[FL_MOD_SRC_VEL_INV] = 1.0f - v->velocity;
        for (d = 0u; d < 8u; ++d) {
            srcs[FL_MOD_SRC_MACRO_0 + d] = trk->params[(uint32_t)FL_PARAM_MACRO_0 + d];
        }
        {
            double bpm_cur = (double)fl_vr_clampf(trk->params[FL_PARAM_BPM], 40.0f, 240.0f);
            double cyc = fmod(((double)v->age * 0.125) + (double)mgr->note_counter * (bpm_cur / 960.0), 1.0);
            srcs[FL_MOD_SRC_BPM_PHASE] = (float)cyc;
            srcs[FL_MOD_SRC_CHAOS] = sinf((float)(cyc * 6.28318530718) + lfo1_val * 2.1f + lfo2_val * 1.7f);
            srcs[FL_MOD_SRC_VOICE_ID] = ((float)vi / (float)(FL_MAX_VOICES - 1u)) * 2.0f - 1.0f;
        }
        fl_smat_eval_rt(&trk->smat, srcs, dsts, (double)chunk / mgr->sample_rate);
        /* 1-pole TPT slew smoothing on SMAT 40 destinations (~2 ms zip-free control). */
        {
            float sm_a = (float)(1.0 - exp(-1.0 / (mgr->sample_rate * 0.002 / (double)chunk)));
            if (!isfinite(sm_a) || sm_a < 0.05f) { sm_a = 0.25f; }
            if (sm_a > 1.0f) { sm_a = 1.0f; }
            for (d = 0u; d < (uint32_t)FL_MOD_DST_COUNT; ++d) {
                float prev = trk->last_mod_dsts[d];
                float cur = isfinite(dsts[d]) ? dsts[d] : 0.0f;
                float next = prev + sm_a * (cur - prev);
                trk->last_mod_dsts[d] = next;
                dsts[d] = next;
            }
        }

        if (dsts[FL_MOD_DST_LFO1_RATE] != 0.0f) {
            double mod_rate = (double)trk->params[FL_PARAM_LFO1_RATE_HZ] *
                              pow(2.0, (double)dsts[FL_MOD_DST_LFO1_RATE] * 2.0);
            fl_lfo_set_rate(&v->lfo1, mod_rate);
        }

        float artic_gain = 1.0f;
        float fl_pan_off = 0.0f;
        float fl_det_off = 0.0f;
        float fl_cut_off = 0.0f;
        float fl_m0_off = 0.0f;
        float binaural = fl_vr_clampf(trk->params[FL_PARAM_VOICE_BINAURAL], 0.0f, 1.0f);
        float alg_morph = fl_vr_clampf(trk->params[FL_PARAM_FM_ALG_MORPH], 0.0f, 1.0f);
        /* v2.6.0 Wave 5: Waldorf Iridium MK2 Per-Note Parameter Locks (FLAV_LOCK) */
        {
            const fl_flav_lock_entry_t *flk = &trk->flav_lock.entries[v->note & 0x7Fu];
            if (flk->active) {
                fl_det_off = flk->detune_cents;
                fl_pan_off = flk->pan_off;
                fl_cut_off = flk->cutoff_off_oct * 0.25f;
                fl_m0_off = flk->macro0_off;
                artic_gain *= powf(10.0f, fl_vr_clampf(flk->gain_db, -12.0f, 12.0f) * 0.05f);
            }
        }
        /* v2.6.0 Wave 5: ASM Leviasynth Binaural opposing L/R voice detune & pan spread */
        if (binaural > 0.001f) {
            float sign = (vi & 1u) ? 1.0f : -1.0f;
            fl_det_off += sign * 6.0f * binaural;
            fl_pan_off += sign * 0.45f * binaural;
        }
        memset(&rctx, 0, sizeof(rctx));
        pitch_midi = v->current_midi + v->bend_semitones + dsts[FL_MOD_DST_PITCH_SEMITONES] * 12.0f;
        /* v2.6.1: Expressive String Articulations (14) + AT->Palm Mute + MW->Pinch Harmonic */
        {
            const fl_play_artic_cfg_t *pa = &trk->play_artic;
            float age_ramp = (v->age < 240u) ? ((float)v->age / 240.0f) : 1.0f;
            switch (pa->string_art) {
            case 1u: /* PALM MUTE */
                artic_gain *= 0.78f;
                fl_cut_off -= 0.25f;
                break;
            case 2u: /* HARMONIC */
                pitch_midi += 12.0f;
                break;
            case 3u: /* SLIDE UP (-2 -> 0 st over ~50 ms) */
                pitch_midi -= 2.0f * (1.0f - age_ramp);
                break;
            case 4u: /* SLIDE DN (+2 -> 0 st over ~50 ms) */
                pitch_midi += 2.0f * (1.0f - age_ramp);
                break;
            case 5u: /* HAMMER-ON (softer attack) */
                artic_gain *= (0.65f + 0.35f * age_ramp);
                break;
            case 6u: /* PULL-OFF (lighter transient + slight brightness dip) */
                artic_gain *= 0.86f;
                fl_cut_off -= 0.10f;
                break;
            case 7u: /* BEND +2 */
                pitch_midi += 2.0f * (v->age < 120u ? ((float)v->age / 120.0f) : 1.0f);
                break;
            case 8u: /* VIBRATO */
            case 13u: /* REPIQUE */
                pitch_midi += 0.22f * sinf((float)v->age * 0.08f);
                break;
            case 9u: /* DEAD NOTE */
                artic_gain *= 0.55f;
                fl_cut_off -= 0.40f;
                break;
            case 10u: /* STRUM DN */
                pitch_midi -= 0.04f * (float)(vi & 3u);
                fl_pan_off += ((float)(vi & 3u) - 1.5f) * 0.10f;
                break;
            case 11u: /* STRUM UP */
                pitch_midi += 0.04f * (float)(vi & 3u);
                fl_pan_off -= ((float)(vi & 3u) - 1.5f) * 0.10f;
                break;
            case 12u: /* RASGUEO (bright rhythmic burst feel) */
                artic_gain *= (0.85f + 0.18f * sinf((float)v->age * 0.25f));
                fl_cut_off += 0.18f;
                break;
            default:
                break;
            }
            if (pa->mw_pinch_hrm && v->mod_wheel > 0.35f) {
                pitch_midi += (v->mod_wheel > 0.72f) ? 12.0f : 7.0f;
            }
            if (pa->at_palm_mute && v->pressure > 0.25f) {
                artic_gain *= fl_vr_clampf(1.0f - (v->pressure - 0.25f) * 0.55f, 0.35f, 1.0f);
            }
        }
        rctx.freq_hz = fl_tuning_midi_to_hz(&mgr->tuning, pitch_midi);
        rctx.detune_cents = trk->params[FL_PARAM_OSC_DETUNE_CENTS] +
                            dsts[FL_MOD_DST_DETUNE_CENTS] * 100.0f +
                            v->flavour_seed * flavour * 12.0f + fl_det_off;
        rctx.waveform = trk->params[FL_PARAM_OSC_WAVEFORM];
        rctx.pulse_width = fl_vr_clampf(trk->params[FL_PARAM_OSC_PULSE_WIDTH] + dsts[FL_MOD_DST_PULSE_WIDTH] * 0.4f, 0.05f, 0.95f);
        rctx.mod_cutoff = env_mod_val * 0.5f + fl_cut_off;
        rctx.mod_timbre = fl_vr_clampf(v->slide + v->flavour_seed * flavour * 0.04f + alg_morph * 0.35f, 0.0f, 1.0f);
        rctx.aftertouch = fl_vr_clampf(v->pressure, 0.0f, 1.0f);
        rctx.velocity = v->velocity;
        rctx.sample_rate = mgr->sample_rate;
        rctx.voice_index = vi;
        rctx.active_voices = cur_active;
        rctx.note = v->note;
        rctx.gate = (v->state == FL_VOICE_ACTIVE) ? 1u : 0u;
        rctx.track_params = trk->params;
        rctx.track_param_count = (uint32_t)FL_PARAM_COUNT;
        rctx.deep_parity = &trk->deep_parity;
        if (mgr->ext_in_l != NULL) {
            rctx.audio_in_l = mgr->ext_in_l + mgr->ext_in_offset;
        }
        if (mgr->ext_in_r != NULL) {
            rctx.audio_in_r = mgr->ext_in_r + mgr->ext_in_offset;
        }
        fl_vr_fill_macros(trk->params, &rctx);
        for (d = 0u; d < 4u; ++d) {
            rctx.macro[d] = fl_vr_clampf(rctx.macro[d] + dsts[FL_MOD_DST_MACRO_0 + d] * 0.5f + ((d == 0u) ? fl_m0_off : 0.0f), 0.0f, 1.0f);
            rctx.macro[4u + d] = fl_vr_clampf(rctx.macro[4u + d] + dsts[FL_MOD_DST_MACRO_4 + d] * 0.5f, 0.0f, 1.0f);
        }
        /* v2.6.1: Strike position offset on physical percussion engines (PLATE-2D/PHISEM/MODAL-BAR) */
        if (v->engine_idx == 14u || v->engine_idx == 22u || v->engine_idx == 50u || v->engine_idx == 52u) {
            float sp_off = (trk->play_artic.strike_pos - 0.35f) * 0.6f;
            rctx.macro[2] = fl_vr_clampf(rctx.macro[2] + sp_off, 0.0f, 1.0f);
        }
        if (trk->play_artic.string_art == 5u || trk->play_artic.string_art == 10u ||
            trk->play_artic.string_art == 11u || trk->play_artic.string_art == 12u) {
            float pick_boost = (trk->play_artic.string_art == 12u) ? 0.22f :
                               ((trk->play_artic.string_art == 5u) ? -0.10f : 0.12f);
            rctx.mod_timbre = fl_vr_clampf(rctx.mod_timbre + pick_boost, 0.0f, 1.0f);
        }

        float g_eng_a = fl_engine_loudness_trim(v->engine_idx);
        memset(v_l, 0, chunk * sizeof(float));
        memset(v_r, 0, chunk * sizeof(float));
        vt_a = (v->engine_idx < mgr->engine_count) ? mgr->engines[v->engine_idx] : NULL;
        if (vt_a != NULL && vt_a->voice_render != NULL) {
            vt_a->voice_render(fl_vr_state_a(mgr, vi), mgr->engine_shared[v->engine_idx],
                               &rctx, v_l, v_r, chunk);
            for (s = 0u; s < chunk; ++s) {
                v_l[s] *= g_eng_a;
                v_r[s] *= g_eng_a;
            }
        }
        if (v->dual_active) {
            morph = fl_vr_clampf(trk->params[FL_PARAM_ENGINE_MORPH] + dsts[FL_MOD_DST_ENGINE_MORPH] * 0.5f, 0.0f, 1.0f);
            vt_b = (v->engine_b_idx < mgr->engine_count) ? mgr->engines[v->engine_b_idx] : NULL;
            if (vt_b != NULL && vt_b->voice_render != NULL && morph > 0.001f) {
                uint32_t droute = (uint32_t)floorf(fl_vr_clampf(trk->params[FL_PARAM_DUAL_ROUTE], 0.0f, 3.0f) + 0.5f);
                float ga = cosf(morph * (float)FL_HALF_PI);
                float gb = sinf(morph * (float)FL_HALF_PI) * fl_engine_loudness_trim(v->engine_b_idx);
                float trim_b = fl_engine_loudness_trim(v->engine_b_idx);
                memset(b_l, 0, chunk * sizeof(float));
                memset(b_r, 0, chunk * sizeof(float));
                vt_b->voice_render(fl_vr_state_b(mgr, vi), mgr->engine_shared[v->engine_b_idx],
                                   &rctx, b_l, b_r, chunk);
                /* v2.6.0 Wave 5: MiniFreak 49 Dual-Engine Routing (0=MORPH, 1=RING, 2=FM, 3=SERIES) */
                for (s = 0u; s < chunk; ++s) {
                    float al = v_l[s], ar = v_r[s];
                    float bl = b_l[s], br = b_r[s];
                    if (droute == 1u) { /* RING A x B */
                        v_l[s] = al * (1.0f - morph) + (al * bl * trim_b * 1.4f) * morph;
                        v_r[s] = ar * (1.0f - morph) + (ar * br * trim_b * 1.4f) * morph;
                    } else if (droute == 2u) { /* FM A -> B */
                        v_l[s] = al * (1.0f - morph) + tanhf(bl * trim_b + al * 2.2f * morph) * 0.72f * morph;
                        v_r[s] = ar * (1.0f - morph) + tanhf(br * trim_b + ar * 2.2f * morph) * 0.72f * morph;
                    } else if (droute == 3u) { /* SERIES A -> B */
                        v_l[s] = tanhf((al + bl * trim_b * morph) * (1.0f + morph * 0.85f)) * 0.75f;
                        v_r[s] = tanhf((ar + br * trim_b * morph) * (1.0f + morph * 0.85f)) * 0.75f;
                    } else { /* 0: Equal-Power MORPH */
                        v_l[s] = al * ga + bl * gb;
                        v_r[s] = ar * ga + br * gb;
                    }
                }
            }
        }

        pan = fl_vr_clampf(v->pan + dsts[FL_MOD_DST_PAN] + v->flavour_seed * flavour * 0.15f + fl_pan_off, -1.0f, 1.0f);
        theta = (float)FL_HALF_PI_HALF * (pan + 1.0f);
        gain_l = cosf(theta);
        gain_r = sinf(theta);
        amp_mod = fl_vr_clampf(1.0f + dsts[FL_MOD_DST_AMP_GAIN], 0.0f, 2.0f) * artic_gain;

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
            trk_l[t][s] += sl;
            trk_r[t][s] += sr_val;
        }

        if (!fl_env_dadsr_is_active(&v->env_amp)) {
            v->state = FL_VOICE_IDLE;
            v->last_out_l = 0.0f;
            v->last_out_r = 0.0f;
        } else {
            total_active++;
        }
    }
    mgr->active_count = total_active;
}

void fl_voice_mgr_render(fl_voice_mgr_t *mgr, float *out_l, float *out_r, uint32_t frames)
{
    uint32_t pos = 0u;
    if (mgr == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    while (pos < frames) {
        uint32_t chunk = frames - pos;
        float buf_l[FL_MAX_TRACKS][FL_VOICE_SUBBLOCK];
        float buf_r[FL_MAX_TRACKS][FL_VOICE_SUBBLOCK];
        float *ptrs_l[FL_MAX_TRACKS];
        float *ptrs_r[FL_MAX_TRACKS];
        uint8_t active[FL_MAX_TRACKS];
        uint32_t voices[FL_MAX_TRACKS];
        uint32_t t, s;

        if (chunk > FL_VOICE_SUBBLOCK) { chunk = FL_VOICE_SUBBLOCK; }
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            ptrs_l[t] = buf_l[t];
            ptrs_r[t] = buf_r[t];
        }
        fl_voice_mgr_render_tracks(mgr, ptrs_l, ptrs_r, active, voices, chunk);
        memset(out_l + pos, 0, chunk * sizeof(float));
        memset(out_r + pos, 0, chunk * sizeof(float));
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            if (!active[t]) { continue; }
            for (s = 0u; s < chunk; ++s) {
                out_l[pos + s] += buf_l[t][s];
                out_r[pos + s] += buf_r[t][s];
            }
        }
        pos += chunk;
    }
}
