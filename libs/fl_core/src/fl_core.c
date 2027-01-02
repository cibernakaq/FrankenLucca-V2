/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_core_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FL_V2_VERSION_STR     "2.5.0"
#define FL_V2_MIN_SAMPLE_RATE 8000.0
#define FL_V2_MAX_SAMPLE_RATE 384000.0

static int fl_is_global_param(fl_param_id_t id)
{
    return (id == FL_PARAM_MASTER_GAIN || id == FL_PARAM_MASTER_LIMITER ||
            id == FL_PARAM_PRESET_FX_MODE || id == FL_PARAM_BPM);
}

static void fl_core_drain_events(fl_core_t *core)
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
            if (trk < FL_MAX_TRACKS && core->arp[trk].cfg.enabled != 0u) {
                fl_arp_note_on(&core->arp[trk], note, (uint8_t)(ev.value * 127.0f + 0.5f));
            } else if (((ev.id >> 16u) & 1u) != 0u) {
                fl_voice_mgr_note_on_track(&core->voice_mgr, trk, ch, note, ev.value);
            } else {
                fl_voice_mgr_note_on(&core->voice_mgr, ch, note, ev.value);
            }
            break;
        }
        case FL_RT_EVENT_NOTE_OFF: {
            uint8_t ch = (uint8_t)((ev.id >> 8u) & 0x0Fu);
            uint8_t note = (uint8_t)(ev.id & 0x7Fu);
            uint32_t at = core->voice_mgr.active_track;
            if (at < FL_MAX_TRACKS && core->arp[at].cfg.enabled != 0u) {
                fl_arp_note_off(&core->arp[at], note);
            }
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
            uint32_t trk = ((ev.id >> 30u) & 1u) ? core->voice_mgr.active_track
                                                 : ((ev.id >> 27u) & 0x07u);
            fl_voice_mgr_set_track_smat_slot_ex(&core->voice_mgr, trk,
                ev.id & 0x3Fu,
                (fl_mod_src_t)((ev.id >> 6u) & 0x1Fu),
                (fl_mod_dst_t)((ev.id >> 11u) & 0x1Fu),
                (fl_mod_src_t)((ev.id >> 16u) & 0x1Fu),
                ev.value,
                (fl_mod_curve_t)((ev.id >> 21u) & 0x07u),
                (fl_mod_polarity_t)((ev.id >> 24u) & 0x03u),
                (uint8_t)((ev.id >> 26u) & 1u));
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
        sh->enabled = (t == 0u) ? 1u : 0u;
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
    fl_perf_init(core);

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
    core->trk_shadow[track_idx].enabled = enabled ? 1u : 0u;
    ev.type = (uint32_t)FL_RT_EVENT_TRACK_ENABLE;
    ev.sample_offset = 0u;
    ev.id = track_idx;
    ev.value = enabled ? 1.0f : 0.0f;
    (void)fl_spsc_push(&core->event_q, &ev);
}

int fl_core_get_track_enabled(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    return (int)core->trk_shadow[track_idx].enabled;
}

void fl_core_set_track_mix(fl_core_t *core, uint32_t track_idx,
                           float volume, float pan, int muted, int solo)
{
    fl_rt_event_t ev;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->trk_shadow[track_idx].muted = muted ? 1u : 0u;
    core->trk_shadow[track_idx].solo = solo ? 1u : 0u;
    ev.sample_offset = 0u;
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
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity) { fl_core_note_on_ch(core, 0u, note, velocity); }
void fl_core_note_off(fl_core_t *core, uint8_t note) { fl_core_note_off_ch(core, 0u, note, 0u); }

void fl_core_all_notes_off(fl_core_t *core)
{
    fl_rt_event_t ev = { (uint32_t)FL_RT_EVENT_ALL_NOTES_OFF, 0u, 0u, 0.0f };
    if (core != NULL) { (void)fl_spsc_push(&core->event_q, &ev); }
}

void fl_core_mpe_pitch_bend(fl_core_t *core, uint8_t channel, float semitones)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(semitones)) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_PITCH; ev.sample_offset = 0u; ev.id = channel & 0x0Fu; ev.value = semitones;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mpe_pressure(fl_core_t *core, uint8_t channel, float pressure_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(pressure_01)) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_PRESSURE; ev.sample_offset = 0u; ev.id = channel & 0x0Fu; ev.value = pressure_01;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mpe_slide(fl_core_t *core, uint8_t channel, float slide_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(slide_01)) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_SLIDE; ev.sample_offset = 0u; ev.id = channel & 0x0Fu; ev.value = slide_01;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mod_wheel(fl_core_t *core, uint8_t channel, float mod_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(mod_01)) { return; }
    ev.type = (uint32_t)FL_RT_EVENT_MOD_WHEEL; ev.sample_offset = 0u; ev.id = channel & 0x0Fu; ev.value = mod_01;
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
    ev.id = (slot & 0x3Fu) | (((uint32_t)src & 0x1Fu) << 6u) | (((uint32_t)dst & 0x1Fu) << 11u) |
            (((uint32_t)via & 0x1Fu) << 16u) | (((uint32_t)curve & 0x07u) << 21u) |
            (((uint32_t)polarity & 0x03u) << 24u) | ((bypass ? 1u : 0u) << 26u) |
            ((track_idx & 0x07u) << 27u);
    ev.value = core->trk_shadow[track_idx].smat.slots[slot].amount;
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
    out->enabled = m->trk_shadow[track_idx].enabled;
    out->muted = m->trk_shadow[track_idx].muted;
    out->solo = m->trk_shadow[track_idx].solo;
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
    fl_core_drain_events(core);
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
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

    /* Publish per-track meters, active voices & Pigments Mod Rings offsets. */
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_track_shadow_t *sh = &core->trk_shadow[t];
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
    fl_audio_ftz_leave(ftz);
}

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
