/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room multi-instance CLAP plugin wrapping FrankenLucca V2 Core.
 * Zero mutable process globals (Law #1); zero OS headers (Law #3). */

#include "fl_clap_internal.h"
#include "fl_hoa2_aux.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FL_CLAP_MAX_STATE_BYTES 65536u
#define FL_CLAP_HOA2_CHUNK      512u

/* First member MUST remain `fl_clap_inst_t base` for standard C11
 * pointer-interconvertibility with fl_clap_gui.c. */
typedef struct fl_clap_plugin_state {
    fl_clap_inst_t     base;
    float              base_param[FL_PARAM_COUNT];
    float              param_mod[FL_PARAM_COUNT];
    uint8_t            base_param_init[FL_PARAM_COUNT];
    float              poly_at[16][128];
    float              ch_pressure[16];
    float              note_expr_vol[16];
    float              note_expr_pan[16];
#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
    fl_hoa2_binaural_t hoa2_bin;
    float              hoa2_scratch[FL_HOA2_CHANNELS][FL_CLAP_HOA2_CHUNK];
#endif
} fl_clap_plugin_state_t;

static float clap_clampf(float v, float lo, float hi)
{
    if (!isfinite(v)) { return lo; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

static void clap_init_ext_state(fl_clap_plugin_state_t *st)
{
    uint32_t i;
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)i);
        st->base_param[i] = (desc != NULL) ? desc->default_val : 0.0f;
        st->param_mod[i] = 0.0f;
        st->base_param_init[i] = 0u;
    }
    memset(st->poly_at, 0, sizeof(st->poly_at));
    memset(st->ch_pressure, 0, sizeof(st->ch_pressure));
    for (i = 0u; i < 16u; ++i) {
        st->note_expr_vol[i] = 1.0f;
        st->note_expr_pan[i] = 0.5f;
    }
#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
    fl_hoa2_binaural_init(&st->hoa2_bin, st->base.sample_rate);
#endif
}

/* Recompute effective channel pressure without letting one released note erase
 * another active note's Poly AT value. */
static void clap_push_effective_pressure(fl_clap_plugin_state_t *st, uint8_t ch)
{
    uint32_t n;
    float best = st->ch_pressure[ch];
    for (n = 0u; n < 128u; ++n) {
        if (st->poly_at[ch][n] > best) { best = st->poly_at[ch][n]; }
    }
    fl_core_mpe_pressure(st->base.core, ch, clap_clampf(best, 0.0f, 1.0f));
}

static const char *const k_fl_clap_features[] = {
    CLAP_PLUGIN_FEATURE_INSTRUMENT,
    CLAP_PLUGIN_FEATURE_SYNTHESIZER,
    CLAP_PLUGIN_FEATURE_STEREO,
    NULL
};

static const clap_plugin_descriptor_t k_fl_clap_desc = {
    CLAP_VERSION_INIT,
    "org.frankenlucca.v2",
    "FrankenLucca V2",
    "FrankenLucca",
    "https://github.com/frankenlucca",
    "https://github.com/frankenlucca",
    "https://github.com/frankenlucca",
    "2.5.0",
    "Clean-room Apache-2.0 multi-instance synthesizer engine",
    k_fl_clap_features
};

/* ----------------------------------------------------- Audio Ports Ext --- */
static uint32_t fl_clap_audio_ports_count(const clap_plugin_t *plugin, bool is_input)
{
    (void)plugin;
#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
    return is_input ? 1u : 2u;
#else
    return is_input ? 1u : 1u;
#endif
}

static bool fl_clap_audio_ports_get(const clap_plugin_t *plugin,
                                    uint32_t index,
                                    bool is_input,
                                    clap_audio_port_info_t *info)
{
    (void)plugin;
    if (info == NULL) { return false; }
    memset(info, 0, sizeof(*info));
    if (is_input) {
        if (index != 0u) { return false; }
        info->id = 1u;
        (void)snprintf(info->name, sizeof(info->name), "%s", "Sidechain In");
        info->channel_count = 2u;
        info->port_type = CLAP_PORT_STEREO;
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
    if (index == 0u) {
        info->id = 0u;
        (void)snprintf(info->name, sizeof(info->name), "%s", "Main Out");
        info->flags = CLAP_AUDIO_PORT_IS_MAIN;
        info->channel_count = 2u;
        info->port_type = CLAP_PORT_STEREO;
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
    if (index == 1u) {
        info->id = 2u;
        (void)snprintf(info->name, sizeof(info->name), "%s", "HOA2 Ambisonic Out");
        info->flags = 0u;
        info->channel_count = FL_HOA2_CHANNELS;
        info->port_type = CLAP_PORT_AMBISONIC;
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
#endif
    return false;
}

static const clap_plugin_audio_ports_t k_fl_clap_audio_ports = {
    fl_clap_audio_ports_count,
    fl_clap_audio_ports_get
};

#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
static bool fl_clap_ambi_is_config_supported(const clap_plugin_t *plugin, const clap_ambisonic_config_t *cfg)
{
    (void)plugin;
    return (cfg != NULL && cfg->ordering == CLAP_AMBISONIC_ORDERING_ACN &&
            cfg->normalization == CLAP_AMBISONIC_NORMALIZATION_SN3D);
}

static bool fl_clap_ambi_get_config(const clap_plugin_t *plugin, bool is_input,
                                    uint32_t port_index, clap_ambisonic_config_t *cfg)
{
    (void)plugin;
    if (is_input || port_index != 1u || cfg == NULL) { return false; }
    cfg->ordering = CLAP_AMBISONIC_ORDERING_ACN;
    cfg->normalization = CLAP_AMBISONIC_NORMALIZATION_SN3D;
    return true;
}

static const clap_plugin_ambisonic_t k_fl_clap_ambisonic = {
    fl_clap_ambi_is_config_supported, fl_clap_ambi_get_config
};
#endif

/* ------------------------------------------------------ Note Ports Ext --- */
static uint32_t fl_clap_note_ports_count(const clap_plugin_t *plugin, bool is_input)
{
    (void)plugin;
    return is_input ? 1u : 0u;
}

static bool fl_clap_note_ports_get(const clap_plugin_t *plugin, uint32_t index,
                                   bool is_input, clap_note_port_info_t *info)
{
    (void)plugin;
    if (!is_input || index != 0u || info == NULL) { return false; }
    memset(info, 0, sizeof(*info));
    info->id = 0u;
    info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
    info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
    (void)snprintf(info->name, sizeof(info->name), "%s", "MIDI / Note In");
    return true;
}

static const clap_plugin_note_ports_t k_fl_clap_note_ports = {
    fl_clap_note_ports_count, fl_clap_note_ports_get
};

/* --------------------------------------------------- Event Dispatch Helper --- */
static void fl_clap_apply_param_with_mod(fl_clap_plugin_state_t *st, fl_param_id_t pid)
{
    float eff = fl_param_sanitize(pid, st->base_param[pid] + st->param_mod[pid]);
    fl_core_set_param(st->base.core, pid, eff);
}

static void fl_clap_handle_note_expr(fl_clap_plugin_state_t *st,
                                     const clap_event_note_expression_t *ev)
{
    uint8_t ch = (uint8_t)((ev->channel >= 0) ? (ev->channel & 0x0F) : 0);
    if (!isfinite(ev->value)) { return; }
    switch (ev->expression_id) {
    case CLAP_NOTE_EXPRESSION_VOLUME: {
        float v = clap_clampf((float)ev->value, 0.0f, 4.0f);
        if (fabsf(v - st->note_expr_vol[ch]) > 1e-4f) {
            st->note_expr_vol[ch] = v;
            if (ch < FL_CORE_MAX_TRACKS) {
                float pan = st->note_expr_pan[ch] * 2.0f - 1.0f;
                fl_core_set_track_mix(st->base.core, ch, clap_clampf(v, 0.0f, 1.5f), pan, 0, 0);
            }
        }
        break;
    }
    case CLAP_NOTE_EXPRESSION_PAN: {
        float p01 = clap_clampf((float)ev->value, 0.0f, 1.0f);
        if (fabsf(p01 - st->note_expr_pan[ch]) > 1e-4f) {
            st->note_expr_pan[ch] = p01;
            if (ch < FL_CORE_MAX_TRACKS) {
                float vol = clap_clampf(st->note_expr_vol[ch], 0.0f, 1.5f);
                fl_core_set_track_mix(st->base.core, ch, vol, p01 * 2.0f - 1.0f, 0, 0);
            }
        }
        break;
    }
    case CLAP_NOTE_EXPRESSION_TUNING:
        fl_core_mpe_pitch_bend(st->base.core, ch, clap_clampf((float)ev->value, -120.0f, 120.0f));
        break;
    case CLAP_NOTE_EXPRESSION_VIBRATO:
        fl_core_mod_wheel(st->base.core, ch, clap_clampf((float)ev->value, 0.0f, 1.0f));
        break;
    case CLAP_NOTE_EXPRESSION_EXPRESSION: {
        float e01 = clap_clampf((float)ev->value, 0.0f, 1.0f);
        if (ch < FL_CORE_MAX_TRACKS) {
            float vol = clap_clampf(st->note_expr_vol[ch] * e01, 0.0f, 1.5f);
            fl_core_set_track_mix(st->base.core, ch, vol, st->note_expr_pan[ch] * 2.0f - 1.0f, 0, 0);
        }
        break;
    }
    case CLAP_NOTE_EXPRESSION_BRIGHTNESS:
        fl_core_mpe_slide(st->base.core, ch, clap_clampf((float)ev->value, 0.0f, 1.0f));
        break;
    case CLAP_NOTE_EXPRESSION_PRESSURE: {
        float pr = clap_clampf((float)ev->value, 0.0f, 1.0f);
        if (ev->key >= 0 && ev->key < 128) {
            st->poly_at[ch][ev->key] = pr;
            fl_core_poly_pressure(st->base.core, ch, (uint8_t)ev->key, pr);
        } else {
            st->ch_pressure[ch] = pr;
            clap_push_effective_pressure(st, ch);
        }
        break;
    }
    default:
        break;
    }
}

static void fl_clap_handle_event(fl_clap_plugin_state_t *st, const clap_event_header_t *hdr)
{
    if (st == NULL || st->base.core == NULL || hdr == NULL) { return; }
    if (hdr->space_id != CLAP_CORE_EVENT_SPACE_ID) { return; }

    switch (hdr->type) {
    case CLAP_EVENT_NOTE_ON: {
        const clap_event_note_t *ev = (const clap_event_note_t *)hdr;
        uint8_t ch = (uint8_t)((ev->channel >= 0) ? (ev->channel & 0x0F) : 0);
        uint8_t note = (uint8_t)((ev->key >= 0) ? (ev->key & 0x7F) : 0);
        double scaled = ev->velocity * 127.0;
        uint8_t vel;
        if (!isfinite(scaled) || scaled <= 0.0) { vel = 1u; }
        else if (scaled >= 127.0) { vel = 127u; }
        else { vel = (uint8_t)(scaled + 0.5); if (vel == 0u) { vel = 1u; } }
        st->poly_at[ch][note] = 0.0f;
        fl_core_note_on_ch(st->base.core, ch, note, vel);
        break;
    }
    case CLAP_EVENT_NOTE_OFF:
    case CLAP_EVENT_NOTE_CHOKE: {
        const clap_event_note_t *ev = (const clap_event_note_t *)hdr;
        uint8_t ch = (uint8_t)((ev->channel >= 0) ? (ev->channel & 0x0F) : 0);
        uint8_t note = (uint8_t)((ev->key >= 0) ? (ev->key & 0x7F) : 0);
        st->poly_at[ch][note] = 0.0f;
        clap_push_effective_pressure(st, ch);
        fl_core_note_off_ch(st->base.core, ch, note, 0u);
        break;
    }
    case CLAP_EVENT_NOTE_EXPRESSION:
        fl_clap_handle_note_expr(st, (const clap_event_note_expression_t *)hdr);
        break;
    case CLAP_EVENT_PARAM_VALUE: {
        const clap_event_param_value_t *ev = (const clap_event_param_value_t *)hdr;
        fl_param_id_t pid;
        if (fl_param_find_by_tag((uint32_t)ev->param_id, &pid) && isfinite(ev->value)) {
            st->base_param[pid] = fl_param_sanitize(pid, (float)ev->value);
            st->base_param_init[pid] = 1u;
            fl_clap_apply_param_with_mod(st, pid);
        }
        break;
    }
    case CLAP_EVENT_PARAM_MOD: {
        const clap_event_param_mod_t *ev = (const clap_event_param_mod_t *)hdr;
        fl_param_id_t pid;
        if (fl_param_find_by_tag((uint32_t)ev->param_id, &pid) && isfinite(ev->amount)) {
            const fl_param_desc_t *desc = fl_param_get_desc(pid);
            float span = (desc != NULL) ? (desc->max_val - desc->min_val) : 1.0f;
            if (!st->base_param_init[pid]) {
                st->base_param[pid] = fl_core_get_param(st->base.core, pid);
                st->base_param_init[pid] = 1u;
            }
            st->param_mod[pid] = clap_clampf((float)ev->amount, -span, span);
            fl_clap_apply_param_with_mod(st, pid);
        }
        break;
    }
    case CLAP_EVENT_MIDI: {
        const clap_event_midi_t *ev = (const clap_event_midi_t *)hdr;
        uint8_t status = (uint8_t)(ev->data[0] & 0xF0u);
        uint8_t ch = (uint8_t)(ev->data[0] & 0x0Fu);
        uint8_t d1 = (uint8_t)(ev->data[1] & 0x7Fu);
        uint8_t d2 = (uint8_t)(ev->data[2] & 0x7Fu);
        switch (status) {
        case 0x90u:
            if (d2 == 0u) {
                st->poly_at[ch][d1] = 0.0f;
                clap_push_effective_pressure(st, ch);
                fl_core_note_off_ch(st->base.core, ch, d1, 0u);
            } else {
                st->poly_at[ch][d1] = 0.0f;
                fl_core_note_on_ch(st->base.core, ch, d1, d2);
            }
            break;
        case 0x80u:
            st->poly_at[ch][d1] = 0.0f;
            clap_push_effective_pressure(st, ch);
            fl_core_note_off_ch(st->base.core, ch, d1, d2);
            break;
        case 0xE0u: {
            int raw14 = ((int)d2 << 7) | (int)d1;
            float norm = ((float)raw14 - 8192.0f) / 8192.0f;
            float range = fl_core_get_param(st->base.core, FL_PARAM_MPE_PITCH_RANGE);
            fl_core_mpe_pitch_bend(st->base.core, ch, norm * range);
            break;
        }
        case 0xD0u:
            st->ch_pressure[ch] = (float)d1 * (1.0f / 127.0f);
            clap_push_effective_pressure(st, ch);
            break;
        case 0xA0u: {
            float pr = (float)d2 * (1.0f / 127.0f);
            st->poly_at[ch][d1] = pr;
            fl_core_poly_pressure(st->base.core, ch, d1, pr);
            break;
        }
        case 0xF0u:
            if (ev->data[0] == 0xFCu) {
                memset(st->poly_at, 0, sizeof(st->poly_at));
                fl_core_all_notes_off(st->base.core);
            }
            break;
        case 0xB0u:
            if (d1 == 1u) { fl_core_mod_wheel(st->base.core, ch, (float)d2 * (1.0f / 127.0f)); }
            else if (d1 == 74u) { fl_core_mpe_slide(st->base.core, ch, (float)d2 * (1.0f / 127.0f)); }
            else if (d1 == 120u || d1 == 123u) {
                memset(st->poly_at[ch], 0, sizeof(st->poly_at[ch]));
                fl_core_all_notes_off(st->base.core);
            }
            break;
        default:
            break;
        }
        break;
    }
    default:
        break;
    }
}

/* ---------------------------------------------------------- Params Ext --- */
static uint32_t fl_clap_params_count(const clap_plugin_t *plugin) { (void)plugin; return fl_param_count(); }

static bool fl_clap_params_get_info(const clap_plugin_t *plugin, uint32_t idx, clap_param_info_t *info)
{
    const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)idx);
    (void)plugin;
    if (info == NULL || desc == NULL) { return false; }
    memset(info, 0, sizeof(*info));
    info->id = (clap_id)desc->stable_tag;
    info->flags = CLAP_PARAM_IS_AUTOMATABLE |
        (((desc->flags & FL_PARAM_FLAG_STEPPED) != 0u) ? CLAP_PARAM_IS_STEPPED : CLAP_PARAM_IS_MODULATABLE);
    (void)snprintf(info->name, sizeof(info->name), "%s", desc->name);
    (void)snprintf(info->module, sizeof(info->module), "%s", "Core");
    info->min_value = (double)desc->min_val;
    info->max_value = (double)desc->max_val;
    info->default_value = (double)desc->default_val;
    return true;
}

static bool fl_clap_params_get_value(const clap_plugin_t *plugin, clap_id param_id, double *out_value)
{
    const fl_clap_plugin_state_t *st;
    fl_param_id_t pid;
    const fl_param_desc_t *desc;
    if (plugin == NULL || out_value == NULL) { return false; }
    st = (const fl_clap_plugin_state_t *)plugin->plugin_data;
    if (!fl_param_find_by_tag((uint32_t)param_id, &pid)) { return false; }
    if (st != NULL && st->base_param_init[pid]) { *out_value = (double)st->base_param[pid]; return true; }
    if (st != NULL && st->base.core != NULL) { *out_value = (double)fl_core_get_param(st->base.core, pid); return true; }
    desc = fl_param_get_desc(pid);
    if (desc == NULL) { return false; }
    *out_value = (double)desc->default_val;
    return true;
}

static bool fl_clap_params_value_to_text(const clap_plugin_t *plugin, clap_id param_id,
                                         double value, char *out_buf, uint32_t out_cap)
{
    fl_param_id_t pid;
    const fl_param_desc_t *desc;
    (void)plugin;
    if (out_buf == NULL || out_cap == 0u || !isfinite(value)) { return false; }
    if (!fl_param_find_by_tag((uint32_t)param_id, &pid)) { return false; }
    desc = fl_param_get_desc(pid);
    if (desc == NULL) { return false; }
    if ((desc->flags & FL_PARAM_FLAG_STEPPED) != 0u) { (void)snprintf(out_buf, out_cap, "%d", (int)floor(value + 0.5)); }
    else { (void)snprintf(out_buf, out_cap, "%.3f %s", value, desc->unit); }
    return true;
}

static bool fl_clap_params_text_to_value(const clap_plugin_t *plugin, clap_id param_id,
                                         const char *text, double *out_value)
{
    fl_param_id_t pid;
    char *endptr = NULL;
    double parsed;
    (void)plugin;
    if (text == NULL || out_value == NULL || !fl_param_find_by_tag((uint32_t)param_id, &pid)) { return false; }
    parsed = strtod(text, &endptr);
    if (endptr == text || !isfinite(parsed)) { return false; }
    *out_value = (double)fl_param_sanitize(pid, (float)parsed);
    return true;
}

static void fl_clap_params_flush(const clap_plugin_t *plugin, const clap_input_events_t *in,
                                 const clap_output_events_t *out)
{
    fl_clap_plugin_state_t *st;
    uint32_t count, i;
    (void)out;
    if (plugin == NULL || in == NULL) { return; }
    st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    count = in->size(in);
    for (i = 0u; i < count; ++i) { fl_clap_handle_event(st, in->get(in, i)); }
}

static const clap_plugin_params_t k_fl_clap_params = {
    fl_clap_params_count, fl_clap_params_get_info, fl_clap_params_get_value,
    fl_clap_params_value_to_text, fl_clap_params_text_to_value, fl_clap_params_flush
};

/* ----------------------------------------------------------- State Ext --- */
static bool fl_clap_state_save(const clap_plugin_t *plugin, const clap_ostream_t *stream)
{
    const fl_clap_plugin_state_t *st;
    size_t needed, written, sent = 0u;
    uint8_t *buf;
    if (plugin == NULL || stream == NULL || stream->write == NULL) { return false; }
    st = (const fl_clap_plugin_state_t *)plugin->plugin_data;
    if (st == NULL || st->base.core == NULL) { return false; }
    needed = fl_core_save_state(st->base.core, NULL, 0u);
    if (needed == 0u || needed > FL_CLAP_MAX_STATE_BYTES) { return false; }
    buf = (uint8_t *)malloc(needed);
    if (buf == NULL) { return false; }
    written = fl_core_save_state(st->base.core, buf, needed);
    if (written != needed) { free(buf); return false; }
    while (sent < written) {
        int64_t n = stream->write(stream, buf + sent, written - sent);
        if (n <= 0) { free(buf); return false; }
        sent += (size_t)n;
    }
    free(buf);
    return true;
}

static bool fl_clap_state_load(const clap_plugin_t *plugin, const clap_istream_t *stream)
{
    fl_clap_plugin_state_t *st;
    uint8_t *buf;
    size_t total = 0u;
    fl_tlv_status_t res;
    if (plugin == NULL || stream == NULL || stream->read == NULL) { return false; }
    st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    if (st == NULL || st->base.core == NULL) { return false; }
    buf = (uint8_t *)malloc(FL_CLAP_MAX_STATE_BYTES);
    if (buf == NULL) { return false; }
    while (total < FL_CLAP_MAX_STATE_BYTES) {
        int64_t n = stream->read(stream, buf + total, FL_CLAP_MAX_STATE_BYTES - total);
        if (n < 0) { free(buf); return false; }
        if (n == 0) { break; }
        total += (size_t)n;
    }
    res = fl_core_load_state(st->base.core, buf, total);
    free(buf);
    if (res == FL_TLV_OK) {
        uint32_t i;
        for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
            st->base_param[i] = fl_core_get_param(st->base.core, (fl_param_id_t)i);
            st->param_mod[i] = 0.0f;
            st->base_param_init[i] = 1u;
        }
    }
    return (res == FL_TLV_OK);
}

static const clap_plugin_state_t k_fl_clap_state = {
    fl_clap_state_save,
    fl_clap_state_load
};

/* ----------------------------------------------------- Plugin Lifecycle --- */
static bool fl_clap_init(const clap_plugin_t *plugin)
{
    fl_clap_plugin_state_t *st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    fl_core_config_t cfg;
    if (st == NULL) { return false; }
    if (st->base.core == NULL) {
        cfg = fl_core_default_config(st->base.sample_rate, st->base.max_frames);
        fl_engines_attach_config(&cfg);
        st->base.core = fl_core_create(&cfg);
    }
    if (st->base.seq == NULL) {
        st->base.seq = fl_seq_create(st->base.sample_rate, 0xC1A92026u);
    }
    clap_init_ext_state(st);
    return (st->base.core != NULL);
}

static void fl_clap_destroy(const clap_plugin_t *plugin)
{
    fl_clap_plugin_state_t *st;
    if (plugin == NULL) { return; }
    st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    if (st != NULL) {
        fl_clap_gui_cleanup(&st->base);
        fl_seq_destroy(st->base.seq);
        st->base.seq = NULL;
        fl_core_destroy(st->base.core);
        st->base.core = NULL;
        free(st);
    }
}

static bool fl_clap_activate(const clap_plugin_t *plugin, double sample_rate,
                             uint32_t min_frames_count, uint32_t max_frames_count)
{
    fl_clap_plugin_state_t *st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    uint8_t *saved = NULL;
    size_t saved_len = 0u;
    fl_core_config_t cfg;
    fl_core_t *next_core;
    (void)min_frames_count;
    if (st == NULL) { return false; }
    if (st->base.core != NULL) {
        saved_len = fl_core_save_state(st->base.core, NULL, 0u);
        if (saved_len > 0u && saved_len <= FL_CLAP_MAX_STATE_BYTES) {
            saved = (uint8_t *)malloc(saved_len);
            if (saved != NULL) {
                (void)fl_core_save_state(st->base.core, saved, saved_len);
            }
        }
    }
    cfg = fl_core_default_config(sample_rate, max_frames_count > 0u ? max_frames_count : 512u);
    fl_engines_attach_config(&cfg);
    next_core = fl_core_create(&cfg);
    if (next_core == NULL) { free(saved); return false; }
    if (saved != NULL) { (void)fl_core_load_state(next_core, saved, saved_len); free(saved); }
    fl_core_destroy(st->base.core);
    st->base.core = next_core;
    st->base.sample_rate = sample_rate;
    st->base.max_frames = cfg.max_block_frames;
    st->base.active = 1;
#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
    fl_hoa2_binaural_init(&st->hoa2_bin, sample_rate);
#endif
    return true;
}

static void fl_clap_deactivate(const clap_plugin_t *plugin)
{
    fl_clap_plugin_state_t *st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    if (st != NULL) { st->base.active = 0; }
}

static bool fl_clap_start_processing(const clap_plugin_t *plugin) { (void)plugin; return true; }

static void fl_clap_stop_processing(const clap_plugin_t *plugin)
{
    fl_clap_plugin_state_t *st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    if (st != NULL && st->base.core != NULL) {
        memset(st->poly_at, 0, sizeof(st->poly_at));
        fl_core_all_notes_off(st->base.core);
    }
}

static void fl_clap_reset(const clap_plugin_t *plugin)
{
    fl_clap_plugin_state_t *st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    if (st != NULL && st->base.core != NULL) {
        memset(st->poly_at, 0, sizeof(st->poly_at));
        fl_core_all_notes_off(st->base.core);
    }
#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
    if (st != NULL) { fl_hoa2_binaural_reset(&st->hoa2_bin); }
#endif
}

static clap_process_status fl_clap_process(const clap_plugin_t *plugin,
                                           const clap_process_t *process)
{
    fl_clap_plugin_state_t *st;
    uint32_t frames, i;
    if (plugin == NULL || process == NULL) { return CLAP_PROCESS_ERROR; }
    st = (fl_clap_plugin_state_t *)plugin->plugin_data;
    if (st == NULL || st->base.core == NULL || !st->base.active) { return CLAP_PROCESS_ERROR; }
    if (process->in_events != NULL) {
        uint32_t ev_count = process->in_events->size(process->in_events);
        for (i = 0u; i < ev_count; ++i) {
            fl_clap_handle_event(st, process->in_events->get(process->in_events, i));
        }
    }
    frames = process->frames_count;
    if (process->audio_outputs_count > 0u && process->audio_outputs != NULL &&
        process->audio_outputs[0].channel_count >= 2u &&
        process->audio_outputs[0].data32 != NULL &&
        process->audio_outputs[0].data32[0] != NULL &&
        process->audio_outputs[0].data32[1] != NULL) {
        float *out_l = process->audio_outputs[0].data32[0];
        float *out_r = process->audio_outputs[0].data32[1];
        const float *in_l = NULL, *in_r = NULL;
        if (process->audio_inputs_count > 0u && process->audio_inputs != NULL &&
            process->audio_inputs[0].channel_count >= 2u &&
            process->audio_inputs[0].data32 != NULL) {
            in_l = process->audio_inputs[0].data32[0];
            in_r = process->audio_inputs[0].data32[1];
        }
        fl_core_process_with_input(st->base.core, in_l, in_r, out_l, out_r, frames);
#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
        if (process->audio_outputs_count > 1u && process->audio_outputs[1].data32 != NULL) {
            const clap_audio_buffer_t *aux = &process->audio_outputs[1];
            if (aux->channel_count >= FL_HOA2_CHANNELS) {
                fl_hoa2_encode_stereo_block(out_l, out_r, aux->data32, frames, 45.0f);
            } else if (aux->channel_count >= 2u && aux->data32[0] != NULL && aux->data32[1] != NULL) {
                uint32_t off = 0u, c;
                while (off < frames) {
                    uint32_t chunk = frames - off;
                    float *ptrs[FL_HOA2_CHANNELS];
                    if (chunk > FL_CLAP_HOA2_CHUNK) { chunk = FL_CLAP_HOA2_CHUNK; }
                    for (c = 0u; c < FL_HOA2_CHANNELS; ++c) { ptrs[c] = st->hoa2_scratch[c]; }
                    fl_hoa2_encode_stereo_block(out_l + off, out_r + off, ptrs, chunk, 45.0f);
                    fl_hoa2_decode_binaural_block((const float *const *)ptrs,
                                                  aux->data32[0] + off, aux->data32[1] + off,
                                                  chunk, &st->hoa2_bin);
                    off += chunk;
                }
            }
        }
#endif
    }
    return CLAP_PROCESS_CONTINUE;
}

static const void *fl_clap_get_extension(const clap_plugin_t *plugin, const char *id)
{
    (void)plugin;
    if (id == NULL) { return NULL; }
    if (strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) { return &k_fl_clap_audio_ports; }
    if (strcmp(id, CLAP_EXT_NOTE_PORTS) == 0) { return &k_fl_clap_note_ports; }
    if (strcmp(id, CLAP_EXT_PARAMS) == 0) { return &k_fl_clap_params; }
    if (strcmp(id, CLAP_EXT_STATE) == 0) { return &k_fl_clap_state; }
    if (strcmp(id, CLAP_EXT_GUI) == 0) { return &k_fl_clap_gui; }
#if defined(FL_V2_DAW_AMBISONICS) && FL_V2_DAW_AMBISONICS
    if (strcmp(id, CLAP_EXT_AMBISONIC) == 0 || strcmp(id, CLAP_EXT_AMBISONIC_COMPAT) == 0) {
        return &k_fl_clap_ambisonic;
    }
#endif
    return NULL;
}

static void fl_clap_on_main_thread(const clap_plugin_t *plugin) { (void)plugin; }

/* ----------------------------------------------------- Factory & Entry --- */
static uint32_t fl_factory_get_plugin_count(const clap_plugin_factory_t *factory)
{
    (void)factory;
    return 1u;
}

static const clap_plugin_descriptor_t *fl_factory_get_plugin_descriptor(
    const clap_plugin_factory_t *factory, uint32_t index)
{
    (void)factory;
    return (index == 0u) ? &k_fl_clap_desc : NULL;
}

static const clap_plugin_t *fl_factory_create_plugin(
    const clap_plugin_factory_t *factory, const clap_host_t *host, const char *plugin_id)
{
    fl_clap_plugin_state_t *st;
    (void)factory;
    if (host == NULL || plugin_id == NULL) { return NULL; }
    if (!clap_version_is_compatible(host->clap_version)) { return NULL; }
    if (strcmp(plugin_id, k_fl_clap_desc.id) != 0) { return NULL; }
    st = (fl_clap_plugin_state_t *)calloc(1u, sizeof(*st));
    if (st == NULL) { return NULL; }
    st->base.host = host;
    st->base.sample_rate = 48000.0;
    st->base.max_frames = 512u;
    st->base.plugin.desc = &k_fl_clap_desc;
    st->base.plugin.plugin_data = st;
    st->base.plugin.init = fl_clap_init;
    st->base.plugin.destroy = fl_clap_destroy;
    st->base.plugin.activate = fl_clap_activate;
    st->base.plugin.deactivate = fl_clap_deactivate;
    st->base.plugin.start_processing = fl_clap_start_processing;
    st->base.plugin.stop_processing = fl_clap_stop_processing;
    st->base.plugin.reset = fl_clap_reset;
    st->base.plugin.process = fl_clap_process;
    st->base.plugin.get_extension = fl_clap_get_extension;
    st->base.plugin.on_main_thread = fl_clap_on_main_thread;
    return &st->base.plugin;
}

static const clap_plugin_factory_t k_fl_clap_factory = {
    fl_factory_get_plugin_count,
    fl_factory_get_plugin_descriptor,
    fl_factory_create_plugin
};

static bool fl_entry_init(const char *plugin_path) { (void)plugin_path; return true; }
static void fl_entry_deinit(void) {}
static const void *fl_entry_get_factory(const char *factory_id)
{
    if (factory_id == NULL) { return NULL; }
    return (strcmp(factory_id, CLAP_PLUGIN_FACTORY_ID) == 0) ? &k_fl_clap_factory : NULL;
}

CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION_INIT,
    fl_entry_init,
    fl_entry_deinit,
    fl_entry_get_factory
};
