/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_simd.h"
#include "fl_v2/fl_spsc.h"
#include "fl_v2/fl_voice_mgr.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FL_V2_VERSION_STR     "2.0.0-fase1"
#define FL_V2_MIN_SAMPLE_RATE 8000.0
#define FL_V2_MAX_SAMPLE_RATE 384000.0

struct fl_core {
    double                sample_rate;
    uint32_t              max_block_frames;
    fl_hal_host_t         hal;

    /* Control-thread -> Audio-thread lock-free SPSC queue. */
    fl_spsc_event_queue_t event_q;

    /* Bit-packed IEEE-754 float shadow mirror for wait-free control reads. */
    FL_ATOMIC(uint32_t)   shadow_params[FL_PARAM_COUNT];
    FL_ATOMIC(uint32_t)   active_voices_mirror;

    /* Control-thread-owned shadow state for TLV save/load (zero audio-thread contention). */
    fl_smat_t             shadow_smat;
    fl_mseg_node_t        shadow_mseg[FL_MSEG_MAX_NODES];
    uint32_t              shadow_mseg_count;

    /* Lock-free seqlock microtuning table mirror (control -> audio thread). */
    FL_ATOMIC(uint32_t)   tuning_seq;
    fl_tuning_table_t     shadow_tuning;
    uint32_t              audio_tuning_seq;

    /* Audio-thread-owned 32-voice polyphonic engine, master ZDF bus & stereo FX rack. */
    fl_voice_mgr_t        voice_mgr;
    fl_zdf_filter_t       master_zdf_l;
    fl_zdf_filter_t       master_zdf_r;
    uint8_t               master_zdf_was_enabled;
    fl_fx_rack_t          fx_rack;

    /* Lock-free master loudness & 4x True-Peak telemetry (bit-packed floats). */
    FL_ATOMIC(uint32_t)   tel_m_lufs;
    FL_ATOMIC(uint32_t)   tel_s_lufs;
    FL_ATOMIC(uint32_t)   tel_i_lufs;
    FL_ATOMIC(uint32_t)   tel_tp_db;
    FL_ATOMIC(uint32_t)   tel_tp_hold_db;

    /* Lock-free stereo oscilloscope ring buffer (bit-packed floats). */
    FL_ATOMIC(uint32_t)   scope_l[FL_SCOPE_RING_SIZE];
    FL_ATOMIC(uint32_t)   scope_r[FL_SCOPE_RING_SIZE];
    FL_ATOMIC(uint32_t)   scope_wpos;
};

static uint32_t fl_float_to_bits(float v)
{
    uint32_t bits = 0u;
    memcpy(&bits, &v, sizeof(bits));
    return bits;
}

static float fl_bits_to_float(uint32_t bits)
{
    float v = 0.0f;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

static void fl_core_drain_events(fl_core_t *core)
{
    fl_rt_event_t ev;
    while (fl_spsc_pop(&core->event_q, &ev)) {
        switch ((fl_rt_event_type_t)ev.type) {
        case FL_RT_EVENT_PARAM:
            fl_voice_mgr_set_param(&core->voice_mgr, (fl_param_id_t)ev.id, ev.value);
            break;
        case FL_RT_EVENT_NOTE_ON: {
            uint8_t ch = (uint8_t)((ev.id >> 8u) & 0x0Fu);
            uint8_t note = (uint8_t)(ev.id & 0x7Fu);
            fl_voice_mgr_note_on(&core->voice_mgr, ch, note, ev.value);
            break;
        }
        case FL_RT_EVENT_NOTE_OFF: {
            uint8_t ch = (uint8_t)((ev.id >> 8u) & 0x0Fu);
            uint8_t note = (uint8_t)(ev.id & 0x7Fu);
            fl_voice_mgr_note_off(&core->voice_mgr, ch, note);
            break;
        }
        case FL_RT_EVENT_ALL_NOTES_OFF:
            fl_voice_mgr_all_notes_off(&core->voice_mgr);
            break;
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
        case FL_RT_EVENT_SMAT_SLOT: {
            uint32_t slot = ev.id & 0xFFu;
            fl_mod_src_t src = (fl_mod_src_t)((ev.id >> 8u) & 0xFFu);
            fl_mod_dst_t dst = (fl_mod_dst_t)((ev.id >> 16u) & 0xFFu);
            fl_mod_src_t via = (fl_mod_src_t)((ev.id >> 24u) & 0xFFu);
            fl_voice_mgr_set_smat_slot(&core->voice_mgr, slot, src, dst, via, ev.value);
            break;
        }
        case FL_RT_EVENT_NONE:
        default:
            break;
        }
    }
}

const char *fl_core_version_string(void)
{
    return FL_V2_VERSION_STR;
}

fl_core_config_t fl_core_default_config(double sample_rate, uint32_t max_block_frames)
{
    fl_core_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.sample_rate = sample_rate;
    cfg.max_block_frames = max_block_frames;
    cfg.hal.abi_version = FL_HAL_ABI_VERSION;
    cfg.engine = NULL;
    return cfg;
}

fl_core_t *fl_core_create(const fl_core_config_t *config)
{
    fl_core_t *core;
    double sr = 48000.0;
    uint32_t max_frames = 512u;
    uint32_t i;
    const fl_engine_vtable_t *single_engine = NULL;
    const fl_engine_vtable_t *const *engine_list = NULL;
    uint32_t engine_count = 0u;

    if (config != NULL) {
        if (isfinite(config->sample_rate) &&
            config->sample_rate >= FL_V2_MIN_SAMPLE_RATE &&
            config->sample_rate <= FL_V2_MAX_SAMPLE_RATE) {
            sr = config->sample_rate;
        } else {
            return NULL;
        }
        if (config->max_block_frames > 0u) {
            max_frames = config->max_block_frames;
        }
        single_engine = config->engine;
        engine_list = config->engines;
        engine_count = config->engine_count;
    }

    core = (fl_core_t *)calloc(1u, sizeof(*core));
    if (core == NULL) {
        return NULL;
    }

    core->sample_rate = sr;
    core->max_block_frames = max_frames;
    if (config != NULL) {
        core->hal = config->hal;
    } else {
        core->hal.abi_version = FL_HAL_ABI_VERSION;
    }

    fl_spsc_init(&core->event_q);
    fl_smat_init(&core->shadow_smat);
    fl_tuning_init_12tet(&core->shadow_tuning, 440.0f);
    FL_ATOMIC_INIT(&core->tuning_seq, 0u);
    core->audio_tuning_seq = 0u;
    fl_zdf_init(&core->master_zdf_l, sr, FL_ZDF_LADDER_4P);
    fl_zdf_init(&core->master_zdf_r, sr, FL_ZDF_LADDER_4P);
    core->master_zdf_was_enabled = 0u;
    fl_fx_rack_init(&core->fx_rack, sr);
    FL_ATOMIC_INIT(&core->active_voices_mirror, 0u);
    FL_ATOMIC_INIT(&core->tel_m_lufs, fl_float_to_bits(-70.0f));
    FL_ATOMIC_INIT(&core->tel_s_lufs, fl_float_to_bits(-70.0f));
    FL_ATOMIC_INIT(&core->tel_i_lufs, fl_float_to_bits(-70.0f));
    FL_ATOMIC_INIT(&core->tel_tp_db, fl_float_to_bits(-120.0f));
    FL_ATOMIC_INIT(&core->tel_tp_hold_db, fl_float_to_bits(-120.0f));

    if (engine_list != NULL && engine_count > 0u) {
        if (!fl_voice_mgr_init(&core->voice_mgr, sr, engine_list, engine_count)) {
            free(core);
            return NULL;
        }
    } else if (single_engine != NULL) {
        const fl_engine_vtable_t *one[1];
        one[0] = single_engine;
        if (!fl_voice_mgr_init(&core->voice_mgr, sr, one, 1u)) {
            free(core);
            return NULL;
        }
    } else {
        if (!fl_voice_mgr_init(&core->voice_mgr, sr, NULL, 0u)) {
            free(core);
            return NULL;
        }
    }

    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)i);
        float def = (desc != NULL) ? desc->default_val : 0.0f;
        FL_ATOMIC_INIT(&core->shadow_params[i], fl_float_to_bits(def));
    }

    core->shadow_mseg_count = core->voice_mgr.mseg_node_count;
    for (i = 0u; i < core->shadow_mseg_count && i < FL_MSEG_MAX_NODES; ++i) {
        core->shadow_mseg[i] = core->voice_mgr.mseg_template[i];
    }

    if (core->hal.log.log_msg != NULL) {
        void *log_ctx = (core->hal.log.ctx != NULL) ? core->hal.log.ctx : core->hal.ctx;
        core->hal.log.log_msg(log_ctx, (int)FL_LOG_INFO, "fl_core_create: initialized 32-voice instance");
    }

    return core;
}

void fl_core_destroy(fl_core_t *core)
{
    if (core == NULL) {
        return;
    }
    fl_voice_mgr_destroy(&core->voice_mgr);
    free(core);
}

void fl_core_set_param(fl_core_t *core, fl_param_id_t id, float value)
{
    float sanitized;
    fl_rt_event_t ev;

    if (core == NULL || (int)id < 0 || id >= FL_PARAM_COUNT) {
        return;
    }
    sanitized = fl_param_sanitize(id, value);
    FL_ATOMIC_STORE(&core->shadow_params[id], fl_float_to_bits(sanitized), FL_MO_RELEASE);

    ev.type = (uint32_t)FL_RT_EVENT_PARAM;
    ev.sample_offset = 0u;
    ev.id = (uint32_t)id;
    ev.value = sanitized;
    (void)fl_spsc_push(&core->event_q, &ev);
}

float fl_core_get_param(const fl_core_t *core, fl_param_id_t id)
{
    uint32_t bits;
    if (core == NULL || (int)id < 0 || id >= FL_PARAM_COUNT) {
        return 0.0f;
    }
    bits = FL_ATOMIC_LOAD(&((fl_core_t *)core)->shadow_params[id], FL_MO_ACQUIRE);
    return fl_bits_to_float(bits);
}

void fl_core_note_on_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t velocity)
{
    fl_rt_event_t ev;
    if (core == NULL) {
        return;
    }
    if (velocity == 0u) {
        fl_core_note_off_ch(core, channel, note, 0u);
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_NOTE_ON;
    ev.sample_offset = 0u;
    ev.id = ((uint32_t)(channel & 0x0Fu) << 8u) | (uint32_t)(note & 0x7Fu);
    ev.value = (float)velocity / 127.0f;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_note_off_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t release_vel)
{
    fl_rt_event_t ev;
    (void)release_vel;
    if (core == NULL) {
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_NOTE_OFF;
    ev.sample_offset = 0u;
    ev.id = ((uint32_t)(channel & 0x0Fu) << 8u) | (uint32_t)(note & 0x7Fu);
    ev.value = 0.0f;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity)
{
    fl_core_note_on_ch(core, 0u, note, velocity);
}

void fl_core_note_off(fl_core_t *core, uint8_t note)
{
    fl_core_note_off_ch(core, 0u, note, 0u);
}

void fl_core_all_notes_off(fl_core_t *core)
{
    fl_rt_event_t ev;
    if (core == NULL) {
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_ALL_NOTES_OFF;
    ev.sample_offset = 0u;
    ev.id = 0u;
    ev.value = 0.0f;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mpe_pitch_bend(fl_core_t *core, uint8_t channel, float semitones)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(semitones)) {
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_PITCH;
    ev.sample_offset = 0u;
    ev.id = (uint32_t)(channel & 0x0Fu);
    ev.value = semitones;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mpe_pressure(fl_core_t *core, uint8_t channel, float pressure_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(pressure_01)) {
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_PRESSURE;
    ev.sample_offset = 0u;
    ev.id = (uint32_t)(channel & 0x0Fu);
    ev.value = pressure_01;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mpe_slide(fl_core_t *core, uint8_t channel, float slide_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(slide_01)) {
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_MPE_SLIDE;
    ev.sample_offset = 0u;
    ev.id = (uint32_t)(channel & 0x0Fu);
    ev.value = slide_01;
    (void)fl_spsc_push(&core->event_q, &ev);
}

void fl_core_mod_wheel(fl_core_t *core, uint8_t channel, float mod_01)
{
    fl_rt_event_t ev;
    if (core == NULL || !isfinite(mod_01)) {
        return;
    }
    ev.type = (uint32_t)FL_RT_EVENT_MOD_WHEEL;
    ev.sample_offset = 0u;
    ev.id = (uint32_t)(channel & 0x0Fu);
    ev.value = mod_01;
    (void)fl_spsc_push(&core->event_q, &ev);
}

int fl_core_set_smat_slot(fl_core_t *core, uint32_t slot,
                          fl_mod_src_t src, fl_mod_dst_t dst,
                          fl_mod_src_t via, float amount)
{
    fl_rt_event_t ev;
    if (core == NULL) {
        return 0;
    }
    if (!fl_smat_set_slot(&core->shadow_smat, slot, src, dst, via, amount)) {
        return 0;
    }
    ev.type = (uint32_t)FL_RT_EVENT_SMAT_SLOT;
    ev.sample_offset = 0u;
    ev.id = (slot & 0xFFu) |
            (((uint32_t)src & 0xFFu) << 8u) |
            (((uint32_t)dst & 0xFFu) << 16u) |
            (((uint32_t)via & 0xFFu) << 24u);
    ev.value = core->shadow_smat.slots[slot].amount;
    (void)fl_spsc_push(&core->event_q, &ev);
    return 1;
}

int fl_core_set_tuning_table(fl_core_t *core, const fl_tuning_table_t *table)
{
    uint32_t seq;
    uint32_t i;
    if (core == NULL || table == NULL) {
        return 0;
    }
    for (i = 0u; i < 128u; ++i) {
        if (!isfinite(table->freq_hz[i]) || table->freq_hz[i] <= 0.0f || table->freq_hz[i] > 24000.0f) {
            return 0;
        }
    }
    seq = FL_ATOMIC_LOAD(&core->tuning_seq, FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->tuning_seq, seq + 1u, FL_MO_RELEASE);
    core->shadow_tuning = *table;
    FL_ATOMIC_STORE(&core->tuning_seq, seq + 2u, FL_MO_RELEASE);
    return 1;
}

int fl_core_set_tuning_preset(fl_core_t *core, fl_tuning_preset_t preset,
                              uint8_t root_note, float ref_a4_hz)
{
    fl_tuning_table_t tbl;
    if (core == NULL) {
        return 0;
    }
    fl_tuning_load_preset(&tbl, preset, root_note, ref_a4_hz);
    return fl_core_set_tuning_table(core, &tbl);
}

int fl_core_load_tuning_scl(fl_core_t *core, const char *scl_text, size_t len,
                            uint8_t root_note, float ref_a4_hz)
{
    fl_tuning_table_t tbl;
    if (core == NULL || !fl_tuning_parse_scl(&tbl, scl_text, len, root_note, ref_a4_hz)) {
        return 0;
    }
    return fl_core_set_tuning_table(core, &tbl);
}

void fl_core_get_tuning_table(const fl_core_t *core, fl_tuning_table_t *out_table)
{
    fl_core_t *mut = (fl_core_t *)core;
    uint32_t s0, s1;
    if (out_table == NULL) {
        return;
    }
    if (mut == NULL) {
        fl_tuning_init_12tet(out_table, 440.0f);
        return;
    }
    do {
        s0 = FL_ATOMIC_LOAD(&mut->tuning_seq, FL_MO_ACQUIRE);
        *out_table = mut->shadow_tuning;
        s1 = FL_ATOMIC_LOAD(&mut->tuning_seq, FL_MO_ACQUIRE);
    } while ((s0 & 1u) != 0u || s0 != s1);
}

size_t fl_core_save_state(const fl_core_t *core, uint8_t *buf, size_t capacity)
{
    fl_tlv_snapshot_t snap;
    uint32_t i;

    if (core == NULL) {
        return 0u;
    }
    memset(&snap, 0, sizeof(snap));
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        snap.params[i] = fl_core_get_param(core, (fl_param_id_t)i);
    }
    snap.smat = core->shadow_smat;
    snap.mseg_node_count = core->shadow_mseg_count;
    for (i = 0u; i < snap.mseg_node_count && i < FL_MSEG_MAX_NODES; ++i) {
        snap.mseg_nodes[i] = core->shadow_mseg[i];
    }
    return fl_tlv_encode_snapshot(&snap, buf, capacity);
}

fl_tlv_status_t fl_core_load_state(fl_core_t *core, const uint8_t *buf, size_t len)
{
    fl_tlv_snapshot_t snap;
    fl_tlv_status_t st;
    uint32_t i;

    if (core == NULL || buf == NULL) {
        return FL_TLV_ERR_NULL;
    }
    st = fl_tlv_decode_snapshot(buf, len, &snap);
    if (st != FL_TLV_OK) {
        return st;
    }

    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        fl_core_set_param(core, (fl_param_id_t)i, snap.params[i]);
    }
    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        const fl_smat_slot_t *sl = &snap.smat.slots[i];
        (void)fl_core_set_smat_slot(core, i,
                                    (fl_mod_src_t)sl->src,
                                    (fl_mod_dst_t)sl->dst,
                                    (fl_mod_src_t)sl->via_src,
                                    sl->amount);
    }
    if (snap.mseg_node_count > 0u) {
        core->shadow_mseg_count = snap.mseg_node_count;
        for (i = 0u; i < snap.mseg_node_count && i < FL_MSEG_MAX_NODES; ++i) {
            core->shadow_mseg[i] = snap.mseg_nodes[i];
        }
    }
    return FL_TLV_OK;
}

uint32_t fl_core_engine_count(const fl_core_t *core)
{
    return (core != NULL) ? core->voice_mgr.engine_count : 0u;
}

const char *fl_core_engine_name(const fl_core_t *core, uint32_t idx)
{
    if (core == NULL || idx >= core->voice_mgr.engine_count || core->voice_mgr.engines[idx] == NULL) {
        return NULL;
    }
    return core->voice_mgr.engines[idx]->name;
}

uint32_t fl_core_active_voices(const fl_core_t *core)
{
    if (core == NULL) {
        return 0u;
    }
    return FL_ATOMIC_LOAD(&((fl_core_t *)core)->active_voices_mirror, FL_MO_ACQUIRE);
}

uint64_t fl_core_get_dropped_events(const fl_core_t *core)
{
    if (core == NULL) {
        return 0u;
    }
    return fl_spsc_dropped_count(&((fl_core_t *)core)->event_q);
}

void fl_core_get_loudness_telemetry(const fl_core_t *core, fl_loudness_telemetry_t *out)
{
    fl_core_t *mut = (fl_core_t *)core;
    if (out == NULL) {
        return;
    }
    if (mut == NULL) {
        out->momentary_lufs = -70.0f;
        out->short_term_lufs = -70.0f;
        out->integrated_lufs = -70.0f;
        out->true_peak_db = -120.0f;
        out->true_peak_hold_db = -120.0f;
        return;
    }
    out->momentary_lufs = fl_bits_to_float(FL_ATOMIC_LOAD(&mut->tel_m_lufs, FL_MO_ACQUIRE));
    out->short_term_lufs = fl_bits_to_float(FL_ATOMIC_LOAD(&mut->tel_s_lufs, FL_MO_ACQUIRE));
    out->integrated_lufs = fl_bits_to_float(FL_ATOMIC_LOAD(&mut->tel_i_lufs, FL_MO_ACQUIRE));
    out->true_peak_db = fl_bits_to_float(FL_ATOMIC_LOAD(&mut->tel_tp_db, FL_MO_ACQUIRE));
    out->true_peak_hold_db = fl_bits_to_float(FL_ATOMIC_LOAD(&mut->tel_tp_hold_db, FL_MO_ACQUIRE));
}

uint32_t fl_core_read_scope(const fl_core_t *core, float *out_l, float *out_r, uint32_t count)
{
    fl_core_t *mut = (fl_core_t *)core;
    uint32_t wpos, start, i;
    if (mut == NULL || count == 0u || (out_l == NULL && out_r == NULL)) {
        return 0u;
    }
    if (count > FL_SCOPE_RING_SIZE) {
        count = FL_SCOPE_RING_SIZE;
    }
    wpos = FL_ATOMIC_LOAD(&mut->scope_wpos, FL_MO_ACQUIRE);
    start = (wpos + FL_SCOPE_RING_SIZE - count) & (FL_SCOPE_RING_SIZE - 1u);
    for (i = 0u; i < count; ++i) {
        uint32_t idx = (start + i) & (FL_SCOPE_RING_SIZE - 1u);
        if (out_l != NULL) {
            float v = fl_bits_to_float(FL_ATOMIC_LOAD(&mut->scope_l[idx], FL_MO_RELAXED));
            out_l[i] = isfinite(v) ? v : 0.0f;
        }
        if (out_r != NULL) {
            float v = fl_bits_to_float(FL_ATOMIC_LOAD(&mut->scope_r[idx], FL_MO_RELAXED));
            out_r[i] = isfinite(v) ? v : 0.0f;
        }
    }
    return count;
}

void fl_core_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames)
{
    fl_audio_ftz_state_t ftz;
    fl_fx_type_t fx_type;
    float fx_mix, fx_p0, fx_p1, fx_p2;
    uint32_t i;

    if (out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    if (core == NULL) {
        for (i = 0u; i < frames; ++i) {
            out_l[i] = 0.0f;
            out_r[i] = 0.0f;
        }
        return;
    }

    ftz = fl_audio_ftz_enter();
    {
        uint32_t s0 = FL_ATOMIC_LOAD(&core->tuning_seq, FL_MO_ACQUIRE);
        if ((s0 & 1u) == 0u && s0 != core->audio_tuning_seq) {
            fl_tuning_table_t candidate = core->shadow_tuning;
            uint32_t s1 = FL_ATOMIC_LOAD(&core->tuning_seq, FL_MO_ACQUIRE);
            if (s0 == s1) {
                core->voice_mgr.tuning = candidate;
                core->audio_tuning_seq = s0;
            }
        }
    }
    fl_core_drain_events(core);
    fl_voice_mgr_render(&core->voice_mgr, out_l, out_r, frames);
    {
        uint8_t zdf_enabled = (core->voice_mgr.params[FL_PARAM_FILTER_ENABLED] >= 0.5f) ? 1u : 0u;
        if (zdf_enabled != 0u) {
            int raw_mode = (int)floorf(core->voice_mgr.params[FL_PARAM_FILTER_MODE] + 0.5f);
            fl_zdf_mode_t zmode;
            float cutoff, reso, drive, morph;
            if (raw_mode < 0) {
                raw_mode = 0;
            } else if (raw_mode >= (int)FL_ZDF_MODE_COUNT) {
                raw_mode = (int)FL_ZDF_MODE_COUNT - 1;
            }
            zmode = (fl_zdf_mode_t)raw_mode;
            if (core->master_zdf_was_enabled == 0u || core->master_zdf_l.mode != zmode) {
                fl_zdf_reset(&core->master_zdf_l);
                fl_zdf_reset(&core->master_zdf_r);
                core->master_zdf_l.mode = zmode;
                core->master_zdf_r.mode = zmode;
            }
            cutoff = core->voice_mgr.params[FL_PARAM_FILTER_CUTOFF];
            reso = core->voice_mgr.params[FL_PARAM_FILTER_RESO];
            drive = core->voice_mgr.params[FL_PARAM_FILTER_DRIVE];
            morph = core->voice_mgr.params[FL_PARAM_FILTER_MORPH];
            fl_zdf_set_params(&core->master_zdf_l, cutoff, reso, drive, morph);
            fl_zdf_set_params(&core->master_zdf_r, cutoff, reso, drive, morph);
            fl_zdf_process_block(&core->master_zdf_l, out_l, out_l, frames);
            fl_zdf_process_block(&core->master_zdf_r, out_r, out_r, frames);
        }
        core->master_zdf_was_enabled = zdf_enabled;
    }
    fx_type = (fl_fx_type_t)(int)core->voice_mgr.params[FL_PARAM_FX_TYPE];
    fx_mix = core->voice_mgr.params[FL_PARAM_FX_MIX];
    fx_p0 = core->voice_mgr.params[FL_PARAM_FX_P0];
    fx_p1 = core->voice_mgr.params[FL_PARAM_FX_P1];
    fx_p2 = core->voice_mgr.params[FL_PARAM_FX_P2];
    fl_fx_rack_process_stereo(&core->fx_rack, fx_type, fx_mix, fx_p0, fx_p1, fx_p2,
                              out_l, out_r, frames);
    fl_fx_rack_meter_stereo(&core->fx_rack, out_l, out_r, frames);
    FL_ATOMIC_STORE(&core->tel_m_lufs, fl_float_to_bits(core->fx_rack.lufs.momentary_lufs), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_s_lufs, fl_float_to_bits(core->fx_rack.lufs.short_term_lufs), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_i_lufs, fl_float_to_bits(core->fx_rack.lufs.integrated_lufs), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_tp_db, fl_float_to_bits(core->fx_rack.lufs.true_peak_db), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->tel_tp_hold_db, fl_float_to_bits(core->fx_rack.lufs.true_peak_hold_db), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->active_voices_mirror,
                    fl_voice_mgr_active_count(&core->voice_mgr),
                    FL_MO_RELEASE);
    {
        uint32_t wpos = FL_ATOMIC_LOAD(&core->scope_wpos, FL_MO_RELAXED);
        uint32_t step = (frames > FL_SCOPE_RING_SIZE) ? (frames - FL_SCOPE_RING_SIZE) : 0u;
        for (i = step; i < frames; ++i) {
            uint32_t idx = (wpos + (i - step)) & (FL_SCOPE_RING_SIZE - 1u);
            FL_ATOMIC_STORE(&core->scope_l[idx], fl_float_to_bits(out_l[i]), FL_MO_RELAXED);
            FL_ATOMIC_STORE(&core->scope_r[idx], fl_float_to_bits(out_r[i]), FL_MO_RELAXED);
        }
        FL_ATOMIC_STORE(&core->scope_wpos,
                        (wpos + (frames - step)) & (FL_SCOPE_RING_SIZE - 1u),
                        FL_MO_RELEASE);
    }
    fl_audio_ftz_leave(ftz);
}
