/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Lock-free UI->RT atomic staging bridge for extended modulation parameters
 * (MSEG nodes & BPM sync, LFO advanced, SlopeGen, SMAT slew, Motion Lanes,
 * FL-AUTO lane). Uses formal C11 _Atomic acquire/release & per-item dirty
 * flags + even/odd seqlock generations (Laws #1, #4, #5). Zero globals, zero heap. */

#ifndef FL_V2_CORE_MOD_SYNC_H
#define FL_V2_CORE_MOD_SYNC_H

#include "fl_v2/fl_spsc.h"
#include "fl_v2/fl_voice_mgr.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_mod_sync_mseg_node {
    FL_ATOMIC(uint32_t) seq;
    fl_mseg_node_t      node;
} fl_mod_sync_mseg_node_t;

typedef struct fl_mod_sync_mseg_sync {
    FL_ATOMIC(uint32_t) dirty;
    FL_ATOMIC(uint32_t) seq;
    uint8_t             sync;
    float               div_beats;
} fl_mod_sync_mseg_sync_t;

typedef struct fl_mod_sync_lfo_adv {
    FL_ATOMIC(uint32_t) dirty;
    FL_ATOMIC(uint32_t) seq;
    float               delay_ms;
    float               fade_ms;
    float               phase_offset;
    uint8_t             one_shot;
    float               sh_slew_ms;
} fl_mod_sync_lfo_adv_t;

typedef struct fl_mod_sync_slope {
    FL_ATOMIC(uint32_t) dirty;
    FL_ATOMIC(uint32_t) seq;
    uint8_t             mode;
    float               rate_hz;
    float               shape;
    float               curve;
    float               smooth;
    float               shift;
} fl_mod_sync_slope_t;

typedef struct fl_mod_sync_smat_slew {
    FL_ATOMIC(uint32_t) dirty;
    FL_ATOMIC(uint32_t) seq;
    float               rise_ms;
    float               fall_ms;
} fl_mod_sync_smat_slew_t;

typedef struct fl_mod_sync_motion_cfg {
    FL_ATOMIC(uint32_t) dirty;
    FL_ATOMIC(uint32_t) seq;
    uint8_t             enabled;
    uint8_t             length;
    float               div_beats;
    float               smooth;
} fl_mod_sync_motion_cfg_t;

typedef struct fl_mod_sync_auto_cfg {
    FL_ATOMIC(uint32_t) dirty;
    FL_ATOMIC(uint32_t) seq;
    uint8_t             enabled;
    uint8_t             target_param_id;
    float               rate_bars;
} fl_mod_sync_auto_cfg_t;

typedef struct fl_mod_sync {
    double                  sample_rate;

    /* Global MSEG node template staging (16 nodes). */
    FL_ATOMIC(uint32_t)     mseg_node_dirty[FL_MSEG_MAX_NODES];
    fl_mod_sync_mseg_node_t mseg_nodes[FL_MSEG_MAX_NODES];
    FL_ATOMIC(uint32_t)     mseg_node_count;

    /* Per-track MSEG BPM-sync staging. */
    fl_mod_sync_mseg_sync_t mseg_sync[FL_MAX_TRACKS];

    /* Per-track advanced LFO1/LFO2 staging. */
    fl_mod_sync_lfo_adv_t   lfo_adv[FL_MAX_TRACKS][2];

    /* Per-track 4-phase SlopeGen staging. */
    fl_mod_sync_slope_t     slope[FL_MAX_TRACKS];

    /* Per-track SMAT 40-slot slew staging. */
    fl_mod_sync_smat_slew_t smat_slew[FL_MAX_TRACKS][FL_SMAT_MAX_SLOTS];
    FL_ATOMIC(uint32_t)     smat_slew_any_dirty[FL_MAX_TRACKS];

    /* Per-track Motion Lanes 1..4 staging (atomic step floats + seqlock config). */
    FL_ATOMIC(uint32_t)     motion_step_bits[FL_MAX_TRACKS][FL_MOTION_LANE_COUNT][FL_MOTION_STEPS];
    FL_ATOMIC(uint32_t)     motion_step_dirty[FL_MAX_TRACKS][FL_MOTION_LANE_COUNT];
    fl_mod_sync_motion_cfg_t motion_cfg[FL_MAX_TRACKS][FL_MOTION_LANE_COUNT];

    /* Per-track FL-AUTO 64-point automation lane staging. */
    FL_ATOMIC(uint32_t)     auto_pt_bits[FL_MAX_TRACKS][FL_AUTO_LANE_POINTS];
    FL_ATOMIC(uint32_t)     auto_pt_dirty[FL_MAX_TRACKS];
    FL_ATOMIC(uint32_t)     auto_clear_req[FL_MAX_TRACKS];
    fl_mod_sync_auto_cfg_t  auto_cfg[FL_MAX_TRACKS];
} fl_mod_sync_t;

/** Initialize all atomic shadow staging fields. [Control thread] */
void  fl_mod_sync_init(fl_mod_sync_t *sync, double sample_rate);

/* --- Control/UI-thread lock-free staging setters (never touch voice_mgr) --- */
void  fl_mod_sync_stage_mseg_node(fl_mod_sync_t *sync, uint32_t idx,
                                  const fl_mseg_node_t *node);
void  fl_mod_sync_stage_mseg_bpm_sync(fl_mod_sync_t *sync, uint32_t track_idx,
                                      int bpm_sync, float div_beats);
void  fl_mod_sync_stage_lfo_advanced(fl_mod_sync_t *sync, uint32_t track_idx,
                                     uint32_t lfo_idx, float delay_ms,
                                     float fade_ms, float phase_offset,
                                     int one_shot, float sh_slew_ms);
void  fl_mod_sync_stage_slope_gen(fl_mod_sync_t *sync, uint32_t track_idx,
                                  uint32_t mode, float rate_hz, float shape,
                                  float slope, float smooth, float shift);
int   fl_mod_sync_stage_smat_slew(fl_mod_sync_t *sync, uint32_t track_idx,
                                  uint32_t slot, float rise_ms, float fall_ms);
void  fl_mod_sync_stage_motion_step(fl_mod_sync_t *sync, uint32_t track_idx,
                                    uint32_t lane_idx, uint32_t step_idx,
                                    float val_bipolar);
float fl_mod_sync_read_motion_step(const fl_mod_sync_t *sync, uint32_t track_idx,
                                   uint32_t lane_idx, uint32_t step_idx);
void  fl_mod_sync_stage_motion_config(fl_mod_sync_t *sync, uint32_t track_idx,
                                      uint32_t lane_idx, int enabled,
                                      uint32_t length, float div_beats,
                                      float smooth);
void  fl_mod_sync_stage_auto_config(fl_mod_sync_t *sync, uint32_t track_idx,
                                    int enabled, uint32_t target_param_id,
                                    float rate_bars);
void  fl_mod_sync_stage_auto_point(fl_mod_sync_t *sync, uint32_t track_idx,
                                   uint32_t pt_idx, float val_01);
float fl_mod_sync_read_auto_point(const fl_mod_sync_t *sync, uint32_t track_idx,
                                  uint32_t pt_idx);
void  fl_mod_sync_stage_auto_clear(fl_mod_sync_t *sync, uint32_t track_idx);

/** Apply all pending staged updates onto `vm` (zero alloc, non-blocking). [RT thread] */
void  fl_mod_sync_apply_rt(fl_mod_sync_t *sync, fl_voice_mgr_t *vm);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_CORE_MOD_SYNC_H */
