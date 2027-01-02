/* SPDX-License-Identifier: Apache-2.0 */
#ifndef FL_V2_PRESETS_INTERNAL_H
#define FL_V2_PRESETS_INTERNAL_H

#include "fl_v2/fl_presets.h"

extern const fl_preset_t k_fl_presets_bank_a[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_b[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_c[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_d[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_e[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_f[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_g[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_h[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_i[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_j[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_k[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_l[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_m[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_n[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_o[FL_TIDAL_DS_PRESET_COUNT];
extern const fl_preset_t k_fl_presets_bank_p[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_q[FL_PRESET_BANK_SIZE];
extern const fl_preset_t k_fl_presets_bank_r[80u];
extern const fl_preset_t k_fl_presets_bank_s[80u];
extern const fl_preset_t k_fl_presets_bank_t[100u];
extern const fl_preset_t k_fl_presets_bank_u[FL_PRESET_MIT_HG_COUNT];
extern const fl_preset_t k_fl_presets_bank_v[150u];
extern const fl_preset_t k_fl_presets_bank_w[150u];
extern const fl_preset_t k_fl_presets_bank_x[150u];
extern const fl_preset_t k_fl_presets_bank_y[150u];
extern const fl_preset_t k_fl_presets_bank_z[150u];
extern const fl_preset_t k_fl_presets_bank_z2[110u];
extern const fl_preset_t k_fl_presets_bank_v27[FL_PRESET_V27_COUNT];

typedef struct fl_tidal_ds_preset_cfg {
    uint8_t scene_mode;
    uint8_t osc1_type;
    uint8_t osc2_type;
    uint8_t osc3_type;
    uint8_t flt_route;
    uint8_t flt1_type;
    uint8_t flt2_type;
    uint8_t ws_type;
    float   cross_mod;
} fl_tidal_ds_preset_cfg_t;

extern const fl_tidal_ds_preset_cfg_t k_fl_tidal_ds_preset_cfg[FL_TIDAL_DS_PRESET_COUNT];

#endif /* FL_V2_PRESETS_INTERNAL_H */
