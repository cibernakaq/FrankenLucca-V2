/* SPDX-License-Identifier: Apache-2.0 */
#ifndef FL_V2_CORE_H
#define FL_V2_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_engine.h"
#include "fl_v2/fl_hal.h"
#include "fl_v2/fl_params.h"
#include "fl_v2/fl_smat.h"
#include "fl_v2/fl_tlv.h"
#include "fl_v2/fl_tuning.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque multi-instance synthesizer engine context (Law #1: zero mutable globals). */
typedef struct fl_core fl_core_t;

typedef struct fl_core_config {
    double                           sample_rate;
    uint32_t                         max_block_frames;
    fl_hal_host_t                    hal;
    const fl_engine_vtable_t        *engine;       /* Single engine override (optional) */
    const fl_engine_vtable_t *const *engines;      /* Multi-engine registry table (optional) */
    uint32_t                         engine_count; /* Number of entries in `engines` */
} fl_core_config_t;

const char      *fl_core_version_string(void);
fl_core_config_t fl_core_default_config(double sample_rate, uint32_t max_block_frames);

fl_core_t *fl_core_create(const fl_core_config_t *config);
void       fl_core_destroy(fl_core_t *core);

/* Control-thread API (wait-free / lock-free SPSC into RT audio thread). */
void     fl_core_set_param(fl_core_t *core, fl_param_id_t id, float value);
float    fl_core_get_param(const fl_core_t *core, fl_param_id_t id);

void     fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity);
void     fl_core_note_off(fl_core_t *core, uint8_t note);
void     fl_core_note_on_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t velocity);
void     fl_core_note_off_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t release_vel);
void     fl_core_all_notes_off(fl_core_t *core);

/* MPE & SMAT modulation API (lock-free SPSC into RT audio thread). */
void fl_core_mpe_pitch_bend(fl_core_t *core, uint8_t channel, float semitones);
void fl_core_mpe_pressure(fl_core_t *core, uint8_t channel, float pressure_01);
void fl_core_mpe_slide(fl_core_t *core, uint8_t channel, float slide_01);
void fl_core_mod_wheel(fl_core_t *core, uint8_t channel, float mod_01);
int  fl_core_set_smat_slot(fl_core_t *core, uint32_t slot,
                           fl_mod_src_t src, fl_mod_dst_t dst,
                           fl_mod_src_t via, float amount);

/* Per-instance microtuning API (lock-free seqlock into RT audio thread). */
int  fl_core_set_tuning_table(fl_core_t *core, const fl_tuning_table_t *table);
int  fl_core_set_tuning_preset(fl_core_t *core, fl_tuning_preset_t preset,
                               uint8_t root_note, float ref_a4_hz);
int  fl_core_load_tuning_scl(fl_core_t *core, const char *scl_text, size_t len,
                             uint8_t root_note, float ref_a4_hz);
void fl_core_get_tuning_table(const fl_core_t *core, fl_tuning_table_t *out_table);

/* Versioned little-endian TLV state serialization (control thread). */
size_t          fl_core_save_state(const fl_core_t *core, uint8_t *buf, size_t capacity);
fl_tlv_status_t fl_core_load_state(fl_core_t *core, const uint8_t *buf, size_t len);

typedef struct fl_loudness_telemetry {
    float momentary_lufs;
    float short_term_lufs;
    float integrated_lufs;
    float true_peak_db;
    float true_peak_hold_db;
} fl_loudness_telemetry_t;

#define FL_SCOPE_RING_SIZE 256u

/* Lock-free telemetry. */
uint32_t    fl_core_engine_count(const fl_core_t *core);
const char *fl_core_engine_name(const fl_core_t *core, uint32_t idx);
uint32_t    fl_core_active_voices(const fl_core_t *core);
uint64_t    fl_core_get_dropped_events(const fl_core_t *core);
void        fl_core_get_loudness_telemetry(const fl_core_t *core, fl_loudness_telemetry_t *out);
uint32_t    fl_core_read_scope(const fl_core_t *core, float *out_l, float *out_r, uint32_t count);

/**
 * Real-time audio callback (Law #4): zero malloc, zero locks, zero I/O.
 * Outputs stereo float buffers of length `frames`.
 */
void fl_core_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_CORE_H */
