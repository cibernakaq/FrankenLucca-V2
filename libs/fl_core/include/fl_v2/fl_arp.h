/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room RT-safe 8-mode Arpeggiator with Bjorklund Euclidean gating,
 * ratcheting, latch, tempo-compressed swing, and FLA3 v1 TLV serialization.
 * Zero globals, zero RT allocation. Equations in docs/ACADEMIC_REFERENCES.md. */

#ifndef FL_V2_ARP_H
#define FL_V2_ARP_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_core fl_core_t;

#define FL_ARP_MAX_HELD    16u
#define FL_ARP_MAX_ACTIVE  16u
#define FL_ARP_MAX_STEPS   32u
#define FL_ARP_DIV_COUNT   10u
#define FL_ARP_TLV_MAGIC   "FLA3"
#define FL_ARP_TLV_VERSION 2u
#define FL_ARP_TLV_HEADER  16u
#define FL_ARP_CHORD_MODES 13u

typedef enum fl_arp_mode {
    FL_ARP_MODE_UP          = 0,
    FL_ARP_MODE_DOWN        = 1,
    FL_ARP_MODE_UP_DOWN     = 2,
    FL_ARP_MODE_DOWN_UP     = 3,
    FL_ARP_MODE_RANDOM      = 4,
    FL_ARP_MODE_AS_PLAYED   = 5,
    FL_ARP_MODE_CHORD       = 6,
    FL_ARP_MODE_EUCLID      = 7,
    FL_ARP_MODE_UP_DOWN_INC = 8,
    FL_ARP_MODE_DOWN_UP_INC = 9,
    FL_ARP_MODE_CONVERGE    = 10,
    FL_ARP_MODE_DIVERGE     = 11,
    FL_ARP_MODE_CONV_DIV    = 12,
    FL_ARP_MODE_THUMB_UP    = 13,
    FL_ARP_MODE_THUMB_DOWN  = 14,
    FL_ARP_MODE_PINKY_UP    = 15,
    FL_ARP_MODE_PINKY_DOWN  = 16,
    FL_ARP_MODE_BROWNIAN    = 17,
    FL_ARP_MODE_EUCLID_CHD  = 18,
    FL_ARP_MODE_POLY_3_2    = 19,
    FL_ARP_MODE_POLY_5_4    = 20,
    FL_ARP_MODE_STRUM_UP    = 21,
    FL_ARP_MODE_STRUM_DOWN  = 22,
    FL_ARP_MODE_BOUNCE      = 23,
    FL_ARP_MODE_OCT_JUMP    = 24,
    FL_ARP_MODE_BASSLINE    = 25,
    FL_ARP_MODE_ACID_303    = 26,
    FL_ARP_MODE_TRANCE_16   = 27,
    FL_ARP_MODE_BROKEN_3    = 28,
    FL_ARP_MODE_HARP_GLISS  = 29,
    FL_ARP_MODE_COUNT       = 30
} fl_arp_mode_t;

typedef enum fl_arp_tlv_status {
    FL_ARP_TLV_OK           = 0,
    FL_ARP_TLV_ERR_NULL     = -1,
    FL_ARP_TLV_ERR_SIZE     = -2,
    FL_ARP_TLV_ERR_MAGIC    = -3,
    FL_ARP_TLV_ERR_VERSION  = -4,
    FL_ARP_TLV_ERR_CRC      = -5,
    FL_ARP_TLV_ERR_RANGE    = -6,
    FL_ARP_TLV_ERR_NONFIN   = -7
} fl_arp_tlv_status_t;

typedef struct fl_arp_config {
    uint8_t enabled;
    uint8_t mode;       /* fl_arp_mode_t */
    uint8_t octaves;    /* [1..4] */
    uint8_t latch;      /* 0 or 1 */
    uint8_t div_idx;    /* [0..9] */
    uint8_t ratchet;    /* [1..4] */
    uint8_t euclid_k;   /* [0..32] */
    uint8_t euclid_n;   /* [1..32] */
    float   bpm;           /* [20..300] */
    float   gate_pct;      /* [5..100] */
    float   swing;         /* [0..0.45] */
    float   strum_ms;      /* [0..80] */
    float   humanize_time; /* [0..1] */
    float   humanize_vel;  /* [0..1] */
    int8_t  oct_spread;    /* [-2..+2] */
    uint8_t chord_mem_mode;/* [0..12] (0=off, 1..12 factory voicings) */
    uint8_t rsv_cfg[2];
} fl_arp_config_t;

typedef struct fl_arp_held_note {
    uint8_t  note;
    uint8_t  velocity;
    uint8_t  phys_down;
    uint8_t  rsv;
    uint32_t order;
} fl_arp_held_note_t;

typedef struct fl_arp_active_note {
    uint8_t  active;
    uint8_t  channel;
    uint8_t  note;
    uint8_t  rsv;
    uint32_t rem_samples;
} fl_arp_active_note_t;

typedef struct fl_arp_vis_telemetry {
    uint32_t step_counter;
    uint32_t euclid_step;
    uint32_t pattern_idx;
    uint32_t held_count;
    uint32_t triggers_fired;
    uint8_t  last_note;
    uint8_t  last_vel;
    uint8_t  enabled;
    uint8_t  mode;
} fl_arp_vis_telemetry_t;

typedef struct fl_arp {
    double               sample_rate;
    fl_arp_config_t      cfg;
    fl_arp_held_note_t   held[FL_ARP_MAX_HELD];
    uint32_t             held_count;
    uint32_t             order_seq;
    fl_arp_active_note_t active[FL_ARP_MAX_ACTIVE];
    uint32_t             euclid_mask;
    uint32_t             euclid_step;
    uint32_t             pattern_idx;
    uint32_t             step_counter;
    uint32_t             sub_idx;
    uint32_t             samples_to_next;
    uint32_t             rng_state;
    uint32_t             triggers_fired;
    int8_t               bounce_dir;
    uint8_t              last_note;
    uint8_t              last_vel;
    uint8_t              rsv;
} fl_arp_t;

/** Initialize an arpeggiator instance with explicit sample rate and PRNG seed. [Control thread] */
void fl_arp_init(fl_arp_t *arp, double sample_rate, uint32_t seed);
/** Reset playback cursors, active notes, and held buffer. [RT-safe] */
void fl_arp_reset(fl_arp_t *arp);
/** Apply validated arpeggiator configuration (mode, octaves, strum, humanize, chord memory). [Control/RT] */
void fl_arp_set_config(fl_arp_t *arp, const fl_arp_config_t *cfg);
/** Push a held MIDI note into the arpeggiator chord buffer. [RT-safe] */
void fl_arp_note_on(fl_arp_t *arp, uint8_t note, uint8_t velocity);
/** Release a held MIDI note (honors Latch mode when active). [RT-safe] */
void fl_arp_note_off(fl_arp_t *arp, uint8_t note);
/** Release all sounding arp notes on `track` and clear held notes. [RT-safe] */
void fl_arp_clear_notes(fl_arp_t *arp, fl_core_t *core, uint32_t track);

/**
 * Advance arpeggiator by `frames` audio samples, emitting note on/off events
 * for `track` into `core`. [RT-safe: zero allocation, zero globals]
 */
void fl_arp_process_block(fl_arp_t *arp, fl_core_t *core,
                          uint32_t track, uint32_t frames);

/** Return human-readable name for arp mode `0..29` (e.g. "UP", "ACID303"). [Thread-safe] */
const char *fl_arp_mode_name(uint32_t mode);
/** Encode arp config into schema-validated FLA3 v2 TLV with IEEE CRC-32. [Control thread] */
size_t fl_arp_save_tlv(const fl_arp_t *arp, uint8_t *buf, size_t cap);
/** Decode FLA3 v1/v2 TLV buffer into `arp` with bounds and CRC checks. [Control thread] */
fl_arp_tlv_status_t fl_arp_load_tlv(fl_arp_t *arp, const uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ARP_H */
