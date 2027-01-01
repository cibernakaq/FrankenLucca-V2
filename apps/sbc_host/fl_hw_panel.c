/* SPDX-License-Identifier: Apache-2.0 */
/* Dedicated hardware SBC control surface state machine (zero heap allocs). */

#include "fl_hw_panel.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *const k_page_titles[FL_HW_PAGE_COUNT] = {
    "MACROS", "ZDF FILTER", "ENV & MOD", "FX RACK",
    "SEQUENCER", "GEN LAB", "PRESETS", "SYSTEM"
};

static const char *const k_zdf_names[9] = {
    "SVF LP", "SVF BP", "SVF HP", "Notch",
    "Ladder 4P", "Diode 303", "SK LP", "SK HP", "SEM Morph"
};

static const char *const k_fx_names[8] = {
    "BYPASS", "DISPR", "DYNEQ", "TUBE", "FEM 3D", "SPFRZ", "HTUNE", "AMBI"
};

static float hwp_clamp(float v, float lo, float hi)
{
    if (!isfinite(v)) { return lo; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

static void hwp_step_param(fl_core_t *core, fl_param_id_t id, int32_t detents, float step)
{
    const fl_param_desc_t *d = fl_param_get_desc(id);
    float cur, nxt;
    if (core == NULL || d == NULL) { return; }
    cur = fl_core_get_param(core, id);
    nxt = hwp_clamp(cur + (float)detents * step, d->min_val, d->max_val);
    fl_core_set_param(core, id, nxt);
}

static void hwp_fill_slot(fl_hw_knob_slot_t *slot, const char *label, float norm, const char *txt)
{
    (void)snprintf(slot->label, sizeof(slot->label), "%s", label != NULL ? label : "-");
    (void)snprintf(slot->value_text, sizeof(slot->value_text), "%s", txt != NULL ? txt : "");
    slot->norm_01 = hwp_clamp(norm, 0.0f, 1.0f);
}

void fl_hw_panel_init(fl_hw_panel_t *panel)
{
    if (panel == NULL) { return; }
    memset(panel, 0, sizeof(*panel));
    panel->active_page = FL_HW_PAGE_OSC_MACROS;
}

void fl_hw_panel_set_page(fl_hw_panel_t *panel, fl_hw_page_t page)
{
    if (panel == NULL || (int)page < 0 || page >= FL_HW_PAGE_COUNT) { return; }
    panel->active_page = page;
}

void fl_hw_panel_turn_encoder(fl_hw_panel_t *panel, fl_core_t *core, fl_seq_t *seq,
                              uint32_t enc_idx, int32_t detents, int shift_held)
{
    float fine = shift_held ? 0.2f : 1.0f;
    if (panel == NULL || core == NULL || enc_idx >= FL_HW_ENCODER_COUNT || detents == 0) {
        return;
    }

    switch (panel->active_page) {
    case FL_HW_PAGE_OSC_MACROS:
        hwp_step_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + enc_idx), detents, 0.04f * fine);
        break;
    case FL_HW_PAGE_ZDF_FILTER:
        switch (enc_idx) {
        case 0u: fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, detents > 0 ? 1.0f : 0.0f); break;
        case 1u: hwp_step_param(core, FL_PARAM_FILTER_MODE, detents > 0 ? 1 : -1, 1.0f); break;
        case 2u: {
            float cut = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
            cut = hwp_clamp(cut * powf(2.0f, (float)detents * 0.25f * fine), 20.0f, 20000.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, cut);
            break;
        }
        case 3u: hwp_step_param(core, FL_PARAM_FILTER_RESO, detents, 0.05f * fine); break;
        case 4u: hwp_step_param(core, FL_PARAM_FILTER_DRIVE, detents, 0.15f * fine); break;
        case 5u: hwp_step_param(core, FL_PARAM_FILTER_MORPH, detents, 0.05f * fine); break;
        case 6u: hwp_step_param(core, FL_PARAM_ENGINE_ID, detents > 0 ? 1 : -1, 1.0f); break;
        default: hwp_step_param(core, FL_PARAM_MASTER_GAIN, detents, 0.04f * fine); break;
        }
        break;
    case FL_HW_PAGE_ENV_MOD: {
        static const fl_param_id_t k_env_map[8] = {
            FL_PARAM_ENV_DELAY_MS, FL_PARAM_ENV_ATTACK_MS, FL_PARAM_ENV_DECAY_MS,
            FL_PARAM_ENV_SUSTAIN, FL_PARAM_ENV_RELEASE_MS, FL_PARAM_PORTAMENTO_MS,
            FL_PARAM_LFO1_RATE_HZ, FL_PARAM_LFO2_RATE_HZ
        };
        float step = (enc_idx == 3u) ? 0.04f : ((enc_idx >= 6u) ? 0.35f : 25.0f);
        hwp_step_param(core, k_env_map[enc_idx], detents, step * fine);
        break;
    }
    case FL_HW_PAGE_FX_RACK:
        switch (enc_idx) {
        case 0u: hwp_step_param(core, FL_PARAM_FX_TYPE, detents > 0 ? 1 : -1, 1.0f); break;
        case 1u: hwp_step_param(core, FL_PARAM_FX_MIX, detents, 0.05f * fine); break;
        case 2u: hwp_step_param(core, FL_PARAM_FX_P0, detents, 0.05f * fine); break;
        case 3u: hwp_step_param(core, FL_PARAM_FX_P1, detents, 0.05f * fine); break;
        case 4u: hwp_step_param(core, FL_PARAM_FX_P2, detents, 0.05f * fine); break;
        case 5u:
        case 6u:
        case 7u: {
            uint32_t bus = enc_idx - 5u;
            uint32_t at = fl_core_get_active_track(core);
            float sv = hwp_clamp(fl_core_get_track_send(core, at, bus) + (float)detents * 0.05f * fine, 0.0f, 1.0f);
            fl_core_set_track_send(core, at, bus, sv);
            break;
        }
        default: break;
        }
        break;
    case FL_HW_PAGE_SEQUENCER:
        if (seq != NULL) {
            if (enc_idx == 0u) {
                fl_seq_set_playing(seq, detents > 0 ? 1 : 0, core);
            } else if (enc_idx == 1u) {
                fl_seq_set_bpm(seq, hwp_clamp(fl_seq_get_bpm(seq) + (float)detents * (shift_held ? 0.5f : 2.0f), 40.0f, 300.0f));
            } else if (enc_idx == 2u) {
                fl_seq_set_swing(seq, hwp_clamp(fl_seq_get_swing(seq) + (float)detents * 0.02f * fine, 0.0f, 0.45f));
            } else if (enc_idx == 3u) {
                int32_t t = (int32_t)panel->selected_track + (detents > 0 ? 1 : -1);
                if (t < 0) { t = 0; }
                if (t > 3) { t = 3; }
                panel->selected_track = (uint32_t)t;
            }
        }
        break;
    case FL_HW_PAGE_GEN_LAB:
        if (enc_idx == 0u) {
            int32_t a = (int32_t)panel->gen_algo + (detents > 0 ? 1 : -1);
            if (a < 0) { a = 0; }
            if (a >= (int32_t)FL_GEN_ALGO_COUNT) { a = (int32_t)FL_GEN_ALGO_COUNT - 1; }
            panel->gen_algo = (uint32_t)a;
        }
        break;
    case FL_HW_PAGE_PRESETS:
        if (enc_idx == 0u) {
            uint32_t total = fl_preset_count();
            int32_t idx = (int32_t)panel->active_preset_id + (detents > 0 ? 1 : -1);
            if (idx < 0) { idx = 0; }
            if (idx >= (int32_t)total) { idx = (int32_t)total - 1; }
            panel->active_preset_id = (uint32_t)idx;
            (void)fl_preset_apply(core, panel->active_preset_id);
        } else if (enc_idx == 2u) {
            hwp_step_param(core, FL_PARAM_ENGINE_ID, detents > 0 ? 1 : -1, 1.0f);
        } else if (enc_idx == 7u) {
            hwp_step_param(core, FL_PARAM_MASTER_GAIN, detents, 0.04f * fine);
        }
        break;
    case FL_HW_PAGE_SYSTEM:
        if (enc_idx == 0u) {
            int32_t p = (int32_t)panel->tuning_preset + (detents > 0 ? 1 : -1);
            if (p < 0) { p = 0; }
            if (p > 6) { p = 6; }
            panel->tuning_preset = (uint32_t)p;
            (void)fl_core_set_tuning_preset(core, (fl_tuning_preset_t)panel->tuning_preset, 69u, 440.0f);
        }
        break;
    default:
        break;
    }
}

void fl_hw_panel_push_encoder(fl_hw_panel_t *panel, fl_core_t *core, fl_seq_t *seq,
                              uint32_t enc_idx)
{
    if (panel == NULL || core == NULL || enc_idx >= FL_HW_ENCODER_COUNT) { return; }
    if (panel->active_page == FL_HW_PAGE_OSC_MACROS) {
        fl_core_set_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + enc_idx), 0.5f);
    } else if (panel->active_page == FL_HW_PAGE_PRESETS && enc_idx == 5u) {
        (void)fl_hw_panel_flip_ab(panel, core);
    } else if (panel->active_page == FL_HW_PAGE_PRESETS && enc_idx == 6u) {
        fl_core_all_notes_off(core);
    } else if (panel->active_page == FL_HW_PAGE_GEN_LAB && enc_idx == 5u && seq != NULL) {
        fl_gen_config_t gcfg;
        fl_gen_config_default(&gcfg, (fl_gen_algo_t)panel->gen_algo);
        (void)fl_gen_generate_track(seq, panel->selected_track, &gcfg);
    }
}

void fl_hw_panel_turn_quad(fl_hw_panel_t *panel, fl_core_t *core, fl_seq_t *seq,
                           uint32_t quad_idx, int32_t detents, int shift_held)
{
    float fine = shift_held ? 0.2f : 1.0f;
    (void)panel;
    if (core == NULL || quad_idx >= FL_HW_QUAD_COUNT || detents == 0) {
        return;
    }
    switch ((fl_hw_quad_id_t)quad_idx) {
    case FL_HW_QUAD_MASTER:
        hwp_step_param(core, FL_PARAM_MASTER_GAIN, detents, 0.04f * fine);
        break;
    case FL_HW_QUAD_BPM: {
        float bpm = fl_core_get_param(core, FL_PARAM_BPM);
        float nxt = hwp_clamp(bpm + (float)detents * (shift_held ? 0.5f : 2.0f), 40.0f, 240.0f);
        fl_core_set_param(core, FL_PARAM_BPM, nxt);
        if (seq != NULL) {
            fl_seq_set_bpm(seq, nxt);
        }
        break;
    }
    case FL_HW_QUAD_CUTOFF: {
        float cut = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
        cut = hwp_clamp(cut * powf(2.0f, (float)detents * 0.25f * fine), 20.0f, 20000.0f);
        fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, cut);
        fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 1.0f);
        break;
    }
    case FL_HW_QUAD_RESO:
        hwp_step_param(core, FL_PARAM_FILTER_RESO, detents, 0.05f * fine);
        break;
    default:
        break;
    }
}

void fl_hw_panel_push_quad(fl_hw_panel_t *panel, fl_core_t *core, fl_seq_t *seq,
                           uint32_t quad_idx)
{
    (void)panel;
    if (core == NULL || quad_idx >= FL_HW_QUAD_COUNT) {
        return;
    }
    switch ((fl_hw_quad_id_t)quad_idx) {
    case FL_HW_QUAD_MASTER:
        fl_core_set_param(core, FL_PARAM_MASTER_GAIN,
                          fl_core_get_param(core, FL_PARAM_MASTER_GAIN) > 0.01f ? 0.0f : 0.5f);
        break;
    case FL_HW_QUAD_BPM:
        fl_core_set_param(core, FL_PARAM_BPM, 120.0f);
        if (seq != NULL) { fl_seq_set_bpm(seq, 120.0f); }
        break;
    case FL_HW_QUAD_CUTOFF:
        fl_core_set_param(core, FL_PARAM_FILTER_ENABLED,
                          fl_core_get_param(core, FL_PARAM_FILTER_ENABLED) >= 0.5f ? 0.0f : 1.0f);
        break;
    case FL_HW_QUAD_RESO:
        fl_core_set_param(core, FL_PARAM_FILTER_RESO, 0.15f);
        break;
    default:
        break;
    }
}

int fl_hw_panel_save_ab(fl_hw_panel_t *panel, const fl_core_t *core, uint8_t slot)
{
    if (panel == NULL || core == NULL) { return 0; }
    if (slot == 0u) {
        panel->slot_a_len = fl_core_save_state(core, panel->slot_a, sizeof(panel->slot_a));
        return panel->slot_a_len > 0u;
    }
    panel->slot_b_len = fl_core_save_state(core, panel->slot_b, sizeof(panel->slot_b));
    return panel->slot_b_len > 0u;
}

int fl_hw_panel_flip_ab(fl_hw_panel_t *panel, fl_core_t *core)
{
    uint8_t target;
    if (panel == NULL || core == NULL) { return 0; }
    target = (panel->active_ab_slot == 0u) ? 1u : 0u;
    if (target == 0u && panel->slot_a_len > 0u) {
        if (fl_core_load_state(core, panel->slot_a, panel->slot_a_len) == FL_TLV_OK) {
            panel->active_ab_slot = 0u;
            return 1;
        }
    } else if (target == 1u && panel->slot_b_len > 0u) {
        if (fl_core_load_state(core, panel->slot_b, panel->slot_b_len) == FL_TLV_OK) {
            panel->active_ab_slot = 1u;
            return 1;
        }
    }
    return 0;
}

void fl_hw_panel_snapshot(const fl_hw_panel_t *panel, const fl_core_t *core,
                          const fl_seq_t *seq, fl_hw_display_state_t *out)
{
    fl_loudness_telemetry_t tel;
    const fl_preset_t *pr;
    uint32_t eid, fx_id, i;
    char tmp[20];

    if (panel == NULL || core == NULL || out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    eid = (uint32_t)hwp_clamp(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f,
                              (float)(FL_ENGINE_REGISTRY_COUNT - 1u));
    fx_id = (uint32_t)hwp_clamp(fl_core_get_param(core, FL_PARAM_FX_TYPE), 0.0f,
                                (float)(FL_FX_TYPE_COUNT - 1u));
    pr = fl_preset_get(panel->active_preset_id);
    fl_core_get_loudness_telemetry(core, &tel);

    out->active_page = panel->active_page;
    out->page_title = k_page_titles[panel->active_page];
    out->engine_id = eid;
    out->engine_name = fl_core_engine_name(core, eid);
    out->engine_family = fl_engine_family_name(eid);
    out->preset_id = panel->active_preset_id;
    out->preset_name = (pr != NULL && pr->name != NULL) ? pr->name : "Init";
    out->active_voices = fl_core_active_voices(core);
    out->active_track = fl_core_get_active_track(core);
    out->track_enabled_mask = 0u;
    for (i = 0u; i < FL_CORE_MAX_TRACKS; ++i) {
        if (fl_core_get_track_enabled(core, i)) {
            out->track_enabled_mask |= (uint8_t)(1u << i);
        }
    }
    out->active_ab_slot = panel->active_ab_slot;
    out->lufs_momentary = tel.momentary_lufs;
    out->true_peak_db = tel.true_peak_db;
    (void)fl_core_read_scope(core, out->scope_l, out->scope_r, FL_HW_SCOPE_POINTS);

    {
        float mg = fl_core_get_param(core, FL_PARAM_MASTER_GAIN);
        float bpm = (seq != NULL) ? fl_seq_get_bpm(seq) : fl_core_get_param(core, FL_PARAM_BPM);
        float cut = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
        float res = fl_core_get_param(core, FL_PARAM_FILTER_RESO);
        (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(mg * 100.0f + 0.5f));
        hwp_fill_slot(&out->quad[FL_HW_QUAD_MASTER], "MASTER", mg, tmp);
        (void)snprintf(tmp, sizeof(tmp), "%d BPM", (int)(bpm + 0.5f));
        hwp_fill_slot(&out->quad[FL_HW_QUAD_BPM], "BPM", (bpm - 40.0f) / 200.0f, tmp);
        (void)snprintf(tmp, sizeof(tmp), "%d Hz", (int)(cut + 0.5f));
        hwp_fill_slot(&out->quad[FL_HW_QUAD_CUTOFF], "CUTOFF", logf(cut / 20.0f) / logf(1000.0f), tmp);
        (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(res * 100.0f + 0.5f));
        hwp_fill_slot(&out->quad[FL_HW_QUAD_RESO], "RESO", res, tmp);
    }

    if (panel->active_page == FL_HW_PAGE_OSC_MACROS) {
        for (i = 0u; i < FL_HW_ENCODER_COUNT; ++i) {
            float v = fl_core_get_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + i));
            (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(v * 100.0f + 0.5f));
            hwp_fill_slot(&out->knobs[i], fl_engine_macro_name(eid, i), v, tmp);
        }
    } else if (panel->active_page == FL_HW_PAGE_ZDF_FILTER) {
        uint32_t zmode = (uint32_t)hwp_clamp(fl_core_get_param(core, FL_PARAM_FILTER_MODE), 0.0f, 8.0f);
        float en = fl_core_get_param(core, FL_PARAM_FILTER_ENABLED);
        float cut = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
        float res = fl_core_get_param(core, FL_PARAM_FILTER_RESO);
        float drv = fl_core_get_param(core, FL_PARAM_FILTER_DRIVE);
        float mrp = fl_core_get_param(core, FL_PARAM_FILTER_MORPH);
        float mg = fl_core_get_param(core, FL_PARAM_MASTER_GAIN);
        hwp_fill_slot(&out->knobs[0], "ZDF Bus", en, en >= 0.5f ? "ON" : "BYPASS");
        hwp_fill_slot(&out->knobs[1], "Mode", (float)zmode / 8.0f, k_zdf_names[zmode]);
        (void)snprintf(tmp, sizeof(tmp), "%d Hz", (int)(cut + 0.5f));
        hwp_fill_slot(&out->knobs[2], "Cutoff", logf(cut / 20.0f) / logf(1000.0f), tmp);
        (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(res * 100.0f + 0.5f));
        hwp_fill_slot(&out->knobs[3], "Reso", res, tmp);
        (void)snprintf(tmp, sizeof(tmp), "%.1fx", (double)drv);
        hwp_fill_slot(&out->knobs[4], "Drive", (drv - 1.0f) / 3.0f, tmp);
        (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(mrp * 100.0f + 0.5f));
        hwp_fill_slot(&out->knobs[5], "Morph", mrp, tmp);
        hwp_fill_slot(&out->knobs[6], "Engine", (float)eid / (float)(FL_ENGINE_REGISTRY_COUNT - 1u), out->engine_name);
        (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(mg * 100.0f + 0.5f));
        hwp_fill_slot(&out->knobs[7], "Master", mg, tmp);
    } else if (panel->active_page == FL_HW_PAGE_FX_RACK) {
        float mix = fl_core_get_param(core, FL_PARAM_FX_MIX);
        uint32_t at = fl_core_get_active_track(core);
        hwp_fill_slot(&out->knobs[0], "FX Type", (float)fx_id / (float)(FL_FX_TYPE_COUNT - 1u),
                      (fx_id < 8u) ? k_fx_names[fx_id] : fl_fx_type_name((fl_fx_type_t)fx_id));
        (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(mix * 100.0f + 0.5f));
        hwp_fill_slot(&out->knobs[1], "Mix", mix, tmp);
        for (i = 0u; i < 3u; ++i) {
            float pv = fl_core_get_param(core, (fl_param_id_t)(FL_PARAM_FX_P0 + i));
            (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(pv * 100.0f + 0.5f));
            hwp_fill_slot(&out->knobs[2u + i], fl_fx_param_name(fx_id, i), pv, tmp);
        }
        for (i = 0u; i < 3u; ++i) {
            float sv = fl_core_get_track_send(core, at, i);
            char sl[8];
            (void)snprintf(sl, sizeof(sl), "Send %u", i + 1u);
            (void)snprintf(tmp, sizeof(tmp), "%d%%", (int)(sv * 100.0f + 0.5f));
            hwp_fill_slot(&out->knobs[5u + i], sl, sv, tmp);
        }
    } else {
        float bpm = (seq != NULL) ? fl_seq_get_bpm(seq) : 120.0f;
        for (i = 0u; i < FL_HW_ENCODER_COUNT; ++i) {
            (void)snprintf(tmp, sizeof(tmp), "E%u", i + 1u);
            hwp_fill_slot(&out->knobs[i], k_page_titles[panel->active_page],
                          (i == 1u && seq != NULL) ? (bpm - 40.0f) / 260.0f : 0.5f, tmp);
        }
    }
}
