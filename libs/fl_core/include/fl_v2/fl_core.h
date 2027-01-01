/* SPDX-License-Identifier: Apache-2.0 */
#ifndef FL_V2_CORE_H
#define FL_V2_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_engine.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_hal.h"
#include "fl_v2/fl_params.h"
#include "fl_v2/fl_smat.h"
#include "fl_v2/fl_tlv.h"
#include "fl_v2/fl_tuning.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_CORE_MAX_TRACKS 8u
#define FL_SEND_BUS_COUNT  3u
#define FL_MUTATE_UNDO_MAX 4u

typedef struct fl_send_bus_cfg {
    uint32_t fx_type;      /* fl_fx_type_t (0..FL_FX_TYPE_COUNT-1) */
    float    return_gain;  /* [0..1.5] */
    float    p0;           /* [0..1] */
    float    p1;           /* [0..1] */
    float    p2;           /* [0..1] */
} fl_send_bus_cfg_t;

/* Smart Mutate 8-group mask & guardrail flags. */
#define FL_MUT_OSC   (1u << 0)
#define FL_MUT_FLT   (1u << 1)
#define FL_MUT_ENV   (1u << 2)
#define FL_MUT_MOD   (1u << 3)
#define FL_MUT_FX    (1u << 4)
#define FL_MUT_ARP   (1u << 5)
#define FL_MUT_DEEP  (1u << 6)
#define FL_MUT_SPACE (1u << 7)

#define FL_MUT_KEEP_PLAYABLE (1u << 0)
#define FL_MUT_LOCK_PITCH    (1u << 1)
#define FL_MUT_LOCK_FX       (1u << 2)

typedef struct fl_mutate_config {
    uint32_t group_mask;
    float    intensity;
    uint32_t guardrails;
    uint32_t seed;
} fl_mutate_config_t;

typedef struct fl_track_telemetry {
    uint8_t  enabled;
    uint8_t  muted;
    uint8_t  solo;
    uint8_t  rsv;
    uint32_t active_voices;
    uint32_t engine_id;
    float    peak_l;
    float    peak_r;
} fl_track_telemetry_t;

typedef struct fl_fx_telemetry {
    float    dyneq_gr_db[FL_DYNEQ_BANDS];
    uint8_t  dyneq_act_mask;
    uint8_t  rsv[3];
    float    dispr_fc_hz;
    float    dispr_r;
    uint32_t dispr_stages;
    float    limiter_gr_db;
} fl_fx_telemetry_t;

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

/* 8-track multitimbral workstation API. */
void     fl_core_set_active_track(fl_core_t *core, uint32_t track_idx);
uint32_t fl_core_get_active_track(const fl_core_t *core);
void     fl_core_set_track_enabled(fl_core_t *core, uint32_t track_idx, int enabled);
int      fl_core_get_track_enabled(const fl_core_t *core, uint32_t track_idx);
void     fl_core_set_track_mix(fl_core_t *core, uint32_t track_idx,
                               float volume, float pan, int muted, int solo);
void     fl_core_set_track_part(fl_core_t *core, uint32_t track_idx,
                                uint8_t part_mode, uint8_t midi_ch,
                                uint8_t key_lo, uint8_t key_hi);
void     fl_core_set_route_follow(fl_core_t *core, int enabled);
void     fl_core_set_track_param(fl_core_t *core, uint32_t track_idx,
                                 fl_param_id_t id, float value);
float    fl_core_get_track_param(const fl_core_t *core, uint32_t track_idx,
                                 fl_param_id_t id);

/* 3 global stereo Send/Return FX buses (lock-free atomics into RT audio thread). */
void     fl_core_set_track_send(fl_core_t *core, uint32_t track_idx,
                                uint32_t bus_idx, float level_01);
float    fl_core_get_track_send(const fl_core_t *core, uint32_t track_idx,
                                uint32_t bus_idx);
void     fl_core_set_send_bus(fl_core_t *core, uint32_t bus_idx,
                              const fl_send_bus_cfg_t *cfg);
void     fl_core_get_send_bus(const fl_core_t *core, uint32_t bus_idx,
                              fl_send_bus_cfg_t *out_cfg);

void     fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity);
void     fl_core_note_off(fl_core_t *core, uint8_t note);
void     fl_core_note_on_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t velocity);
void     fl_core_note_on_track(fl_core_t *core, uint32_t track_idx, uint8_t note, uint8_t velocity);
void     fl_core_note_off_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t release_vel);
void     fl_core_all_notes_off(fl_core_t *core);

/* MPE & SMAT 40 modulation API (lock-free SPSC into RT audio thread). */
void fl_core_mpe_pitch_bend(fl_core_t *core, uint8_t channel, float semitones);
void fl_core_mpe_pressure(fl_core_t *core, uint8_t channel, float pressure_01);
void fl_core_mpe_slide(fl_core_t *core, uint8_t channel, float slide_01);
void fl_core_mod_wheel(fl_core_t *core, uint8_t channel, float mod_01);
int  fl_core_set_smat_slot(fl_core_t *core, uint32_t slot,
                           fl_mod_src_t src, fl_mod_dst_t dst,
                           fl_mod_src_t via, float amount);
int  fl_core_set_smat_slot_ex(fl_core_t *core, uint32_t track_idx, uint32_t slot,
                              fl_mod_src_t src, fl_mod_dst_t dst, fl_mod_src_t via,
                              float amount, fl_mod_curve_t curve,
                              fl_mod_polarity_t polarity, int bypass);
int  fl_core_get_smat_slot(const fl_core_t *core, uint32_t track_idx, uint32_t slot,
                           fl_smat_slot_t *out_slot);

/* Smart Mutate, 4-step Undo & Compare A/B (control thread). */
void     fl_mutate_config_default(fl_mutate_config_t *cfg);
void     fl_core_mutate(fl_core_t *core, uint32_t track_idx, const fl_mutate_config_t *cfg);
int      fl_core_undo_mutate(fl_core_t *core, uint32_t track_idx);
uint32_t fl_core_undo_depth(const fl_core_t *core, uint32_t track_idx);
void     fl_core_compare_capture_a(fl_core_t *core, uint32_t track_idx);
int      fl_core_compare_toggle_ab(fl_core_t *core, uint32_t track_idx);
int      fl_core_compare_is_b(const fl_core_t *core, uint32_t track_idx);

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
void        fl_core_get_track_telemetry(const fl_core_t *core, uint32_t track_idx,
                                        fl_track_telemetry_t *out);
void        fl_core_get_mod_telemetry(const fl_core_t *core, uint32_t track_idx,
                                      float out_dsts[FL_MOD_DST_COUNT]);
void        fl_core_get_fx_telemetry(const fl_core_t *core, fl_fx_telemetry_t *out);
uint32_t    fl_core_read_scope(const fl_core_t *core, float *out_l, float *out_r, uint32_t count);

/**
 * Real-time audio callback (Law #4): zero malloc, zero locks, zero I/O.
 * Outputs stereo float buffers of length `frames`.
 */
void fl_core_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames);

/**
 * Real-time audio callback with optional stereo external/sidechain input buffers.
 * Either `in_l`/`in_r` may be NULL.
 */
void fl_core_process_with_input(fl_core_t *core,
                                const float *in_l, const float *in_r,
                                float *out_l, float *out_r, uint32_t frames);

/**
 * Lock-free off-RT seqlock latent vector injection for NPU-driven RAVE-AI morphing.
 * Zero mutexes, zero heap allocations; safe to read from the audio thread.
 */
void fl_core_set_npu_latent(fl_core_t *core, float lx, float ly, float confidence);
int  fl_core_get_npu_latent(const fl_core_t *core, float *out_lx, float *out_ly,
                            float *out_confidence);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_CORE_H */
