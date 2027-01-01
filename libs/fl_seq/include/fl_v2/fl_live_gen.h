/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/**
 * Wotja-inspired live generative music engine:
 *  - Inter-track FOLLOW roles (FREE, FOLLOW_PITCH, FOLLOW_CHORD, FOLLOW_RHYTHM)
 *  - Voice archetypes (PATTERN, AMBIENT, DRONE, RHYTHMIC, REPEATER loop-then-mutate)
 *  - 8 bar-quantized live scenes with mute/density/evolve snapshots
 *  - Compact FLMIX CRC-32 TLV + Base64URL `flmix://` seed URI
 * Zero globals, zero heap allocation during RT/bar updates.
 */

#ifndef FL_V2_LIVE_GEN_H
#define FL_V2_LIVE_GEN_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_gen_rules.h"
#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_LIVE_GEN_TRACKS 8u
#define FL_LIVE_GEN_SCENES 8u
#define FL_LIVE_GEN_URI_MAX 1024u
#define FL_LIVE_GEN_MAGIC "FLMX"
#define FL_LIVE_GEN_VERSION 1u

typedef enum fl_gen_role {
    FL_GEN_ROLE_FREE          = 0,
    FL_GEN_ROLE_FOLLOW_PITCH  = 1,
    FL_GEN_ROLE_FOLLOW_CHORD  = 2,
    FL_GEN_ROLE_FOLLOW_RHYTHM = 3,
    FL_GEN_ROLE_COUNT
} fl_gen_role_t;

typedef enum fl_gen_archetype {
    FL_GEN_ARCH_PATTERN  = 0,
    FL_GEN_ARCH_AMBIENT  = 1,
    FL_GEN_ARCH_DRONE    = 2,
    FL_GEN_ARCH_RHYTHMIC = 3,
    FL_GEN_ARCH_REPEATER = 4,
    FL_GEN_ARCH_COUNT
} fl_gen_archetype_t;

typedef struct fl_live_track_cfg {
    uint8_t role;           /* fl_gen_role_t */
    uint8_t archetype;      /* fl_gen_archetype_t */
    uint8_t source_track;   /* Leader track [0..7] for FOLLOW_* */
    uint8_t step_delay;     /* Contrapuntal delay [0..8] steps */
    int8_t  harmonic_offset;/* Diatonic scale-degree offset [-12..+12] */
    uint8_t repeat_bars;    /* Cycles held before mutating in REPEATER [1..16] */
    uint8_t mutate_pct;     /* Mutation percentage after repeat_bars [0..100] */
    uint8_t density_pct;    /* Target hit density [5..100] */
    uint8_t bars_elapsed;   /* Runtime repeater cycle counter */
    uint8_t last_note;      /* Pitch memory for Markov evolution */
    uint8_t rsv[2];
} fl_live_track_cfg_t;

typedef struct fl_live_scene {
    uint8_t mute_mask;       /* Bitmask T1..T8 muted */
    uint8_t density_override;/* 0 = keep track density, 1..100 = override */
    uint8_t root_pc;         /* Root pitch class [0..11] */
    uint8_t scale_id;        /* Scale ID [0..11] */
    float   evolve_drift;    /* [0..1] */
    char    label[16];
} fl_live_scene_t;

typedef struct fl_live_gen {
    fl_gen_rules_t      rules;
    fl_live_track_cfg_t tracks[FL_LIVE_GEN_TRACKS];
    fl_live_scene_t     scenes[FL_LIVE_GEN_SCENES];
    uint8_t             active_scene;
    int8_t              queued_scene; /* -1 = none */
    uint8_t             rsv[2];
    uint32_t            bar_counter;
} fl_live_gen_t;

/** Initialize default live generative state with 8 scenes and musical leader/follower roles. [Control/RT] */
void fl_live_gen_init(fl_live_gen_t *lg, uint64_t seed);

/** Apply current rules, archetypes, and FOLLOW roles onto `seq` tracks (16..64 steps). [Control/RT] */
void fl_live_gen_apply_to_seq(fl_live_gen_t *lg, fl_seq_t *seq, uint32_t length_steps);

/** Advance one bar: promote any queued scene and apply REPEATER/drift mutation safely. [RT-safe] */
void fl_live_gen_on_bar(fl_live_gen_t *lg, fl_seq_t *seq);

/** Queue a scene (`0..7`) for bar-quantized transition. [Control/RT] */
int fl_live_gen_queue_scene(fl_live_gen_t *lg, uint32_t scene_idx);

/** Return static display label for a `fl_gen_role_t`. [Thread-safe] */
const char *fl_live_gen_role_name(fl_gen_role_t role);

/** Return static display label for a `fl_gen_archetype_t`. [Thread-safe] */
const char *fl_live_gen_archetype_name(fl_gen_archetype_t arch);

/** Encode `fl_live_gen_t` to compact little-endian FLMX TLV with IEEE CRC-32. [Control thread] */
size_t fl_live_gen_save_tlv(const fl_live_gen_t *lg, uint8_t *buf, size_t capacity);

/** Decode & CRC-validate FLMX TLV into `lg` (returns 0 on success, < 0 on error). [Control thread] */
int fl_live_gen_load_tlv(fl_live_gen_t *lg, const uint8_t *buf, size_t len);

/** Export compact `flmix://<base64url>` seed URI (null-terminated, `< 1 KB`). [Control thread] */
size_t fl_live_gen_export_uri(const fl_live_gen_t *lg, char *out_uri, size_t capacity);

/** Import and validate a `flmix://<base64url>` seed URI (0 on success, < 0 on error). [Control thread] */
int fl_live_gen_import_uri(fl_live_gen_t *lg, const char *uri);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_LIVE_GEN_H */
