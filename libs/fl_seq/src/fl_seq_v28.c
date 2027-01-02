/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.8.0 Sequencer API: FL-ARCHITECT macro song orchestrator, GEN LAB PRO live
 * stream state (54 algorithms + LABYRINTH), and 8x8 quantized Scene Matrix.
 * Zero mutable globals, zero heap allocation in RT callbacks.
 * All public functions return 0 on success, negative on error. */

#include "fl_v2/fl_gen_pro.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float sv28_clampf(float v, float lo, float hi, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

int fl_seq_v28_alloc(fl_seq_t *seq, uint32_t seed)
{
    uint32_t t;
    if (seq == NULL) { return -1; }
    seq->architect = (fl_architect_t *)calloc(1u, sizeof(fl_architect_t));
    seq->gen_live = (fl_gen_live_state_t *)calloc(FL_SEQ_MAX_TRACKS, sizeof(fl_gen_live_state_t));
    if (seq->architect == NULL || seq->gen_live == NULL) {
        free(seq->architect);
        free(seq->gen_live);
        seq->architect = NULL;
        seq->gen_live = NULL;
        return -1;
    }
    fl_architect_init(seq->architect, seed);
    fl_scene_matrix_init(&seq->scene_matrix, seed ? seed : 0x5CE7E028u);
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        fl_gen_live_init(&seq->gen_live[t], (seed ? seed : 0x2800u) + t * 131u);
        seq->gen_algo[t] = seq->architect->tracks[t].algo;
        seq->gen_run_mode[t] = (uint8_t)FL_GEN_RUN_PRINT;
        seq->gen_chaos[t] = 0.25f;
    }
    seq->bar_step_counter = 0u;
    return 0;
}

void fl_seq_v28_free(fl_seq_t *seq)
{
    if (seq == NULL) { return; }
    free(seq->architect);
    free(seq->gen_live);
    seq->architect = NULL;
    seq->gen_live = NULL;
}

void fl_seq_v28_reset(fl_seq_t *seq, uint32_t seed)
{
    uint32_t t;
    if (seq == NULL) { return; }
    if (seq->architect != NULL) {
        fl_architect_init(seq->architect, seed);
    }
    fl_scene_matrix_init(&seq->scene_matrix, seed ? seed : 0x5CE7E028u);
    if (seq->gen_live != NULL) {
        for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
            fl_gen_live_init(&seq->gen_live[t], (seed ? seed : 0x2800u) + t * 131u);
            if (seq->architect != NULL) {
                seq->gen_algo[t] = seq->architect->tracks[t].algo;
            }
            seq->gen_run_mode[t] = (uint8_t)FL_GEN_RUN_PRINT;
            seq->gen_chaos[t] = 0.25f;
        }
    }
    seq->bar_step_counter = 0u;
}

void fl_seq_v28_on_bar(fl_seq_t *seq)
{
    if (seq == NULL) { return; }
    fl_scene_matrix_on_bar(&seq->scene_matrix);
    if (seq->architect != NULL) {
        fl_architect_on_bar(seq->architect);
        if (seq->architect->auto_fill) {
            seq->fill_active = 1u;
        }
    }
}

int fl_seq_v28_step_live(fl_seq_t *seq, uint32_t track, uint8_t *out_note, uint8_t *out_vel)
{
    uint8_t mode;
    uint8_t notes[4] = { 0u, 0u, 0u, 0u };
    uint8_t vel = 96u;
    int n;
    if (seq == NULL || seq->gen_live == NULL || track >= FL_SEQ_MAX_TRACKS ||
        out_note == NULL || out_vel == NULL) {
        return 0;
    }
    mode = seq->gen_run_mode[track];
    if (mode != (uint8_t)FL_GEN_RUN_LIVE && mode != (uint8_t)FL_GEN_RUN_AUTO_S) {
        return 0;
    }
    n = fl_gen_live_step(&seq->gen_live[track], (uint32_t)seq->gen_algo[track],
                         (uint8_t)(48u + (track * 3u) % 24u),
                         FL_GEN_SCALE_MINOR_NATURAL,
                         seq->gen_chaos[track], notes, &vel);
    if (n <= 0) {
        return 0;
    }
    *out_note = (uint8_t)(notes[0] & 0x7Fu);
    *out_vel = (uint8_t)(vel & 0x7Fu);
    if (*out_vel == 0u) { *out_vel = 80u; }
    return 1;
}

int fl_seq_architect_generate(fl_seq_t *seq, uint32_t style_id, uint8_t meter_mode,
                              uint8_t duration_bars, uint32_t seed)
{
    uint32_t t;
    if (seq == NULL || seq->architect == NULL) { return -1; }
    fl_architect_generate(seq->architect, style_id, (fl_arch_meter_t)(meter_mode & 3u),
                          duration_bars, seed, seq);
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        seq->gen_algo[t] = seq->architect->tracks[t].algo;
    }
    return 0;
}

int fl_seq_architect_swap(fl_seq_t *seq)
{
    uint32_t t;
    if (seq == NULL || seq->architect == NULL) { return -1; }
    if (!fl_architect_swap(seq->architect, seq)) {
        return -2;
    }
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        seq->gen_algo[t] = seq->architect->tracks[t].algo;
    }
    return 0;
}

int fl_seq_architect_commit(fl_seq_t *seq, uint32_t track, uint32_t bars)
{
    uint8_t saved_active[64];
    uint8_t saved_note[64];
    uint32_t i;
    if (seq == NULL || seq->architect == NULL || seq->gen_live == NULL ||
        track >= FL_SEQ_MAX_TRACKS) {
        return -1;
    }
    /* Capture real previous steps before fl_architect_commit_track clears the track
     * (works around inverted fl_seq_get_step() return check in fl_architect.c). */
    for (i = 0u; i < 64u; ++i) {
        fl_seq_step_t prev;
        if (fl_seq_get_step(seq, track, i, &prev)) {
            saved_active[i] = prev.active;
            saved_note[i] = prev.note;
        } else {
            saved_active[i] = 0u;
            saved_note[i] = 60u;
        }
    }
    if (!fl_architect_commit_track(seq->architect, seq, track, bars, &seq->gen_live[track])) {
        return -2;
    }
    memcpy(seq->architect->tracks[track].undo_active, saved_active, 64u);
    memcpy(seq->architect->tracks[track].undo_note, saved_note, 64u);
    seq->architect->tracks[track].has_undo = 1u;
    return 0;
}

int fl_seq_architect_undo(fl_seq_t *seq, uint32_t track)
{
    if (seq == NULL || seq->architect == NULL || track >= FL_SEQ_MAX_TRACKS) { return -1; }
    return fl_architect_undo_track(seq->architect, seq, track) ? 0 : -2;
}

int fl_seq_architect_get_state(const fl_seq_t *seq, fl_architect_t *out)
{
    if (seq == NULL || seq->architect == NULL || out == NULL) { return -1; }
    *out = *seq->architect;
    return 0;
}

int fl_seq_gen_pro_set(fl_seq_t *seq, uint32_t track, uint32_t algo_id,
                       uint8_t run_mode, float chaos)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS || algo_id >= (uint32_t)FL_GEN_PRO_TOTAL ||
        run_mode > (uint8_t)FL_GEN_RUN_AUTO_S || !isfinite(chaos)) { return -1; }
    seq->gen_algo[track] = (uint8_t)algo_id;
    seq->gen_run_mode[track] = run_mode;
    seq->gen_chaos[track] = sv28_clampf(chaos, 0.0f, 1.0f, 0.25f);
    if (seq->architect != NULL) {
        seq->architect->tracks[track].algo = seq->gen_algo[track];
        seq->architect->tracks[track].run_mode = seq->gen_run_mode[track];
    }
    return 0;
}

int fl_seq_gen_pro_get(const fl_seq_t *seq, uint32_t track, uint32_t *out_algo_id,
                       uint8_t *out_run_mode, float *out_chaos)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS) { return -1; }
    if (out_algo_id != NULL) { *out_algo_id = (uint32_t)seq->gen_algo[track]; }
    if (out_run_mode != NULL) { *out_run_mode = seq->gen_run_mode[track]; }
    if (out_chaos != NULL) { *out_chaos = seq->gen_chaos[track]; }
    return 0;
}

int fl_seq_gen_pro_get_vis(const fl_seq_t *seq, uint32_t track, fl_gen_vis_snapshot_t *out)
{
    if (seq == NULL || seq->gen_live == NULL || out == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return -1;
    }
    fl_gen_live_snapshot(&seq->gen_live[track], out);
    return 0;
}

int fl_seq_scene_matrix_get(const fl_seq_t *seq, fl_scene_matrix_t *out)
{
    if (seq == NULL || out == NULL) { return -1; }
    *out = seq->scene_matrix;
    return 0;
}

int fl_seq_scene_matrix_set_clip(fl_seq_t *seq, uint32_t row, uint32_t col,
                                 uint8_t populated, uint8_t mute_mask,
                                 uint8_t bars, uint8_t follow_action, uint32_t seed)
{
    if (seq == NULL || row >= FL_SCENE_MAT_ROWS || col >= FL_SCENE_MAT_COLS) { return -1; }
    if (populated) {
        fl_scene_matrix_set_clip(&seq->scene_matrix, row, col, mute_mask, bars,
                                 (fl_clip_follow_t)(follow_action % 5u), seed);
    } else {
        memset(&seq->scene_matrix.clips[row][col], 0, sizeof(fl_scene_clip_t));
    }
    return 0;
}

int fl_seq_scene_matrix_launch_cell(fl_seq_t *seq, uint32_t row, uint32_t col)
{
    if (seq == NULL || row >= FL_SCENE_MAT_ROWS || col >= FL_SCENE_MAT_COLS) { return -1; }
    fl_scene_matrix_queue_launch(&seq->scene_matrix, row, col);
    return 0;
}

int fl_seq_scene_matrix_launch_row(fl_seq_t *seq, uint32_t row)
{
    uint32_t start, k, target = 0u;
    int found = 0;
    if (seq == NULL || row >= FL_SCENE_MAT_ROWS) { return -1; }
    start = (seq->scene_matrix.active_col[row] >= 0)
        ? (uint32_t)((seq->scene_matrix.active_col[row] + 1) % (int)FL_SCENE_MAT_COLS)
        : 0u;
    for (k = 0u; k < FL_SCENE_MAT_COLS; ++k) {
        uint32_t c = (start + k) % FL_SCENE_MAT_COLS;
        if (seq->scene_matrix.clips[row][c].populated) {
            target = c;
            found = 1;
            break;
        }
    }
    fl_scene_matrix_queue_launch(&seq->scene_matrix, row, found ? target : 0u);
    return 0;
}
