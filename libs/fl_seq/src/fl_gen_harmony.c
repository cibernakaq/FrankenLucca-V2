/* SPDX-License-Identifier: Apache-2.0 */
/* G3:GEN LAB harmony engines: Canon, ChordCond, and Neo-Riemannian Tonnetz Macro. */

#include "fl_gen_internal.h"

#include <stdlib.h>
#include <string.h>

typedef struct fl_canon_snap {
    uint8_t active;
    uint8_t note;
    uint8_t velocity;
    uint8_t gate_pct;
    uint8_t ratchet;
    int8_t  micro_ticks;
} fl_canon_snap_t;

fl_triad_t fl_gen_nr_apply(fl_triad_t triad, fl_nr_op_t op)
{
    uint8_t r = (uint8_t)(triad.root_pc % 12u);
    fl_triad_t out = triad;
    out.root_pc = r;

    switch (op) {
    case FL_NR_OP_P:
        out.quality = (triad.quality == FL_TRIAD_MAJOR) ? FL_TRIAD_MINOR : FL_TRIAD_MAJOR;
        break;
    case FL_NR_OP_L:
        if (triad.quality == FL_TRIAD_MAJOR) {
            out.root_pc = (uint8_t)((r + 4u) % 12u);
            out.quality = FL_TRIAD_MINOR;
        } else {
            out.root_pc = (uint8_t)((r + 8u) % 12u);
            out.quality = FL_TRIAD_MAJOR;
        }
        break;
    case FL_NR_OP_R:
        if (triad.quality == FL_TRIAD_MAJOR) {
            out.root_pc = (uint8_t)((r + 9u) % 12u);
            out.quality = FL_TRIAD_MINOR;
        } else {
            out.root_pc = (uint8_t)((r + 3u) % 12u);
            out.quality = FL_TRIAD_MAJOR;
        }
        break;
    default:
        break;
    }
    return out;
}

void fl_gen_triad_pitches(fl_triad_t triad, uint8_t base_octave_midi, uint8_t out_notes[3])
{
    int32_t third = (triad.quality == FL_TRIAD_MAJOR) ? 4 : 3;
    int32_t root_base = (int32_t)(base_octave_midi - (base_octave_midi % 12u)) +
                        (int32_t)(triad.root_pc % 12u);
    out_notes[0] = fl_gen_clamp_u8(root_base, 0u, 127u);
    out_notes[1] = fl_gen_clamp_u8(root_base + third, 0u, 127u);
    out_notes[2] = fl_gen_clamp_u8(root_base + 7, 0u, 127u);
}

static uint8_t fl_closest_pc_in_range(uint8_t target_pc, int32_t prev_pitch,
                                      int32_t lo, int32_t hi)
{
    int32_t best = lo;
    int32_t best_dist = 1000;
    int32_t note;
    for (note = lo; note <= hi; ++note) {
        if ((note % 12) == (int32_t)(target_pc % 12u)) {
            int32_t dist = note >= prev_pitch ? (note - prev_pitch) : (prev_pitch - note);
            if (dist < best_dist) {
                best_dist = dist;
                best = note;
            }
        }
    }
    return fl_gen_clamp_u8(best, 0u, 127u);
}

static void fl_voice_lead_triad_4(fl_triad_t triad, const uint8_t prev[4], uint8_t out[4])
{
    uint8_t pcs[3];
    static const uint8_t perm[6][3] = {
        { 0u, 1u, 2u }, { 0u, 2u, 1u }, { 1u, 0u, 2u },
        { 1u, 2u, 0u }, { 2u, 0u, 1u }, { 2u, 1u, 0u }
    };
    uint32_t p;
    int32_t best_cost = 100000;
    uint8_t best[4];

    pcs[0] = (uint8_t)(triad.root_pc % 12u);
    pcs[1] = (uint8_t)((triad.root_pc + (triad.quality == FL_TRIAD_MAJOR ? 4u : 3u)) % 12u);
    pcs[2] = (uint8_t)((triad.root_pc + 7u) % 12u);

    /* Bass tracks triad root cleanly within [36..55]. */
    out[0] = fl_closest_pc_in_range(pcs[0], (int32_t)prev[0], 36, 55);
    best[0] = out[0];
    best[1] = prev[1];
    best[2] = prev[2];
    best[3] = prev[3];

    for (p = 0u; p < 6u; ++p) {
        uint8_t cand[4];
        int32_t cost = 0;
        int32_t v;
        cand[0] = out[0];
        cand[1] = fl_closest_pc_in_range(pcs[perm[p][0]], (int32_t)prev[1],
                                         (int32_t)cand[0], 68);
        cand[2] = fl_closest_pc_in_range(pcs[perm[p][1]], (int32_t)prev[2],
                                         (int32_t)cand[1], 79);
        cand[3] = fl_closest_pc_in_range(pcs[perm[p][2]], (int32_t)prev[3],
                                         (int32_t)cand[2], 88);
        for (v = 0; v < 4; ++v) {
            int32_t d = (int32_t)cand[v] - (int32_t)prev[v];
            cost += d >= 0 ? d : -d;
        }
        if (cost < best_cost) {
            best_cost = cost;
            memcpy(best, cand, sizeof(best));
        }
    }
    memcpy(out, best, sizeof(best));
}

int fl_gen_run_canon(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t src_tr = (cfg->src_track < FL_SEQ_MAX_TRACKS) ? (uint32_t)cfg->src_track : 0u;
    uint32_t len = fl_gen_clamp_len(cfg->length);
    fl_canon_snap_t snap[FL_SEQ_MAX_STEPS];
    uint32_t i;
    uint32_t active_src = 0u;
    int32_t pitch_sum = 0;
    int32_t axis = 60;
    int32_t rot;
    int invert = (cfg->canon_flags & FL_GEN_CANON_INVERT) != 0u;
    int retro = (cfg->canon_flags & FL_GEN_CANON_RETROGRADE) != 0u;
    float s_prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 1.0f);

    memset(snap, 0, sizeof(snap));
    for (i = 0u; i < len; ++i) {
        fl_seq_step_t st;
        if (fl_seq_get_step(seq, src_tr, i, &st) && st.active) {
            snap[i].active = 1u;
            snap[i].note = st.note;
            snap[i].velocity = st.velocity > 0u ? st.velocity : 90u;
            snap[i].gate_pct = st.gate_pct >= 1u ? st.gate_pct : 60u;
            snap[i].ratchet = st.ratchet >= 1u ? st.ratchet : 1u;
            snap[i].micro_ticks = st.micro_ticks;
            pitch_sum += (int32_t)st.note;
            active_src++;
        }
    }

    if (active_src == 0u) {
        fl_gen_rng_t rng;
        fl_gen_rng_init(&rng, cfg->seed ^ 0x43414E4Fu);
        for (i = 0u; i < len; i += 2u) {
            int32_t deg = fl_gen_rng_range_i32(&rng, 0, 7);
            snap[i].active = 1u;
            snap[i].note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, deg);
            snap[i].velocity = (uint8_t)fl_gen_rng_range_i32(&rng, 76, 112);
            snap[i].gate_pct = 62u;
            snap[i].ratchet = 1u;
            snap[i].micro_ticks = 0;
            pitch_sum += (int32_t)snap[i].note;
            active_src++;
        }
    }

    if (active_src > 0u) {
        axis = pitch_sum / (int32_t)active_src;
    }

    {
        int64_t r = (int64_t)cfg->rotation % (int64_t)len;
        if (r < 0) {
            r += (int64_t)len;
        }
        rot = (int32_t)r;
    }

    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);

    for (i = 0u; i < len; ++i) {
        uint32_t src_idx = retro ? (len - 1u - i) : i;
        uint32_t dst_idx = (i + (uint32_t)rot) % len;
        fl_seq_step_t st;
        int32_t note;

        if (!snap[src_idx].active) {
            continue;
        }
        note = (int32_t)snap[src_idx].note;
        if (invert) {
            note = 2 * axis - note;
        }
        note += (int32_t)cfg->canon_transpose;

        fl_gen_step_clear(&st);
        st.active = 1u;
        st.note = fl_gen_clamp_u8(note, 0u, 127u);
        st.velocity = snap[src_idx].velocity;
        st.gate_pct = snap[src_idx].gate_pct;
        st.ratchet = snap[src_idx].ratchet;
        st.micro_ticks = snap[src_idx].micro_ticks;
        st.probability = s_prob;
        fl_seq_set_step(seq, track, dst_idx, &st);
    }
    return 1;
}

static fl_triad_t fl_modal_triad_at(uint8_t root_note, fl_gen_scale_t scale, uint32_t deg_idx)
{
    uint8_t r = fl_gen_scale_degree_note(root_note, scale, (int32_t)deg_idx);
    uint8_t t = fl_gen_scale_degree_note(root_note, scale, (int32_t)deg_idx + 2);
    fl_triad_t tr;
    tr.root_pc = (uint8_t)(r % 12u);
    tr.quality = (((int32_t)t - (int32_t)r + 12) % 12 == 4) ? FL_TRIAD_MAJOR : FL_TRIAD_MINOR;
    return tr;
}

int fl_gen_run_chord_cond_ensemble(fl_seq_t *seq, const fl_gen_config_t *cfg)
{
    static const uint8_t prog[8] = { 0u, 5u, 3u, 4u, 0u, 2u, 3u, 4u };
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint32_t rate = fl_gen_clamp_u8((int32_t)cfg->chord_rate, 1u, 64u);
    uint8_t prev[4] = { 48u, 60u, 64u, 67u };
    uint32_t t;
    uint32_t s;
    fl_gen_rng_t rng;

    if (cfg->chord_rate == 0u) {
        rate = 8u;
    }
    fl_gen_rng_init(&rng, cfg->seed ^ 0x43484F52u);
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        fl_seq_clear_track(seq, t);
        fl_seq_set_track_length(seq, t, len);
    }

    for (s = 0u; s < len; s += rate) {
        uint32_t idx = (s / rate) & 7u;
        fl_triad_t tr = fl_modal_triad_at(cfg->root_note, cfg->scale, prog[idx]);
        uint8_t voicing[4];
        if ((fl_gen_rng_u32(&rng) & 7u) == 0u) {
            tr = fl_gen_nr_apply(tr, (fl_nr_op_t)(fl_gen_rng_u32(&rng) % 3u));
        }
        fl_voice_lead_triad_4(tr, prev, voicing);
        memcpy(prev, voicing, sizeof(prev));

        for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
            fl_seq_step_t st;
            uint32_t n = (uint32_t)voicing[t & 3u] + (t >= 4u ? 12u : 0u);
            fl_gen_step_clear(&st);
            st.active = 1u;
            st.note = (uint8_t)(n > 127u ? 127u : n);
            st.velocity = fl_gen_clamp_u8((int32_t)(82u + (t == 0u ? 18u : (t == 3u ? 12u : 0u))),
                                          1u, 127u);
            st.gate_pct = 86u;
            st.ratchet = 1u;
            st.probability = fl_gen_clampf(cfg->step_prob, 0.2f, 1.0f, 1.0f);
            fl_seq_set_step(seq, t, s, &st);
        }
    }
    return 1;
}

int fl_gen_run_chord_cond(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    static const uint8_t prog[8] = { 0u, 5u, 3u, 4u, 0u, 2u, 3u, 4u };
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint32_t rate = cfg->chord_rate > 0u ? fl_gen_clamp_u8((int32_t)cfg->chord_rate, 1u, 64u) : 8u;
    uint8_t prev[4] = { 48u, 60u, 64u, 67u };
    uint8_t voicing[4] = { 48u, 60u, 64u, 67u };
    uint32_t s;
    float s_prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 1.0f);

    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);

    for (s = 0u; s < len; ++s) {
        fl_seq_step_t st;
        if ((s % rate) == 0u) {
            fl_triad_t tr = fl_modal_triad_at(cfg->root_note, cfg->scale, prog[(s / rate) & 7u]);
            fl_voice_lead_triad_4(tr, prev, voicing);
            memcpy(prev, voicing, sizeof(prev));
        }
        if ((s & 1u) != 0u) {
            continue;
        }
        fl_gen_step_clear(&st);
        st.active = 1u;
        st.note = voicing[(s >> 1u) & 3u];
        st.velocity = ((s % rate) == 0u) ? 104u : 78u;
        st.gate_pct = 62u;
        st.ratchet = 1u;
        st.probability = s_prob;
        fl_seq_set_step(seq, track, s, &st);
    }
    return 1;
}

static fl_nr_op_t fl_tonnetz_next_op(uint8_t mode, uint32_t chord_idx,
                                     fl_nr_op_t prev_op, fl_gen_rng_t *rng)
{
    if (mode == 1u) {
        return (chord_idx & 1u) == 0u ? FL_NR_OP_P : FL_NR_OP_L;
    }
    if (mode == 2u) {
        return (chord_idx & 1u) == 0u ? FL_NR_OP_P : FL_NR_OP_R;
    }
    {
        uint32_t r = fl_gen_rng_u32(rng) % 3u;
        fl_nr_op_t op = (fl_nr_op_t)r;
        if (op == prev_op) {
            op = (fl_nr_op_t)((r + 1u) % 3u);
        }
        return op;
    }
}

static float fl_tonnetz_distance_norm(fl_triad_t tonic, fl_triad_t cur)
{
    int32_t d = ((int32_t)cur.root_pc - (int32_t)tonic.root_pc + 12) % 12;
    if (d > 6) {
        d = 12 - d;
    }
    return fl_gen_clampf(((float)d + (cur.quality != tonic.quality ? 0.5f : 0.0f)) / 6.5f,
                         0.0f, 1.0f, 0.0f);
}

int fl_gen_run_tonnetz_ensemble(fl_seq_t *seq, const fl_gen_config_t *cfg)
{
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint32_t rate = cfg->chord_rate > 0u ? fl_gen_clamp_u8((int32_t)cfg->chord_rate, 1u, 64u) : 8u;
    fl_triad_t tonic;
    fl_triad_t cur;
    fl_nr_op_t prev_op = FL_NR_OP_R;
    uint8_t prev_v[4] = { 48u, 60u, 64u, 67u };
    uint32_t chord_idx = 0u;
    uint32_t s;
    uint32_t t;
    fl_gen_rng_t rng;
    float s_prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 1.0f);
    fl_param_id_t pl_param = (cfg->p_lock_param < (uint8_t)FL_PARAM_COUNT)
        ? (fl_param_id_t)cfg->p_lock_param : FL_PARAM_MACRO_0;

    tonic.root_pc = (uint8_t)(cfg->root_note % 12u);
    tonic.quality = (cfg->scale == FL_GEN_SCALE_MINOR_NATURAL ||
                     cfg->scale == FL_GEN_SCALE_DORIAN ||
                     cfg->scale == FL_GEN_SCALE_PHRYGIAN ||
                     cfg->scale == FL_GEN_SCALE_HARMONIC_MINOR)
        ? FL_TRIAD_MINOR : FL_TRIAD_MAJOR;
    cur = tonic;

    fl_gen_rng_init(&rng, cfg->seed ^ 0x544E5A32u);
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        fl_seq_clear_track(seq, t);
        fl_seq_set_track_length(seq, t, len);
    }

    for (s = 0u; s < len; ++s) {
        uint8_t voicing[4];
        if ((s % rate) == 0u) {
            if (chord_idx > 0u) {
                prev_op = fl_tonnetz_next_op(cfg->tonnetz_mode, chord_idx - 1u, prev_op, &rng);
                cur = fl_gen_nr_apply(cur, prev_op);
            }
            fl_voice_lead_triad_4(cur, prev_v, voicing);
            memcpy(prev_v, voicing, sizeof(prev_v));
            chord_idx++;

            /* Track 0: Bass + optional Tonnetz-distance macro p-lock. */
            {
                fl_seq_step_t st;
                fl_gen_step_clear(&st);
                st.active = 1u;
                st.note = voicing[0];
                st.velocity = 100u;
                st.gate_pct = 85u;
                st.ratchet = 1u;
                st.probability = 1.0f;
                if (cfg->enable_plocks) {
                    st.flags = FL_SEQ_STEP_FLAG_PLOCK;
                    st.p_lock_param = (uint8_t)pl_param;
                    st.p_lock_value = fl_param_from_normalized(
                        pl_param, fl_tonnetz_distance_norm(tonic, cur));
                }
                fl_seq_set_step(seq, 0u, s, &st);
            }
            /* Tracks 1 & 2: inner parsimonious triad voices. */
            for (t = 1u; t <= 2u; ++t) {
                fl_seq_step_t st;
                fl_gen_step_clear(&st);
                st.active = 1u;
                st.note = voicing[t];
                st.velocity = 82u;
                st.gate_pct = 88u;
                st.ratchet = 1u;
                st.probability = s_prob;
                fl_seq_set_step(seq, t, s, &st);
            }
        }
        /* Track 3: sparse melodic arpeggio over the active Tonnetz triad. */
        if ((s & 1u) == 0u && fl_gen_rng_unit_f(&rng) <= (0.4f + 0.5f * cfg->density)) {
            fl_seq_step_t st;
            fl_gen_step_clear(&st);
            st.active = 1u;
            st.note = fl_gen_clamp_u8(
                (int32_t)prev_v[1u + (fl_gen_rng_u32(&rng) % 3u)] + 12, 0u, 127u);
            st.velocity = (uint8_t)fl_gen_rng_range_i32(&rng, 70, 112);
            st.gate_pct = 55u;
            st.ratchet = (fl_gen_rng_unit_f(&rng) < cfg->ratchet_prob) ? 2u : 1u;
            st.probability = s_prob;
            fl_seq_set_step(seq, 3u, s, &st);
        }
        /* Tracks 4..7: upper octave doubling & rhythmic counterpoint for 8-track ensemble. */
        if ((s % rate) == 0u) {
            for (t = 4u; t < FL_SEQ_MAX_TRACKS; ++t) {
                fl_seq_step_t st;
                int32_t oct_off = ((t == 4u) ? -12 : ((t == 7u) ? 12 : 0));
                fl_gen_step_clear(&st);
                st.active = 1u;
                st.note = fl_gen_clamp_u8((int32_t)voicing[t & 3u] + oct_off, 0u, 127u);
                st.velocity = (uint8_t)(72u + (t & 3u) * 8u);
                st.gate_pct = 70u;
                st.ratchet = 1u;
                st.probability = s_prob;
                fl_seq_set_step(seq, t, s, &st);
            }
        }
    }
    return 1;
}

int fl_gen_run_tonnetz_macro(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len = fl_gen_clamp_len(cfg->length);
    uint32_t rate = cfg->chord_rate > 0u ? fl_gen_clamp_u8((int32_t)cfg->chord_rate, 1u, 64u) : 8u;
    fl_triad_t tonic;
    fl_triad_t cur;
    fl_nr_op_t prev_op = FL_NR_OP_R;
    uint8_t triad_notes[3];
    uint32_t chord_idx = 0u;
    uint32_t s;
    fl_gen_rng_t rng;
    float s_prob = fl_gen_clampf(cfg->step_prob, 0.0f, 1.0f, 1.0f);
    fl_param_id_t pl_param = (cfg->p_lock_param < (uint8_t)FL_PARAM_COUNT)
        ? (fl_param_id_t)cfg->p_lock_param : FL_PARAM_MACRO_0;

    tonic.root_pc = (uint8_t)(cfg->root_note % 12u);
    tonic.quality = (cfg->scale == FL_GEN_SCALE_MINOR_NATURAL ||
                     cfg->scale == FL_GEN_SCALE_DORIAN ||
                     cfg->scale == FL_GEN_SCALE_PHRYGIAN ||
                     cfg->scale == FL_GEN_SCALE_HARMONIC_MINOR)
        ? FL_TRIAD_MINOR : FL_TRIAD_MAJOR;
    cur = tonic;

    fl_gen_rng_init(&rng, cfg->seed ^ 0x544E5A31u);
    fl_seq_clear_track(seq, track);
    fl_seq_set_track_length(seq, track, len);
    fl_gen_triad_pitches(cur, cfg->root_note, triad_notes);

    for (s = 0u; s < len; ++s) {
        fl_seq_step_t st;
        int is_change = ((s % rate) == 0u);
        if (is_change) {
            if (chord_idx > 0u) {
                prev_op = fl_tonnetz_next_op(cfg->tonnetz_mode, chord_idx - 1u, prev_op, &rng);
                cur = fl_gen_nr_apply(cur, prev_op);
            }
            fl_gen_triad_pitches(cur, cfg->root_note, triad_notes);
            chord_idx++;
        }
        if (!is_change && (s & 1u) != 0u) {
            continue;
        }
        fl_gen_step_clear(&st);
        st.active = 1u;
        st.note = triad_notes[s % 3u];
        st.velocity = is_change ? 104u : 78u;
        st.gate_pct = is_change ? 75u : 52u;
        st.ratchet = 1u;
        st.probability = is_change ? 1.0f : s_prob;
        if (cfg->enable_plocks && is_change) {
            st.flags = FL_SEQ_STEP_FLAG_PLOCK;
            st.p_lock_param = (uint8_t)pl_param;
            st.p_lock_value = fl_param_from_normalized(
                pl_param, fl_tonnetz_distance_norm(tonic, cur));
        }
        fl_seq_set_step(seq, track, s, &st);
    }
    return 1;
}
