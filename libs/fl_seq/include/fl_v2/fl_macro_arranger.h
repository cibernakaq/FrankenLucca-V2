/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room Macro Arranger (WORK/FORM) designed from peer-reviewed literature:
 *  - Hierarchical phrase form (GTTM, Lerdahl & Jackendoff 1983)
 *  - Recursive tonal harmony (PCFG, Rohrmeier 2011)
 *  - Neo-Riemannian Tonnetz voice-leading (Cohn 1998; Tymoczko 2011)
 *  - SPEAC tension arcs (Cope 1987-2005)
 *  - Cadential anticipation auto-FILL (ITPRA, Huron 2006)
 *  - Multi-agent 8-track role density allocation (Eigenfeldt & Pasquier 2010-2013)
 * Zero mutable globals, zero RT malloc/locks, multi-instance per fl_core_t*. */

#ifndef FL_V2_MACRO_ARRANGER_H
#define FL_V2_MACRO_ARRANGER_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_tlv.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_ARR_MAX_SECTIONS      16u
#define FL_ARR_MAX_BARS_PER_SEC  64u
#define FL_ARR_NAME_LEN          24u
#define FL_ARR_MAX_CHORDS        64u
#define FL_ARR_STEPS_PER_SEC     64u

typedef enum fl_arr_speac {
    FL_ARR_SPEAC_STMT = 0, /* Statement (home/opening stability) */
    FL_ARR_SPEAC_EXT  = 1, /* Extension (continuation/variation) */
    FL_ARR_SPEAC_ANT  = 2, /* Antecedent (rising tension/pre-dominant) */
    FL_ARR_SPEAC_CLMX = 3, /* Climax (peak density/brightness/harmony) */
    FL_ARR_SPEAC_CONS = 4, /* Consequent (cadential resolution) */
    FL_ARR_SPEAC_COUNT
} fl_arr_speac_t;

typedef enum fl_arr_tension_curve {
    FL_ARR_CURVE_LINEAR    = 0,
    FL_ARR_CURVE_ARCH      = 1,
    FL_ARR_CURVE_RAMP_UP   = 2,
    FL_ARR_CURVE_RAMP_DOWN = 3,
    FL_ARR_CURVE_WAVE      = 4,
    FL_ARR_CURVE_COUNT
} fl_arr_tension_curve_t;

typedef enum fl_arr_tempo_mode {
    FL_ARR_TEMPO_STEP        = 0,
    FL_ARR_TEMPO_LINEAR_RAMP = 1,
    FL_ARR_TEMPO_COUNT
} fl_arr_tempo_mode_t;

typedef enum fl_arr_form_preset {
    FL_ARR_FORM_AB          = 0,
    FL_ARR_FORM_ABA         = 1,
    FL_ARR_FORM_AABA        = 2,
    FL_ARR_FORM_ABAC        = 3,
    FL_ARR_FORM_RONDO_ABACA = 4,
    FL_ARR_FORM_SONATA      = 5,
    FL_ARR_FORM_PROG_BUILD  = 6,
    FL_ARR_FORM_CUSTOM      = 7,
    FL_ARR_FORM_COUNT
} fl_arr_form_preset_t;

typedef struct fl_arr_section {
    char                   name[FL_ARR_NAME_LEN];
    fl_arr_speac_t         speac;
    uint16_t               bars;            /* [1..64] */
    uint8_t                time_num;        /* numerator [1..16] */
    uint8_t                time_den;        /* denominator {2,4,8,16} */
    uint8_t                aksak_mode;      /* FL_AKSAK_* [0..7] */
    uint8_t                tempo_mode;      /* fl_arr_tempo_mode_t */
    float                  bpm;             /* [20..300] */
    float                  bpm_end;         /* target BPM when LINEAR_RAMP */
    float                  tension_start;   /* [0..1] */
    float                  tension_peak;    /* [0..1] */
    float                  tension_end;     /* [0..1] */
    fl_arr_tension_curve_t tension_curve;
    uint8_t                root_pc;         /* [0..11] */
    fl_gen_scale_t         scale;
    uint8_t                chords_per_bar;  /* [1..4] */
    uint8_t                use_tonnetz;     /* 0 or 1 */
    uint8_t                auto_fill;       /* Huron ITPRA final-bar FILL */
    uint8_t                track_mask;      /* 8-bit mask, invariant >= 1 bit set */
    uint8_t                track_algos[FL_SEQ_MAX_TRACKS];
    int8_t                 track_octaves[FL_SEQ_MAX_TRACKS];
    uint32_t               seed;
} fl_arr_section_t;

typedef struct fl_arr_telemetry {
    uint8_t        playing;
    uint8_t        auto_fill_active;
    uint8_t        section_count;
    uint8_t        speac;
    uint32_t       section_idx;
    uint32_t       bar_in_section;
    uint32_t       total_bar;
    uint32_t       total_bars;
    float          current_bpm;
    float          current_tension;
    uint8_t        time_num;
    uint8_t        time_den;
    uint8_t        rsv[2];
} fl_arr_telemetry_t;

typedef struct fl_macro_arranger fl_macro_arranger_t;

/* Instance lifecycle */
fl_macro_arranger_t *fl_macro_arranger_create(double sample_rate, uint32_t seed);
void                 fl_macro_arranger_destroy(fl_macro_arranger_t *arr);
void                 fl_macro_arranger_reset(fl_macro_arranger_t *arr, uint32_t seed);

/* Names & curves */
const char *fl_arr_speac_name(fl_arr_speac_t speac);
const char *fl_arr_form_name(fl_arr_form_preset_t form);
float       fl_arr_eval_tension(const fl_arr_section_t *sec, float u_01);
/** Core API `fl_arr_eval_bpm` (see header contract & docs/ACADEMIC_REFERENCES.md). */
float       fl_arr_eval_bpm(const fl_arr_section_t *sec, float u_01);

/* Section & form programming */
void     fl_arr_section_default(fl_arr_section_t *sec, const char *name,
                                fl_arr_speac_t speac, uint16_t bars, uint32_t seed);
int      fl_macro_arranger_load_form_preset(fl_macro_arranger_t *arr,
                                            fl_arr_form_preset_t form,
                                            float base_bpm, uint8_t root_pc,
                                            fl_gen_scale_t scale, uint32_t seed);
/** Schema-validated serializer/parser `fl_macro_arranger_parse_blueprint`. [Control thread] */
int      fl_macro_arranger_parse_blueprint(fl_macro_arranger_t *arr,
                                           const char *blueprint,
                                           float base_bpm, uint8_t root_pc,
                                           fl_gen_scale_t scale, uint32_t seed);
/** Update configuration or parameter state via `fl_macro_arranger_set_section`. [Control/RT] */
int      fl_macro_arranger_set_section(fl_macro_arranger_t *arr, uint32_t idx,
                                       const fl_arr_section_t *sec);
int      fl_macro_arranger_get_section(const fl_macro_arranger_t *arr, uint32_t idx,
                                       fl_arr_section_t *out_sec);
/** Return item count reported by `fl_macro_arranger_section_count`. [Thread-safe] */
uint32_t fl_macro_arranger_section_count(const fl_macro_arranger_t *arr);
uint32_t fl_macro_arranger_total_bars(const fl_macro_arranger_t *arr);

/* Composition (control thread): populates PCFG/Tonnetz chords & 8-track patterns per section. */
int fl_macro_arranger_compose(fl_macro_arranger_t *arr);

/* Playback transport & RT streaming (zero heap, zero locks, unlimited work length). */
void fl_macro_arranger_set_playing(fl_macro_arranger_t *arr, int playing, fl_core_t *core);
int  fl_macro_arranger_is_playing(const fl_macro_arranger_t *arr);
int  fl_macro_arranger_jump_section(fl_macro_arranger_t *arr, uint32_t section_idx,
                                    fl_core_t *core);
/** Process an audio block through `fl_macro_arranger_process_block`. [RT-safe] */
void fl_macro_arranger_process_block(fl_macro_arranger_t *arr, fl_core_t *core,
                                     uint32_t frames);
void fl_macro_arranger_get_telemetry(const fl_macro_arranger_t *arr,
                                     fl_arr_telemetry_t *out);

/* Render flattened work into 1024-step x 8-track fl_seq_t for fine P-Lock editing. */
int fl_macro_arranger_render_to_seq(const fl_macro_arranger_t *arr, fl_seq_t *seq);

/* Export full multi-tempo / multi-meter SMF Type 1 .mid (no 1024-step ceiling!). */
size_t fl_macro_arranger_export_smf(const fl_macro_arranger_t *arr,
                                    uint8_t *buf, size_t capacity);

/* Versioned little-endian FLA2 TLV serialization with IEEE CRC-32. */
size_t          fl_macro_arranger_save_tlv(const fl_macro_arranger_t *arr,
                                           uint8_t *buf, size_t capacity);
fl_tlv_status_t fl_macro_arranger_load_tlv(fl_macro_arranger_t *arr,
                                           const uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_MACRO_ARRANGER_H */
