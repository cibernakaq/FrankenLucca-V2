/* SPDX-License-Identifier: Apache-2.0 */
/* 1024-step x 4-track RT-safe polymetric sequencer (zero globals, zero RT malloc). */

#ifndef FL_V2_SEQ_H
#define FL_V2_SEQ_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_scene_matrix.h"
#include "fl_v2/fl_seq_kernels.h"
#include "fl_v2/fl_tlv.h"

struct fl_architect;
struct fl_gen_live_state;
struct fl_gen_vis_snapshot;

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SEQ_MAX_TRACKS         8u
#define FL_SEQ_MAX_STEPS          1024u
#define FL_SEQ_MAX_RATCHET        8u
#define FL_SEQ_MAX_PENDING_OFFS   64u
#define FL_SEQ_MAX_PENDING_RATCH  64u

#define FL_SEQ_STEP_FLAG_NONE     0u
#define FL_SEQ_STEP_FLAG_PLOCK    (1u << 0)

typedef enum fl_trig_cond {
    FL_TRIG_ALWAYS    = 0,
    FL_TRIG_FILL      = 1,
    FL_TRIG_NOT_FILL  = 2,
    FL_TRIG_PRE       = 3,
    FL_TRIG_NOT_PRE   = 4,
    FL_TRIG_NEI       = 5,
    FL_TRIG_NOT_NEI   = 6,
    FL_TRIG_FIRST     = 7,
    FL_TRIG_NOT_FIRST = 8,
    FL_TRIG_1_2       = 9,
    FL_TRIG_2_2       = 10,
    FL_TRIG_1_3       = 11,
    FL_TRIG_2_3       = 12,
    FL_TRIG_3_3       = 13,
    FL_TRIG_1_4       = 14,
    FL_TRIG_2_4       = 15,
    FL_TRIG_4_4       = 16,
    FL_TRIG_COND_COUNT = 17
} fl_trig_cond_t;

typedef struct fl_seq_step {
    uint8_t active;
    uint8_t note;
    uint8_t velocity;
    uint8_t gate_pct;     /* [1..100] */
    uint8_t ratchet;      /* [1..8] */
    uint8_t flags;        /* FL_SEQ_STEP_FLAG_* */
    int8_t  micro_ticks;  /* [-48..+48] fine offset */
    uint8_t p_lock_param; /* fl_param_id_t index */
    uint8_t trig_cond;    /* fl_trig_cond_t [0..16] */
    uint8_t rsv[3];
    float   probability;  /* [0.0..1.0] */
    float   p_lock_value; /* plain parameter value */
} fl_seq_step_t;

typedef struct fl_seq_pending_off {
    uint64_t off_sample;
    uint8_t  channel;
    uint8_t  note;
    uint8_t  active;
    uint8_t  rsv;
} fl_seq_pending_off_t;

typedef struct fl_seq_pending_ratchet {
    uint64_t fire_sample;
    uint64_t off_sample;
    uint8_t  channel;
    uint8_t  note;
    uint8_t  velocity;
    uint8_t  active;
} fl_seq_pending_ratchet_t;

typedef struct fl_seq_pending_micro {
    uint64_t fire_sample;
    double   step_samples;
    uint32_t track_idx;
    uint32_t step_idx;
    uint8_t  active;
    uint8_t  rsv[3];
} fl_seq_pending_micro_t;

typedef enum fl_seq_dir {
    FL_SEQ_DIR_FWD      = 0,
    FL_SEQ_DIR_REV      = 1,
    FL_SEQ_DIR_PINGPONG = 2,
    FL_SEQ_DIR_RANDOM   = 3,
    FL_SEQ_DIR_COUNT    = 4
} fl_seq_dir_t;

typedef struct fl_seq_track {
    uint32_t      length;             /* [1..1024] */
    uint8_t       midi_channel;       /* [0..15] */
    uint8_t       clock_mul;          /* [1..16] */
    uint8_t       clock_div;          /* [1..16] */
    uint8_t       muted;              /* 0 or 1 */
    int8_t        transpose;          /* [-48..+48] */
    uint8_t       last_step_fired;
    uint8_t       direction;          /* fl_seq_dir_t [0..3] */
    uint8_t       aksak_mode;         /* FL_AKSAK_* [0..7] */
    uint8_t       ping_rev;           /* ping-pong bounce state */
    int8_t        vel_bias;           /* live velocity offset [-64..+64] */
    uint16_t      loop_start;         /* live stutter window start [0..1023] */
    uint16_t      loop_len;           /* live stutter window len (0 = full track) */
    float         prob_scale;         /* live probability multiplier [0..2], default 1.0 */
    float         gate_scale;         /* live gate multiplier [0.25..2.0], default 1.0 */
    uint32_t      loop_count;
    uint32_t      cur_step;
    int32_t       early_fired_step;   /* -1 if none, else step idx fired early via micro_ticks < 0 */
    double        step_accum_samples;
    fl_seq_step_t steps[FL_SEQ_MAX_STEPS];
} fl_seq_track_t;

typedef struct fl_seq {
    double                   sample_rate;
    float                    bpm;              /* [20..300] */
    float                    swing;            /* [0.0..0.45] */
    uint8_t                  playing;
    uint8_t                  fill_active;
    uint8_t                  rsv[2];
    uint32_t                 rng_seed;
    uint32_t                 rng_state[4];     /* per-instance xoshiro128+ */
    uint64_t                 sample_pos;
    uint64_t                 notes_triggered;
    fl_canon_lane_t          canon;
    fl_chord_cond_t          chord_cond;
    fl_seq_track_t           tracks[FL_SEQ_MAX_TRACKS];
    fl_seq_pending_off_t     pending_offs[FL_SEQ_MAX_PENDING_OFFS];
    fl_seq_pending_ratchet_t pending_ratchets[FL_SEQ_MAX_PENDING_RATCH];
    fl_seq_pending_micro_t   pending_micro[FL_SEQ_MAX_PENDING_OFFS];
    /* v2.8.0: FL-ARCHITECT, GEN LAB PRO live stream engines & 8x8 Scene Matrix */
    struct fl_architect     *architect;
    struct fl_gen_live_state *gen_live;
    uint8_t                  gen_algo[FL_SEQ_MAX_TRACKS];
    uint8_t                  gen_run_mode[FL_SEQ_MAX_TRACKS];
    float                    gen_chaos[FL_SEQ_MAX_TRACKS];
    fl_scene_matrix_t        scene_matrix;
    uint32_t                 bar_step_counter;
} fl_seq_t;

/** Allocate and initialize a 1024-step x 8-track sequencer instance. [Control thread] */
fl_seq_t *fl_seq_create(double sample_rate, uint32_t seed);
/** Destroy sequencer instance (`NULL` safe). [Control thread] */
void      fl_seq_destroy(fl_seq_t *seq);
/** Clear all tracks, pending events, and re-seed deterministic PRNG. [Control thread] */
void      fl_seq_reset(fl_seq_t *seq, uint32_t seed);

/** Set sequencer tempo clamped to `[20..300]` BPM. [Control thread] */
void      fl_seq_set_bpm(fl_seq_t *seq, float bpm);
/** Get current sequencer BPM. [Thread-safe on owning thread] */
float     fl_seq_get_bpm(const fl_seq_t *seq);
/** Set 16th-note swing ratio (`0.0..0.45`). [Control thread] */
void      fl_seq_set_swing(fl_seq_t *seq, float swing_0_45);
/** Get current swing ratio (`0.0..0.45`). [Control thread] */
float     fl_seq_get_swing(const fl_seq_t *seq);
/** Start or stop transport; stopping flushes pending offs/ratchets on `core`. [Owning thread] */
void      fl_seq_set_playing(fl_seq_t *seq, int playing, fl_core_t *core);
/** Query transport playing state (`0` or `1`). Owning thread or triple-buffered slot only. */
int       fl_seq_is_playing(const fl_seq_t *seq);
/** Update deterministic xoshiro128+ PRNG seed. [Control thread] */
void      fl_seq_set_seed(fl_seq_t *seq, uint32_t seed);
/** Activate/deactivate live performance FILL flag for trig conditions. [Control/RT] */
void      fl_seq_set_fill(fl_seq_t *seq, int active);
/** Query live FILL flag (`0` or `1`). [RT-safe] */
int       fl_seq_get_fill(const fl_seq_t *seq);
/** Return short label for conditional trigger enum `0..16`. [Thread-safe] */
const char *fl_seq_trig_cond_name(fl_trig_cond_t cond);

/** Set polymetric track length (`1..1024`). [Control thread] */
int       fl_seq_set_track_length(fl_seq_t *seq, uint32_t track, uint32_t length);
/** Set per-track clock multiplier/divider (`1..16` / `1..16`). [Control thread] */
int       fl_seq_set_track_clock(fl_seq_t *seq, uint32_t track, uint8_t mul, uint8_t div);
/** Mute/unmute sequencer track (`0..7`). [Control thread] */
int       fl_seq_set_track_mute(fl_seq_t *seq, uint32_t track, int muted);
/** Set per-track MIDI note transpose (`-48..+48` semitones). [Control thread] */
int       fl_seq_set_track_transpose(fl_seq_t *seq, uint32_t track, int8_t semitones);
/** Set step play direction (`FWD`, `REV`, `PINGPONG`, `RANDOM`). [Control thread] */
int       fl_seq_set_track_dir(fl_seq_t *seq, uint32_t track, fl_seq_dir_t dir);
/** Set asymmetric Aksak metric preset (`FL_AKSAK_*`). [Control thread] */
int       fl_seq_set_track_aksak(fl_seq_t *seq, uint32_t track, uint8_t aksak_mode);
/** Set live stutter loop window (`len = 0` disables window). [Control thread] */
int       fl_seq_set_track_loop(fl_seq_t *seq, uint32_t track, uint16_t start, uint16_t len);
/** Apply live velocity bias, probability multiplier, and gate multiplier. [Control thread] */
int       fl_seq_set_track_live_bias(fl_seq_t *seq, uint32_t track, int8_t vel_bias,
                                     float prob_scale, float gate_scale);
/** Unified SPICE & DICE non-destructive live variation on `track`. [Control thread] */
int       fl_seq_apply_spice_dice(fl_seq_t *seq, uint32_t track, float spice01, uint32_t seed);
/** Configure chord-condition follower lane. [Control thread] */
int       fl_seq_set_chord_cond(fl_seq_t *seq, const fl_chord_cond_t *cc);
/** Configure contrapuntal canon delay lane. [Control thread] */
int       fl_seq_set_canon_lane(fl_seq_t *seq, const fl_canon_lane_t *canon);
/** Return direction name string (`FWD`, `REV`, `PING`, `RAND`). [Thread-safe] */
const char *fl_seq_dir_name(fl_seq_dir_t dir);
/** Write validated step data into `(track, step)`. [Control thread] */
int       fl_seq_set_step(fl_seq_t *seq, uint32_t track, uint32_t step, const fl_seq_step_t *data);
/** Read step data from `(track, step)` into `*out`. [Control thread] */
int       fl_seq_get_step(const fl_seq_t *seq, uint32_t track, uint32_t step, fl_seq_step_t *out);
/** Clear all steps on `track`. [Control thread] */
void      fl_seq_clear_track(fl_seq_t *seq, uint32_t track);
/** Return current playhead step index on `track`. [RT-safe on owning thread] */
uint32_t  fl_seq_track_step_index(const fl_seq_t *seq, uint32_t track);
/** Return total notes fired since reset. [RT-safe on owning thread] */
uint64_t  fl_seq_notes_triggered(const fl_seq_t *seq);

/** RT-safe block processor: zero malloc, zero locks, zero I/O. Triple-buffer owned. */
void fl_seq_process_block(fl_seq_t *seq, fl_core_t *core, uint32_t frames);

/** Encode sequencer state as versioned little-endian FLS2 TLV with IEEE CRC-32. [Control thread] */
size_t          fl_seq_save_tlv(const fl_seq_t *seq, uint8_t *buf, size_t capacity);
/** Decode and validate FLS2 TLV snapshot into `seq`. [Control thread] */
fl_tlv_status_t fl_seq_load_tlv(fl_seq_t *seq, const uint8_t *buf, size_t len);

/* v2.8.0: FL-ARCHITECT, GEN LAB PRO live engines & 8x8 Scene Matrix (0 = OK, <0 = error). */
int fl_seq_architect_generate(fl_seq_t *seq, uint32_t style_id, uint8_t meter_mode,
                              uint8_t duration_bars, uint32_t seed);
int fl_seq_architect_swap(fl_seq_t *seq);
int fl_seq_architect_commit(fl_seq_t *seq, uint32_t track, uint32_t bars);
int fl_seq_architect_undo(fl_seq_t *seq, uint32_t track);
int fl_seq_architect_get_state(const fl_seq_t *seq, struct fl_architect *out);
int fl_seq_gen_pro_set(fl_seq_t *seq, uint32_t track, uint32_t algo_id,
                       uint8_t run_mode, float chaos);
int fl_seq_gen_pro_get(const fl_seq_t *seq, uint32_t track, uint32_t *out_algo_id,
                       uint8_t *out_run_mode, float *out_chaos);
int fl_seq_gen_pro_get_vis(const fl_seq_t *seq, uint32_t track,
                           struct fl_gen_vis_snapshot *out);
int fl_seq_scene_matrix_get(const fl_seq_t *seq, fl_scene_matrix_t *out);
int fl_seq_scene_matrix_set_clip(fl_seq_t *seq, uint32_t row, uint32_t col,
                                 uint8_t populated, uint8_t mute_mask,
                                 uint8_t bars, uint8_t follow_action, uint32_t seed);
int fl_seq_scene_matrix_launch_cell(fl_seq_t *seq, uint32_t row, uint32_t col);
/** Queue the next populated clip in track `row` (`0..7`), or col 0 if none populated. */
int fl_seq_scene_matrix_launch_row(fl_seq_t *seq, uint32_t row);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SEQ_H */
