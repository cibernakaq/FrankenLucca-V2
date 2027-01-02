/* SPDX-License-Identifier: Apache-2.0 */
/* Factory preset lookup, application & TLV export (zero mutable globals). */

#include "fl_presets_internal.h"
#include "fl_v2/fl_engines.h"

#include <stddef.h>
#include <string.h>

static const char *const k_category_names[FL_CAT_COUNT] = {
    "Bass",
    "Lead",
    "Pad",
    "Keys",
    "Pluck",
    "Percussion",
    "Vocal/Organic",
    "FX/Texture"
};

uint32_t fl_preset_count(void)
{
    return FL_PRESET_COUNT;
}

const fl_preset_t *fl_preset_get(uint32_t index)
{
    if (index >= FL_PRESET_COUNT) {
        return NULL;
    }
    if (index < FL_PRESET_BANK_SIZE) {
        return &k_fl_presets_bank_a[index];
    }
    if (index < FL_PRESET_BANK_SIZE * 2u) {
        return &k_fl_presets_bank_b[index - FL_PRESET_BANK_SIZE];
    }
    if (index < FL_PRESET_BANK_SIZE * 3u) {
        return &k_fl_presets_bank_c[index - FL_PRESET_BANK_SIZE * 2u];
    }
    if (index < FL_PRESET_BANK_SIZE * 4u) {
        return &k_fl_presets_bank_d[index - FL_PRESET_BANK_SIZE * 3u];
    }
    if (index < FL_PRESET_BANK_SIZE * 5u) {
        return &k_fl_presets_bank_e[index - FL_PRESET_BANK_SIZE * 4u];
    }
    if (index < FL_PRESET_BANK_SIZE * 6u) {
        return &k_fl_presets_bank_f[index - FL_PRESET_BANK_SIZE * 5u];
    }
    if (index < FL_PRESET_BANK_SIZE * 7u) {
        return &k_fl_presets_bank_g[index - FL_PRESET_BANK_SIZE * 6u];
    }
    if (index < FL_PRESET_BANK_SIZE * 8u) {
        return &k_fl_presets_bank_h[index - FL_PRESET_BANK_SIZE * 7u];
    }
    if (index < FL_PRESET_BANK_SIZE * 9u) {
        return &k_fl_presets_bank_i[index - FL_PRESET_BANK_SIZE * 8u];
    }
    if (index < FL_PRESET_BANK_SIZE * 10u) {
        return &k_fl_presets_bank_j[index - FL_PRESET_BANK_SIZE * 9u];
    }
    if (index < FL_PRESET_BANK_SIZE * 11u) {
        return &k_fl_presets_bank_k[index - FL_PRESET_BANK_SIZE * 10u];
    }
    if (index < FL_PRESET_BANK_SIZE * 12u) {
        return &k_fl_presets_bank_l[index - FL_PRESET_BANK_SIZE * 11u];
    }
    if (index < FL_PRESET_BANK_SIZE * 13u) {
        return &k_fl_presets_bank_m[index - FL_PRESET_BANK_SIZE * 12u];
    }
    if (index < FL_PRESET_BANK_SIZE * 14u) {
        return &k_fl_presets_bank_n[index - FL_PRESET_BANK_SIZE * 13u];
    }
    if (index < FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT) {
        return &k_fl_presets_bank_o[index - FL_PRESET_BASE_COUNT];
    }
    if (index < FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE) {
        return &k_fl_presets_bank_p[index - (FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT)];
    }
    if (index < FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE * 2u) {
        return &k_fl_presets_bank_q[index - (FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE)];
    }
    if (index < FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE * 3u) {
        return &k_fl_presets_bank_r[index - (FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE * 2u)];
    }
    if (index < FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE * 4u) {
        return &k_fl_presets_bank_s[index - (FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE * 3u)];
    }
    if (index < FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE * 4u + FL_PRESET_H4_COUNT) {
        return &k_fl_presets_bank_t[index - (FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_BANK_SIZE * 4u)];
    }
    {
        const uint32_t v24_base = FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT +
                                  FL_PRESET_BANK_SIZE * 4u + FL_PRESET_H4_COUNT +
                                  FL_PRESET_MIT_HG_COUNT;
        if (index < v24_base) {
            return &k_fl_presets_bank_u[index - (v24_base - FL_PRESET_MIT_HG_COUNT)];
        }
        index -= v24_base;
        if (index < 150u) { return &k_fl_presets_bank_v[index]; }
        if (index < 300u) { return &k_fl_presets_bank_w[index - 150u]; }
        if (index < 450u) { return &k_fl_presets_bank_x[index - 300u]; }
        if (index < 600u) { return &k_fl_presets_bank_y[index - 450u]; }
        if (index < 750u) { return &k_fl_presets_bank_z[index - 600u]; }
        if (index < FL_PRESET_V24_COUNT) { return &k_fl_presets_bank_z2[index - 750u]; }
        return &k_fl_presets_bank_v27[index - FL_PRESET_V24_COUNT];
    }
}

const fl_preset_t *fl_preset_find_by_name(const char *name)
{
    uint32_t i;
    if (name == NULL) {
        return NULL;
    }
    for (i = 0u; i < FL_PRESET_COUNT; ++i) {
        const fl_preset_t *p = fl_preset_get(i);
        if (p != NULL && p->name != NULL && strcmp(p->name, name) == 0) {
            return p;
        }
    }
    return NULL;
}

const char *fl_preset_category_name(fl_preset_category_t cat)
{
    if ((int)cat < 0 || cat >= FL_CAT_COUNT) {
        return "Unknown";
    }
    return k_category_names[cat];
}

int fl_preset_apply(fl_core_t *core, uint32_t index)
{
    const fl_preset_t *p = fl_preset_get(index);
    uint32_t m;

    if (core == NULL || p == NULL) {
        return 0;
    }
    fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)p->engine_id);
    {
        /* Decoupled per-preset BS.1770-4 trim: NEVER overwrites user MASTER_GAIN (66%). */
        uint32_t trk_idx = fl_core_get_active_track(core);
        fl_core_set_track_preset_trim(core, trk_idx, p->master_gain / 0.5f);
    }
    fl_core_set_param(core, FL_PARAM_OSC_WAVEFORM, (float)p->osc_wave);
    fl_core_set_param(core, FL_PARAM_OSC_PULSE_WIDTH, p->osc_pw);
    fl_core_set_param(core, FL_PARAM_OSC_DETUNE_CENTS, p->osc_detune);
    fl_core_set_param(core, FL_PARAM_ENV_DELAY_MS, 0.0f);
    fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, p->env_attack_ms);
    fl_core_set_param(core, FL_PARAM_ENV_DECAY_MS, p->env_decay_ms);
    fl_core_set_param(core, FL_PARAM_ENV_SUSTAIN, p->env_sustain);
    fl_core_set_param(core, FL_PARAM_ENV_RELEASE_MS, p->env_release_ms);
    fl_core_set_param(core, FL_PARAM_LFO1_RATE_HZ, p->lfo1_rate_hz);
    fl_core_set_param(core, FL_PARAM_FX_TYPE, (float)p->fx_type);
    fl_core_set_param(core, FL_PARAM_FX_MIX, p->fx_mix);
    fl_core_set_param(core, FL_PARAM_FX_P0, p->fx_p0);
    fl_core_set_param(core, FL_PARAM_FX_P1, p->fx_p1);
    fl_core_set_param(core, FL_PARAM_FX_P2, p->fx_p2);
    fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 0.0f);

    if (p->engine_id == (uint8_t)FL_ENGINE_TIDAL_DS && index >= FL_PRESET_BASE_COUNT) {
        uint32_t ti = index - FL_PRESET_BASE_COUNT;
        if (ti >= FL_TIDAL_DS_PRESET_COUNT && index >= (FL_PRESET_COUNT - FL_PRESET_V27_COUNT)) {
            ti = (index - (FL_PRESET_COUNT - FL_PRESET_V27_COUNT)) % FL_TIDAL_DS_PRESET_COUNT;
        }
        if (ti < FL_TIDAL_DS_PRESET_COUNT) {
            const fl_tidal_ds_preset_cfg_t *dc = &k_fl_tidal_ds_preset_cfg[ti];
            fl_core_set_param(core, FL_PARAM_DS_SCENE_MODE, (float)dc->scene_mode);
            fl_core_set_param(core, FL_PARAM_DS_OSC1_TYPE, (float)dc->osc1_type);
            fl_core_set_param(core, FL_PARAM_DS_OSC2_TYPE, (float)dc->osc2_type);
            fl_core_set_param(core, FL_PARAM_DS_OSC3_TYPE, (float)dc->osc3_type);
            fl_core_set_param(core, FL_PARAM_DS_FLT_ROUTE, (float)dc->flt_route);
            fl_core_set_param(core, FL_PARAM_DS_FLT1_TYPE, (float)dc->flt1_type);
            fl_core_set_param(core, FL_PARAM_DS_FLT2_TYPE, (float)dc->flt2_type);
            fl_core_set_param(core, FL_PARAM_DS_WS_TYPE, (float)dc->ws_type);
            fl_core_set_param(core, FL_PARAM_DS_CROSS_MOD, dc->cross_mod);
        }
    }

    for (m = 0u; m < 8u; ++m) {
        fl_core_set_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + m), p->macro[m]);
    }
    if (p->smat_pitch_amt != 0.0f) {
        (void)fl_core_set_smat_slot(core, 0u, FL_MOD_SRC_LFO1, FL_MOD_DST_PITCH_SEMITONES,
                                    FL_MOD_SRC_NONE, p->smat_pitch_amt);
    } else {
        (void)fl_core_set_smat_slot(core, 0u, FL_MOD_SRC_NONE, FL_MOD_DST_NONE,
                                    FL_MOD_SRC_NONE, 0.0f);
    }
    {
        uint32_t at = fl_core_get_active_track(core);
        fl_core_set_track_preset_id(core, at, index);
        fl_core_track_capture_baseline(core, at);
    }
    return 1;
}

size_t fl_preset_export_tlv(uint32_t index, double sample_rate, uint8_t *buf, size_t capacity)
{
    fl_core_config_t cfg;
    fl_core_t *tmp;
    size_t len = 0u;

    if (index >= FL_PRESET_COUNT) {
        return 0u;
    }
    cfg = fl_core_default_config(sample_rate > 0.0 ? sample_rate : 48000.0, 256u);
    fl_engines_attach_config(&cfg);
    tmp = fl_core_create(&cfg);
    if (tmp == NULL) {
        return 0u;
    }
    if (fl_preset_apply(tmp, index)) {
        len = fl_core_save_state(tmp, buf, capacity);
    }
    fl_core_destroy(tmp);
    return len;
}
