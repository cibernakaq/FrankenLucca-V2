/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Live polymetric controls & step-advance helpers for fl_seq_t (modular companion TU). */

#include "fl_v2/fl_seq.h"

#include <math.h>
#include <string.h>

const char *fl_seq_dir_name(fl_seq_dir_t dir)
{
    static const char *const k_names[FL_SEQ_DIR_COUNT] = { "FWD", "REV", "PING", "RND" };
    if ((int)dir < 0 || (uint32_t)dir >= (uint32_t)FL_SEQ_DIR_COUNT) {
        return "FWD";
    }
    return k_names[(uint32_t)dir];
}

int fl_seq_set_track_dir(fl_seq_t *seq, uint32_t track, fl_seq_dir_t dir)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS ||
        (int)dir < 0 || (uint32_t)dir >= (uint32_t)FL_SEQ_DIR_COUNT) {
        return 0;
    }
    seq->tracks[track].direction = (uint8_t)dir;
    seq->tracks[track].ping_rev = 0u;
    return 1;
}

int fl_seq_set_track_aksak(fl_seq_t *seq, uint32_t track, uint8_t aksak_mode)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS || aksak_mode >= (uint8_t)FL_AKSAK_COUNT) {
        return 0;
    }
    seq->tracks[track].aksak_mode = aksak_mode;
    return 1;
}

int fl_seq_set_track_loop(fl_seq_t *seq, uint32_t track, uint16_t start, uint16_t len)
{
    fl_seq_track_t *tr;
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS || start >= FL_SEQ_MAX_STEPS) {
        return 0;
    }
    tr = &seq->tracks[track];
    if (len == 0u) {
        tr->loop_start = 0u;
        tr->loop_len = 0u;
        return 1;
    }
    if (start >= tr->length) {
        start = (uint16_t)(start % tr->length);
    }
    if ((uint32_t)start + (uint32_t)len > tr->length) {
        len = (uint16_t)(tr->length - (uint32_t)start);
    }
    tr->loop_start = start;
    tr->loop_len = len;
    if (tr->cur_step < (uint32_t)start || tr->cur_step >= (uint32_t)start + (uint32_t)len) {
        tr->cur_step = (uint32_t)start;
    }
    return 1;
}

int fl_seq_set_track_live_bias(fl_seq_t *seq, uint32_t track, int8_t vel_bias,
                               float prob_scale, float gate_scale)
{
    fl_seq_track_t *tr;
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return 0;
    }
    tr = &seq->tracks[track];
    if (vel_bias < -64) { vel_bias = -64; }
    if (vel_bias > 64) { vel_bias = 64; }
    if (!isfinite(prob_scale)) { prob_scale = 1.0f; }
    if (prob_scale < 0.0f) { prob_scale = 0.0f; }
    if (prob_scale > 2.0f) { prob_scale = 2.0f; }
    if (!isfinite(gate_scale)) { gate_scale = 1.0f; }
    if (gate_scale < 0.25f) { gate_scale = 0.25f; }
    if (gate_scale > 2.0f) { gate_scale = 2.0f; }
    tr->vel_bias = vel_bias;
    tr->prob_scale = prob_scale;
    tr->gate_scale = gate_scale;
    return 1;
}

int fl_seq_apply_spice_dice(fl_seq_t *seq, uint32_t track, float spice01, uint32_t seed)
{
    fl_seq_track_t *tr;
    uint32_t s, rng;
    float sp;
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS) { return 0; }
    tr = &seq->tracks[track];
    sp = isfinite(spice01) ? (spice01 < 0.0f ? 0.0f : (spice01 > 1.0f ? 1.0f : spice01)) : 0.0f;
    rng = seed ? seed : 0x591CE001u;
    for (s = 0u; s < tr->length && s < FL_SEQ_MAX_STEPS; ++s) {
        fl_seq_step_t *st = &tr->steps[s];
        int dv;
        rng ^= rng << 13u; rng ^= rng >> 17u; rng ^= rng << 5u;
        if (!st->active) { continue; }
        dv = (int)((rng & 0x1Fu) - 16);
        dv = (int)((float)dv * sp * 1.5f);
        {
            int nv = (int)st->velocity + dv;
            st->velocity = (uint8_t)(nv < 12 ? 12 : (nv > 127 ? 127 : nv));
        }
        if (sp > 0.35f) {
            float p = 1.0f - ((float)((rng >> 8u) & 0xFFu) / 255.0f) * (sp - 0.30f) * 0.8f;
            st->probability = (p < 0.15f) ? 0.15f : (p > 1.0f ? 1.0f : p);
        }
    }
    return 1;
}

int fl_seq_set_chord_cond(fl_seq_t *seq, const fl_chord_cond_t *cc)
{
    if (seq == NULL || cc == NULL) {
        return 0;
    }
    seq->chord_cond = *cc;
    if (seq->chord_cond.count > FL_CCOND_MAX_SLOTS) {
        seq->chord_cond.count = FL_CCOND_MAX_SLOTS;
    }
    return 1;
}

int fl_seq_set_canon_lane(fl_seq_t *seq, const fl_canon_lane_t *canon)
{
    if (seq == NULL || canon == NULL) {
        return 0;
    }
    seq->canon = *canon;
    fl_canon_lane_reset_rt(&seq->canon);
    return 1;
}

uint32_t fl_seq_live_advance_step(fl_seq_track_t *tr, uint32_t rand_u32, int *wrapped)
{
    uint32_t win_start = 0u;
    uint32_t win_len = tr->length > 0u ? tr->length : 1u;
    uint32_t rel, next_rel = 0u;

    if (tr->loop_len > 0u && (uint32_t)tr->loop_start < win_len) {
        win_start = (uint32_t)tr->loop_start;
        win_len = (uint32_t)tr->loop_len;
        if (win_start + win_len > tr->length) {
            win_len = tr->length - win_start;
        }
        if (win_len == 0u) { win_len = 1u; }
    }
    rel = (tr->cur_step >= win_start && tr->cur_step < win_start + win_len)
        ? (tr->cur_step - win_start) : 0u;
    if (wrapped != NULL) { *wrapped = 0; }

    switch ((fl_seq_dir_t)tr->direction) {
    case FL_SEQ_DIR_REV:
        if (rel == 0u) {
            next_rel = win_len - 1u;
            if (wrapped != NULL) { *wrapped = 1; }
        } else {
            next_rel = rel - 1u;
        }
        break;
    case FL_SEQ_DIR_PINGPONG:
        if (win_len <= 1u) {
            next_rel = 0u;
        } else if (!tr->ping_rev) {
            if (rel + 1u >= win_len) {
                tr->ping_rev = 1u;
                next_rel = win_len - 2u;
                if (wrapped != NULL) { *wrapped = 1; }
            } else {
                next_rel = rel + 1u;
            }
        } else {
            if (rel == 0u) {
                tr->ping_rev = 0u;
                next_rel = 1u;
                if (wrapped != NULL) { *wrapped = 1; }
            } else {
                next_rel = rel - 1u;
            }
        }
        break;
    case FL_SEQ_DIR_RANDOM:
        next_rel = rand_u32 % win_len;
        if (next_rel == 0u && wrapped != NULL) { *wrapped = 1; }
        break;
    case FL_SEQ_DIR_FWD:
    default:
        next_rel = (rel + 1u) % win_len;
        if (next_rel == 0u && wrapped != NULL) { *wrapped = 1; }
        break;
    }
    return win_start + next_rel;
}
