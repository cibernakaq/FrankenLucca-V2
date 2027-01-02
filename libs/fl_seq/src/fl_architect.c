/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* FL-ARCHITECT: Clean-room 8-track full-song generative orchestrator
 *  - 15 curated styles (AUTUMN..WILD)
 *  - 4 temporal structures (4/4, POLY 3457, AKSAK, AMB ENO)
 *  - SPEAC + ITPRA expectation arc (auto_fill on bar N-1)
 *  - Non-destructive RAM SWAP, per-track CMT (1B..64B) & per-track UNDO. */

#include "fl_v2/fl_gen_pro.h"

#include <string.h>

static const char *const k_arch_styles[15] = {
    "AUTUMN", "SHORE",  "WOZZA",   "ORBIT",  "LOOPS",
    "HALO",   "MIRROR", "INTERLK", "CRATE",  "COSMIC",
    "STATIC", "FORGE",  "CHAOS",   "FRACTUR","WILD"
};

static const uint8_t k_style_algos[15][8] = {
    { 41, 37, 34, 33, 47, 45, 35, 39 }, /* AUTUMN */
    { 35, 33, 34, 49, 47, 50, 36, 40 }, /* SHORE */
    { 31, 42, 37, 38, 40, 41, 45, 39 }, /* WOZZA */
    { 33, 32, 39, 48, 50, 51, 34, 40 }, /* ORBIT */
    { 35, 37, 38, 41, 36, 31, 34, 39 }, /* LOOPS */
    { 33, 47, 48, 50, 35, 34, 40, 49 }, /* HALO */
    { 34, 45, 38, 36, 46, 33, 44, 31 }, /* MIRROR */
    { 39, 38, 36, 41, 46, 37, 31, 40 }, /* INTERLK */
    { 41, 43, 31, 36, 42, 38, 40, 53 }, /* CRATE */
    { 50, 49, 33, 35, 51, 40, 52, 34 }, /* COSMIC */
    { 44, 52, 46, 49, 31, 40, 41, 51 }, /* STATIC */
    { 41, 43, 52, 38, 40, 46, 31, 39 }, /* FORGE */
    { 52, 49, 51, 32, 40, 44, 31, 53 }, /* CHAOS */
    { 46, 44, 52, 39, 32, 40, 53, 38 }, /* FRACTUR */
    { 40, 52, 51, 32, 49, 31, 53, 39 }  /* WILD */
};

const char *fl_architect_style_name(uint32_t style_id)
{
    return (style_id < 15u) ? k_arch_styles[style_id] : "AUTUMN";
}

void fl_architect_init(fl_architect_t *ar, uint32_t seed)
{
    uint32_t t;
    if (ar == NULL) { return; }
    memset(ar, 0, sizeof(*ar));
    ar->seed = seed ? seed : 0xA8C41701u;
    ar->duration_bars = 16u;
    ar->speac_en = 1u;
    for (t = 0u; t < 8u; ++t) {
        ar->tracks[t].algo = k_style_algos[0][t];
        ar->tracks[t].run_mode = (t >= 4u) ? FL_GEN_RUN_LIVE : FL_GEN_RUN_AUTO_S;
        ar->tracks[t].density_pct = (uint8_t)(45u + (t & 3u) * 12u);
        ar->tracks[t].length_steps = 16u;
    }
}

void fl_architect_generate(fl_architect_t *ar, uint32_t style_id,
                           fl_arch_meter_t meter, uint8_t duration_bars,
                           uint32_t seed, fl_seq_t *seq)
{
    static const uint8_t k_poly_len[8] = { 12, 16, 20, 28, 12, 16, 20, 28 };
    static const uint8_t k_aksak_len[8] = { 7, 14, 9, 11, 7, 9, 11, 8 };
    static const uint8_t k_eno_len[8] = { 5, 7, 11, 13, 17, 19, 23, 29 };
    uint32_t st = style_id % 15u, t;

    if (ar == NULL) { return; }
    memcpy(ar->swap_tracks, ar->tracks, sizeof(ar->tracks));
    ar->swap_style_id = ar->style_id;
    ar->swap_meter_mode = ar->meter_mode;
    ar->swap_duration_bars = ar->duration_bars;
    ar->swap_seed = ar->seed;
    ar->has_swap = 1u;
    ar->style_id = (uint8_t)st;
    ar->meter_mode = (uint8_t)meter;
    ar->duration_bars = (duration_bars >= 4u && duration_bars <= 64u) ? duration_bars : 16u;
    ar->seed = seed ? seed : (ar->seed + 0x9E37u);
    ar->bar_idx = 0u;
    ar->speac_state = FL_SPEAC_STMT;
    ar->auto_fill = 0u;

    for (t = 0u; t < 8u; ++t) {
        fl_gen_config_t cfg;
        uint32_t len = 16u;
        if (meter == FL_ARCH_METER_POLY_3457) { len = k_poly_len[t]; }
        else if (meter == FL_ARCH_METER_AKSAK) { len = k_aksak_len[t]; }
        else if (meter == FL_ARCH_METER_AMB_ENO) { len = k_eno_len[t]; }

        ar->tracks[t].algo = k_style_algos[st][t];
        ar->tracks[t].length_steps = (uint8_t)len;
        ar->tracks[t].mute = 0u;
        if (seq != NULL && t < FL_SEQ_MAX_TRACKS) {
            fl_gen_config_default(&cfg, FL_GEN_ALGO_AKSAK);
            cfg.seed = ar->seed + t * 131u;
            cfg.length = len;
            cfg.root_note = (uint8_t)(36u + (t * 5u) % 36u);
            cfg.density = (float)ar->tracks[t].density_pct * 0.01f;
            cfg.chaos_r = 0.25f + 0.04f * (float)st;
            (void)fl_gen_pro_generate_track(seq, t, ar->tracks[t].algo, &cfg);
        }
    }
}

int fl_architect_swap(fl_architect_t *ar, fl_seq_t *seq)
{
    fl_arch_track_cfg_t tmp[8];
    uint8_t ts, tm, td;
    uint32_t t, tseed;
    if (ar == NULL || !ar->has_swap) { return 0; }
    memcpy(tmp, ar->tracks, sizeof(tmp));
    memcpy(ar->tracks, ar->swap_tracks, sizeof(tmp));
    memcpy(ar->swap_tracks, tmp, sizeof(tmp));
    ts = ar->style_id; ar->style_id = ar->swap_style_id; ar->swap_style_id = ts;
    tm = ar->meter_mode; ar->meter_mode = ar->swap_meter_mode; ar->swap_meter_mode = tm;
    td = ar->duration_bars; ar->duration_bars = ar->swap_duration_bars; ar->swap_duration_bars = td;
    tseed = ar->seed; ar->seed = ar->swap_seed; ar->swap_seed = tseed;
    if (seq != NULL) {
        for (t = 0u; t < 8u && t < FL_SEQ_MAX_TRACKS; ++t) {
            fl_gen_config_t cfg;
            fl_gen_config_default(&cfg, FL_GEN_ALGO_AKSAK);
            cfg.seed = ar->seed + t * 131u;
            cfg.length = ar->tracks[t].length_steps ? ar->tracks[t].length_steps : 16u;
            cfg.root_note = (uint8_t)(36u + (t * 5u) % 36u);
            (void)fl_gen_pro_generate_track(seq, t, ar->tracks[t].algo, &cfg);
        }
    }
    return 1;
}

void fl_architect_on_bar(fl_architect_t *ar)
{
    uint32_t dur, pos, q;
    if (ar == NULL) { return; }
    dur = (ar->duration_bars >= 4u) ? ar->duration_bars : 16u;
    ar->bar_idx++;
    pos = ar->bar_idx % dur;
    /* Huron (2006) ITPRA expectation fill on final bar N-1 */
    ar->auto_fill = (ar->speac_en && pos == (dur - 1u)) ? 1u : 0u;
    if (ar->speac_en) {
        q = (pos * 5u) / dur;
        ar->speac_state = (uint8_t)((q < 5u) ? q : 4u);
    }
}

int fl_architect_commit_track(fl_architect_t *ar, fl_seq_t *seq,
                              uint32_t track, uint32_t bars,
                              fl_gen_live_state_t *ls)
{
    uint32_t steps, i;
    if (ar == NULL || seq == NULL || ls == NULL || track >= 8u || track >= FL_SEQ_MAX_TRACKS) {
        return 0;
    }
    if (bars < 1u) { bars = 1u; }
    if (bars > 64u) { bars = 64u; }
    steps = bars * 16u;
    if (steps > FL_SEQ_MAX_STEPS) { steps = FL_SEQ_MAX_STEPS; }

    /* Save per-track UNDO snapshot (first 64 steps) */
    for (i = 0u; i < 64u; ++i) {
        fl_seq_step_t prev;
        if (fl_seq_get_step(seq, track, i, &prev) == 0) {
            ar->tracks[track].undo_active[i] = prev.active;
            ar->tracks[track].undo_note[i] = prev.note;
        } else {
            ar->tracks[track].undo_active[i] = 0u;
            ar->tracks[track].undo_note[i] = 60u;
        }
    }
    ar->tracks[track].has_undo = 1u;

    fl_seq_clear_track(seq, track);
    (void)fl_seq_set_track_length(seq, track, steps);
    for (i = 0u; i < steps; ++i) {
        uint8_t notes[4] = { 0, 0, 0, 0 }, vel = 96u;
        int n = fl_gen_live_step(ls, ar->tracks[track].algo,
                                 (uint8_t)(48u + (track * 3u) % 24u),
                                 FL_GEN_SCALE_MINOR_NATURAL, 0.18f, notes, &vel);
        if (n > 0) {
            fl_seq_step_t st;
            memset(&st, 0, sizeof(st));
            st.active = 1u; st.note = notes[0]; st.velocity = vel;
            st.gate_pct = 65u; st.ratchet = 1u; st.probability = 1.0f;
            (void)fl_seq_set_step(seq, track, i, &st);
        }
    }
    return 1;
}

int fl_architect_undo_track(fl_architect_t *ar, fl_seq_t *seq, uint32_t track)
{
    uint32_t i;
    if (ar == NULL || seq == NULL || track >= 8u || track >= FL_SEQ_MAX_TRACKS) { return 0; }
    if (!ar->tracks[track].has_undo) { return 0; }
    for (i = 0u; i < 64u; ++i) {
        fl_seq_step_t st;
        memset(&st, 0, sizeof(st));
        st.active = ar->tracks[track].undo_active[i];
        st.note = ar->tracks[track].undo_note[i];
        st.velocity = 96u; st.gate_pct = 65u; st.ratchet = 1u; st.probability = 1.0f;
        (void)fl_seq_set_step(seq, track, i, &st);
    }
    ar->tracks[track].has_undo = 0u;
    return 1;
}
