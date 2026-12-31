/* SPDX-License-Identifier: Apache-2.0 */
/* Dedicated hardware SBC control surface (8 rotary encoders + soft pages + A/B TLV). */

#ifndef FL_HW_PANEL_H
#define FL_HW_PANEL_H

#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_HW_ENCODER_COUNT  8u
#define FL_HW_QUAD_COUNT     4u
#define FL_HW_TOTAL_ENCODERS 12u
#define FL_HW_SCOPE_POINTS   128u
#define FL_HW_TLV_MAX        4096u

typedef enum fl_hw_quad_id {
    FL_HW_QUAD_MASTER = 0,
    FL_HW_QUAD_BPM    = 1,
    FL_HW_QUAD_CUTOFF = 2,
    FL_HW_QUAD_RESO   = 3
} fl_hw_quad_id_t;

typedef enum fl_hw_page {
    FL_HW_PAGE_OSC_MACROS = 0,
    FL_HW_PAGE_ZDF_FILTER = 1,
    FL_HW_PAGE_ENV_MOD    = 2,
    FL_HW_PAGE_FX_RACK    = 3,
    FL_HW_PAGE_SEQUENCER  = 4,
    FL_HW_PAGE_GEN_LAB    = 5,
    FL_HW_PAGE_PRESETS    = 6,
    FL_HW_PAGE_SYSTEM     = 7,
    FL_HW_PAGE_COUNT
} fl_hw_page_t;

typedef struct fl_hw_knob_slot {
    char  label[16];
    char  value_text[20];
    float norm_01;
} fl_hw_knob_slot_t;

typedef struct fl_hw_display_state {
    fl_hw_page_t      active_page;
    const char       *page_title;
    const char       *engine_name;
    const char       *engine_family;
    const char       *preset_name;
    uint32_t          engine_id;
    uint32_t          preset_id;
    uint32_t          active_voices;
    uint32_t          active_track;
    uint8_t           track_enabled_mask;
    uint8_t           active_ab_slot; /* 0 = A, 1 = B */
    float             lufs_momentary;
    float             true_peak_db;
    fl_hw_knob_slot_t knobs[FL_HW_ENCODER_COUNT];
    fl_hw_knob_slot_t quad[FL_HW_QUAD_COUNT];
    float             scope_l[FL_HW_SCOPE_POINTS];
    float             scope_r[FL_HW_SCOPE_POINTS];
} fl_hw_display_state_t;

typedef struct fl_hw_panel {
    fl_hw_page_t active_page;
    uint32_t     active_preset_id;
    uint32_t     selected_track;
    uint32_t     gen_algo;
    uint32_t     tuning_preset;
    uint8_t      active_ab_slot;
    uint8_t      slot_a[FL_HW_TLV_MAX];
    size_t       slot_a_len;
    uint8_t      slot_b[FL_HW_TLV_MAX];
    size_t       slot_b_len;
} fl_hw_panel_t;

void fl_hw_panel_init(fl_hw_panel_t *panel);
void fl_hw_panel_set_page(fl_hw_panel_t *panel, fl_hw_page_t page);
void fl_hw_panel_turn_encoder(fl_hw_panel_t *panel, fl_core_t *core, fl_seq_t *seq,
                              uint32_t enc_idx, int32_t detents, int shift_held);
void fl_hw_panel_push_encoder(fl_hw_panel_t *panel, fl_core_t *core, fl_seq_t *seq,
                              uint32_t enc_idx);
void fl_hw_panel_turn_quad(fl_hw_panel_t *panel, fl_core_t *core, fl_seq_t *seq,
                           uint32_t quad_idx, int32_t detents, int shift_held);
void fl_hw_panel_push_quad(fl_hw_panel_t *panel, fl_core_t *core, fl_seq_t *seq,
                           uint32_t quad_idx);
int  fl_hw_panel_save_ab(fl_hw_panel_t *panel, const fl_core_t *core, uint8_t slot);
int  fl_hw_panel_flip_ab(fl_hw_panel_t *panel, fl_core_t *core);
void fl_hw_panel_snapshot(const fl_hw_panel_t *panel, const fl_core_t *core,
                          const fl_seq_t *seq, fl_hw_display_state_t *out);

#ifdef __cplusplus
}
#endif

#endif /* FL_HW_PANEL_H */
