/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_core_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FL_V2_VERSION_STR     "3.0.1"
#define FL_V2_MIN_SAMPLE_RATE 8000.0
#define FL_V2_MAX_SAMPLE_RATE 384000.0

static int fl_is_global_param(fl_param_id_t id)
{
    return (id == FL_PARAM_MASTER_GAIN || id == FL_PARAM_MASTER_LIMITER ||
            id == FL_PARAM_PRESET_FX_MODE || id == FL_PARAM_BPM);
}

void fl_core_drain_events(fl_core_t *core)
{
    fl_rt_event_t ev;
    while (fl_spsc_pop(&core->event_q, &ev)) {
        switch ((fl_rt_event_type_t)ev.type) {
        case FL_RT_EVENT_PARAM:
            fl_voice_mgr_set_param(&core->voice_mgr, (fl_param_id_t)ev.id, ev.value);
            break;
        case FL_RT_EVENT_TRACK_PARAM:
            fl_voice_mgr_set_track_param(&core->voice_mgr,
                                         (ev.id >> 16u) & 0x07u,
                                         (fl_param_id_t)(ev.id & 0xFFFFu),
                                         ev.value);
            break;
        case FL_RT_EVENT_NOTE_ON: {
            uint8_t ch = (uint8_t)((ev.id >> 8u) & 0x0Fu);
            uint8_t note = (uint8_t)(ev.id & 0x7Fu);
            uint32_t trk = (((ev.id >> 16u) & 1u) != 0u) ? ((ev.id >> 17u) & 0x07u)
                                                         : core->voice_mgr.active_track;
            if (trk < FL_MAX_TRACKS) {
                fl_play_artic_cfg_t *pa = &core->play_artic_cfg[trk];
                fl_play_artic_rt_t *prt = &core->play_artic_rt[trk];
                if (pa->keyswitch_en && note >= FL_PLAY_ARTIC_KS_LO && note <= FL_PLAY_ARTIC_KS_HI) {
                    pa->string_art = (uint8_t)(note - FL_PLAY_ARTIC_KS_LO);
                    break;
                }
                if (pa->hh_choke_en && (note == FL_MIDI_HH_CLOSED || note == FL_MIDI_HH_PEDAL)) {
                    fl_voice_mgr_note_off(&core->voice_mgr, ch, FL_MIDI_HH_OPEN);
                }
                if (pa->flam_en && ev.value > 0.05f) {
                    float grace = ev.value * 0.55f;
                    fl_voice_mgr_note_on_track(&core->voice_mgr, trk, ch, note, grace);
                    prt->flam_pending = 1u;
                    prt->flam_channel = ch;
                    prt->flam_note = note;
                    prt->flam_vel = ev.value;
                    prt->flam_countdown = (uint32_t)(core->sample_rate * 0.002 + 0.5);
                }
                if (pa->note_repeat_div != 0u) {
                    prt->nr_held = 1u;
                    prt->nr_channel = ch;
                    prt->nr_note = note;
                    prt->nr_vel = ev.value;
                    prt->nr_countdown = fl_note_repeat_period_samples(
                        pa->note_repeat_div, core->voice_mgr.tracks[trk].params[FL_PARAM_BPM], core->sample_rate);
                }
            }
            if (trk < FL_MAX_TRACKS && core->arp[trk].cfg.enabled != 0u) {
                fl_arp_note_on(&core->arp[trk], note, (uint8_t)(ev.value * 127.0f + 0.5f));
            } else if (!(trk < FL_MAX_TRACKS && core->play_artic_rt[trk].flam_pending &&
                         core->play_artic_rt[trk].flam_note == note)) {
                if (((ev.id >> 16u) & 1u) != 0u) {
                    fl_voice_mgr_note_on_track(&core->voice_mgr, trk, ch, note, ev.value);
                } else {
                    fl_voice_mgr_note_on(&core->voice_mgr, ch, note, ev.value);
                }
            }
            break;
        }
        case FL_RT_EVENT_NOTE_OFF: {
            uint8_t ch = (uint8_t)((ev.id >> 8u) & 0x0Fu);
            uint8_t note = (uint8_t)(ev.id & 0x7Fu);
            uint32_t ti;
            for (ti = 0u; ti < FL_MAX_TRACKS; ++ti) {
                if (core->play_artic_rt[ti].nr_note == note &&
                    core->play_artic_rt[ti].nr_channel == ch) {
                    core->play_artic_rt[ti].nr_held = 0u;
                }
                if (core->arp[ti].cfg.enabled != 0u &&
                    (ti == core->voice_mgr.active_track ||
                     core->voice_mgr.tracks[ti].midi_channel == ch ||
                     core->voice_mgr.tracks[ti].part_mode == 0u)) {
                    fl_arp_note_off(&core->arp[ti], note);
                }
            }
            FL_ATOMIC_STORE(&core->poly_at[ch & 0x0Fu][note & 0x7Fu], fl_f2u(0.0f), FL_MO_RELEASE);
            fl_voice_mgr_note_off(&core->voice_mgr, ch, note);
            break;
        }
        case FL_RT_EVENT_ALL_NOTES_OFF: {
            uint32_t ti;
            for (ti = 0u; ti < FL_MAX_TRACKS; ++ti) {
                fl_arp_reset(&core->arp[ti]);
            }
            fl_voice_mgr_all_notes_off(&core->voice_mgr);
            break;
        }
        case FL_RT_EVENT_MPE_PITCH:
            fl_voice_mgr_mpe_pitch(&core->voice_mgr, (uint8_t)(ev.id & 0x0Fu), ev.value);
            break;
        case FL_RT_EVENT_MPE_PRESSURE:
            fl_voice_mgr_mpe_pressure(&core->voice_mgr, (uint8_t)(ev.id & 0x0Fu), ev.value);
            break;
        case FL_RT_EVENT_MPE_SLIDE:
            fl_voice_mgr_mpe_slide(&core->voice_mgr, (uint8_t)(ev.id & 0x0Fu), ev.value);
            break;
        case FL_RT_EVENT_MOD_WHEEL:
            fl_voice_mgr_mod_wheel(&core->voice_mgr, (uint8_t)(ev.id & 0x0Fu), ev.value);
            break;
        case FL_RT_EVENT_SMAT_SLOT:
            fl_voice_mgr_set_smat_slot(&core->voice_mgr, ev.id & 0xFFu,
                                       (fl_mod_src_t)((ev.id >> 8u) & 0xFFu),
                                       (fl_mod_dst_t)((ev.id >> 16u) & 0xFFu),
                                       (fl_mod_src_t)((ev.id >> 24u) & 0xFFu),
                                       ev.value);
            break;
        case FL_RT_EVENT_SMAT_SLOT_EX: {
            uint32_t trk = (ev.id >> 24u) & 0x07u;
            fl_voice_mgr_set_track_smat_slot_ex(&core->voice_mgr, trk,
                ev.id & 0x3Fu,
                (fl_mod_src_t)((ev.id >> 6u) & 0x3Fu),
                (fl_mod_dst_t)((ev.id >> 12u) & 0x3Fu),
                (fl_mod_src_t)((ev.id >> 18u) & 0x3Fu),
                ev.value,
                (fl_mod_curve_t)(ev.aux & 0x07u),
                (fl_mod_polarity_t)((ev.id >> 28u) & 0x03u),
                (uint8_t)((ev.id >> 27u) & 1u));
            break;
        }
        case FL_RT_EVENT_TRACK_SELECT:
            fl_voice_mgr_set_active_track(&core->voice_mgr, ev.id & 0x07u);
            break;
        case FL_RT_EVENT_TRACK_ENABLE:
            fl_voice_mgr_set_track_enabled(&core->voice_mgr, ev.id & 0x07u, ev.value >= 0.5f ? 1u : 0u);
            break;
        case FL_RT_EVENT_TRACK_MIX:
            fl_voice_mgr_set_track_mix(&core->voice_mgr, ev.id & 0x07u, (ev.id >> 8u) & 0x03u, ev.value);
            break;
        case FL_RT_EVENT_TRACK_PART:
            fl_voice_mgr_set_track_part(&core->voice_mgr, ev.id & 0x07u,
                                        (uint8_t)((ev.id >> 8u) & 0xFFu),
                                        (uint8_t)ev.value,
                                        (uint8_t)((ev.id >> 16u) & 0x7Fu),
                                        (uint8_t)((ev.id >> 24u) & 0x7Fu));
            break;
        case FL_RT_EVENT_ROUTE_FOLLOW:
            fl_voice_mgr_set_route_follow(&core->voice_mgr, ev.id ? 1u : 0u);
            break;
        case FL_RT_EVENT_NONE:
        default:
            break;
        }
    }
}

const char *fl_core_version_string(void) { return FL_V2_VERSION_STR; }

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
    uint32_t max_frames = 512u, i, t;
    const fl_engine_vtable_t *single_engine = NULL;
    const fl_engine_vtable_t *const *engine_list = NULL;
    uint32_t engine_count = 0u;

    if (config != NULL) {
        if (isfinite(config->sample_rate) && config->sample_rate >= FL_V2_MIN_SAMPLE_RATE &&
            config->sample_rate <= FL_V2_MAX_SAMPLE_RATE) {
            sr = config->sample_rate;
        } else {
            return NULL;
        }
        if (config->max_block_frames > 0u) { max_frames = config->max_block_frames; }
        single_engine = config->engine;
        engine_list = config->engines;
        engine_count = config->engine_count;
    }

    core = (fl_core_t *)calloc(1u, sizeof(*core));
    if (core == NULL) { return NULL; }
    core->sample_rate = sr;
    core->max_block_frames = max_frames;
    if (config != NULL) { core->hal = config->hal; }
    else { core->hal.abi_version = FL_HAL_ABI_VERSION; }

    fl_spsc_init(&core->event_q);
    fl_tuning_init_12tet(&core->shadow_tuning, 440.0f);
    FL_ATOMIC_INIT(&core->tuning_seq, 0u);
    FL_ATOMIC_INIT(&core->active_track_mirror, 0u);
    FL_ATOMIC_INIT(&core->active_voices_mirror, 0u);
    FL_ATOMIC_INIT(&core->tel_m_lufs, fl_f2u(-70.0f));
    FL_ATOMIC_INIT(&core->tel_s_lufs, fl_f2u(-70.0f));
    FL_ATOMIC_INIT(&core->tel_i_lufs, fl_f2u(-70.0f));
    FL_ATOMIC_INIT(&core->tel_tp_db, fl_f2u(-120.0f));
    FL_ATOMIC_INIT(&core->tel_tp_hold_db, fl_f2u(-120.0f));
    FL_ATOMIC_INIT(&core->tel_lim_gr_db, fl_f2u(0.0f));
    FL_ATOMIC_INIT(&core->tel_dyneq_mask, 0u);
    FL_ATOMIC_INIT(&core->tel_dispr_fc, fl_f2u(1000.0f));
    FL_ATOMIC_INIT(&core->tel_dispr_r, fl_f2u(0.0f));
    FL_ATOMIC_INIT(&core->tel_dispr_stages, 0u);
    FL_ATOMIC_INIT(&core->scope_wpos, 0u);
    for (i = 0u; i < FL_DYNEQ_BANDS; ++i) { FL_ATOMIC_INIT(&core->tel_dyneq_gr[i], fl_f2u(0.0f)); }

    fl_tp_limiter_init(&core->master_limiter, sr, -1.0f);
    fl_fx_rack_init(&core->fx_rack, sr);
    fl_send_bus_init(core, sr);
    fl_mod_sync_init(&core->mod_sync, sr);
    fl_gm_bus_init(&core->gm_bus, sr);
    fl_core_ext_init(core, sr);
    for (t = 0u; t < FL_MAX_TRACKS; ++t) { fl_track_dsp_init(&core->track_dsp[t], sr); }

    if (engine_list != NULL && engine_count > 0u) {
        if (!fl_voice_mgr_init(&core->voice_mgr, sr, engine_list, engine_count)) { free(core); return NULL; }
    } else if (single_engine != NULL) {
        const fl_engine_vtable_t *one[1] = { single_engine };
        if (!fl_voice_mgr_init(&core->voice_mgr, sr, one, 1u)) { free(core); return NULL; }
    } else if (!fl_voice_mgr_init(&core->voice_mgr, sr, NULL, 0u)) {
        free(core);
        return NULL;
    }

    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_track_shadow_t *sh = &core->trk_shadow[t];
        FL_ATOMIC_INIT(&sh->enabled, (t == 0u) ? 1u : 0u);
        FL_ATOMIC_INIT(&sh->muted, 0u);
        FL_ATOMIC_INIT(&sh->solo, 0u);
        sh->mutate_rng = 0x51A7F00Du + t * 0x9E3779B9u;
        fl_smat_init(&sh->smat);
        FL_ATOMIC_INIT(&sh->active_voices, 0u);
        FL_ATOMIC_INIT(&sh->peak_l, fl_f2u(0.0f));
        FL_ATOMIC_INIT(&sh->peak_r, fl_f2u(0.0f));
        for (i = 0u; i < (uint32_t)FL_MOD_DST_COUNT; ++i) { FL_ATOMIC_INIT(&sh->mod_dsts[i], fl_f2u(0.0f)); }
        for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
            const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)i);
            FL_ATOMIC_INIT(&sh->params[i], fl_f2u(desc != NULL ? desc->default_val : 0.0f));
        }
    }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_play_artic_default(&core->play_artic_cfg[t]);
        fl_play_artic_default(&core->play_artic_shadow[t]);
        fl_play_artic_rt_reset(&core->play_artic_rt[t]);
        FL_ATOMIC_INIT(&core->play_artic_dirty[t], 0u);
        for (i = 0u; i < 6u; ++i) { FL_ATOMIC_INIT(&core->arp_tel[t][i], 0u); }
    }
    fl_perf_init(core);
    fl_core_v28_init(core, sr);

    core->shadow_mseg_count = core->voice_mgr.mseg_node_count;
    for (i = 0u; i < core->shadow_mseg_count && i < FL_MSEG_MAX_NODES; ++i) {
        core->shadow_mseg[i] = core->voice_mgr.mseg_template[i];
    }
    if (core->hal.log.log_msg != NULL) {
        void *log_ctx = (core->hal.log.ctx != NULL) ? core->hal.log.ctx : core->hal.ctx;
        core->hal.log.log_msg(log_ctx, (int)FL_LOG_INFO, "fl_core_create: 8-track 32-voice instance ready");
    }
    return core;
}

void fl_core_destroy(fl_core_t *core)
{
    if (core == NULL) { return; }
    fl_core_ext_destroy(core);
    fl_voice_mgr_destroy(&core->voice_mgr);
    free(core);
}

void fl_core_set_active_track(fl_core_t *core, uint32_t track_idx)
{
    fl_rt_event_t ev;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    FL_ATOMIC_STORE(&core->active_track_mirror, track_idx, FL_MO_RELEASE);
    ev.type = (uint32_t)FL_RT_EVENT_TRACK_SELECT;
    ev.sample_offset = 0u;
    ev.id = track_idx;
    ev.value = 0.0f;
    ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

uint32_t fl_core_get_active_track(const fl_core_t *core)
{
    if (core == NULL) { return 0u; }
    return FL_ATOMIC_LOAD(&((fl_core_t *)core)->active_track_mirror, FL_MO_ACQUIRE);
}

void fl_core_set_track_enabled(fl_core_t *core, uint32_t track_idx, int enabled)
{
    fl_rt_event_t ev;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    FL_ATOMIC_STORE(&core->trk_shadow[track_idx].enabled, enabled ? 1u : 0u, FL_MO_RELEASE);
    ev.type = (uint32_t)FL_RT_EVENT_TRACK_ENABLE;
    ev.sample_offset = 0u;
    ev.id = track_idx;
    ev.value = enabled ? 1.0f : 0.0f;
    ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

int fl_core_get_track_enabled(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    return (int)FL_ATOMIC_LOAD(&((fl_core_t *)core)->trk_shadow[track_idx].enabled, FL_MO_ACQUIRE);
}

void fl_core_set_track_mix(fl_core_t *core, uint32_t track_idx,
                           float volume, float pan, int muted, int solo)
{
    fl_rt_event_t ev;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    FL_ATOMIC_STORE(&core->trk_shadow[track_idx].muted, muted ? 1u : 0u, FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->trk_shadow[track_idx].solo, solo ? 1u : 0u, FL_MO_RELEASE);
    ev.sample_offset = 0u;
    ev.aux = 0u;
    ev.type = (uint32_t)FL_RT_EVENT_TRACK_MIX;
    ev.id = track_idx;            ev.value = volume; (void)fl_spsc_push(&core->event_q, &ev);
    ev.id = track_idx | (1u<<8u); ev.value = pan;    (void)fl_spsc_push(&core->event_q, &ev);
    ev.id = track_idx | (2u<<8u); ev.value = muted ? 1.0f : 0.0f; (void)fl_spsc_push(&core->event_q, &ev);
    ev.id = track_idx | (3u<<8u); ev.value = solo ? 1.0f : 0.0f;  (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_set_track_part(fl_core_t *core, uint32_t track_idx,
                            uint8_t part_mode, uint8_t midi_ch,
                            uint8_t key_lo, uint8_t key_hi)
{
    fl_rt_event_t ev;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_TRACK_PART;
    ev.sample_offset = 0u;
    ev.id = track_idx | ((uint32_t)part_mode << 8u) |
            ((uint32_t)(key_lo & 0x7Fu) << 16u) | ((uint32_t)(key_hi & 0x7Fu) << 24u);
    ev.value = (float)(midi_ch & 0x0Fu);
    ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_set_route_follow(fl_core_t *core, int enabled)
{
    fl_rt_event_t ev;
    if (core == NULL) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_ROUTE_FOLLOW;
    ev.sample_offset = 0u;
    ev.id = enabled ? 1u : 0u;
    ev.value = 0.0f;
    ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_set_track_param(fl_core_t *core, uint32_t track_idx, fl_param_id_t id, float value)
{
    float sanitized;
    fl_rt_event_t ev;
    if (core == NULL || track_idx >= FL_MAX_TRACKS || (int)id < 0 || id >= FL_PARAM_COUNT) { return; }
    sanitized = fl_param_sanitize(id, value);
    if (fl_is_global_param(id)) {
        uint32_t t;
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            FL_ATOMIC_STORE(&core->trk_shadow[t].params[id], fl_f2u(sanitized), FL_MO_RELEASE);
        }
        ev.type = (uint32_t)FL_RT_EVENT_PARAM;
        ev.id = (uint32_t)id;
    } else {
        FL_ATOMIC_STORE(&core->trk_shadow[track_idx].params[id], fl_f2u(sanitized), FL_MO_RELEASE);
        ev.type = (uint32_t)FL_RT_EVENT_TRACK_PARAM;
        ev.id = (track_idx << 16u) | (uint32_t)id;
    }
    ev.sample_offset = 0u;
    ev.value = sanitized;
    ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

float fl_core_get_track_param(const fl_core_t *core, uint32_t track_idx, fl_param_id_t id)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || (int)id < 0 || id >= FL_PARAM_COUNT) {
        return 0.0f;
    }
    return fl_u2f(FL_ATOMIC_LOAD(&((fl_core_t *)core)->trk_shadow[track_idx].params[id], FL_MO_ACQUIRE));
}

void fl_core_set_param(fl_core_t *core, fl_param_id_t id, float value)
{
    if (core == NULL) { return; }
    fl_core_set_track_param(core, fl_core_get_active_track(core), id, value);
}

float fl_core_get_param(const fl_core_t *core, fl_param_id_t id)
{
    if (core == NULL) { return 0.0f; }
    return fl_core_get_track_param(core, fl_core_get_active_track(core), id);
}

void fl_core_note_on_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t velocity)
{
    fl_rt_event_t ev;
    if (core == NULL) { return; }
    if (velocity == 0u) { fl_core_note_off_ch(core, channel, note, 0u); return; }
    ev.type = (uint32_t)FL_RT_EVENT_NOTE_ON;
    ev.sample_offset = 0u;
    ev.id = ((uint32_t)(channel & 0x0Fu) << 8u) | (uint32_t)(note & 0x7Fu);
    ev.value = (float)velocity / 127.0f;
    ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_note_on_track(fl_core_t *core, uint32_t track_idx, uint8_t note, uint8_t velocity)
{
    fl_rt_event_t ev;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    if (velocity == 0u) { fl_core_note_off_ch(core, (uint8_t)track_idx, note, 0u); return; }
    ev.type = (uint32_t)FL_RT_EVENT_NOTE_ON;
    ev.sample_offset = 0u;
    ev.id = ((uint32_t)(track_idx & 0x0Fu) << 8u) | (uint32_t)(note & 0x7Fu) |
            (1u << 16u) | ((track_idx & 0x07u) << 17u);
    ev.value = (float)velocity / 127.0f;
    ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_note_off_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t release_vel)
{
    fl_rt_event_t ev;
    (void)release_vel;
    if (core == NULL) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_NOTE_OFF;
    ev.sample_offset = 0u;
    ev.id = ((uint32_t)(channel & 0x0Fu) << 8u) | (uint32_t)(note & 0x7Fu);
    ev.value = 0.0f;
    ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity) { fl_core_note_on_ch(core, 0u, note, velocity); }
void fl_core_note_off(fl_core_t *core, uint8_t note) { fl_core_note_off_ch(core, 0u, note, 0u); }

void fl_core_all_notes_off(fl_core_t *core)
{
    fl_rt_event_t ev = { (uint32_t)FL_RT_EVENT_ALL_NOTES_OFF, 0u, 0u, 0.0f, 0u };
    if (core != NULL) { (void)fl_spsc_push(&core->event_q, &ev); }
}

void fl_core_mpe_pitch_bend(fl_core_t *core, uint8_t channel, float semitones)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(semitones)) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_PITCH; ev.sample_offset = 0u; ev.id = channel & 0x0Fu; ev.value = semitones; ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mpe_pressure(fl_core_t *core, uint8_t channel, float pressure_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(pressure_01)) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_PRESSURE; ev.sample_offset = 0u; ev.id = channel & 0x0Fu; ev.value = pressure_01; ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mpe_slide(fl_core_t *core, uint8_t channel, float slide_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(slide_01)) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_SLIDE; ev.sample_offset = 0u; ev.id = channel & 0x0Fu; ev.value = slide_01; ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mod_wheel(fl_core_t *core, uint8_t channel, float mod_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(mod_01)) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_MOD_WHEEL; ev.sample_offset = 0u; ev.id = channel & 0x0Fu; ev.value = mod_01; ev.aux = 0u;
    (void)fl_spsc_push(&core->event_q, &ev);
}

int fl_core_set_smat_slot_ex(fl_core_t *core, uint32_t track_idx, uint32_t slot,
                             fl_mod_src_t src, fl_mod_dst_t dst, fl_mod_src_t via,
                             float amount, fl_mod_curve_t curve,
                             fl_mod_polarity_t polarity, int bypass)
{
    fl_rt_event_t ev;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    if (!fl_smat_set_slot_ex(&core->trk_shadow[track_idx].smat, slot, src, dst, via,
                             amount, curve, polarity, bypass ? 1u : 0u)) {
        return 0;
    }
    ev.type = (uint32_t)FL_RT_EVENT_SMAT_SLOT_EX;
    ev.sample_offset = 0u;
    ev.id = (slot & 0x3Fu) | (((uint32_t)src & 0x3Fu) << 6u) | (((uint32_t)dst & 0x3Fu) << 12u) |
            (((uint32_t)via & 0x3Fu) << 18u) | ((track_idx & 0x07u) << 24u) |
            ((bypass ? 1u : 0u) << 27u) | (((uint32_t)polarity & 0x03u) << 28u);
    ev.value = core->trk_shadow[track_idx].smat.slots[slot].amount;
    ev.aux = (uint32_t)curve & 0x07u;
    (void)fl_spsc_push(&core->event_q, &ev);
    return 1;
}

int fl_core_set_smat_slot(fl_core_t *core, uint32_t slot, fl_mod_src_t src,
                          fl_mod_dst_t dst, fl_mod_src_t via, float amount)
{
    if (core == NULL) { return 0; }
    return fl_core_set_smat_slot_ex(core, fl_core_get_active_track(core), slot, src, dst, via,
                                    amount, FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 0);
}

int fl_core_get_smat_slot(const fl_core_t *core, uint32_t track_idx, uint32_t slot,
                          fl_smat_slot_t *out_slot)
{
    if (core == NULL || out_slot == NULL || track_idx >= FL_MAX_TRACKS || slot >= FL_SMAT_MAX_SLOTS) {
        return 0;
    }
    *out_slot = core->trk_shadow[track_idx].smat.slots[slot];
    return 1;
}

void fl_core_get_arp_telemetry(const fl_core_t *core, uint32_t track,
                               fl_arp_vis_telemetry_t *out)
{
    fl_core_t *m = (fl_core_t *)core;
    uint32_t packed;
    if (out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    if (m == NULL || track >= FL_MAX_TRACKS) { return; }
    out->step_counter   = FL_ATOMIC_LOAD(&m->arp_tel[track][0], FL_MO_ACQUIRE);
    out->euclid_step    = FL_ATOMIC_LOAD(&m->arp_tel[track][1], FL_MO_ACQUIRE);
    out->pattern_idx    = FL_ATOMIC_LOAD(&m->arp_tel[track][2], FL_MO_ACQUIRE);
    out->held_count     = FL_ATOMIC_LOAD(&m->arp_tel[track][3], FL_MO_ACQUIRE);
    out->triggers_fired = FL_ATOMIC_LOAD(&m->arp_tel[track][4], FL_MO_ACQUIRE);
    packed              = FL_ATOMIC_LOAD(&m->arp_tel[track][5], FL_MO_ACQUIRE);
    out->last_note      = (uint8_t)(packed & 0xFFu);
    out->last_vel       = (uint8_t)((packed >> 8u) & 0xFFu);
    out->mode           = (uint8_t)((packed >> 16u) & 0xFFu);
    out->enabled        = (uint8_t)((packed >> 24u) & 0xFFu);
}

int fl_core_set_play_artic(fl_core_t *core, uint32_t track, const fl_play_artic_cfg_t *cfg)
{
    fl_play_artic_cfg_t san;
    if (core == NULL || cfg == NULL || track >= FL_MAX_TRACKS) { return 0; }
    san = *cfg;
    fl_play_artic_sanitize(&san);
    core->play_artic_shadow[track] = san;
    FL_ATOMIC_STORE(&core->play_artic_dirty[track], 1u, FL_MO_RELEASE);
    return 1;
}

int fl_core_get_play_artic(const fl_core_t *core, uint32_t track, fl_play_artic_cfg_t *out)
{
    if (core == NULL || out == NULL || track >= FL_MAX_TRACKS) { return 0; }
    *out = core->play_artic_shadow[track];
    return 1;
}

uint32_t fl_core_engine_count(const fl_core_t *core) { return (core != NULL) ? core->voice_mgr.engine_count : 0u; }

const char *fl_core_engine_name(const fl_core_t *core, uint32_t idx)
{
    if (core == NULL || idx >= core->voice_mgr.engine_count || core->voice_mgr.engines[idx] == NULL) { return NULL; }
    return core->voice_mgr.engines[idx]->name;
}

uint32_t fl_core_active_voices(const fl_core_t *core)
{
    return (core != NULL) ? FL_ATOMIC_LOAD(&((fl_core_t *)core)->active_voices_mirror, FL_MO_ACQUIRE) : 0u;
}

uint64_t fl_core_get_dropped_events(const fl_core_t *core)
{
    return (core != NULL) ? fl_spsc_dropped_count(&((fl_core_t *)core)->event_q) : 0u;
}

void fl_core_get_loudness_telemetry(const fl_core_t *core, fl_loudness_telemetry_t *out)
{
    fl_core_t *m = (fl_core_t *)core;
    if (out == NULL) { return; }
    if (m == NULL) {
        out->momentary_lufs = -70.0f; out->short_term_lufs = -70.0f; out->integrated_lufs = -70.0f;
        out->true_peak_db = -120.0f; out->true_peak_hold_db = -120.0f; return;
    }
    out->momentary_lufs = fl_u2f(FL_ATOMIC_LOAD(&m->tel_m_lufs, FL_MO_ACQUIRE));
    out->short_term_lufs = fl_u2f(FL_ATOMIC_LOAD(&m->tel_s_lufs, FL_MO_ACQUIRE));
    out->integrated_lufs = fl_u2f(FL_ATOMIC_LOAD(&m->tel_i_lufs, FL_MO_ACQUIRE));
    out->true_peak_db = fl_u2f(FL_ATOMIC_LOAD(&m->tel_tp_db, FL_MO_ACQUIRE));
    out->true_peak_hold_db = fl_u2f(FL_ATOMIC_LOAD(&m->tel_tp_hold_db, FL_MO_ACQUIRE));
}

void fl_core_get_track_telemetry(const fl_core_t *core, uint32_t track_idx, fl_track_telemetry_t *out)
{
    fl_core_t *m = (fl_core_t *)core;
    if (out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    if (m == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    out->enabled = (uint8_t)FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].enabled, FL_MO_ACQUIRE);
    out->muted = (uint8_t)FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].muted, FL_MO_ACQUIRE);
    out->solo = (uint8_t)FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].solo, FL_MO_ACQUIRE);
    out->active_voices = FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].active_voices, FL_MO_ACQUIRE);
    out->engine_id = (uint32_t)fl_core_get_track_param(core, track_idx, FL_PARAM_ENGINE_ID);
    out->peak_l = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].peak_l, FL_MO_ACQUIRE));
    out->peak_r = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].peak_r, FL_MO_ACQUIRE));
}

void fl_core_get_mod_telemetry(const fl_core_t *core, uint32_t track_idx, float out_dsts[FL_MOD_DST_COUNT])
{
    fl_core_t *m = (fl_core_t *)core;
    uint32_t d;
    if (out_dsts == NULL) { return; }
    for (d = 0u; d < (uint32_t)FL_MOD_DST_COUNT; ++d) {
        out_dsts[d] = (m != NULL && track_idx < FL_MAX_TRACKS)
            ? fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_dsts[d], FL_MO_ACQUIRE)) : 0.0f;
    }
}

void fl_core_get_mod_vis_telemetry(const fl_core_t *core, uint32_t track_idx,
                                   fl_mod_vis_telemetry_t *out)
{
    fl_core_t *m = (fl_core_t *)core;
    uint32_t fl;
    if (out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    if (m == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    fl = FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_flags, FL_MO_ACQUIRE);
    out->env_amp_lvl   = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[0],  FL_MO_ACQUIRE));
    out->env_mod_lvl   = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[1],  FL_MO_ACQUIRE));
    out->env_aux_lvl   = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[2],  FL_MO_ACQUIRE));
    out->mseg_phase    = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[3],  FL_MO_ACQUIRE));
    out->mseg_lvl      = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[4],  FL_MO_ACQUIRE));
    out->slope_phase   = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[5],  FL_MO_ACQUIRE));
    out->lfo1_phase    = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[6],  FL_MO_ACQUIRE));
    out->lfo2_phase    = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[7],  FL_MO_ACQUIRE));
    out->lfo3_phase    = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[8],  FL_MO_ACQUIRE));
    out->tide_val[0]   = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[9],  FL_MO_ACQUIRE));
    out->tide_val[1]   = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[10], FL_MO_ACQUIRE));
    out->tide_val[2]   = fl_u2f(FL_ATOMIC_LOAD(&m->trk_shadow[track_idx].mod_vis_bits[11], FL_MO_ACQUIRE));
    out->env_amp_stage = (uint8_t)(fl & 0x0Fu);
    out->active        = (uint8_t)((fl >> 8u) & 0x01u);
}

void fl_core_get_fx_telemetry(const fl_core_t *core, fl_fx_telemetry_t *out)
{
    fl_core_t *m = (fl_core_t *)core;
    uint32_t b;
    if (out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    if (m == NULL) { return; }
    for (b = 0u; b < FL_DYNEQ_BANDS; ++b) {
        out->dyneq_gr_db[b] = fl_u2f(FL_ATOMIC_LOAD(&m->tel_dyneq_gr[b], FL_MO_ACQUIRE));
    }
    out->dyneq_act_mask = (uint8_t)FL_ATOMIC_LOAD(&m->tel_dyneq_mask, FL_MO_ACQUIRE);
    out->dispr_fc_hz = fl_u2f(FL_ATOMIC_LOAD(&m->tel_dispr_fc, FL_MO_ACQUIRE));
    out->dispr_r = fl_u2f(FL_ATOMIC_LOAD(&m->tel_dispr_r, FL_MO_ACQUIRE));
    out->dispr_stages = FL_ATOMIC_LOAD(&m->tel_dispr_stages, FL_MO_ACQUIRE);
    out->limiter_gr_db = fl_u2f(FL_ATOMIC_LOAD(&m->tel_lim_gr_db, FL_MO_ACQUIRE));
}

uint32_t fl_core_read_scope(const fl_core_t *core, float *out_l, float *out_r, uint32_t count)
{
    fl_core_t *m = (fl_core_t *)core;
    uint32_t wpos, start, i;
    if (m == NULL || count == 0u || (out_l == NULL && out_r == NULL)) { return 0u; }
    if (count > FL_SCOPE_RING_SIZE) { count = FL_SCOPE_RING_SIZE; }
    wpos = FL_ATOMIC_LOAD(&m->scope_wpos, FL_MO_ACQUIRE);
    start = (wpos + FL_SCOPE_RING_SIZE - count) & (FL_SCOPE_RING_SIZE - 1u);
    for (i = 0u; i < count; ++i) {
        uint32_t idx = (start + i) & (FL_SCOPE_RING_SIZE - 1u);
        if (out_l != NULL) { float v = fl_u2f(FL_ATOMIC_LOAD(&m->scope_l[idx], FL_MO_RELAXED)); out_l[i] = isfinite(v) ? v : 0.0f; }
        if (out_r != NULL) { float v = fl_u2f(FL_ATOMIC_LOAD(&m->scope_r[idx], FL_MO_RELAXED)); out_r[i] = isfinite(v) ? v : 0.0f; }
    }
    return count;
}

/* fl_core_process & fl_core_process_with_input live in fl_core_process.c. */

void fl_core_set_npu_latent(fl_core_t *core, float lx, float ly, float confidence)
{
    uint32_t seq;
    if (core == NULL) { return; }
    if (!isfinite(lx)) { lx = 0.0f; }
    if (!isfinite(ly)) { ly = 0.0f; }
    if (!isfinite(confidence)) { confidence = 0.0f; }
    if (lx < 0.0f) { lx = 0.0f; } else if (lx > 1.0f) { lx = 1.0f; }
    if (ly < 0.0f) { ly = 0.0f; } else if (ly > 1.0f) { ly = 1.0f; }
    if (confidence < 0.0f) { confidence = 0.0f; } else if (confidence > 1.0f) { confidence = 1.0f; }

    seq = FL_ATOMIC_LOAD(&core->npu_seq, FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->npu_seq, seq + 1u, FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->npu_lx, fl_f2u(lx), FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->npu_ly, fl_f2u(ly), FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->npu_conf, fl_f2u(confidence), FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->npu_seq, seq + 2u, FL_MO_RELEASE);
}

int fl_core_get_npu_latent(const fl_core_t *core, float *out_lx, float *out_ly,
                           float *out_confidence)
{
    uint32_t s0, s1, lx, ly, cf;
    uint32_t tries;
    if (core == NULL) { return 0; }
    for (tries = 0u; tries < 4u; ++tries) {
        s0 = FL_ATOMIC_LOAD(&core->npu_seq, FL_MO_ACQUIRE);
        if ((s0 & 1u) != 0u) { continue; }
        lx = FL_ATOMIC_LOAD(&core->npu_lx, FL_MO_RELAXED);
        ly = FL_ATOMIC_LOAD(&core->npu_ly, FL_MO_RELAXED);
        cf = FL_ATOMIC_LOAD(&core->npu_conf, FL_MO_RELAXED);
        s1 = FL_ATOMIC_LOAD(&core->npu_seq, FL_MO_ACQUIRE);
        if (s0 == s1) {
            if (out_lx != NULL) { *out_lx = fl_u2f(lx); }
            if (out_ly != NULL) { *out_ly = fl_u2f(ly); }
            if (out_confidence != NULL) { *out_confidence = fl_u2f(cf); }
            return (s0 != 0u) ? 1 : 0;
        }
    }
    return 0;
}
