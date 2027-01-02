/* SPDX-License-Identifier: Apache-2.0 */
#ifndef FL_V2_CORE_H
#define FL_V2_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_arp.h"
#include "fl_v2/fl_deep_parity.h"
#include "fl_v2/fl_engine.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_hal.h"
#include "fl_v2/fl_organic_mod.h"
#include "fl_v2/fl_params.h"
#include "fl_v2/fl_play_artic.h"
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

typedef struct fl_mod_vis_telemetry {
    float   env_amp_lvl;
    float   env_mod_lvl;
    float   env_aux_lvl;
    float   mseg_phase;
    float   mseg_lvl;
    float   slope_phase;
    float   lfo1_phase;
    float   lfo2_phase;
    float   lfo3_phase;
    float   tide_val[3];
    uint8_t env_amp_stage;
    uint8_t active;
    uint8_t rsv[2];
} fl_mod_vis_telemetry_t;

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

/** Returns semantic version string of the FrankenLucca V2 core (e.g. "2.0.0"). [Thread-safe] */
const char      *fl_core_version_string(void);
/** Build a zero-initialized config with default HAL ABI version. [Control thread] */
fl_core_config_t fl_core_default_config(double sample_rate, uint32_t max_block_frames);

/** Allocate and initialize an isolated core instance (`NULL` on bad SR or OOM). [Control thread] */
fl_core_t *fl_core_create(const fl_core_config_t *config);
/** Destroy a core instance and release owned resources (`NULL` safe). [Control thread] */
void       fl_core_destroy(fl_core_t *core);

/* Control-thread API (wait-free / lock-free SPSC into RT audio thread). */
/** Set a parameter on the active track (or globally for master/BPM). [Control thread, SPSC] */
void     fl_core_set_param(fl_core_t *core, fl_param_id_t id, float value);
/** Read shadowed parameter value on the active track. [Thread-safe, atomic] */
float    fl_core_get_param(const fl_core_t *core, fl_param_id_t id);

/* 8-track multitimbral workstation API. */
/** Select active editing track index (`0..7`). [Control thread, SPSC] */
void     fl_core_set_active_track(fl_core_t *core, uint32_t track_idx);
/** Return active track index (`0..7`). [Thread-safe, atomic] */
uint32_t fl_core_get_active_track(const fl_core_t *core);
/** Enable or idle-gate a track (`0` = zero DSP cost). [Control thread, SPSC] */
void     fl_core_set_track_enabled(fl_core_t *core, uint32_t track_idx, int enabled);
/** Query whether a track is enabled (`0` or `1`). [Thread-safe] */
int      fl_core_get_track_enabled(const fl_core_t *core, uint32_t track_idx);
/** Configure per-track volume (`0..1.5`), pan (`-1..+1`), mute and solo flags. [Control thread, SPSC] */
void     fl_core_set_track_mix(fl_core_t *core, uint32_t track_idx,
                               float volume, float pan, int muted, int solo);
/** Configure multitimbral part mode, MIDI channel (`0..15`), and key range. [Control thread, SPSC] */
void     fl_core_set_track_part(fl_core_t *core, uint32_t track_idx,
                                uint8_t part_mode, uint8_t midi_ch,
                                uint8_t key_lo, uint8_t key_hi);
/** Toggle automatic MIDI routing follow on track selection. [Control thread, SPSC] */
void     fl_core_set_route_follow(fl_core_t *core, int enabled);
/** Set a parameter on an explicit track (`0..7`). [Control thread, SPSC] */
void     fl_core_set_track_param(fl_core_t *core, uint32_t track_idx,
                                 fl_param_id_t id, float value);
/** Read shadowed parameter value from an explicit track (`0..7`). [Thread-safe, atomic] */
float    fl_core_get_track_param(const fl_core_t *core, uint32_t track_idx,
                                 fl_param_id_t id);

/* 3 global stereo Send/Return FX buses (lock-free atomics into RT audio thread). */
/** Set send level (`0..1`) from `track_idx` to stereo bus `bus_idx` (`0..2`). [Thread-safe] */
void     fl_core_set_track_send(fl_core_t *core, uint32_t track_idx,
                                uint32_t bus_idx, float level_01);
/** Read send level (`0..1`) for `(track_idx, bus_idx)`. [Thread-safe] */
float    fl_core_get_track_send(const fl_core_t *core, uint32_t track_idx,
                                uint32_t bus_idx);
/** Configure FX algorithm and return gain for send bus `0..2`. [Control thread] */
void     fl_core_set_send_bus(fl_core_t *core, uint32_t bus_idx,
                              const fl_send_bus_cfg_t *cfg);
/** Read current send bus configuration (`0..2`). [Control thread] */
void     fl_core_get_send_bus(const fl_core_t *core, uint32_t bus_idx,
                              fl_send_bus_cfg_t *out_cfg);

/** Trigger Note-On on channel 0 / active track. [Lock-free SPSC] */
void     fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity);
/** Trigger Note-Off on channel 0 / active track. [Lock-free SPSC] */
void     fl_core_note_off(fl_core_t *core, uint8_t note);
/** Trigger Note-On on explicit MIDI channel (`0..15`). [Lock-free SPSC] */
void     fl_core_note_on_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t velocity);
/** Trigger Note-On directly targeting track `0..7`. [Lock-free SPSC] */
void     fl_core_note_on_track(fl_core_t *core, uint32_t track_idx, uint8_t note, uint8_t velocity);
/** Trigger Note-Off with release velocity on MIDI channel `0..15`. [Lock-free SPSC] */
void     fl_core_note_off_ch(fl_core_t *core, uint8_t channel, uint8_t note, uint8_t release_vel);
/** Panic: immediately release all voices and reset arpeggiators. [Lock-free SPSC] */
void     fl_core_all_notes_off(fl_core_t *core);

/* MPE & SMAT 40 modulation API (lock-free SPSC into RT audio thread). */
/** Set MPE per-channel pitch bend in semitones. [Lock-free SPSC] */
void fl_core_mpe_pitch_bend(fl_core_t *core, uint8_t channel, float semitones);
/** Set MPE channel/aftertouch pressure (`0..1`). [Lock-free SPSC] */
void fl_core_mpe_pressure(fl_core_t *core, uint8_t channel, float pressure_01);
/** Set MPE CC74 slide/timbre (`0..1`). [Lock-free SPSC] */
void fl_core_mpe_slide(fl_core_t *core, uint8_t channel, float slide_01);
/** Set non-returning modulation wheel (`0..1`). [Lock-free SPSC] */
void fl_core_mod_wheel(fl_core_t *core, uint8_t channel, float mod_01);
/** Assign a basic SMAT modulation slot (`0..39`) on the active track. [Lock-free SPSC] */
int  fl_core_set_smat_slot(fl_core_t *core, uint32_t slot,
                           fl_mod_src_t src, fl_mod_dst_t dst,
                           fl_mod_src_t via, float amount);
/** Assign an extended SMAT slot with curve, polarity, and bypass flags. [Lock-free SPSC] */
int  fl_core_set_smat_slot_ex(fl_core_t *core, uint32_t track_idx, uint32_t slot,
                              fl_mod_src_t src, fl_mod_dst_t dst, fl_mod_src_t via,
                              float amount, fl_mod_curve_t curve,
                              fl_mod_polarity_t polarity, int bypass);
/** Read shadowed SMAT slot state from `track_idx`. [Thread-safe] */
int  fl_core_get_smat_slot(const fl_core_t *core, uint32_t track_idx, uint32_t slot,
                           fl_smat_slot_t *out_slot);

/* Smart Mutate, 4-step Undo & Compare A/B (control thread). */
/** Initialize Smart Mutate config with safe playable defaults. [Thread-safe] */
void     fl_mutate_config_default(fl_mutate_config_t *cfg);
/** Persist active Smart Mutate config used when `fl_core_mutate(..., NULL)` is called. [Control thread] */
void     fl_core_set_mutate_config(fl_core_t *core, const fl_mutate_config_t *cfg);
/** Read active Smart Mutate config. [Thread-safe] */
void     fl_core_get_mutate_config(const fl_core_t *core, fl_mutate_config_t *out_cfg);
/** Apply guardrail-aware patch mutation to `track_idx` and push Undo snapshot. [Control thread] */
void     fl_core_mutate(fl_core_t *core, uint32_t track_idx, const fl_mutate_config_t *cfg);
/** Revert last Smart Mutate on `track_idx` (`1` if restored, `0` if empty). [Control thread] */
int      fl_core_undo_mutate(fl_core_t *core, uint32_t track_idx);
/** Return remaining Smart Mutate undo snapshots (`0..4`). [Control thread] */
uint32_t fl_core_undo_depth(const fl_core_t *core, uint32_t track_idx);
/** Snapshot current track parameters into Compare slot A. [Control thread] */
void     fl_core_compare_capture_a(fl_core_t *core, uint32_t track_idx);
/** Toggle active Compare slot between A and B (`1` if now on B). [Control thread] */
int      fl_core_compare_toggle_ab(fl_core_t *core, uint32_t track_idx);
/** Query whether Compare slot B is currently active (`0` or `1`). [Control thread] */
int      fl_core_compare_is_b(const fl_core_t *core, uint32_t track_idx);

/* Per-instance microtuning API (lock-free seqlock into RT audio thread). */
/** Publish a complete custom tuning table via seqlock. [Control thread] */
int  fl_core_set_tuning_table(fl_core_t *core, const fl_tuning_table_t *table);
/** Select a built-in temperament preset (`12-TET`, `Just`, `Pythag`, etc.). [Control thread] */
int  fl_core_set_tuning_preset(fl_core_t *core, fl_tuning_preset_t preset,
                               uint8_t root_note, float ref_a4_hz);
/** Parse and apply a Scala `.scl` text buffer to this instance. [Control thread] */
int  fl_core_load_tuning_scl(fl_core_t *core, const char *scl_text, size_t len,
                             uint8_t root_note, float ref_a4_hz);
/** Copy the currently active tuning table out safely. [Thread-safe] */
void fl_core_get_tuning_table(const fl_core_t *core, fl_tuning_table_t *out_table);

/* Versioned little-endian TLV state serialization (control thread). */
/** Encode full multi-track instance state into little-endian TLV (`0` if buffer too small). [Control thread] */
size_t          fl_core_save_state(const fl_core_t *core, uint8_t *buf, size_t capacity);
/** Decode and bounds-validate a TLV snapshot into `core`. [Control thread] */
fl_tlv_status_t fl_core_load_state(fl_core_t *core, const uint8_t *buf, size_t len);

typedef struct fl_loudness_telemetry {
    float momentary_lufs;
    float short_term_lufs;
    float integrated_lufs;
    float true_peak_db;
    float true_peak_hold_db;
} fl_loudness_telemetry_t;

#define FL_SCOPE_RING_SIZE 2048u

/* Lock-free telemetry. */
/** Read real-time ARP animation telemetry for `track` (`0..7`). [Thread-safe] */
void fl_core_get_arp_telemetry(const fl_core_t *core, uint32_t track,
                               fl_arp_vis_telemetry_t *out);
/** Set expressive string/percussion playing techniques on `track` (`0..7`). [Control thread] */
int  fl_core_set_play_artic(fl_core_t *core, uint32_t track, const fl_play_artic_cfg_t *cfg);
/** Read expressive string/percussion playing techniques on `track` (`0..7`). [Thread-safe] */
int  fl_core_get_play_artic(const fl_core_t *core, uint32_t track, fl_play_artic_cfg_t *out);
/** Return number of registered synthesis engines (`73` in v2.0.0, `78` in v2.1.0). [Thread-safe] */
uint32_t    fl_core_engine_count(const fl_core_t *core);
/** Return display name of engine `idx`. [Thread-safe] */
const char *fl_core_engine_name(const fl_core_t *core, uint32_t idx);
/** Return total currently active polyphonic voices across all tracks. [Thread-safe, atomic] */
uint32_t    fl_core_active_voices(const fl_core_t *core);
/** Return count of dropped control->RT SPSC events since creation. [Thread-safe, atomic] */
uint64_t    fl_core_get_dropped_events(const fl_core_t *core);
/** Read ITU-R BS.1770-4 Momentary/Short/Integrated LUFS & True-Peak telemetry. [Thread-safe] */
void        fl_core_get_loudness_telemetry(const fl_core_t *core, fl_loudness_telemetry_t *out);
/** Read per-track voice count, enable/mute/solo flags, and stereo peaks. [Thread-safe] */
void        fl_core_get_track_telemetry(const fl_core_t *core, uint32_t track_idx,
                                        fl_track_telemetry_t *out);
/** Read live SMAT modulation destination offsets for UI mod rings. [Thread-safe] */
void        fl_core_get_mod_telemetry(const fl_core_t *core, uint32_t track_idx,
                                      float out_dsts[FL_MOD_DST_COUNT]);
/** Read real-time DSP envelope/MSEG/slope/LFO/TIDE phase & level snapshot. [Thread-safe] */
void        fl_core_get_mod_vis_telemetry(const fl_core_t *core, uint32_t track_idx,
                                          fl_mod_vis_telemetry_t *out);
/** Read master DYNEQ GR, DISPR group-delay, and limiter telemetry. [Thread-safe] */
void        fl_core_get_fx_telemetry(const fl_core_t *core, fl_fx_telemetry_t *out);
/** Copy up to `count` recent stereo oscilloscope samples from the atomic ring. [Thread-safe] */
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
void fl_core_set_npu_xy(fl_core_t *core, float x_01, float y_01);

/* Per-track real-time Arpeggiator API (INT-2). */
/** Replace arpeggiator configuration for `track_idx` (`0..7`). [Control thread] */
void fl_core_set_arp_config(fl_core_t *core, uint32_t track_idx, const fl_arp_config_t *cfg);
/** Read active arpeggiator configuration for `track_idx` (`1` on success). [Control thread] */
int  fl_core_get_arp_config(const fl_core_t *core, uint32_t track_idx, fl_arp_config_t *out_cfg);
/** Enable or disable per-track arpeggiator. [Control thread] */
void fl_core_set_arp_enabled(fl_core_t *core, uint32_t track_idx, int enabled);
/** Enable or disable arpeggiator Latch mode. [Control thread] */
void fl_core_set_arp_latch(fl_core_t *core, uint32_t track_idx, int latch);

/* Extended modulation control API (INT-2: MSEG-16, LFO adv, SlopeGen, SMAT slew). */
/** Update one node (`0..15`) of the shared 16-segment MSEG template. [Control thread] */
void fl_core_set_mseg_node(fl_core_t *core, uint32_t idx, const fl_mseg_node_t *node);
/** Enable/disable tempo-synced MSEG cycling in beats. [Control thread] */
void fl_core_set_mseg_bpm_sync(fl_core_t *core, uint32_t track_idx, int sync, float div_beats);
/** Configure delay, fade-in, phase offset, one-shot, and S&H slew for LFO `0..1`. [Control thread] */
void fl_core_set_lfo_advanced(fl_core_t *core, uint32_t track_idx, uint32_t lfo_idx,
                              float delay_ms, float fade_ms, float phase_offset,
                              int one_shot, float sh_slew_ms);
/** Configure PolySlope/Tides-style multi-mode slope generator. [Control thread] */
void fl_core_set_slope_gen(fl_core_t *core, uint32_t track_idx, uint32_t mode,
                           float rate_hz, float shape, float slope, float smooth, float shift);
/** Configure asymmetric rise/fall slew limiter (ms) on a SMAT slot. [Control thread] */
int  fl_core_set_smat_slew(fl_core_t *core, uint32_t track_idx, uint32_t slot,
                           float rise_ms, float fall_ms);

/* 16-step Motion Lanes (1-2) & 64-point FL-AUTO automation lane API. */
/** Set a bipolar step value (`-1..+1`) on Motion Lane `0..1`, step `0..15`. [Control thread] */
void  fl_core_set_motion_step(fl_core_t *core, uint32_t track_idx, uint32_t lane_idx,
                              uint32_t step_idx, float val_bipolar);
/** Read a bipolar step value (`-1..+1`) from Motion Lane `0..1`, step `0..15`. [Thread-safe] */
float fl_core_get_motion_step(const fl_core_t *core, uint32_t track_idx, uint32_t lane_idx,
                              uint32_t step_idx);
/** Configure Motion Lane `0..1` enable, length (`1..16`), beat division, and smoothing (`0..0.96`). [Control thread] */
void  fl_core_set_motion_config(fl_core_t *core, uint32_t track_idx, uint32_t lane_idx,
                                int enabled, uint32_t length, float div_beats, float smooth);
/** Configure FL-AUTO 64-point automation lane enable, target parameter ID, and loop rate in bars. [Control thread] */
void  fl_core_set_auto_lane_config(fl_core_t *core, uint32_t track_idx, int enabled,
                                   uint32_t target_param_id, float rate_bars);
/** Set a normalized point (`0..1`) on FL-AUTO lane (`pt_idx` in `0..63`). [Control thread] */
void  fl_core_set_auto_lane_point(fl_core_t *core, uint32_t track_idx, uint32_t pt_idx,
                                  float val_01);
/** Read a normalized point (`0..1`) from FL-AUTO lane (`pt_idx` in `0..63`). [Thread-safe] */
float fl_core_get_auto_lane_point(const fl_core_t *core, uint32_t track_idx, uint32_t pt_idx);
/** Reset all 64 FL-AUTO points to `0.5` and rewind phase. [Control thread] */
void  fl_core_clear_auto_lane(fl_core_t *core, uint32_t track_idx);

/* Control-thread live asset & UserDSP WASM loaders (INT-2; zero RT malloc). */
/** Parse and install an in-memory SoundFont 2 bank for ROMPLER-SF. [Control thread] */
int      fl_core_load_sf2_bank(fl_core_t *core, const uint8_t *data, size_t len);
/** Parse and install a WAV sample buffer for ROMPLER-SF / SLICE. [Control thread] */
int      fl_core_load_rompler_wav(fl_core_t *core, const uint8_t *data, size_t len);
/** Return count of loaded ROMPLER-SF sample zones. [Thread-safe] */
uint32_t fl_core_get_rompler_zone_count(const fl_core_t *core);
/** Load a custom impulse response into the UPOLS convolution FX. [Control thread] */
int      fl_core_load_conv_ir(fl_core_t *core, const float *ir_data,
                              uint32_t frames, uint32_t channels, uint32_t sample_rate);
/** Parse and load a DX7 `.syx` voice into FM6-DX on `track_idx`. [Control thread] */
int      fl_core_load_fm6_syx(fl_core_t *core, uint32_t track_idx,
                              const uint8_t *syx, size_t len, uint32_t voice_idx);
/** Load a fuel-metered UserDSP `.wasm` module into `track_idx`. [Control thread] */
int      fl_core_load_user_wasm(fl_core_t *core, uint32_t track_idx,
                                const uint8_t *wasm, size_t len);
/** Unload any active UserDSP `.wasm` module from `track_idx`. [Control thread] */
void     fl_core_unload_user_wasm(fl_core_t *core, uint32_t track_idx);
/** Query whether a UserDSP `.wasm` module is currently loaded (`0` or `1`). [Thread-safe] */
int      fl_core_is_user_wasm_loaded(const fl_core_t *core, uint32_t track_idx);

/* Performance Layer API (INT-5: PARTS/PARTS 2, RST+Undo, WAYPNTS 4-corner, HOLD=FX 16). */
typedef enum fl_parts_mode {
    FL_PARTS_MONO        = 0,
    FL_PARTS_LAYER       = 1,
    FL_PARTS_SPLIT       = 2,
    FL_PARTS_ROUND_ROBIN = 3,
    FL_PARTS_RND_ROBIN   = 4,
    FL_PARTS_XFADE       = 5,
    FL_PARTS_DUEL        = 6,
    FL_PARTS_COUNT       = 7
} fl_parts_mode_t;

#define FL_PUNCH_FX_COUNT 16u

#ifndef FL_SPLIT_ZONE_OFF
#define FL_SPLIT_ZONE_OFF   0u
#define FL_SPLIT_ZONE_LOW   1u
#define FL_SPLIT_ZONE_HI    2u
#define FL_SPLIT_ZONE_FULL  3u
#endif

#ifndef FL_CH_MODE_FOLW
#define FL_CH_MODE_FOLW     0u
#define FL_CH_MODE_OMNI     17u
#endif

/** Set keyboard multi-part routing mode (`MONO/LAYER/SPLIT/R-RBN/RND-R/XFADE/DUEL`). [Control thread] */
void            fl_core_parts_set_mode(fl_core_t *core, fl_parts_mode_t mode, uint8_t split_note);
/** Return active keyboard multi-part mode. [Thread-safe] */
fl_parts_mode_t fl_core_parts_get_mode(const fl_core_t *core);
/** Return active split point MIDI note (`0..127`). [Thread-safe] */
uint8_t         fl_core_parts_get_split_note(const fl_core_t *core);
/** Set 8-bit `T1..T8` LAYER membership mask. [Control thread] */
void            fl_core_parts_set_layer_mask(fl_core_t *core, uint8_t mask);
/** Return 8-bit `T1..T8` LAYER membership mask. [Thread-safe] */
uint8_t         fl_core_parts_get_layer_mask(const fl_core_t *core);
/** Set per-track SPLIT zone (`0=OFF, 1=LOW, 2=HI, 3=FULL`). [Control thread] */
void            fl_core_parts_set_track_zone(fl_core_t *core, uint32_t track_idx, uint8_t zone);
/** Get per-track SPLIT zone. [Thread-safe] */
uint8_t         fl_core_parts_get_track_zone(const fl_core_t *core, uint32_t track_idx);
/** Enable/disable part (enforces MIN 1 PART ON; releases voices on off). [Control thread] */
int             fl_core_parts_set_track_enabled(fl_core_t *core, uint32_t track_idx, int enabled);
/** Get part enabled state (`0` or `1`). [Thread-safe] */
int             fl_core_parts_get_track_enabled(const fl_core_t *core, uint32_t track_idx);
/** Set per-track MIDI channel mode (`0=FOLW, 1..16=CH1..16, 17=OMNI`). [Control thread] */
void            fl_core_parts_set_track_ch_mode(fl_core_t *core, uint32_t track_idx, uint8_t ch_mode);
/** Get per-track MIDI channel mode. [Thread-safe] */
uint8_t         fl_core_parts_get_track_ch_mode(const fl_core_t *core, uint32_t track_idx);
/** Set per-track transpose (`-24..+24` semitones). [Control thread] */
void            fl_core_parts_set_track_transpose(fl_core_t *core, uint32_t track_idx, int8_t semis);
/** Get per-track transpose (`-24..+24`). [Thread-safe] */
int8_t          fl_core_parts_get_track_transpose(const fl_core_t *core, uint32_t track_idx);
/** Set per-track key range (`0..127`). [Control thread] */
void            fl_core_parts_set_track_key_range(fl_core_t *core, uint32_t track_idx, uint8_t lo, uint8_t hi);
/** Get per-track key range. [Thread-safe] */
void            fl_core_parts_get_track_key_range(const fl_core_t *core, uint32_t track_idx, uint8_t *out_lo, uint8_t *out_hi);

/** Save current track parameters as baseline for 1-tap `RST`. [Control thread] */
void fl_core_track_capture_baseline(fl_core_t *core, uint32_t track_idx);
/** Restore baseline parameters on `track_idx` while keeping an Undo snapshot. [Control thread] */
int  fl_core_track_reset(fl_core_t *core, uint32_t track_idx);
/** Revert the most recent track `RST`. [Control thread] */
int  fl_core_track_reset_undo(fl_core_t *core, uint32_t track_idx);
/** Associate active factory preset ID with `track_idx`. [Control/UI] */
void     fl_core_set_track_preset_id(fl_core_t *core, uint32_t track_idx, uint32_t preset_id);
/** Read active factory preset ID associated with `track_idx`. [Thread-safe] */
uint32_t fl_core_get_track_preset_id(const fl_core_t *core, uint32_t track_idx);

/** Capture current macro/filter state into 4-corner Waypoints slot `0..3`. [Control thread] */
void fl_core_waypnts_capture(fl_core_t *core, uint32_t track_idx, uint32_t corner_idx);
/** Bilinearly morph across the 4 Waypoints corners at `(x_01, y_01)`. [Control thread] */
void fl_core_waypnts_set_xy(fl_core_t *core, uint32_t track_idx, float x_01, float y_01);
/** Configure automatic Waypoints Lissajous orbit LFO rate (Hz) and depth (`0..1`). [Control thread] */
void fl_core_waypnts_set_orbit(fl_core_t *core, uint32_t track_idx, float rate_hz, float depth_01);
/** Read active Waypoints XY coordinates. [Thread-safe] */
void fl_core_waypnts_get_xy(const fl_core_t *core, float *out_x, float *out_y);

/** Engage momentary Live Punch-In FX slot (`0..15`). [Lock-free atomic] */
void     fl_core_punch_fx_press(fl_core_t *core, uint32_t slot);
/** Release momentary Live Punch-In FX slot (`0..15`). [Lock-free atomic] */
void     fl_core_punch_fx_release(fl_core_t *core, uint32_t slot);
/** Return 16-bit bitmask of currently held Punch-In FX slots. [Thread-safe, atomic] */
uint32_t fl_core_punch_fx_mask(const fl_core_t *core);
/** Return short display label for Punch-In FX slot `0..15`. [Thread-safe] */
const char *fl_core_punch_fx_name(uint32_t slot);

/* Core-First UX state extensions (v2.3.0): Scale-Lock, 16-band Draw-EQ, Preset Favorites. */
#define FL_DRAWEQ_BANDS 16u
#define FL_FAV_WORDS    96u

/** Configure global Scale-Lock state for keyboards, SEQ, and GEN. [Control thread] */
void  fl_core_set_scale_lock(fl_core_t *core, int enabled, uint8_t root_pc, uint8_t scale_id);
/** Read global Scale-Lock state. [Thread-safe] */
void  fl_core_get_scale_lock(const fl_core_t *core, int *out_en, uint8_t *out_root, uint8_t *out_scale);

/** Set 16-band peaking Draw-EQ gain (`-12..+12 dB`) on `track_idx` (`0..7`). [Control thread] */
void  fl_core_set_draweq_band(fl_core_t *core, uint32_t track_idx, uint32_t band, float gain_db);
/** Read 16-band Draw-EQ gain (`dB`) on `track_idx`. [Thread-safe] */
float fl_core_get_draweq_band(const fl_core_t *core, uint32_t track_idx, uint32_t band);
/** Set Draw-EQ Q (`0.5..8.0`) on `track_idx`. [Control thread] */
void  fl_core_set_draweq_q(fl_core_t *core, uint32_t track_idx, float q);
/** Read Draw-EQ Q on `track_idx`. [Thread-safe] */
float fl_core_get_draweq_q(const fl_core_t *core, uint32_t track_idx);
/** Enable or bypass Draw-EQ on `track_idx`. [Control thread] */
void  fl_core_set_draweq_enabled(fl_core_t *core, uint32_t track_idx, int enabled);
/** Query Draw-EQ enabled flag on `track_idx`. [Thread-safe] */
int   fl_core_get_draweq_enabled(const fl_core_t *core, uint32_t track_idx);
/** Apply Draw-EQ preset (`0=Flat, 1=Tilt+, 2=Scoop, 3=Vocal`) on `track_idx`. [Control thread] */
void  fl_core_set_draweq_preset(fl_core_t *core, uint32_t track_idx, uint32_t preset_id);

/** Mark or unmark a factory preset ID as favorite (up to 3072 IDs). [Control thread] */
void  fl_core_set_preset_fav(fl_core_t *core, uint32_t preset_id, int fav);
/** Query favorite state for a preset ID (`0` or `1`). [Thread-safe] */
int   fl_core_get_preset_fav(const fl_core_t *core, uint32_t preset_id);

/* v2.4.0 MICRO 77 + .kbm & FLAV_LOCK Core API wrappers. */
int  fl_core_set_tuning_micro77(fl_core_t *core, uint32_t scale_idx,
                                uint8_t root_note, float ref_a4_hz);
int  fl_core_load_tuning_kbm(fl_core_t *core, const char *kbm_text, size_t len);
void fl_core_flav_lock_set_note(fl_core_t *core, uint8_t midi_note, float cutoff_oct,
                                float detune_ct, float pan_off, float gain_db);
void fl_core_flav_lock_clear_note(fl_core_t *core, uint8_t midi_note);

/* v2.5.0: Per-track preset loudness trim (decoupled from MASTER_GAIN 66%) & Control All. */
void  fl_core_set_track_preset_trim(fl_core_t *core, uint32_t track_idx, float trim_gain);
float fl_core_get_track_preset_trim(const fl_core_t *core, uint32_t track_idx);
void  fl_core_control_all_capture(fl_core_t *core);
void  fl_core_control_all_apply_offset(fl_core_t *core, fl_param_id_t id, float delta_norm);
void  fl_core_control_all_restore(fl_core_t *core);

/* v2.8.0: Deep Engine Parity, Organic Mod (TIDE/SWARM), Labyrinth UI shadow, SYNTH-DSL VM.
 * All v2.8.0 functions return 0 on success, negative on error. */
int fl_core_get_deep_parity(const fl_core_t *core, uint32_t track, fl_deep_parity_state_t *out);
int fl_core_set_deep_parity(fl_core_t *core, uint32_t track, const fl_deep_parity_state_t *in);
int fl_core_set_wseq_lane_step(fl_core_t *core, uint32_t track, uint32_t slot,
                               uint32_t lane, uint32_t step, uint8_t val);
int fl_core_set_wseq_meta(fl_core_t *core, uint32_t track, uint32_t active_slot,
                          uint8_t dir, uint8_t sync_div);
int fl_core_set_slice_pro(fl_core_t *core, uint32_t track, uint8_t active_slices,
                          uint8_t time_lock, uint8_t lazy_chop);
int fl_core_set_labyrinth_cfg(fl_core_t *core, uint32_t track,
                              uint16_t reg_a, uint16_t reg_b,
                              uint8_t bits_a, uint8_t bits_b,
                              uint8_t chained, uint8_t freeze, float corrupt);
int fl_core_get_organic_mod(const fl_core_t *core, uint32_t track, fl_organic_mod_t *out);
int fl_core_set_organic_mod_rates(fl_core_t *core, uint32_t track, float r0, float r1, float r2);
int fl_core_eval_synth_dsl(fl_core_t *core, uint32_t track, const char *script,
                           char *err_buf, size_t err_cap);
int fl_core_get_synth_dsl_status(const fl_core_t *core, uint32_t track,
                                 uint32_t *out_nodes, char *out_last_script, size_t cap);

/* v3.0.0: Sample rate query, true per-note Poly AT, MIDI 2.0 UMP 1.1 RX,
 * LZFSE compressed state ("FLLZ"), and 16-ch General MIDI Bus API. */
double   fl_core_get_sample_rate(const fl_core_t *core);
void     fl_core_poly_pressure(fl_core_t *core, uint8_t ch, uint8_t note, float pressure_01);
float    fl_core_get_poly_pressure(const fl_core_t *core, uint8_t ch, uint8_t note);
int      fl_core_rx_ump(fl_core_t *core, const uint32_t *words, size_t word_count);
size_t   fl_core_save_state_compressed(const fl_core_t *core, uint8_t *out, size_t capacity);
int      fl_core_load_state_compressed(fl_core_t *core, const uint8_t *data, size_t len);
void     fl_core_gm_bus_set_enabled(fl_core_t *core, int enabled);
int      fl_core_gm_bus_is_enabled(const fl_core_t *core);
void     fl_core_gm_bus_set_master_gain(fl_core_t *core, float gain);
void     fl_core_gm_bus_set_ch_vol(fl_core_t *core, uint8_t ch, uint8_t vol_127);
void     fl_core_gm_bus_set_ch_pan(fl_core_t *core, uint8_t ch, uint8_t pan_127);
void     fl_core_gm_bus_set_ch_mute(fl_core_t *core, uint8_t ch, int mute);
void     fl_core_gm_bus_set_ch_solo(fl_core_t *core, uint8_t ch, int solo);
void     fl_core_gm_bus_set_ch_transpose(fl_core_t *core, uint8_t ch, int8_t semis);
void     fl_core_gm_bus_program_change(fl_core_t *core, uint8_t ch, uint8_t prog);
void     fl_core_gm_bus_cc(fl_core_t *core, uint8_t ch, uint8_t cc_num, uint8_t val);
void     fl_core_gm_bus_note_on(fl_core_t *core, uint8_t ch, uint8_t note, uint8_t vel);
void     fl_core_gm_bus_note_off(fl_core_t *core, uint8_t ch, uint8_t note);
void     fl_core_gm_bus_all_notes_off(fl_core_t *core);
void     fl_core_gm_bus_all_sound_off(fl_core_t *core);
void    *fl_core_get_gm_bus_ptr(fl_core_t *core);
void    *fl_core_get_engine_shared(fl_core_t *core, uint32_t engine_id);
const void *fl_core_get_rompler_bank_raw(const fl_core_t *core);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_CORE_H */
