/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room internal state & composition engine for fl_macro_arranger (WORK/FORM). */

#ifndef FL_MACRO_ARRANGER_INTERNAL_H
#define FL_MACRO_ARRANGER_INTERNAL_H

#include "fl_v2/fl_macro_arranger.h"

typedef struct fl_arr_note_cell {
    uint8_t active;
    uint8_t note;
    uint8_t vel;
    uint8_t gate_pct;
} fl_arr_note_cell_t;

typedef struct fl_arr_compiled_sec {
    uint8_t            chord_count;
    fl_triad_t         chords[FL_ARR_MAX_CHORDS];
    uint8_t            chord_funcs[FL_ARR_MAX_CHORDS];
    fl_arr_note_cell_t cells[FL_SEQ_MAX_TRACKS][FL_ARR_STEPS_PER_SEC];
    uint8_t            step_count; /* steps per bar (usually 16, scaled by time_num/den) */
} fl_arr_compiled_sec_t;

typedef struct fl_arr_pending_off {
    uint64_t off_sample;
    uint8_t  channel;
    uint8_t  note;
    uint8_t  active;
    uint8_t  rsv;
} fl_arr_pending_off_t;

#define FL_ARR_PENDING_OFFS 64u

struct fl_macro_arranger {
    double                sample_rate;
    uint32_t              seed;
    uint8_t               section_count;
    uint8_t               playing;
    uint8_t               auto_fill_active;
    uint8_t               composed;
    fl_arr_form_preset_t  form_preset;
    fl_arr_section_t      sections[FL_ARR_MAX_SECTIONS];
    fl_arr_compiled_sec_t compiled[FL_ARR_MAX_SECTIONS];

    /* RT streaming state (zero heap, zero locks) */
    uint32_t              cur_section;
    uint32_t              cur_bar_in_sec;
    uint32_t              cur_step_in_bar;
    uint32_t              total_bar_pos;
    double                step_accum_samples;
    uint64_t              sample_pos;
    float                 cur_bpm;
    float                 cur_tension;
    fl_arr_pending_off_t  pending_offs[FL_ARR_PENDING_OFFS];
};

#endif /* FL_MACRO_ARRANGER_INTERNAL_H */
