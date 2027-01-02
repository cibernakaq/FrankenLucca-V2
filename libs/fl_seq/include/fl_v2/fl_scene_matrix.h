/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room 4x4 quantized Scene Matrix clip launcher (zero globals, zero RT malloc). */

#ifndef FL_V2_SCENE_MATRIX_H
#define FL_V2_SCENE_MATRIX_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SCENE_MAT_ROWS 8u
#define FL_SCENE_MAT_COLS 8u

typedef enum fl_clip_follow {
    FL_CLIP_FOLLOW_LOOP = 0,
    FL_CLIP_FOLLOW_NEXT = 1,
    FL_CLIP_FOLLOW_PREV = 2,
    FL_CLIP_FOLLOW_RAND = 3,
    FL_CLIP_FOLLOW_STOP = 4
} fl_clip_follow_t;

typedef struct fl_scene_clip {
    uint8_t  populated;
    uint8_t  mute_mask;
    uint8_t  follow_action;
    uint8_t  bars;          /* 1..16 */
    uint32_t pattern_seed;
} fl_scene_clip_t;

typedef struct fl_scene_matrix {
    fl_scene_clip_t clips[FL_SCENE_MAT_ROWS][FL_SCENE_MAT_COLS];
    int8_t          active_col[FL_SCENE_MAT_ROWS]; /* -1 = stopped */
    int8_t          queued_col[FL_SCENE_MAT_ROWS]; /* -1 = none */
    uint32_t        bar_in_clip[FL_SCENE_MAT_ROWS];
    uint32_t        rng;
} fl_scene_matrix_t;

void fl_scene_matrix_init(fl_scene_matrix_t *sm, uint32_t seed);
void fl_scene_matrix_set_clip(fl_scene_matrix_t *sm, uint32_t row, uint32_t col,
                              uint8_t mute_mask, uint8_t bars,
                              fl_clip_follow_t follow, uint32_t seed);
void fl_scene_matrix_queue_launch(fl_scene_matrix_t *sm, uint32_t row, uint32_t col);
void fl_scene_matrix_launch_scene(fl_scene_matrix_t *sm, uint32_t col);
void fl_scene_matrix_on_bar(fl_scene_matrix_t *sm);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SCENE_MATRIX_H */
