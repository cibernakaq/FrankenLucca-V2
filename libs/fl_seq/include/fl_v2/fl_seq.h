/* SPDX-License-Identifier: Apache-2.0 */
/* 1024-step x 4-track RT-safe polymetric sequencer (zero globals, zero RT malloc). */

#ifndef FL_V2_SEQ_H
#define FL_V2_SEQ_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_tlv.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SEQ_MAX_TRACKS         4u
#define FL_SEQ_MAX_STEPS          1024u
#define FL_SEQ_MAX_RATCHET        8u
#define FL_SEQ_MAX_PENDING_OFFS   64u
#define FL_SEQ_MAX_PENDING_RATCH  64u

#define FL_SEQ_STEP_FLAG_NONE     0u
#define FL_SEQ_STEP_FLAG_PLOCK    (1u << 0)

typedef struct fl_seq_step {
    uint8_t active;
    uint8_t note;
    uint8_t velocity;
    uint8_t gate_pct;     /* [1..100] */
    uint8_t ratchet;      /* [1..8] */
    uint8_t flags;        /* FL_SEQ_STEP_FLAG_* */
    int8_t  micro_ticks;  /* [-48..+48] fine offset */
    uint8_t p_lock_param; /* fl_param_id_t index */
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

typedef struct fl_seq_track {
    uint32_t      length;             /* [1..1024] */
    uint8_t       midi_channel;       /* [0..15] */
    uint8_t       clock_mul;          /* [1..16] */
    uint8_t       clock_div;          /* [1..16] */
    uint8_t       muted;              /* 0 or 1 */
    int8_t        transpose;          /* [-48..+48] */
    uint8_t       rsv[3];
    uint32_t      cur_step;
    double        step_accum_samples;
    fl_seq_step_t steps[FL_SEQ_MAX_STEPS];
} fl_seq_track_t;

typedef struct fl_seq {
    double                   sample_rate;
    float                    bpm;              /* [20..300] */
    float                    swing;            /* [0.0..0.45] */
    uint8_t                  playing;
    uint8_t                  rsv[3];
    uint32_t                 rng_seed;
    uint32_t                 rng_state[4];     /* per-instance xoshiro128+ */
    uint64_t                 sample_pos;
    uint64_t                 notes_triggered;
    fl_seq_track_t           tracks[FL_SEQ_MAX_TRACKS];
    fl_seq_pending_off_t     pending_offs[FL_SEQ_MAX_PENDING_OFFS];
    fl_seq_pending_ratchet_t pending_ratchets[FL_SEQ_MAX_PENDING_RATCH];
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

int       fl_seq_set_track_length(fl_seq_t *seq, uint32_t track, uint32_t length);
int       fl_seq_set_track_clock(fl_seq_t *seq, uint32_t track, uint8_t mul, uint8_t div);
int       fl_seq_set_track_mute(fl_seq_t *seq, uint32_t track, int muted);
int       fl_seq_set_track_transpose(fl_seq_t *seq, uint32_t track, int8_t semitones);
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
