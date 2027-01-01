/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
#include "fl_v2/fl_auto_lane.h"
#include "fl_v2/fl_params.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static float al_clampf(float v, float lo, float hi)
{
    if (!isfinite(v)) { return lo; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

void fl_auto_lane_init(fl_auto_lane_t *lane)
{
    uint32_t i;
    if (lane == NULL) { return; }
    memset(lane, 0, sizeof(*lane));
    lane->enabled = 0u;
    lane->target_param_id = (uint8_t)FL_PARAM_MACRO_0;
    lane->rate_bars = 2.0f;
    for (i = 0u; i < FL_AUTO_LANE_POINTS; ++i) {
        lane->points[i] = 0.5f;
    }
    lane->phase = 0.0;
    lane->cur_val = 0.5f;
}

void fl_auto_lane_clear(fl_auto_lane_t *lane)
{
    uint32_t i;
    if (lane == NULL) { return; }
    for (i = 0u; i < FL_AUTO_LANE_POINTS; ++i) {
        lane->points[i] = 0.5f;
    }
    lane->phase = 0.0;
    lane->cur_val = 0.5f;
}

float fl_auto_lane_process(fl_auto_lane_t *lane, double sample_rate, float bpm, uint32_t frames)
{
    double safe_sr, safe_bpm, safe_bars, beats_per_sec, pts_per_sec;
    uint32_t i0, i1;
    double frac;
    float v0, v1, out;

    if (lane == NULL) { return 0.5f; }
    if (!lane->enabled) { return al_clampf(lane->cur_val, 0.0f, 1.0f); }

    safe_sr = (isfinite(sample_rate) && sample_rate >= 8000.0) ? sample_rate : 48000.0;
    safe_bpm = (double)al_clampf(bpm, 20.0f, 300.0f);
    safe_bars = (double)al_clampf(lane->rate_bars, 0.25f, 16.0f);

    /* 4/4 bar = 4 beats */
    beats_per_sec = safe_bpm / 60.0;
    pts_per_sec = (beats_per_sec / (safe_bars * 4.0)) * (double)FL_AUTO_LANE_POINTS;
    lane->phase += pts_per_sec * ((double)frames / safe_sr);
    if (!isfinite(lane->phase) || lane->phase < 0.0) {
        lane->phase = 0.0;
    }
    if (lane->phase >= (double)FL_AUTO_LANE_POINTS) {
        lane->phase = fmod(lane->phase, (double)FL_AUTO_LANE_POINTS);
    }

    i0 = (uint32_t)lane->phase % FL_AUTO_LANE_POINTS;
    i1 = (i0 + 1u) % FL_AUTO_LANE_POINTS;
    frac = lane->phase - floor(lane->phase);
    v0 = al_clampf(lane->points[i0], 0.0f, 1.0f);
    v1 = al_clampf(lane->points[i1], 0.0f, 1.0f);
    out = al_clampf(v0 + (float)frac * (v1 - v0), 0.0f, 1.0f);
    lane->cur_val = out;
    return out;
}
