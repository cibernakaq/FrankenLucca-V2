/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Context-aware 8-encoder parameter mapping & handlers across all 11 Groups x 52 Pages. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

static fl_param_id_t knob_param_for_ctx(const fl_ui_t *ui, uint32_t idx)
{
    uint32_t sub = ui->subpage[ui->active_group];
    uint32_t i = idx & 7u;
    switch (ui->active_group) {
    case FL_UI_GRP_FLT: {
        static const fl_param_id_t k_f0[8] = {
            FL_PARAM_FILTER_CUTOFF, FL_PARAM_FILTER_RESO, FL_PARAM_FILTER_DRIVE, FL_PARAM_FILTER_MORPH,
            FL_PARAM_FILTER_MODE, FL_PARAM_FILTER2_CUTOFF, FL_PARAM_FILTER2_RESO, FL_PARAM_DS_CROSS_MOD
        };
        static const fl_param_id_t k_f1[8] = {
            FL_PARAM_FILTER2_CUTOFF, FL_PARAM_FILTER2_RESO, FL_PARAM_FILTER2_DRIVE, FL_PARAM_FILTER2_MODE,
            FL_PARAM_FILTER_ROUTING, FL_PARAM_FILTER_CUTOFF, FL_PARAM_FILTER_RESO, FL_PARAM_FILTER_ENABLED
        };
        return (sub == 1u) ? k_f1[i] : k_f0[i];
    }
    case FL_UI_GRP_ENV: {
        static const fl_param_id_t k_e[8] = {
            FL_PARAM_ENV_DELAY_MS, FL_PARAM_ENV_ATTACK_MS, FL_PARAM_ENV_DECAY_MS, FL_PARAM_ENV_SUSTAIN,
            FL_PARAM_ENV_RELEASE_MS, FL_PARAM_PORTAMENTO_MS, FL_PARAM_FILTER_MORPH, FL_PARAM_VOICE_FLAVOUR
        };
        return k_e[i];
    }
    case FL_UI_GRP_LFO: {
        static const fl_param_id_t k_l[8] = {
            FL_PARAM_LFO1_RATE_HZ, FL_PARAM_LFO2_RATE_HZ, FL_PARAM_PORTAMENTO_MS, FL_PARAM_VOICE_FLAVOUR,
            FL_PARAM_MACRO_0, FL_PARAM_MACRO_1, FL_PARAM_FILTER_CUTOFF, FL_PARAM_FILTER_RESO
        };
        return k_l[i];
    }
    case FL_UI_GRP_FX: {
        fl_param_id_t base = (ui->fx_slot_sel == 1u) ? FL_PARAM_FX2_TYPE :
                             ((ui->fx_slot_sel == 2u) ? FL_PARAM_FX3_TYPE : FL_PARAM_FX_TYPE);
        switch (i) {
        case 0u: return base;
        case 1u: return (fl_param_id_t)((uint32_t)base + 1u);
        case 2u: return (fl_param_id_t)((uint32_t)base + 2u);
        case 3u: return (fl_param_id_t)((uint32_t)base + 3u);
        case 4u: return (fl_param_id_t)((uint32_t)base + 4u);
        case 5u: return FL_PARAM_PRESET_FX_MODE;
        case 6u: return FL_PARAM_MASTER_LIMITER;
        default: return FL_PARAM_MASTER_GAIN;
        }
    }
    case FL_UI_GRP_EDIT:
        if (sub == 2u) {
            static const fl_param_id_t k_du[8] = {
                FL_PARAM_ENGINE_ID, FL_PARAM_ENGINE_B_ID, FL_PARAM_ENGINE_MORPH, FL_PARAM_VOICE_FLAVOUR,
                FL_PARAM_MACRO_0, FL_PARAM_MACRO_1, FL_PARAM_OSC_DETUNE_CENTS, FL_PARAM_OSC_PULSE_WIDTH
            };
            return k_du[i];
        }
        if (sub == 3u) {
            static const fl_param_id_t k_vo[8] = {
                FL_PARAM_PORTAMENTO_MS, FL_PARAM_VOICE_FLAVOUR, FL_PARAM_OSC_DETUNE_CENTS, FL_PARAM_OSC_PULSE_WIDTH,
                FL_PARAM_ENV_ATTACK_MS, FL_PARAM_ENV_RELEASE_MS, FL_PARAM_ENV_SMOOTH_MS, FL_PARAM_MPE_PITCH_RANGE
            };
            return k_vo[i];
        }
        break;
    case FL_UI_GRP_HOME:
        if (sub == 4u) {
            static const fl_param_id_t k_ck[8] = {
                FL_PARAM_BPM, FL_PARAM_MASTER_GAIN, FL_PARAM_FILTER_CUTOFF, FL_PARAM_FILTER_RESO,
                FL_PARAM_FX_MIX, FL_PARAM_VOICE_FLAVOUR, FL_PARAM_ENV_RELEASE_MS, FL_PARAM_MASTER_LIMITER
            };
            return k_ck[i];
        }
        break;
    default:
        break;
    }
    return (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + i);
}

static void fmt_param(fl_param_id_t pid, float val, float norm, char *out, size_t cap)
{
    if (pid == FL_PARAM_FILTER_CUTOFF || pid == FL_PARAM_FILTER2_CUTOFF) {
        if (val >= 1000.0f) { (void)snprintf(out, cap, "%.1fkHz", (double)(val * 0.001f)); }
        else { (void)snprintf(out, cap, "%.0fHz", (double)val); }
    } else if (pid == FL_PARAM_ENV_DELAY_MS || pid == FL_PARAM_ENV_ATTACK_MS ||
               pid == FL_PARAM_ENV_DECAY_MS || pid == FL_PARAM_ENV_RELEASE_MS ||
               pid == FL_PARAM_PORTAMENTO_MS) {
        (void)snprintf(out, cap, "%.0fms", (double)val);
    } else if (pid == FL_PARAM_LFO1_RATE_HZ || pid == FL_PARAM_LFO2_RATE_HZ) {
        (void)snprintf(out, cap, "%.2fHz", (double)val);
    } else if (pid == FL_PARAM_BPM) {
        (void)snprintf(out, cap, "%.0fBPM", (double)val);
    } else {
        (void)snprintf(out, cap, "%d%%", (int)(norm * 100.0f + 0.5f));
    }
}

void fl_ui_get_knob_info(const fl_ui_t *ui, const fl_core_t *core, uint32_t idx,
                         char *out_lbl, size_t lbl_cap,
                         char *out_val, size_t val_cap,
                         float *out_norm01, float *out_mod_off)
{
    uint32_t i = idx & 7u;
    uint32_t at = fl_core_get_active_track(core);
    uint32_t ecnt = fl_core_engine_count(core);
    uint32_t eid = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f,
                                           (float)(ecnt > 0u ? ecnt - 1u : 0u));
    float mods[FL_MOD_DST_COUNT];
    fl_param_id_t pid = knob_param_for_ctx(ui, i);
    const fl_param_desc_t *d = fl_param_get_desc(pid);
    float val = fl_core_get_param(core, pid);
    float norm = fl_param_to_normalized(pid, val);

    fl_core_get_mod_telemetry(core, at, mods);
    *out_mod_off = 0.0f;

    if (fl_ui_v28_knob_info(ui, core, i, out_lbl, lbl_cap, out_val, val_cap, out_norm01, out_mod_off)) {
        return;
    }

    /* Special live readouts for Draw-EQ 16B (bands 1..8 / 9..16 bank) & Save Mutate */
    if (ui->active_group == FL_UI_GRP_FLT && ui->subpage[FL_UI_GRP_FLT] == 3u) {
        uint32_t band = (ui->eq_enc_bank ? 8u : 0u) + i;
        float gdb = fl_core_get_draweq_band(core, at, band);
        (void)snprintf(out_lbl, lbl_cap, "EQ B%u", band + 1u);
        (void)snprintf(out_val, val_cap, "%+.1fdB", (double)gdb);
        *out_norm01 = fl_ui_clampf((gdb + 12.0f) / 24.0f, 0.0f, 1.0f);
        return;
    }
    if (ui->active_group == FL_UI_GRP_SAVE && ui->subpage[FL_UI_GRP_SAVE] == 4u && i == 0u) {
        fl_mutate_config_t mc;
        fl_core_get_mutate_config(core, &mc);
        (void)snprintf(out_lbl, lbl_cap, "INTENS");
        (void)snprintf(out_val, val_cap, "%d%%", (int)(mc.intensity * 100.0f + 0.5f));
        *out_norm01 = fl_ui_clampf(mc.intensity, 0.0f, 1.0f);
        return;
    }

    if (pid >= FL_PARAM_MACRO_0 && pid <= FL_PARAM_MACRO_7) {
        uint32_t m = (uint32_t)(pid - FL_PARAM_MACRO_0);
        (void)snprintf(out_lbl, lbl_cap, "%s", fl_engine_macro_name(eid, m));
        if (m < 4u) { *out_mod_off = mods[FL_MOD_DST_MACRO_0 + m] * 0.5f; }
    } else {
        (void)snprintf(out_lbl, lbl_cap, "%s", d ? d->name : "CTRL");
        if (pid == FL_PARAM_FILTER_CUTOFF) { *out_mod_off = mods[FL_MOD_DST_FILTER_CUTOFF]; }
        else if (pid == FL_PARAM_FILTER_RESO) { *out_mod_off = mods[FL_MOD_DST_FILTER_RESO]; }
    }
    fmt_param(pid, val, norm, out_val, val_cap);
    *out_norm01 = fl_ui_clampf(norm, 0.0f, 1.0f);
    *out_mod_off = fl_ui_clampf(*out_mod_off, -1.0f, 1.0f);
}

void fl_ui_knob_drag(fl_ui_t *ui, fl_core_t *core, uint32_t idx, float norm01)
{
    uint32_t at = fl_core_get_active_track(core);
    float n = fl_ui_clampf(norm01, 0.0f, 1.0f);
    if (fl_ui_v28_knob_set(ui, core, NULL, idx & 7u, n)) { return; }
    if (ui->active_group == FL_UI_GRP_FLT && ui->subpage[FL_UI_GRP_FLT] == 3u) {
        uint32_t band = (ui->eq_enc_bank ? 8u : 0u) + (idx & 7u);
        fl_core_set_draweq_band(core, at, band, n * 24.0f - 12.0f);
        return;
    }
    if (ui->active_group == FL_UI_GRP_SAVE && ui->subpage[FL_UI_GRP_SAVE] == 4u && (idx & 7u) == 0u) {
        fl_mutate_config_t mc;
        fl_core_get_mutate_config(core, &mc);
        mc.intensity = fl_ui_clampf(n, 0.05f, 1.0f);
        fl_core_set_mutate_config(core, &mc);
        return;
    }
    {
        fl_param_id_t pid = knob_param_for_ctx(ui, idx & 7u);
        fl_core_set_param(core, pid, fl_param_from_normalized(pid, n));
    }
}

void fl_ui_encoder_apply(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                         uint32_t enc_idx, int32_t detents, int fine_mode)
{
    float fine = fine_mode ? 0.2f : 1.0f;
    if (ui == NULL || core == NULL || detents == 0) { return; }
    if (enc_idx < 8u && ui->active_group == FL_UI_GRP_ARP && ui->subpage[FL_UI_GRP_ARP] == 0u) {
        if (fl_ui_arp_handle_encoder(core, enc_idx, detents, fine_mode)) { return; }
    }
    if (enc_idx < 8u && ui->active_group == FL_UI_GRP_SEQ && ui->subpage[FL_UI_GRP_SEQ] == 11u) {
        if (fl_ui_livegen_handle_encoder(ui, core, seq, enc_idx, detents, fine_mode)) { return; }
    }
    if (enc_idx < 8u) {
        char dummy_l[24], dummy_v[24];
        float cur_n = 0.0f, cur_m = 0.0f;
        uint32_t at = fl_core_get_active_track(core);
        if (fl_ui_v28_knob_info(ui, core, enc_idx, dummy_l, sizeof(dummy_l),
                                dummy_v, sizeof(dummy_v), &cur_n, &cur_m)) {
            float nn = fl_ui_clampf(cur_n + (float)detents * 0.05f * fine, 0.0f, 1.0f);
            if (fl_ui_v28_knob_set(ui, core, seq, enc_idx, nn)) { return; }
        }
        if (ui->active_group == FL_UI_GRP_FLT && ui->subpage[FL_UI_GRP_FLT] == 3u) {
            uint32_t band = (ui->eq_enc_bank ? 8u : 0u) + enc_idx;
            float g = fl_core_get_draweq_band(core, at, band) + (float)detents * 1.0f * fine;
            fl_core_set_draweq_band(core, at, band, g);
            return;
        }
        if (ui->active_group == FL_UI_GRP_SAVE && ui->subpage[FL_UI_GRP_SAVE] == 4u && enc_idx == 0u) {
            fl_mutate_config_t mc;
            fl_core_get_mutate_config(core, &mc);
            mc.intensity = fl_ui_clampf(mc.intensity + (float)detents * 0.05f * fine, 0.05f, 1.0f);
            fl_core_set_mutate_config(core, &mc);
            return;
        }
        {
            fl_param_id_t pid = knob_param_for_ctx(ui, enc_idx);
            float n = fl_param_to_normalized(pid, fl_core_get_param(core, pid));
            n = fl_ui_clampf(n + (float)detents * 0.04f * fine, 0.0f, 1.0f);
            fl_core_set_param(core, pid, fl_param_from_normalized(pid, n));
        }
    } else if (enc_idx < 12u) {
        uint32_t q = enc_idx - 8u;
        if (q == 0u) {
            fl_core_set_param(core, FL_PARAM_MASTER_GAIN,
                fl_ui_clampf(fl_core_get_param(core, FL_PARAM_MASTER_GAIN) + (float)detents * 0.04f * fine, 0.0f, 1.0f));
        } else if (q == 1u) {
            float bpm = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_BPM) + (float)detents * (fine_mode ? 0.5f : 2.0f), 40.0f, 240.0f);
            fl_core_set_param(core, FL_PARAM_BPM, bpm);
            if (seq != NULL) { fl_seq_set_bpm(seq, bpm); }
        } else if (q == 2u) {
            float cut = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF) * powf(2.0f, (float)detents * 0.25f * fine), 20.0f, 20000.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 1.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, cut);
        } else {
            fl_core_set_param(core, FL_PARAM_FILTER_RESO,
                fl_ui_clampf(fl_core_get_param(core, FL_PARAM_FILTER_RESO) + (float)detents * 0.05f * fine, 0.0f, 1.0f));
        }
    }
}
