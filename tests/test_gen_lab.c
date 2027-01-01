/* SPDX-License-Identifier: Apache-2.0 */
/* Comprehensive unit & integration tests for G3:GEN LAB (Sprint 3.2). */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_seq.h"

static int g_failures = 0;

#define CHECK(cond, msg)                                                      \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
            g_failures++;                                                     \
        }                                                                     \
    } while (0)

static uint32_t count_active(const fl_seq_t *seq, uint32_t track, uint32_t len)
{
    uint32_t i;
    uint32_t c = 0u;
    for (i = 0u; i < len; ++i) {
        fl_seq_step_t st;
        if (fl_seq_get_step(seq, track, i, &st) && st.active) {
            c++;
        }
    }
    return c;
}

static void verify_track_bounds(const fl_seq_t *seq, uint32_t track, uint32_t len,
                                const char *label)
{
    uint32_t i;
    for (i = 0u; i < len; ++i) {
        fl_seq_step_t st;
        CHECK(fl_seq_get_step(seq, track, i, &st), label);
        if (!st.active && st.note == 0u && st.velocity == 0u &&
            st.gate_pct == 0u && st.ratchet == 0u && st.flags == 0u &&
            st.micro_ticks == 0 && st.probability == 0.0f) {
            continue;
        }
        CHECK(st.note <= 127u, "note <= 127");
        CHECK(st.velocity <= 127u, "velocity <= 127");
        CHECK(st.gate_pct >= 1u && st.gate_pct <= 100u, "gate_pct in [1..100]");
        CHECK(st.ratchet >= 1u && st.ratchet <= FL_SEQ_MAX_RATCHET, "ratchet in [1..8]");
        CHECK(st.micro_ticks >= -48 && st.micro_ticks <= 48, "micro_ticks in [-48..48]");
        CHECK(isfinite(st.probability) && st.probability >= 0.0f && st.probability <= 1.0f,
              "probability in [0..1]");
        CHECK(isfinite(st.p_lock_value), "p_lock_value finite");
    }
}

static int tracks_equal(const fl_seq_t *a, const fl_seq_t *b, uint32_t track, uint32_t len)
{
    uint32_t i;
    for (i = 0u; i < len; ++i) {
        fl_seq_step_t sa;
        fl_seq_step_t sb;
        (void)fl_seq_get_step(a, track, i, &sa);
        (void)fl_seq_get_step(b, track, i, &sb);
        if (memcmp(&sa, &sb, sizeof(sa)) != 0) {
            return 0;
        }
    }
    return 1;
}

static void test_bjorklund_invariants(void)
{
    static const uint32_t cases[8][2] = {
        { 0u, 16u }, { 3u, 8u }, { 5u, 8u }, { 5u, 16u },
        { 7u, 12u }, { 11u, 16u }, { 16u, 16u }, { 37u, 1024u }
    };
    uint8_t mask[FL_SEQ_MAX_STEPS];
    uint8_t mask_rot[FL_SEQ_MAX_STEPS];
    uint32_t c;
    uint32_t i;

    for (c = 0u; c < 8u; ++c) {
        uint32_t k = cases[c][0];
        uint32_t n = cases[c][1];
        uint32_t ret = fl_gen_bjorklund(k, n, 0, mask);
        uint32_t sum = 0u;
        uint32_t expected = (k < n) ? k : n;
        for (i = 0u; i < n; ++i) {
            sum += mask[i] ? 1u : 0u;
        }
        CHECK(ret == expected && sum == expected, "bjorklund sum == min(k, n)");
    }

    /* Tresillo E(3, 8) = [1,0,0,1,0,0,1,0] */
    (void)fl_gen_bjorklund(3u, 8u, 0, mask);
    CHECK(mask[0] == 1u && mask[1] == 0u && mask[2] == 0u && mask[3] == 1u &&
          mask[4] == 0u && mask[5] == 0u && mask[6] == 1u && mask[7] == 0u,
          "E(3,8) Tresillo exact");

    /* Cinquillo E(5, 8) cyclic necklace has 5 hits, rotation invariance check */
    (void)fl_gen_bjorklund(5u, 8u, 0, mask);
    CHECK(mask[0] == 1u && mask[1] == 0u && mask[2] == 1u && mask[3] == 0u &&
          mask[4] == 1u && mask[5] == 1u && mask[6] == 0u && mask[7] == 1u,
          "E(5,8) floor-diff exact");

    (void)fl_gen_bjorklund(5u, 8u, 3, mask_rot);
    for (i = 0u; i < 8u; ++i) {
        CHECK(mask_rot[(i + 3u) % 8u] == mask[i], "bjorklund rotation exact");
    }
    (void)fl_gen_bjorklund(5u, 8u, -5, mask_rot);
    for (i = 0u; i < 8u; ++i) {
        CHECK(mask_rot[(i + 3u) % 8u] == mask[i], "bjorklund negative rotation exact");
    }
}

static int triad_voice_shift(fl_triad_t a, fl_triad_t b)
{
    uint8_t na[3];
    uint8_t nb[3];
    uint8_t pca[3];
    uint8_t pcb[3];
    static const uint8_t perm[6][3] = {
        { 0u, 1u, 2u }, { 0u, 2u, 1u }, { 1u, 0u, 2u },
        { 1u, 2u, 0u }, { 2u, 0u, 1u }, { 2u, 1u, 0u }
    };
    int best = 100;
    uint32_t p;
    uint32_t i;

    fl_gen_triad_pitches(a, 60u, na);
    fl_gen_triad_pitches(b, 60u, nb);
    for (i = 0u; i < 3u; ++i) {
        pca[i] = (uint8_t)(na[i] % 12u);
        pcb[i] = (uint8_t)(nb[i] % 12u);
    }
    for (p = 0u; p < 6u; ++p) {
        int sum = 0;
        for (i = 0u; i < 3u; ++i) {
            int d = ((int)pcb[perm[p][i]] - (int)pca[i] + 12) % 12;
            if (d > 6) {
                d = 12 - d;
            }
            sum += d;
        }
        if (sum < best) {
            best = sum;
        }
    }
    return best;
}

static void test_neo_riemannian_laws(void)
{
    uint32_t r;
    uint32_t q;
    for (r = 0u; r < 12u; ++r) {
        for (q = 0u; q < 2u; ++q) {
            fl_triad_t start;
            fl_triad_t t;
            uint8_t seen[24];
            uint32_t k;

            start.root_pc = (uint8_t)r;
            start.quality = (fl_triad_quality_t)q;

            /* Involutions: P^2 = L^2 = R^2 = I & parsimonious shift <= 2 */
            {
                static const fl_nr_op_t ops[3] = { FL_NR_OP_P, FL_NR_OP_L, FL_NR_OP_R };
                uint32_t oi;
                for (oi = 0u; oi < 3u; ++oi) {
                    fl_triad_t step1 = fl_gen_nr_apply(start, ops[oi]);
                    fl_triad_t step2 = fl_gen_nr_apply(step1, ops[oi]);
                    CHECK(step2.root_pc == start.root_pc && step2.quality == start.quality,
                          "NR op involution == I");
                    CHECK(triad_voice_shift(start, step1) <= 2,
                          "NR op parsimonious voice-leading <= 2");
                }
            }

            /* Hexatonic cycle (PL)^3 = I with 6 distinct triads */
            memset(seen, 0, sizeof(seen));
            t = start;
            for (k = 0u; k < 6u; ++k) {
                uint32_t id = (uint32_t)t.root_pc * 2u + (uint32_t)t.quality;
                CHECK(!seen[id], "hexatonic cycle triad distinct");
                seen[id] = 1u;
                t = fl_gen_nr_apply(t, (k & 1u) == 0u ? FL_NR_OP_P : FL_NR_OP_L);
            }
            CHECK(t.root_pc == start.root_pc && t.quality == start.quality,
                  "hexatonic cycle (PL)^3 == I");

            /* Octatonic cycle (PR)^4 = I with 8 distinct triads */
            memset(seen, 0, sizeof(seen));
            t = start;
            for (k = 0u; k < 8u; ++k) {
                uint32_t id = (uint32_t)t.root_pc * 2u + (uint32_t)t.quality;
                CHECK(!seen[id], "octatonic cycle triad distinct");
                seen[id] = 1u;
                t = fl_gen_nr_apply(t, (k & 1u) == 0u ? FL_NR_OP_P : FL_NR_OP_R);
            }
            CHECK(t.root_pc == start.root_pc && t.quality == start.quality,
                  "octatonic cycle (PR)^4 == I");
        }
    }
}

static void test_all_algos_determinism_and_bounds(void)
{
    fl_seq_t *a = fl_seq_create(48000.0, 101u);
    fl_seq_t *b = fl_seq_create(48000.0, 999u);
    fl_seq_t *c = fl_seq_create(48000.0, 101u);
    uint32_t algo;

    CHECK(a != NULL && b != NULL && c != NULL, "seq create");
    if (a == NULL || b == NULL || c == NULL) {
        fl_seq_destroy(a);
        fl_seq_destroy(b);
        fl_seq_destroy(c);
        return;
    }

    for (algo = 0u; algo < (uint32_t)FL_GEN_ALGO_COUNT; ++algo) {
        fl_gen_config_t cfg;
        fl_gen_config_default(&cfg, (fl_gen_algo_t)algo);
        cfg.length = 64u;
        cfg.seed = 0xCAFE0000u + algo;
        cfg.src_track = 0u;
        cfg.rotation = 3;
        cfg.canon_flags = FL_GEN_CANON_INVERT | FL_GEN_CANON_RETROGRADE;

        /* Self-source canon test on track 0 */
        CHECK(fl_gen_generate_track(a, 0u, &cfg), "gen track A");
        CHECK(fl_gen_generate_track(b, 0u, &cfg), "gen track B");
        CHECK(tracks_equal(a, b, 0u, cfg.length), "identical seed => bit-exact parity");
        CHECK(count_active(a, 0u, cfg.length) > 0u, "generated track non-empty");
        verify_track_bounds(a, 0u, cfg.length, "algo bounds");

        /* Different seed produces variation on stochastic/chaotic generators */
        if (algo == (uint32_t)FL_GEN_ALGO_AKSAK ||
            algo == (uint32_t)FL_GEN_ALGO_FL_PAT_V2 ||
            algo == (uint32_t)FL_GEN_ALGO_SYMBOLIC_GROOVE ||
            algo == (uint32_t)FL_GEN_ALGO_TONNETZ_MACRO ||
            algo == (uint32_t)FL_GEN_ALGO_ACAD_MARKOV ||
            algo == (uint32_t)FL_GEN_ALGO_FRONTIER_CHAOS) {
            cfg.seed = 0xBEEF0000u + algo * 37u;
            CHECK(fl_gen_generate_track(c, 0u, &cfg), "gen track C");
            CHECK(!tracks_equal(a, c, 0u, cfg.length), "different seed => different output");
        }
    }

    /* Full 1024-step Tonnetz Macro ensemble test */
    {
        fl_gen_config_t cfg;
        uint32_t t;
        fl_gen_config_default(&cfg, FL_GEN_ALGO_TONNETZ_MACRO);
        cfg.length = FL_SEQ_MAX_STEPS;
        cfg.chord_rate = 16u;
        cfg.tonnetz_mode = 0u;
        cfg.enable_plocks = 1u;
        CHECK(fl_gen_generate_ensemble(a, &cfg), "tonnetz 1024 ensemble");
        for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
            CHECK(count_active(a, t, FL_SEQ_MAX_STEPS) > 16u, "tonnetz 1024 track populated");
            verify_track_bounds(a, t, FL_SEQ_MAX_STEPS, "tonnetz 1024 bounds");
        }
    }

    fl_seq_destroy(a);
    fl_seq_destroy(b);
    fl_seq_destroy(c);
}

static void test_gen_editor_non_destructive(void)
{
    fl_seq_t *seq = fl_seq_create(48000.0, 77u);
    fl_seq_t *orig = fl_seq_create(48000.0, 77u);
    fl_gen_config_t cfg;
    fl_gen_edit_params_t ep;
    uint32_t before;
    uint32_t i;
    int any_micro = 0;

    CHECK(seq != NULL && orig != NULL, "editor seq create");
    if (seq == NULL || orig == NULL) {
        fl_seq_destroy(seq);
        fl_seq_destroy(orig);
        return;
    }

    fl_gen_config_default(&cfg, FL_GEN_ALGO_FL_PAT_V2);
    cfg.length = 32u;
    cfg.pulses = 11u;
    cfg.groove_amount = 0.0f;
    cfg.root_note = 60u;
    cfg.scale = FL_GEN_SCALE_CHROMATIC;
    CHECK(fl_gen_generate_track(seq, 0u, &cfg), "editor seed pattern");
    CHECK(fl_gen_generate_track(orig, 0u, &cfg), "editor orig pattern");

    /* ROTATE(+5) then ROTATE(-5) == identity */
    memset(&ep, 0, sizeof(ep));
    ep.op = FL_GEN_EDIT_ROTATE;
    ep.shift_steps = 5;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "rotate +5");
    ep.shift_steps = -5;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "rotate -5");
    CHECK(tracks_equal(seq, orig, 0u, cfg.length), "rotate round-trip identity");

    /* RETROGRADE twice == identity */
    memset(&ep, 0, sizeof(ep));
    ep.op = FL_GEN_EDIT_RETROGRADE;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "retrograde 1");
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "retrograde 2");
    CHECK(tracks_equal(seq, orig, 0u, cfg.length), "retrograde involution identity");

    /* INVERT twice around axis 64 == identity */
    memset(&ep, 0, sizeof(ep));
    ep.op = FL_GEN_EDIT_INVERT;
    ep.axis_note = 64u;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "invert 1");
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "invert 2");
    CHECK(tracks_equal(seq, orig, 0u, cfg.length), "invert involution identity");

    /* DENSITY decrease then increase */
    before = count_active(seq, 0u, cfg.length);
    memset(&ep, 0, sizeof(ep));
    ep.op = FL_GEN_EDIT_DENSITY;
    ep.seed = 2026u;
    ep.amount = -0.6f;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "density prune");
    CHECK(count_active(seq, 0u, cfg.length) < before, "density prune decreased active");
    before = count_active(seq, 0u, cfg.length);
    ep.amount = 0.7f;
    ep.root_note = 60u;
    ep.scale = FL_GEN_SCALE_MINOR_NATURAL;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "density fill");
    CHECK(count_active(seq, 0u, cfg.length) > before, "density fill increased active");

    /* HUMANIZE produces non-zero micro_ticks within [-48..48] */
    memset(&ep, 0, sizeof(ep));
    ep.op = FL_GEN_EDIT_HUMANIZE;
    ep.seed = 4242u;
    ep.amount = 0.85f;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "humanize");
    for (i = 0u; i < cfg.length; ++i) {
        fl_seq_step_t st;
        if (fl_seq_get_step(seq, 0u, i, &st) && st.active && st.micro_ticks != 0) {
            any_micro = 1;
        }
    }
    CHECK(any_micro, "humanize produced non-zero micro_ticks");
    verify_track_bounds(seq, 0u, cfg.length, "post-humanize bounds");

    /* MUTATE alters track while preserving bounds */
    CHECK(fl_gen_generate_track(orig, 0u, &cfg), "reset orig for mutate");
    memset(&ep, 0, sizeof(ep));
    ep.op = FL_GEN_EDIT_MUTATE;
    ep.seed = 9001u;
    ep.amount = 0.85f;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "mutate");
    CHECK(!tracks_equal(seq, orig, 0u, cfg.length), "mutate changed steps");
    verify_track_bounds(seq, 0u, cfg.length, "post-mutate bounds");

    /* QUANTIZE_SCALE snaps 100% of notes to C minor pentatonic {0,3,5,7,10} */
    memset(&ep, 0, sizeof(ep));
    ep.op = FL_GEN_EDIT_QUANTIZE_SCALE;
    ep.root_note = 60u;
    ep.scale = FL_GEN_SCALE_PENTATONIC_MINOR;
    CHECK(fl_gen_edit_track(seq, 0u, &ep), "quantize pentatonic minor");
    for (i = 0u; i < cfg.length; ++i) {
        fl_seq_step_t st;
        if (fl_seq_get_step(seq, 0u, i, &st) && st.active) {
            uint8_t pc = (uint8_t)(st.note % 12u);
            CHECK(pc == 0u || pc == 3u || pc == 5u || pc == 7u || pc == 10u,
                  "quantized pitch belongs to pentatonic minor");
        }
    }

    fl_seq_destroy(seq);
    fl_seq_destroy(orig);
}

static void test_tlv_roundtrip_and_audio_render(void)
{
    const size_t tlv_cap = 98304u;
    uint8_t *buf = (uint8_t *)malloc(tlv_cap);
    fl_seq_t *seq = fl_seq_create(48000.0, 31415u);
    fl_seq_t *dec = fl_seq_create(48000.0, 1u);
    fl_core_config_t core_cfg;
    fl_core_t *core;
    fl_gen_config_t cfg;
    size_t saved;
    uint32_t t;
    float out_l[256];
    float out_r[256];
    double energy = 0.0;
    uint32_t total_frames = 0u;
    uint32_t b;
    int all_finite = 1;

    CHECK(buf != NULL && seq != NULL && dec != NULL, "alloc tlv & seq");
    if (buf == NULL || seq == NULL || dec == NULL) {
        free(buf);
        fl_seq_destroy(seq);
        fl_seq_destroy(dec);
        return;
    }

    /* T0: Tonnetz Macro (1024 steps) */
    fl_gen_config_default(&cfg, FL_GEN_ALGO_TONNETZ_MACRO);
    cfg.length = FL_SEQ_MAX_STEPS;
    cfg.chord_rate = 16u;
    cfg.enable_plocks = 1u;
    CHECK(fl_gen_generate_track(seq, 0u, &cfg), "T0 tonnetz 1024");

    /* T1: FL-PAT v2 */
    fl_gen_config_default(&cfg, FL_GEN_ALGO_FL_PAT_V2);
    cfg.length = 16u;
    cfg.pulses = 5u;
    cfg.ratchet_prob = 0.35f;
    CHECK(fl_gen_generate_track(seq, 1u, &cfg), "T1 fl_pat_v2");

    /* T2: Canon derived from T0 */
    fl_gen_config_default(&cfg, FL_GEN_ALGO_CANON);
    cfg.length = 64u;
    cfg.src_track = 0u;
    cfg.rotation = 4;
    cfg.canon_transpose = 7;
    cfg.canon_flags = FL_GEN_CANON_INVERT;
    CHECK(fl_gen_generate_track(seq, 2u, &cfg), "T2 canon");

    /* T3: Frontier Chaos with p-locks */
    fl_gen_config_default(&cfg, FL_GEN_ALGO_FRONTIER_CHAOS);
    cfg.length = 64u;
    cfg.chaos_r = 3.95f;
    cfg.enable_plocks = 1u;
    cfg.p_lock_param = (uint8_t)FL_PARAM_MACRO_0;
    CHECK(fl_gen_generate_track(seq, 3u, &cfg), "T3 chaos");

    saved = fl_seq_save_tlv(seq, buf, tlv_cap);
    CHECK(saved > 16u && saved < tlv_cap, "FLS2 TLV save succeeded");
    CHECK(fl_seq_load_tlv(dec, buf, saved) == FL_TLV_OK, "FLS2 TLV load OK");
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        CHECK(tracks_equal(seq, dec, t, FL_SEQ_MAX_STEPS), "FLS2 TLV exact track parity");
    }

    /* Render 1.5 s at 48 kHz on fl_core_t* driven by decoded sequencer */
    core_cfg = fl_core_default_config(48000.0, 256u);
    core = fl_core_create(&core_cfg);
    CHECK(core != NULL, "fl_core_create");
    if (core != NULL) {
        fl_seq_set_bpm(dec, 140.0f);
        fl_seq_set_playing(dec, 1, core);
        for (b = 0u; b < 282u; ++b) {
            uint32_t i;
            fl_seq_process_block(dec, core, 256u);
            fl_core_process(core, out_l, out_r, 256u);
            for (i = 0u; i < 256u; ++i) {
                if (!isfinite(out_l[i]) || !isfinite(out_r[i])) {
                    all_finite = 0;
                }
                energy += (double)out_l[i] * (double)out_l[i] +
                          (double)out_r[i] * (double)out_r[i];
            }
            total_frames += 256u;
        }
        fl_seq_set_playing(dec, 0, core);
        CHECK(all_finite, "rendered audio strictly finite");
        CHECK(fl_seq_notes_triggered(dec) > 8u, "notes_triggered > 8");
        CHECK(sqrt(energy / (double)(total_frames * 2u)) > 1e-4, "rendered RMS > 1e-4");
        fl_core_destroy(core);
    }

    free(buf);
    fl_seq_destroy(seq);
    fl_seq_destroy(dec);
}

static void test_wave5_priority_and_macro(void)
{
    static const uint8_t k_aksak[3] = { 2u, 2u, 3u };
    fl_seq_t *seq = fl_seq_create(48000.0, 0x2026u);
    uint64_t m64 = fl_gen_aksak64_mask(k_aksak, 3u, 64u);
    fl_seq_step_t st;
    uint32_t t;
    CHECK(seq != NULL, "seq alloc wave5");
    CHECK(m64 != 0u && (m64 & 1u) != 0u && ((m64 >> 2u) & 1u) != 0u && ((m64 >> 4u) & 1u) != 0u,
          "aksak64 2+2+3 bit positions");
    CHECK(fl_gen_parse_fl_pat_v2("X.x. | o r 3X -", seq, 7u, 60u, FL_GEN_SCALE_MINOR_NATURAL) == 1,
          "FL-PAT v2 parse on track 7");
    CHECK(seq->tracks[7].length == 8u, "FL-PAT v2 exact step length == 8");
    CHECK(fl_seq_get_step(seq, 7u, 0u, &st) && st.active && st.velocity == 118u, "FL-PAT v2 accent");
    CHECK(fl_seq_get_step(seq, 7u, 5u, &st) && st.active && st.ratchet == 2u, "FL-PAT v2 ratchet");
    CHECK(fl_gen_macro_compose(seq, 0xABCDu, 60u, FL_GEN_SCALE_DORIAN, 16u) == 1,
          "8-track macro compose");
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        CHECK(seq->tracks[t].length == 16u, "macro compose track length");
    }
    fl_seq_destroy(seq);
}

int main(void)
{
    test_bjorklund_invariants();
    test_neo_riemannian_laws();
    test_all_algos_determinism_and_bounds();
    test_gen_editor_non_destructive();
    test_tlv_roundtrip_and_audio_render();
    test_wave5_priority_and_macro();

    if (g_failures != 0) {
        fprintf(stderr, "test_gen_lab FAILED (%d failure(s))\n", g_failures);
        return 1;
    }
    printf("test_gen_lab PASS\n");
    return 0;
}
