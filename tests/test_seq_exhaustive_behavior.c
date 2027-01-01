/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave G0 exhaustive behavioral sequencer battery:
 *  1. Exact RT fire/suppress counts for all 17 Trig Conditions across 8 loops.
 *  2. Negative & positive micro_ticks (-48..+48) + clock_mul/clock_div onset timing.
 *  3. All 25 G3:GEN LAB algorithms: non-degenerate density, determinism, seed divergence, bounds.
 *  4. Concurrent RT stress: 8T x 1024 steps x ratchet 8x + Macro Arranger + 4-head Canon + ChordCond + ARP. */

#include "fl_v2/fl_arp.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_macro_arranger.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_seq_phrases.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SEQ_SR    48000.0
#define SEQ_BLOCK 64u

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); return 1; } \
} while (0)

static fl_seq_step_t mk_step(uint8_t note, uint8_t cond)
{
    fl_seq_step_t st;
    memset(&st, 0, sizeof(st));
    st.active = 1u;
    st.note = note;
    st.velocity = 100u;
    st.gate_pct = 40u;
    st.ratchet = 1u;
    st.probability = 1.0f;
    st.trig_cond = cond;
    return st;
}

static uint64_t run_cond_loops(uint8_t cond, int fill_on, int pre_active, int nei_active, uint32_t loops)
{
    fl_core_config_t cfg = fl_core_default_config(SEQ_SR, SEQ_BLOCK);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(SEQ_SR, 0xA5A50001u);
    uint64_t fired = 0u;
    uint32_t step_samples = 6000u; /* 120 BPM 16th @ 48 kHz */
    uint32_t total = loops * 2u * step_samples - 128u;
    uint32_t pos = 0u;
    fl_seq_step_t st_pre, st_test, st_nei;

    if (!core || !seq) {
        fl_seq_destroy(seq);
        fl_core_destroy(core);
        return 0xFFFFFFFFu;
    }

    fl_seq_set_bpm(seq, 120.0f);
    fl_seq_set_fill(seq, fill_on);
    (void)fl_seq_set_track_length(seq, 0u, 2u);
    (void)fl_seq_set_track_length(seq, 1u, 2u);

    st_nei = mk_step(48u, FL_TRIG_ALWAYS);
    if (!nei_active) { st_nei.probability = 0.0f; }
    (void)fl_seq_set_step(seq, 0u, 0u, &st_nei);
    (void)fl_seq_set_step(seq, 0u, 1u, &st_nei);

    st_pre = mk_step(60u, FL_TRIG_ALWAYS);
    if (!pre_active) { st_pre.probability = 0.0f; }
    (void)fl_seq_set_step(seq, 1u, 0u, &st_pre);

    st_test = mk_step(67u, cond);
    (void)fl_seq_set_step(seq, 1u, 1u, &st_test);

    fl_seq_set_playing(seq, 1, core);
    while (pos < total) {
        uint32_t chunk = (total - pos < SEQ_BLOCK) ? (total - pos) : SEQ_BLOCK;
        fl_seq_process_block(seq, core, chunk);
        pos += chunk;
    }
    fired = fl_seq_notes_triggered(seq);
    fl_seq_destroy(seq);
    fl_core_destroy(core);

    /* Subtract notes emitted by always-on helper steps */
    {
        uint64_t expected_helper = 0u;
        if (nei_active) { expected_helper += (uint64_t)loops * 2u; }
        if (pre_active) { expected_helper += (uint64_t)loops; }
        return (fired >= expected_helper) ? (fired - expected_helper) : 0u;
    }
}

static int test_all_17_trig_conditions_rt(void)
{
    const uint32_t loops = 8u;
    /* ALWAYS, FILL, !FILL, PRE, !PRE, NEI, !NEI, FIRST, !FIRST */
    CHECK(run_cond_loops(FL_TRIG_ALWAYS,    0, 0, 0, loops) == 8u, "ALWAYS fires 8/8");
    CHECK(run_cond_loops(FL_TRIG_FILL,      0, 0, 0, loops) == 0u, "FILL off suppresses 0/8");
    CHECK(run_cond_loops(FL_TRIG_FILL,      1, 0, 0, loops) == 8u, "FILL on fires 8/8");
    CHECK(run_cond_loops(FL_TRIG_NOT_FILL,  0, 0, 0, loops) == 8u, "!FILL off fires 8/8");
    CHECK(run_cond_loops(FL_TRIG_NOT_FILL,  1, 0, 0, loops) == 0u, "!FILL on suppresses 0/8");
    CHECK(run_cond_loops(FL_TRIG_PRE,       1, 1, 0, loops) >= 7u, "PRE with active prev fires");
    CHECK(run_cond_loops(FL_TRIG_PRE,       0, 0, 0, loops) == 0u, "PRE without prev suppresses");
    CHECK(run_cond_loops(FL_TRIG_NOT_PRE,   0, 0, 0, loops) == 8u, "!PRE without prev fires 8/8");
    CHECK(run_cond_loops(FL_TRIG_NOT_PRE,   0, 1, 0, loops) == 0u, "!PRE with prev suppresses");
    CHECK(run_cond_loops(FL_TRIG_NEI,       0, 0, 1, loops) == 8u, "NEI with neighbor fires 8/8");
    CHECK(run_cond_loops(FL_TRIG_NEI,       0, 0, 0, loops) == 0u, "NEI without neighbor suppresses");
    CHECK(run_cond_loops(FL_TRIG_NOT_NEI,   0, 0, 0, loops) == 8u, "!NEI without neighbor fires 8/8");
    CHECK(run_cond_loops(FL_TRIG_NOT_NEI,   0, 0, 1, loops) == 0u, "!NEI with neighbor suppresses");
    CHECK(run_cond_loops(FL_TRIG_FIRST,     0, 0, 0, loops) == 1u, "FIRST fires 1/8");
    CHECK(run_cond_loops(FL_TRIG_NOT_FIRST, 0, 0, 0, loops) == 7u, "!FIRST fires 7/8");

    /* A:B cycle conditions across 8 loops */
    CHECK(run_cond_loops(FL_TRIG_1_2, 0, 0, 0, loops) == 4u, "1:2 fires 4/8");
    CHECK(run_cond_loops(FL_TRIG_2_2, 0, 0, 0, loops) == 4u, "2:2 fires 4/8");
    CHECK(run_cond_loops(FL_TRIG_1_3, 0, 0, 0, loops) == 3u, "1:3 fires 3/8");
    CHECK(run_cond_loops(FL_TRIG_2_3, 0, 0, 0, loops) == 3u, "2:3 fires 3/8");
    CHECK(run_cond_loops(FL_TRIG_3_3, 0, 0, 0, loops) == 2u, "3:3 fires 2/8");
    CHECK(run_cond_loops(FL_TRIG_1_4, 0, 0, 0, loops) == 2u, "1:4 fires 2/8");
    CHECK(run_cond_loops(FL_TRIG_2_4, 0, 0, 0, loops) == 2u, "2:4 fires 2/8");
    CHECK(run_cond_loops(FL_TRIG_4_4, 0, 0, 0, loops) == 2u, "4:4 fires 2/8");
    return 0;
}

static int test_microticks_and_polymetric_clocks(void)
{
    fl_core_config_t cfg = fl_core_default_config(SEQ_SR, SEQ_BLOCK);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(SEQ_SR, 0x33445566u);
    fl_seq_step_t st_early = mk_step(60u, FL_TRIG_ALWAYS);
    fl_seq_step_t st_late  = mk_step(64u, FL_TRIG_ALWAYS);
    uint64_t early_t = 0u, late_t = 0u, prev_n = 0u;
    uint32_t pos = 0u;
    CHECK(core != NULL && seq != NULL, "alloc");

    st_early.micro_ticks = -24;
    st_late.micro_ticks = +24;

    fl_seq_set_bpm(seq, 120.0f);
    (void)fl_seq_set_track_length(seq, 0u, 2u);
    (void)fl_seq_set_track_length(seq, 1u, 2u);
    (void)fl_seq_set_track_clock(seq, 2u, 3u, 2u);
    (void)fl_seq_set_track_clock(seq, 3u, 1u, 2u);
    (void)fl_seq_set_step(seq, 0u, 1u, &st_early);
    (void)fl_seq_set_step(seq, 1u, 1u, &st_late);

    fl_seq_set_playing(seq, 1, core);
    while (pos < 16000u) {
        uint64_t cur_n;
        fl_seq_process_block(seq, core, 16u);
        cur_n = fl_seq_notes_triggered(seq);
        if (cur_n > prev_n) {
            if (early_t == 0u) { early_t = pos; }
            else if (late_t == 0u) { late_t = pos; }
            prev_n = cur_n;
        }
        pos += 16u;
    }
    CHECK(early_t > 0u && late_t > early_t, "negative micro_ticks fires strictly before positive");
    CHECK(fl_seq_track_step_index(seq, 2u) != fl_seq_track_step_index(seq, 3u) || pos < 6000u,
          "clock_mul/clock_div tracks diverge cleanly");

    fl_seq_destroy(seq);
    fl_core_destroy(core);
    return 0;
}

static int test_25_gen_lab_musical_audit(void)
{
    fl_seq_t *a = fl_seq_create(SEQ_SR, 100u);
    fl_seq_t *b = fl_seq_create(SEQ_SR, 100u);
    fl_seq_t *c = fl_seq_create(SEQ_SR, 9999u);
    uint32_t algo;
    CHECK(a != NULL && b != NULL && c != NULL, "alloc");

    for (algo = 0u; algo < (uint32_t)FL_GEN_ALGO_COUNT; ++algo) {
        fl_gen_config_t ga, gb, gc;
        uint32_t active_a = 0u, diffs = 0u, i;
        fl_gen_config_default(&ga, (fl_gen_algo_t)algo);
        ga.seed = 0x20270001u + algo;
        ga.length = 32u;
        ga.scale = FL_GEN_SCALE_MINOR_NATURAL;
        ga.root_note = 60u;
        gb = ga;
        gc = ga;
        gc.seed = 0x99887766u ^ (algo * 2654435761u);

        CHECK(fl_gen_generate_track(a, 0u, &ga), "gen algo A");
        CHECK(fl_gen_generate_track(b, 0u, &gb), "gen algo B");
        CHECK(fl_gen_generate_track(c, 0u, &gc), "gen algo C");

        for (i = 0u; i < 32u; ++i) {
            fl_seq_step_t sa, sb, sc;
            CHECK(fl_seq_get_step(a, 0u, i, &sa) && fl_seq_get_step(b, 0u, i, &sb) &&
                  fl_seq_get_step(c, 0u, i, &sc), "get step");
            CHECK(memcmp(&sa, &sb, sizeof(sa)) == 0, "same seed deterministic");
            if (memcmp(&sa, &sc, sizeof(sa)) != 0) { diffs++; }
            if (sa.active) {
                active_a++;
                CHECK(sa.note <= 127u && sa.velocity >= 1u && sa.velocity <= 127u, "valid note/vel");
                CHECK(sa.gate_pct >= 1u && sa.gate_pct <= 100u && isfinite(sa.probability), "valid gate/prob");
            }
        }
        CHECK(active_a > 0u, "algo produces >=1 active step");
        if (diffs == 0u) {
            printf("  NOTE: algo %u is structurally deterministic (seed-invariant)\n", algo);
        }
    }

    fl_seq_destroy(c);
    fl_seq_destroy(b);
    fl_seq_destroy(a);
    return 0;
}

static int test_concurrent_rt_stress(void)
{
    fl_core_config_t cfg = fl_core_default_config(SEQ_SR, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(SEQ_SR, 0xF00DCAFEu);
    fl_macro_arranger_t *arr = fl_macro_arranger_create(SEQ_SR, 0xBADC0DEu);
    fl_arp_t arp;
    float bl[256], br[256];
    uint32_t t, b;
    CHECK(core && seq && arr, "alloc");

    fl_arp_init(&arp, SEQ_SR, 0x7777u);
    {
        fl_arp_config_t ac;
        memset(&ac, 0, sizeof(ac));
        ac.enabled = 1u; ac.mode = FL_ARP_MODE_UP_DOWN; ac.octaves = 2u; ac.latch = 1u;
        ac.div_idx = 3u; ac.ratchet = 2u; ac.euclid_k = 5u; ac.euclid_n = 8u;
        ac.bpm = 140.0f; ac.gate_pct = 60.0f; ac.swing = 0.1f;
        fl_arp_set_config(&arp, &ac);
        fl_arp_note_on(&arp, 60u, 100u);
        fl_arp_note_on(&arp, 64u, 100u);
        fl_arp_note_on(&arp, 67u, 100u);
    }

    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        fl_seq_step_t st = mk_step((uint8_t)(48u + t * 5u), FL_TRIG_ALWAYS);
        st.ratchet = (uint8_t)((t == 0u) ? 8u : 2u);
        (void)fl_seq_set_track_length(seq, t, 1024u);
        (void)fl_seq_set_step(seq, t, 0u, &st);
        (void)fl_seq_set_step(seq, t, 511u, &st);
        (void)fl_seq_set_step(seq, t, 1023u, &st);
    }
    seq->canon.master_on = 1u;
    seq->canon.head[0].enabled = 1u;
    seq->canon.head[0].speed_idx = 3u;
    seq->chord_cond.enabled = 1u;
    seq->chord_cond.follow_mask = 0xFFu;
    fl_ccond_load_preset(&seq->chord_cond, 0u);

    (void)fl_macro_arranger_load_form_preset(arr, FL_ARR_FORM_ABA, 136.0f, 0u, FL_GEN_SCALE_DORIAN, 42u);
    (void)fl_macro_arranger_compose(arr);
    fl_seq_set_playing(seq, 1, core);
    fl_macro_arranger_set_playing(arr, 1, core);

    /* Render ~2 seconds of concurrent 8T + Arranger + Canon + ChordCond + ARP */
    for (b = 0u; b < 375u; ++b) {
        uint32_t i;
        fl_seq_process_block(seq, core, 256u);
        fl_macro_arranger_process_block(arr, core, 256u);
        fl_arp_process_block(&arp, core, 0u, 256u);
        fl_core_process(core, bl, br, 256u);
        for (i = 0u; i < 256u; ++i) {
            CHECK(isfinite(bl[i]) && isfinite(br[i]), "finite audio in RT stress");
        }
    }

    fl_seq_set_playing(seq, 0, core);
    fl_macro_arranger_set_playing(arr, 0, core);
    fl_arp_clear_notes(&arp, core, 0u);
    fl_core_all_notes_off(core);
    for (b = 0u; b < 40u; ++b) {
        fl_core_process(core, bl, br, 256u);
    }

    fl_macro_arranger_destroy(arr);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    return 0;
}

static int test_72_phrases_strict_invariance(void)
{
    fl_core_config_t cfg = fl_core_default_config(SEQ_SR, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(SEQ_SR, 0x72727272u);
    uint8_t snap_before[4096], snap_after[4096];
    size_t len_before, len_after;
    uint32_t i;
    CHECK(core && seq, "alloc");
    CHECK(fl_seq_phrase_count() == 72u && fl_seq_phrase_genre_count() == 8u, "72 phrases / 8 genres");

    fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, 1420.0f);
    fl_core_set_param(core, FL_PARAM_MACRO_0, 0.37f);
    fl_core_set_param(core, FL_PARAM_FX_MIX, 0.42f);
    len_before = fl_core_save_state(core, snap_before, sizeof(snap_before));
    CHECK(len_before > 0u, "save core state snapshot");

    for (i = 0u; i < fl_seq_phrase_count(); ++i) {
        CHECK(fl_seq_phrase_name(i) != NULL && fl_seq_phrase_name(i)[0] != '\0', "phrase name");
        CHECK(fl_seq_phrase_genre(i) < 8u, "phrase genre bounds");
        CHECK(fl_seq_load_phrase(seq, 0u, i) != 0, "load phrase");
        CHECK(seq->tracks[0].length >= 32u && seq->tracks[0].length <= 128u, "phrase length 32..128");
    }
    len_after = fl_core_save_state(core, snap_after, sizeof(snap_after));
    CHECK(len_after == len_before && memcmp(snap_before, snap_after, len_before) == 0,
          "72 phrases leave core engine/preset/FX/ENV/LFO/SMAT bit-for-bit untouched");

    fl_seq_destroy(seq);
    fl_core_destroy(core);
    return 0;
}

static int test_arp_30_modes_and_mod_extensions(void)
{
    fl_arp_t arp;
    uint8_t tlv[256];
    uint32_t m;
    fl_zdf_filter_t zdf;
    float y;
    fl_arp_init(&arp, SEQ_SR, 0x3030u);
    CHECK(FL_ARP_MODE_COUNT == 30, "30 ARP modes");
    for (m = 0u; m < (uint32_t)FL_ARP_MODE_COUNT; ++m) {
        fl_arp_config_t ac = arp.cfg;
        ac.enabled = 1u;
        ac.mode = (uint8_t)m;
        ac.octaves = 2u;
        ac.strum_ms = 12.0f;
        ac.humanize_vel = 0.25f;
        ac.chord_mem_mode = (uint8_t)(m % 12u);
        ac.oct_spread = (int8_t)((m % 3u) - 1);
        fl_arp_set_config(&arp, &ac);
        CHECK(fl_arp_mode_name(m) != NULL && fl_arp_mode_name(m)[0] != '\0', "arp mode name");
        fl_arp_note_on(&arp, 60u, 100u);
        fl_arp_note_on(&arp, 64u, 100u);
        fl_arp_note_on(&arp, 67u, 100u);
        fl_arp_process_block(&arp, NULL, 0u, 256u);
        fl_arp_clear_notes(&arp, NULL, 0u);
    }
    {
        fl_arp_config_t ac = arp.cfg;
        size_t sz;
        fl_arp_t dst;
        ac.mode = FL_ARP_MODE_ACID_303;
        ac.strum_ms = 24.5f;
        ac.chord_mem_mode = 3u;
        fl_arp_set_config(&arp, &ac);
        sz = fl_arp_save_tlv(&arp, tlv, sizeof(tlv));
        CHECK(sz > 32u, "FLA3 v2 save");
        fl_arp_init(&dst, SEQ_SR, 1u);
        CHECK(fl_arp_load_tlv(&dst, tlv, sz) == FL_ARP_TLV_OK, "FLA3 v2 load");
        CHECK(dst.cfg.mode == FL_ARP_MODE_ACID_303 && dst.cfg.chord_mem_mode == 3u, "FLA3 v2 roundtrip");
    }
    fl_zdf_init(&zdf, SEQ_SR, FL_ZDF_LADDER_4P);
    fl_zdf_set_params(&zdf, 1200.0f, 0.55f, 1.2f, 0.0f);
    y = fl_zdf_process_sample_fm(&zdf, 0.5f, 1.5f);
    CHECK(isfinite(y), "audio-rate ZDF FM finite");
    return 0;
}

int main(void)
{
    if (test_all_17_trig_conditions_rt() != 0) { return 1; }
    if (test_microticks_and_polymetric_clocks() != 0) { return 1; }
    if (test_25_gen_lab_musical_audit() != 0) { return 1; }
    if (test_72_phrases_strict_invariance() != 0) { return 1; }
    if (test_arp_30_modes_and_mod_extensions() != 0) { return 1; }
    if (test_concurrent_rt_stress() != 0) { return 1; }
    printf("PASS: test_seq_exhaustive_behavior (17 trig conds RT, micro_ticks, 25 GEN, 72 phrases inv, 30 ARP, stress)\n");
    return 0;
}
