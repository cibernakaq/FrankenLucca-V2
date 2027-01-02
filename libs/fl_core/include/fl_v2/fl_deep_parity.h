/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Deep Engine Parity state & TLV API (v2.7.0):
 *  - WSEQ 2.0 (4 user slots, 5 independent lanes, dir, sync_div, fit_scale)
 *  - SLICE PRO (16 slices: pitch, gain, rev, choke_grp, time_lock, auto_chop)
 *  - B3 BARS (9 Hammond drawbars 0..8, C/V mode, Leslie mic distance)
 *  - SUBH DIV (4 integer dividers 1..16 + levels)
 *  - SEEDS PRO (4 waypoints + traj/env mode) & VEC ENV (4-stage XY envelope)
 * Zero mutable globals, zero heap allocation in RT accessors. */

#ifndef FL_V2_DEEP_PARITY_H
#define FL_V2_DEEP_PARITY_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_DEEP_WSEQ_SLOTS   4u
#define FL_DEEP_WSEQ_STEPS   16u
#define FL_DEEP_SLICE_COUNT  16u
#define FL_DEEP_B3_BARS      9u
#define FL_DEEP_SUBH_DIVS    4u
#define FL_DEEP_SEED_WPS     4u
#define FL_DEEP_VEC_STAGES   4u
#define FL_DEEP_PARITY_TAG   0x0018u

typedef struct fl_wseq_lane_cfg {
    uint8_t length;       /* 1..16 */
    uint8_t loop_start;   /* 0..15 */
    uint8_t dir;          /* 0=FWD, 1=REV, 2=PING, 3=RND */
    uint8_t fit_scale;    /* 0/1 */
    uint8_t val[FL_DEEP_WSEQ_STEPS]; /* wave/dur_idx/pitch+24/shape/prob */
} fl_wseq_lane_cfg_t;

typedef struct fl_wseq_user_cfg {
    uint8_t            sync_div;  /* 0=FREE, 1=1/32 .. 7=2B */
    uint8_t            rsv[3];
    uint32_t           dice_seed;
    fl_wseq_lane_cfg_t wave;
    fl_wseq_lane_cfg_t timing;
    fl_wseq_lane_cfg_t pitch;
    fl_wseq_lane_cfg_t shape;
    fl_wseq_lane_cfg_t prob;
} fl_wseq_user_cfg_t;

typedef struct fl_slice_item {
    int8_t  pitch_st;     /* -24..+24 */
    uint8_t gain_q7;      /* 0..127 */
    uint8_t reverse;      /* 0/1 */
    uint8_t choke_grp;    /* 0..4 */
    uint8_t start_pct;    /* 0..99 */
    uint8_t rsv[3];
} fl_slice_item_t;

typedef struct fl_slice_pro_cfg {
    uint8_t         time_lock;
    uint8_t         lazy_chop;
    uint8_t         active_slices; /* 1..16 */
    uint8_t         rsv;
    fl_slice_item_t slices[FL_DEEP_SLICE_COUNT];
} fl_slice_pro_cfg_t;

typedef struct fl_b3_bars_cfg {
    uint8_t custom_en;
    uint8_t bars[FL_DEEP_B3_BARS]; /* 0..8 */
    uint8_t cv_mode;               /* 0=AUTO, 1=OFF, 2..7=V1..C3 */
    uint8_t leslie_mic;            /* 0=AUTO, 1=CLOSE, 2=MID, 3=FAR */
} fl_b3_bars_cfg_t;

typedef struct fl_subh_div_cfg {
    uint8_t custom_en;
    uint8_t div[FL_DEEP_SUBH_DIVS]; /* 1..16 */
    uint8_t lvl[FL_DEEP_SUBH_DIVS]; /* 0..127 */
    uint8_t rsv[3];
} fl_subh_div_cfg_t;

typedef struct fl_seeds_pro_cfg {
    uint8_t traj_mode; /* 0=ONCE, 1=LOOP, 2=PING */
    uint8_t env_mode;  /* 0=CLOUD, 1=PLUCK, 2=SWELL, 3=SPARK */
    uint8_t rsv[2];
    float   wp_x[FL_DEEP_SEED_WPS];
    float   wp_y[FL_DEEP_SEED_WPS];
} fl_seeds_pro_cfg_t;

typedef struct fl_vec_env_cfg {
    uint8_t  loop_mode; /* 0=ONCE, 1=LOOP, 2=PING */
    uint8_t  rsv[3];
    float    stage_x[FL_DEEP_VEC_STAGES]; /* -1..+1 */
    float    stage_y[FL_DEEP_VEC_STAGES]; /* -1..+1 */
    uint16_t stage_ms[FL_DEEP_VEC_STAGES]; /* 10..4000 */
} fl_vec_env_cfg_t;

typedef struct fl_deep_parity_state {
    uint8_t            wseq_active_slot;
    uint8_t            rsv[3];
    fl_wseq_user_cfg_t wseq[FL_DEEP_WSEQ_SLOTS];
    fl_slice_pro_cfg_t slice;
    fl_b3_bars_cfg_t   b3;
    fl_subh_div_cfg_t  subh;
    fl_seeds_pro_cfg_t seeds;
    fl_vec_env_cfg_t   vec;
} fl_deep_parity_state_t;

void   fl_deep_parity_init(fl_deep_parity_state_t *st);
void   fl_deep_parity_wseq_dice(fl_wseq_user_cfg_t *cfg, uint32_t seed);
void   fl_deep_parity_slice_auto_chop(fl_slice_pro_cfg_t *cfg, uint32_t num_slices);
size_t fl_deep_parity_save_tlv(const fl_deep_parity_state_t *st, uint8_t *buf, size_t cap);
int    fl_deep_parity_load_tlv(fl_deep_parity_state_t *st, const uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_DEEP_PARITY_H */
