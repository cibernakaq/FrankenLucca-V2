/* SPDX-License-Identifier: Apache-2.0 */
/* 1024-step x 4-track RT-safe polymetric sequencer (zero globals, zero RT malloc). */

#ifndef FL_V2_SEQ_H
#define FL_V2_SEQ_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_seq_kernels.h"
#include "fl_v2/fl_tlv.h"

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
} fl_seq_t;

fl_seq_t *fl_seq_create(double sample_rate, uint32_t seed);
void      fl_seq_destroy(fl_seq_t *seq);
void      fl_seq_reset(fl_seq_t *seq, uint32_t seed);

void      fl_seq_set_bpm(fl_seq_t *seq, float bpm);
float     fl_seq_get_bpm(const fl_seq_t *seq);
void      fl_seq_set_swing(fl_seq_t *seq, float swing_0_45);
float     fl_seq_get_swing(const fl_seq_t *seq);
void      fl_seq_set_playing(fl_seq_t *seq, int playing, fl_core_t *core);
int       fl_seq_is_playing(const fl_seq_t *seq);
void      fl_seq_set_seed(fl_seq_t *seq, uint32_t seed);
void      fl_seq_set_fill(fl_seq_t *seq, int active);
int       fl_seq_get_fill(const fl_seq_t *seq);
const char *fl_seq_trig_cond_name(fl_trig_cond_t cond);

int       fl_seq_set_track_length(fl_seq_t *seq, uint32_t track, uint32_t length);
int       fl_seq_set_track_clock(fl_seq_t *seq, uint32_t track, uint8_t mul, uint8_t div);
int       fl_seq_set_track_mute(fl_seq_t *seq, uint32_t track, int muted);
int       fl_seq_set_track_transpose(fl_seq_t *seq, uint32_t track, int8_t semitones);
int       fl_seq_set_track_dir(fl_seq_t *seq, uint32_t track, fl_seq_dir_t dir);
int       fl_seq_set_track_aksak(fl_seq_t *seq, uint32_t track, uint8_t aksak_mode);
int       fl_seq_set_track_loop(fl_seq_t *seq, uint32_t track, uint16_t start, uint16_t len);
int       fl_seq_set_track_live_bias(fl_seq_t *seq, uint32_t track, int8_t vel_bias,
                                     float prob_scale, float gate_scale);
int       fl_seq_set_chord_cond(fl_seq_t *seq, const fl_chord_cond_t *cc);
int       fl_seq_set_canon_lane(fl_seq_t *seq, const fl_canon_lane_t *canon);
const char *fl_seq_dir_name(fl_seq_dir_t dir);
int       fl_seq_set_step(fl_seq_t *seq, uint32_t track, uint32_t step, const fl_seq_step_t *data);
int       fl_seq_get_step(const fl_seq_t *seq, uint32_t track, uint32_t step, fl_seq_step_t *out);
void      fl_seq_clear_track(fl_seq_t *seq, uint32_t track);
uint32_t  fl_seq_track_step_index(const fl_seq_t *seq, uint32_t track);
uint64_t  fl_seq_notes_triggered(const fl_seq_t *seq);

/* RT-safe block processor: zero malloc, zero locks, zero I/O. */
void fl_seq_process_block(fl_seq_t *seq, fl_core_t *core, uint32_t frames);

/* Versioned little-endian FLS2 TLV serialization with IEEE CRC-32 validation. */
size_t          fl_seq_save_tlv(const fl_seq_t *seq, uint8_t *buf, size_t capacity);
fl_tlv_status_t fl_seq_load_tlv(fl_seq_t *seq, const uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SEQ_H */
