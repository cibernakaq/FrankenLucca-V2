/* SPDX-License-Identifier: Apache-2.0 */
/* Decoupled DADSR and MSEG envelopes (FS-invariant, zero globals).
 * Equations & citations recorded in docs/ACADEMIC_REFERENCES.md. */

#ifndef FL_V2_ENV_H
#define FL_V2_ENV_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_env_stage {
    FL_ENV_IDLE    = 0,
    FL_ENV_DELAY   = 1,
    FL_ENV_ATTACK  = 2,
    FL_ENV_HOLD    = 3,
    FL_ENV_DECAY   = 4,
    FL_ENV_SUSTAIN = 5,
    FL_ENV_RELEASE = 6,
    FL_ENV_STEAL   = 7
} fl_env_stage_t;

typedef struct fl_env_dadsr_params {
    float delay_ms;
    float attack_ms;
    float decay_ms;
    float sustain;
    float release_ms;
} fl_env_dadsr_params_t;

typedef struct fl_env_dadsr {
    double                sample_rate;
    fl_env_dadsr_params_t params;
    fl_env_stage_t        stage;
    float                 level;
    float                 attack_coeff;
    float                 decay_coeff;
    float                 release_coeff;
    float                 steal_step;
    float                 hold_ms;        /* DAHDSR optional hold (default 0.0f) */
    float                 attack_curve;   /* [-1..+1] optional curve bias (default 0.0f) */
    float                 decay_curve;
    float                 release_curve;
    uint32_t              delay_remaining;
    uint32_t              hold_remaining;
} fl_env_dadsr_t;

/** Initialize DAHDSR envelope state at `sample_rate`. [Control thread] */
void  fl_env_dadsr_init(fl_env_dadsr_t *env, double sample_rate);
/** Update delay/attack/decay/sustain/release parameters (`ms`, `0..1`). [Control/RT] */
void  fl_env_dadsr_set_params(fl_env_dadsr_t *env, const fl_env_dadsr_params_t *params);
/** Configure optional hold time (ms) and stage curve biases (`-1..+1`). [Control/RT] */
void  fl_env_dadsr_set_hold_and_curves(fl_env_dadsr_t *env, float hold_ms,
                                       float atk_curve, float dec_curve, float rel_curve);
/** Trigger envelope gate-on (retriggers smoothly from current level). [RT-safe] */
void  fl_env_dadsr_gate_on(fl_env_dadsr_t *env);
/** Enter release stage from current level. [RT-safe] */
void  fl_env_dadsr_gate_off(fl_env_dadsr_t *env);
/** Trigger fast anti-click voice-steal ramp to zero. [RT-safe] */
void  fl_env_dadsr_steal(fl_env_dadsr_t *env);
/** Advance envelope by one sample and return value in `[0..1]`. [RT-safe] */
float fl_env_dadsr_next(fl_env_dadsr_t *env);
/** Query whether envelope is still non-idle (`0` or `1`). [RT-safe] */
int   fl_env_dadsr_is_active(const fl_env_dadsr_t *env);

/* ------------------------------------------- Multi-Segment Envelope (MSEG) --- */
#define FL_MSEG_MAX_NODES 16u

typedef enum fl_mseg_flags {
    FL_MSEG_FLAG_NONE       = 0u,
    FL_MSEG_FLAG_LOOP_START = 1u << 0,
    FL_MSEG_FLAG_LOOP_END   = 1u << 1,
    FL_MSEG_FLAG_SUSTAIN    = 1u << 2
} fl_mseg_flags_t;

typedef struct fl_mseg_node {
    float   time_s;
    float   level;
    float   curve;
    uint8_t flags;
} fl_mseg_node_t;

typedef struct fl_env_mseg {
    double         sample_rate;
    fl_mseg_node_t nodes[FL_MSEG_MAX_NODES];
    uint32_t       node_count;
    uint32_t       seg_idx;
    float          seg_pos;
    float          level;
    uint8_t        active;
    uint8_t        gate;
    uint8_t        holding_sustain;
} fl_env_mseg_t;

/** Initialize 16-node Multi-Segment Envelope Generator. [Control thread] */
void  fl_env_mseg_init(fl_env_mseg_t *mseg, double sample_rate);
/** Set one node (`0..15`) with duration, level, curve, and loop/sustain flags. [Control/RT] */
void  fl_env_mseg_set_node(fl_env_mseg_t *mseg, uint32_t idx, const fl_mseg_node_t *node);
/** Set active node count (`2..16`). [Control/RT] */
void  fl_env_mseg_set_count(fl_env_mseg_t *mseg, uint32_t count);
/** Rescale MSEG total cycle duration to sync with `bpm` and `beats_per_cycle`. [Control/RT] */
void  fl_env_mseg_set_bpm_sync(fl_env_mseg_t *mseg, double bpm, double beats_per_cycle);
/** Trigger MSEG playback from node 0. [RT-safe] */
void  fl_env_mseg_gate_on(fl_env_mseg_t *mseg);
/** Release MSEG hold/loop sustain segment. [RT-safe] */
void  fl_env_mseg_gate_off(fl_env_mseg_t *mseg);
/** Advance MSEG by one sample and return output in `[0..1]`. [RT-safe] */
float fl_env_mseg_next(fl_env_mseg_t *mseg);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ENV_H */
