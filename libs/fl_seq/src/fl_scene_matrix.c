/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 8x8 Clip Launch Matrix (MPC Live III inspired) — clean-room quantized launch. */

#include "fl_v2/fl_scene_matrix.h"

#include <string.h>

static uint32_t sm_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x5CE7E001u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

void fl_scene_matrix_init(fl_scene_matrix_t *sm, uint32_t seed)
{
    uint32_t r;
    if (sm == NULL) { return; }
    memset(sm, 0, sizeof(*sm));
    sm->rng = seed ? seed : 0x5CE7E001u;
    for (r = 0u; r < FL_SCENE_MAT_ROWS; ++r) {
        sm->active_col[r] = -1;
        sm->queued_col[r] = -1;
    }
}

void fl_scene_matrix_set_clip(fl_scene_matrix_t *sm, uint32_t row, uint32_t col,
                              uint8_t mute_mask, uint8_t bars,
                              fl_clip_follow_t follow, uint32_t seed)
{
    fl_scene_clip_t *cl;
    if (sm == NULL || row >= FL_SCENE_MAT_ROWS || col >= FL_SCENE_MAT_COLS) { return; }
    cl = &sm->clips[row][col];
    cl->populated = 1u;
    cl->mute_mask = mute_mask;
    cl->bars = (bars >= 1u && bars <= 16u) ? bars : 4u;
    cl->follow_action = (uint8_t)follow;
    cl->pattern_seed = seed;
}

void fl_scene_matrix_queue_launch(fl_scene_matrix_t *sm, uint32_t row, uint32_t col)
{
    if (sm == NULL || row >= FL_SCENE_MAT_ROWS || col >= FL_SCENE_MAT_COLS) { return; }
    sm->queued_col[row] = (int8_t)col;
}

void fl_scene_matrix_launch_scene(fl_scene_matrix_t *sm, uint32_t col)
{
    uint32_t r;
    if (sm == NULL || col >= FL_SCENE_MAT_COLS) { return; }
    for (r = 0u; r < FL_SCENE_MAT_ROWS; ++r) {
        if (sm->clips[r][col].populated) { sm->queued_col[r] = (int8_t)col; }
    }
}

void fl_scene_matrix_on_bar(fl_scene_matrix_t *sm)
{
    uint32_t r;
    if (sm == NULL) { return; }
    for (r = 0u; r < FL_SCENE_MAT_ROWS; ++r) {
        if (sm->queued_col[r] >= 0) {
            sm->active_col[r] = sm->queued_col[r];
            sm->queued_col[r] = -1;
            sm->bar_in_clip[r] = 0u;
            continue;
        }
        if (sm->active_col[r] >= 0) {
            const fl_scene_clip_t *cl = &sm->clips[r][sm->active_col[r]];
            sm->bar_in_clip[r]++;
            if (cl->bars > 0u && sm->bar_in_clip[r] >= cl->bars) {
                sm->bar_in_clip[r] = 0u;
                switch ((fl_clip_follow_t)cl->follow_action) {
                case FL_CLIP_FOLLOW_NEXT: sm->active_col[r] = (int8_t)((sm->active_col[r] + 1) % (int)FL_SCENE_MAT_COLS); break;
                case FL_CLIP_FOLLOW_PREV: sm->active_col[r] = (int8_t)((sm->active_col[r] + (int)FL_SCENE_MAT_COLS - 1) % (int)FL_SCENE_MAT_COLS); break;
                case FL_CLIP_FOLLOW_RAND: sm->active_col[r] = (int8_t)(sm_rng(&sm->rng) % FL_SCENE_MAT_COLS); break;
                case FL_CLIP_FOLLOW_STOP: sm->active_col[r] = -1; break;
                case FL_CLIP_FOLLOW_LOOP:
                default: break;
                }
            }
        }
    }
}
