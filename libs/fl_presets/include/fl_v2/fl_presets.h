/* SPDX-License-Identifier: Apache-2.0 */
/* Immutable .rodata factory preset bank (2,597 presets across 79 engines). */
#ifndef FL_V2_PRESETS_H
#define FL_V2_PRESETS_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_PRESET_BASE_COUNT     1120u
#define FL_TIDAL_DS_PRESET_COUNT 64u
#define FL_PRESET_W5_COUNT       220u
#define FL_PRESET_W6_COUNT       20u
#define FL_PRESET_G1_COUNT       80u
#define FL_PRESET_H4_COUNT       100u
#define FL_PRESET_MIT_HG_COUNT   37u
#define FL_PRESET_V24_COUNT      860u
#define FL_PRESET_V27_COUNT      96u
#define FL_PRESET_COUNT          (FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + FL_PRESET_W5_COUNT + FL_PRESET_W6_COUNT + FL_PRESET_G1_COUNT + FL_PRESET_H4_COUNT + FL_PRESET_MIT_HG_COUNT + FL_PRESET_V24_COUNT + FL_PRESET_V27_COUNT)
#define FL_PRESETS_PER_ENGINE    20u
#define FL_PRESET_BANK_SIZE      80u

typedef enum fl_preset_category {
    FL_CAT_BASS  = 0,
    FL_CAT_LEAD  = 1,
    FL_CAT_PAD   = 2,
    FL_CAT_KEYS  = 3,
    FL_CAT_PLUCK = 4,
    FL_CAT_PERC  = 5,
    FL_CAT_VOCAL = 6,
    FL_CAT_FX    = 7,
    FL_CAT_COUNT = 8
} fl_preset_category_t;

typedef struct fl_preset {
    uint16_t    id;
    uint8_t     engine_id;      /* 0..68 */
    uint8_t     category;       /* fl_preset_category_t */
    uint8_t     fx_type;        /* fl_fx_type_t (0..7) */
    uint8_t     osc_wave;       /* 0..2 */
    const char *name;           /* unique factory preset name */
    float       master_gain;    /* BS.1770-4 calibrated [0.25..0.75] */
    float       osc_pw;         /* [0.10..0.90] */
    float       osc_detune;     /* cents [-40..40] */
    float       env_attack_ms;  /* [1..70] */
    float       env_decay_ms;   /* [120..1200] */
    float       env_sustain;    /* [0.35..1.0] */
    float       env_release_ms; /* [60..600] */
    float       lfo1_rate_hz;   /* [0.2..8.0] */
    float       smat_pitch_amt; /* [-0.08..0.08] */
    float       macro[8];       /* [0..1] */
    float       fx_mix;         /* [0..0.65] */
    float       fx_p0;
    float       fx_p1;
    float       fx_p2;
} fl_preset_t;

/** Return item count reported by `fl_preset_count`. [Thread-safe] */
uint32_t            fl_preset_count(void);
const fl_preset_t  *fl_preset_get(uint32_t index);
const fl_preset_t  *fl_preset_find_by_name(const char *name);
/** Return static display name string from `fl_preset_category_name`. [Thread-safe] */
const char         *fl_preset_category_name(fl_preset_category_t cat);
int                 fl_preset_apply(fl_core_t *core, uint32_t index);
size_t              fl_preset_export_tlv(uint32_t index, double sample_rate,
                                         uint8_t *buf, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_PRESETS_H */
