/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 64-point BPM-synced parameter automation lane (`FL-AUTO`).
 * Zero mutable globals, zero heap allocation, strictly finite & FS-invariant. */

#ifndef FL_V2_AUTO_LANE_H
#define FL_V2_AUTO_LANE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_AUTO_LANE_POINTS 64u

typedef struct fl_auto_lane {
    uint8_t enabled;
    uint8_t target_param_id;
    uint8_t rsv[2];
    float   rate_bars;                    /* [0.25..16.0] bars per full loop */
    float   points[FL_AUTO_LANE_POINTS];  /* normalized [0..1] */
    double  phase;                        /* [0..FL_AUTO_LANE_POINTS) */
    float   cur_val;                      /* last evaluated [0..1] */
} fl_auto_lane_t;

/** Initialize automation lane to safe flat defaults (disabled, MACRO_0, 2 bars). [Control thread] */
void  fl_auto_lane_init(fl_auto_lane_t *lane);
/** Advance lane by `frames` samples with linear interpolation between points. [RT-safe] */
float fl_auto_lane_process(fl_auto_lane_t *lane, double sample_rate, float bpm, uint32_t frames);
/** Reset all 64 points to 0.5 and rewind phase. [Control thread] */
void  fl_auto_lane_clear(fl_auto_lane_t *lane);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_AUTO_LANE_H */
