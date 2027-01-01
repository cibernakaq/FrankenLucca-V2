/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room multi-instance CLAP plugin wrapping FrankenLucca V2 Core.
 * Zero mutable process globals (Law #1); zero OS headers (Law #3). */

#include "fl_clap_internal.h"

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FL_CLAP_MAX_STATE_BYTES 65536u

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
    "2.0.0",
    "Clean-room Apache-2.0 multi-instance synthesizer engine",
    k_fl_clap_features
};

/* ----------------------------------------------------- Audio Ports Ext --- */
static uint32_t fl_clap_audio_ports_count(const clap_plugin_t *plugin, bool is_input)
{
    (void)plugin;
    return is_input ? 1u : 1u;
}

static bool fl_clap_audio_ports_get(const clap_plugin_t *plugin,
                                    uint32_t index,
                                    bool is_input,
                                    clap_audio_port_info_t *info)
{
    (void)plugin;
    if (index != 0u || info == NULL) {
        return false;
    }
    memset(info, 0, sizeof(*info));
    if (is_input) {
        info->id = 1u;
        (void)snprintf(info->name, sizeof(info->name), "%s", "Sidechain In");
        info->flags = 0u;
        info->channel_count = 2u;
        info->port_type = CLAP_PORT_STEREO;
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
    info->id = 0u;
    (void)snprintf(info->name, sizeof(info->name), "%s", "Main Out");
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    info->channel_count = 2u;
    info->port_type = CLAP_PORT_STEREO;
    info->in_place_pair = CLAP_INVALID_ID;
    return true;
}

static const clap_plugin_audio_ports_t k_fl_clap_audio_ports = {
    fl_clap_audio_ports_count,
    fl_clap_audio_ports_get
};

/* ------------------------------------------------------ Note Ports Ext --- */
static uint32_t fl_clap_note_ports_count(const clap_plugin_t *plugin, bool is_input)
{
    (void)plugin;
    return is_input ? 1u : 0u;
}

static bool fl_clap_note_ports_get(const clap_plugin_t *plugin,
                                   uint32_t index,
                                   bool is_input,
                                   clap_note_port_info_t *info)
{
    (void)plugin;
    if (!is_input || index != 0u || info == NULL) {
        return false;
    }
    memset(info, 0, sizeof(*info));
    info->id = 0u;
    info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
    info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
    (void)snprintf(info->name, sizeof(info->name), "%s", "MIDI / Note In");
    return true;
}

static const clap_plugin_note_ports_t k_fl_clap_note_ports = {
    fl_clap_note_ports_count,
    fl_clap_note_ports_get
};

/* --------------------------------------------------- Event Dispatch Helper --- */
static void fl_clap_handle_event(fl_clap_inst_t *inst, const clap_event_header_t *hdr)
{
    if (inst == NULL || inst->core == NULL || hdr == NULL) {
        return;
    }
    if (hdr->space_id != CLAP_CORE_EVENT_SPACE_ID) {
        return;
    }

    switch (hdr->type) {
    case CLAP_EVENT_NOTE_ON: {
        const clap_event_note_t *ev = (const clap_event_note_t *)hdr;
        uint8_t ch = (uint8_t)((ev->channel >= 0) ? (ev->channel & 0x0F) : 0);
        uint8_t note = (uint8_t)((ev->key >= 0) ? (ev->key & 0x7F) : 0);
        double scaled = ev->velocity * 127.0;
        uint8_t vel;
        if (!isfinite(scaled) || scaled <= 0.0) {
            vel = 1u;
        } else if (scaled >= 127.0) {
            vel = 127u;
        } else {
            vel = (uint8_t)(scaled + 0.5);
            if (vel == 0u) {
                vel = 1u;
            }
        }
        fl_core_note_on_ch(inst->core, ch, note, vel);
        break;
    }
    case CLAP_EVENT_NOTE_OFF:
    case CLAP_EVENT_NOTE_CHOKE: {
        const clap_event_note_t *ev = (const clap_event_note_t *)hdr;
        uint8_t ch = (uint8_t)((ev->channel >= 0) ? (ev->channel & 0x0F) : 0);
        uint8_t note = (uint8_t)((ev->key >= 0) ? (ev->key & 0x7F) : 0);
        fl_core_note_off_ch(inst->core, ch, note, 0u);
        break;
    }
    case CLAP_EVENT_NOTE_EXPRESSION: {
        const clap_event_note_expression_t *ev = (const clap_event_note_expression_t *)hdr;
        uint8_t ch = (uint8_t)((ev->channel >= 0) ? (ev->channel & 0x0F) : 0);
        if (!isfinite(ev->value)) {
            break;
        }
        switch (ev->expression_id) {
        case CLAP_NOTE_EXPRESSION_TUNING:
            fl_core_mpe_pitch_bend(inst->core, ch, (float)ev->value);
            break;
        case CLAP_NOTE_EXPRESSION_PRESSURE:
            fl_core_mpe_pressure(inst->core, ch, (float)ev->value);
            break;
        case CLAP_NOTE_EXPRESSION_BRIGHTNESS:
            fl_core_mpe_slide(inst->core, ch, (float)ev->value);
            break;
        default:
            break;
        }
        break;
    }
    case CLAP_EVENT_PARAM_VALUE: {
        const clap_event_param_value_t *ev = (const clap_event_param_value_t *)hdr;
        fl_param_id_t pid;
        if (fl_param_find_by_tag((uint32_t)ev->param_id, &pid) && isfinite(ev->value)) {
            fl_core_set_param(inst->core, pid, (float)ev->value);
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
                fl_core_note_off_ch(inst->core, ch, d1, 0u);
            } else {
                fl_core_note_on_ch(inst->core, ch, d1, d2);
            }
            break;
        case 0x80u:
            fl_core_note_off_ch(inst->core, ch, d1, d2);
            break;
        case 0xE0u: {
            int raw14 = ((int)d2 << 7) | (int)d1;
            float norm = ((float)raw14 - 8192.0f) / 8192.0f;
            float range = fl_core_get_param(inst->core, FL_PARAM_MPE_PITCH_RANGE);
            fl_core_mpe_pitch_bend(inst->core, ch, norm * range);
            break;
        }
        case 0xD0u:
            fl_core_mpe_pressure(inst->core, ch, (float)d1 / 127.0f);
            break;
        case 0xA0u:
            fl_core_mpe_pressure(inst->core, ch, (float)d2 / 127.0f);
            break;
        case 0xF0u:
            if (ev->data[0] == 0xFCu) {
                fl_core_all_notes_off(inst->core);
            }
            break;
        case 0xB0u:
            if (d1 == 1u) {
                fl_core_mod_wheel(inst->core, ch, (float)d2 / 127.0f);
            } else if (d1 == 74u) {
                fl_core_mpe_slide(inst->core, ch, (float)d2 / 127.0f);
            } else if (d1 == 120u || d1 == 123u) {
                fl_core_all_notes_off(inst->core);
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
static uint32_t fl_clap_params_count(const clap_plugin_t *plugin)
{
    (void)plugin;
    return fl_param_count();
}

static bool fl_clap_params_get_info(const clap_plugin_t *plugin,
                                    uint32_t param_index,
                                    clap_param_info_t *info)
{
    const fl_param_desc_t *desc;
    (void)plugin;
    if (info == NULL) {
        return false;
    }
    desc = fl_param_get_desc((fl_param_id_t)param_index);
    if (desc == NULL) {
        return false;
    }
    memset(info, 0, sizeof(*info));
    info->id = (clap_id)desc->stable_tag;
    info->flags = CLAP_PARAM_IS_AUTOMATABLE;
    if ((desc->flags & FL_PARAM_FLAG_STEPPED) != 0u) {
        info->flags |= CLAP_PARAM_IS_STEPPED;
    }
    (void)snprintf(info->name, sizeof(info->name), "%s", desc->name);
    (void)snprintf(info->module, sizeof(info->module), "%s", "Core");
    info->min_value = (double)desc->min_val;
    info->max_value = (double)desc->max_val;
    info->default_value = (double)desc->default_val;
    return true;
}

static bool fl_clap_params_get_value(const clap_plugin_t *plugin,
                                     clap_id param_id,
                                     double *out_value)
{
    const fl_clap_inst_t *inst;
    fl_param_id_t pid;
    const fl_param_desc_t *desc;

    if (plugin == NULL || out_value == NULL) {
        return false;
    }
    inst = (const fl_clap_inst_t *)plugin->plugin_data;
    if (!fl_param_find_by_tag((uint32_t)param_id, &pid)) {
        return false;
    }
    if (inst != NULL && inst->core != NULL) {
        *out_value = (double)fl_core_get_param(inst->core, pid);
        return true;
    }
    desc = fl_param_get_desc(pid);
    if (desc == NULL) {
        return false;
    }
    *out_value = (double)desc->default_val;
    return true;
}

static bool fl_clap_params_value_to_text(const clap_plugin_t *plugin,
                                         clap_id param_id,
                                         double value,
                                         char *out_buf,
                                         uint32_t out_cap)
{
    fl_param_id_t pid;
    const fl_param_desc_t *desc;
    (void)plugin;
    if (out_buf == NULL || out_cap == 0u || !isfinite(value)) {
        return false;
    }
    if (!fl_param_find_by_tag((uint32_t)param_id, &pid)) {
        return false;
    }
    desc = fl_param_get_desc(pid);
    if (desc == NULL) {
        return false;
    }
    if ((desc->flags & FL_PARAM_FLAG_STEPPED) != 0u) {
        (void)snprintf(out_buf, out_cap, "%d", (int)floor(value + 0.5));
    } else {
        (void)snprintf(out_buf, out_cap, "%.3f %s", value, desc->unit);
    }
    return true;
}

static bool fl_clap_params_text_to_value(const clap_plugin_t *plugin,
                                         clap_id param_id,
                                         const char *param_value_text,
                                         double *out_value)
{
    fl_param_id_t pid;
    char *endptr = NULL;
    double parsed;
    (void)plugin;
    if (param_value_text == NULL || out_value == NULL) {
        return false;
    }
    if (!fl_param_find_by_tag((uint32_t)param_id, &pid)) {
        return false;
    }
    parsed = strtod(param_value_text, &endptr);
    if (endptr == param_value_text || !isfinite(parsed)) {
        return false;
    }
    *out_value = (double)fl_param_sanitize(pid, (float)parsed);
    return true;
}

static void fl_clap_params_flush(const clap_plugin_t *plugin,
                                 const clap_input_events_t *in,
                                 const clap_output_events_t *out)
{
    fl_clap_inst_t *inst;
    uint32_t count;
    uint32_t i;
    (void)out;
    if (plugin == NULL || in == NULL) {
        return;
    }
    inst = (fl_clap_inst_t *)plugin->plugin_data;
    count = in->size(in);
    for (i = 0u; i < count; ++i) {
        fl_clap_handle_event(inst, in->get(in, i));
    }
}

static const clap_plugin_params_t k_fl_clap_params = {
    fl_clap_params_count,
    fl_clap_params_get_info,
    fl_clap_params_get_value,
    fl_clap_params_value_to_text,
    fl_clap_params_text_to_value,
    fl_clap_params_flush
};

/* ----------------------------------------------------------- State Ext --- */
static bool fl_clap_state_save(const clap_plugin_t *plugin, const clap_ostream_t *stream)
{
    const fl_clap_inst_t *inst;
    size_t needed;
    size_t written;
    size_t sent = 0u;
    uint8_t *buf;

    if (plugin == NULL || stream == NULL || stream->write == NULL) {
        return false;
    }
    inst = (const fl_clap_inst_t *)plugin->plugin_data;
    if (inst == NULL || inst->core == NULL) {
        return false;
    }

    needed = fl_core_save_state(inst->core, NULL, 0u);
    if (needed == 0u || needed > FL_CLAP_MAX_STATE_BYTES) {
        return false;
    }
    buf = (uint8_t *)malloc(needed);
    if (buf == NULL) {
        return false;
    }
    written = fl_core_save_state(inst->core, buf, needed);
    if (written != needed) {
        free(buf);
        return false;
    }

    while (sent < written) {
        int64_t n = stream->write(stream, buf + sent, written - sent);
        if (n <= 0) {
            free(buf);
            return false;
        }
        sent += (size_t)n;
    }

    free(buf);
    return true;
}

static bool fl_clap_state_load(const clap_plugin_t *plugin, const clap_istream_t *stream)
{
    fl_clap_inst_t *inst;
    uint8_t *buf;
    size_t total = 0u;
    fl_tlv_status_t st;

    if (plugin == NULL || stream == NULL || stream->read == NULL) {
        return false;
    }
    inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst == NULL || inst->core == NULL) {
        return false;
    }

    buf = (uint8_t *)malloc(FL_CLAP_MAX_STATE_BYTES);
    if (buf == NULL) {
        return false;
    }

    while (total < FL_CLAP_MAX_STATE_BYTES) {
        int64_t n = stream->read(stream, buf + total, FL_CLAP_MAX_STATE_BYTES - total);
        if (n < 0) {
            free(buf);
            return false;
        }
        if (n == 0) {
            break;
        }
        total += (size_t)n;
    }

    st = fl_core_load_state(inst->core, buf, total);
    free(buf);
    return (st == FL_TLV_OK);
}

static const clap_plugin_state_t k_fl_clap_state = {
    fl_clap_state_save,
    fl_clap_state_load
};

/* ----------------------------------------------------- Plugin Lifecycle --- */
static bool fl_clap_init(const clap_plugin_t *plugin)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    fl_core_config_t cfg;
    if (inst == NULL) {
        return false;
    }
    if (inst->core == NULL) {
        cfg = fl_core_default_config(inst->sample_rate, inst->max_frames);
        fl_engines_attach_config(&cfg);
        inst->core = fl_core_create(&cfg);
    }
    if (inst->seq == NULL) {
        inst->seq = fl_seq_create(inst->sample_rate, 0xC1A92026u);
    }
    return (inst->core != NULL);
}

static void fl_clap_destroy(const clap_plugin_t *plugin)
{
    fl_clap_inst_t *inst;
    if (plugin == NULL) {
        return;
    }
    inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst != NULL) {
        fl_clap_gui_cleanup(inst);
        fl_seq_destroy(inst->seq);
        inst->seq = NULL;
        fl_core_destroy(inst->core);
        inst->core = NULL;
        free(inst);
    }
}

static bool fl_clap_activate(const clap_plugin_t *plugin,
                             double sample_rate,
                             uint32_t min_frames_count,
                             uint32_t max_frames_count)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    uint8_t *saved = NULL;
    size_t saved_len = 0u;
    fl_core_config_t cfg;
    fl_core_t *next_core;
    (void)min_frames_count;

    if (inst == NULL) {
        return false;
    }

    if (inst->core != NULL) {
        saved_len = fl_core_save_state(inst->core, NULL, 0u);
        if (saved_len > 0u && saved_len <= FL_CLAP_MAX_STATE_BYTES) {
            saved = (uint8_t *)malloc(saved_len);
            if (saved != NULL) {
                (void)fl_core_save_state(inst->core, saved, saved_len);
            }
        }
    }

    cfg = fl_core_default_config(sample_rate, max_frames_count > 0u ? max_frames_count : 512u);
    fl_engines_attach_config(&cfg);
    next_core = fl_core_create(&cfg);
    if (next_core == NULL) {
        free(saved);
        return false;
    }
    if (saved != NULL) {
        (void)fl_core_load_state(next_core, saved, saved_len);
        free(saved);
    }

    fl_core_destroy(inst->core);
    inst->core = next_core;
    inst->sample_rate = sample_rate;
    inst->max_frames = cfg.max_block_frames;
    inst->active = 1;
    return true;
}

static void fl_clap_deactivate(const clap_plugin_t *plugin)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst != NULL) {
        inst->active = 0;
    }
}

static bool fl_clap_start_processing(const clap_plugin_t *plugin)
{
    (void)plugin;
    return true;
}

static void fl_clap_stop_processing(const clap_plugin_t *plugin)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst != NULL && inst->core != NULL) {
        fl_core_all_notes_off(inst->core);
    }
}

static void fl_clap_reset(const clap_plugin_t *plugin)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst != NULL && inst->core != NULL) {
        fl_core_all_notes_off(inst->core);
    }
}

static clap_process_status fl_clap_process(const clap_plugin_t *plugin,
                                           const clap_process_t *process)
{
    fl_clap_inst_t *inst;
    uint32_t frames;
    uint32_t i;

    if (plugin == NULL || process == NULL) {
        return CLAP_PROCESS_ERROR;
    }
    inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst == NULL || inst->core == NULL || !inst->active) {
        return CLAP_PROCESS_ERROR;
    }

    if (process->in_events != NULL) {
        uint32_t ev_count = process->in_events->size(process->in_events);
        for (i = 0u; i < ev_count; ++i) {
            fl_clap_handle_event(inst, process->in_events->get(process->in_events, i));
        }
    }

    frames = process->frames_count;
    if (process->audio_outputs_count > 0u &&
        process->audio_outputs != NULL &&
        process->audio_outputs[0].channel_count >= 2u &&
        process->audio_outputs[0].data32 != NULL &&
        process->audio_outputs[0].data32[0] != NULL &&
        process->audio_outputs[0].data32[1] != NULL) {
        const float *in_l = NULL;
        const float *in_r = NULL;
        if (process->audio_inputs_count > 0u &&
            process->audio_inputs != NULL &&
            process->audio_inputs[0].channel_count >= 2u &&
            process->audio_inputs[0].data32 != NULL) {
            in_l = process->audio_inputs[0].data32[0];
            in_r = process->audio_inputs[0].data32[1];
        }
        fl_core_process_with_input(inst->core, in_l, in_r,
                                   process->audio_outputs[0].data32[0],
                                   process->audio_outputs[0].data32[1],
                                   frames);
    }

    return CLAP_PROCESS_CONTINUE;
}

static const void *fl_clap_get_extension(const clap_plugin_t *plugin, const char *id)
{
    (void)plugin;
    if (id == NULL) {
        return NULL;
    }
    if (strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) {
        return &k_fl_clap_audio_ports;
    }
    if (strcmp(id, CLAP_EXT_NOTE_PORTS) == 0) {
        return &k_fl_clap_note_ports;
    }
    if (strcmp(id, CLAP_EXT_PARAMS) == 0) {
        return &k_fl_clap_params;
    }
    if (strcmp(id, CLAP_EXT_STATE) == 0) {
        return &k_fl_clap_state;
    }
    if (strcmp(id, CLAP_EXT_GUI) == 0) {
        return &k_fl_clap_gui;
    }
    return NULL;
}

static void fl_clap_on_main_thread(const clap_plugin_t *plugin)
{
    (void)plugin;
}

/* ----------------------------------------------------- Factory & Entry --- */
static uint32_t fl_factory_get_plugin_count(const clap_plugin_factory_t *factory)
{
    (void)factory;
    return 1u;
}

static const clap_plugin_descriptor_t *fl_factory_get_plugin_descriptor(
    const clap_plugin_factory_t *factory,
    uint32_t index)
{
    (void)factory;
    return (index == 0u) ? &k_fl_clap_desc : NULL;
}

static const clap_plugin_t *fl_factory_create_plugin(
    const clap_plugin_factory_t *factory,
    const clap_host_t *host,
    const char *plugin_id)
{
    fl_clap_inst_t *inst;
    (void)factory;
    if (host == NULL || plugin_id == NULL) {
        return NULL;
    }
    if (!clap_version_is_compatible(host->clap_version)) {
        return NULL;
    }
    if (strcmp(plugin_id, k_fl_clap_desc.id) != 0) {
        return NULL;
    }

    inst = (fl_clap_inst_t *)calloc(1u, sizeof(*inst));
    if (inst == NULL) {
        return NULL;
    }

    inst->host = host;
    inst->sample_rate = 48000.0;
    inst->max_frames = 512u;
    inst->plugin.desc = &k_fl_clap_desc;
    inst->plugin.plugin_data = inst;
    inst->plugin.init = fl_clap_init;
    inst->plugin.destroy = fl_clap_destroy;
    inst->plugin.activate = fl_clap_activate;
    inst->plugin.deactivate = fl_clap_deactivate;
    inst->plugin.start_processing = fl_clap_start_processing;
    inst->plugin.stop_processing = fl_clap_stop_processing;
    inst->plugin.reset = fl_clap_reset;
    inst->plugin.process = fl_clap_process;
    inst->plugin.get_extension = fl_clap_get_extension;
    inst->plugin.on_main_thread = fl_clap_on_main_thread;
    return &inst->plugin;
}

static const clap_plugin_factory_t k_fl_clap_factory = {
    fl_factory_get_plugin_count,
    fl_factory_get_plugin_descriptor,
    fl_factory_create_plugin
};

static bool fl_entry_init(const char *plugin_path)
{
    (void)plugin_path;
    return true;
}

static void fl_entry_deinit(void)
{
}

static const void *fl_entry_get_factory(const char *factory_id)
{
    if (factory_id == NULL) {
        return NULL;
    }
    if (strcmp(factory_id, CLAP_PLUGIN_FACTORY_ID) == 0) {
        return &k_fl_clap_factory;
    }
    return NULL;
}

CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION_INIT,
    fl_entry_init,
    fl_entry_deinit,
    fl_entry_get_factory
};
