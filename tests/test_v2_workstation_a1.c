/* SPDX-License-Identifier: Apache-2.0 */
/* Verification suite for Sprint V2-A1: 8-track multitimbral, SSS, Dual-Engine
 * Cross-Morph, Dual ZDF, SMAT 40, Smart Mutate + 4-step Undo + A/B,
 * 3-slot Insert FX (#60 DISPR / #61 DYNEQ), BS.1770-4 True-Peak Limiter,
 * 12-encoder fl_hw_panel, and multi-instance isolation. */

#include "fl_hw_panel.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define A1_SR    48000.0
#define A1_BLOCK 256u

static fl_core_t *make_core(void)
{
    fl_core_config_t cfg = fl_core_default_config(A1_SR, A1_BLOCK);
    fl_engines_attach_config(&cfg);
    return fl_core_create(&cfg);
}

static double render_rms(fl_core_t *c, uint32_t blocks, float *out_pk, int *out_finite)
{
    float l[A1_BLOCK], r[A1_BLOCK];
    double sum = 0.0;
    float pk = 0.0f;
    int fin = 1;
    uint32_t b, i;

    for (b = 0u; b < blocks; ++b) {
        fl_core_process(c, l, r, A1_BLOCK);
        for (i = 0u; i < A1_BLOCK; ++i) {
            if (!isfinite(l[i]) || !isfinite(r[i])) {
                fin = 0;
            }
            if (fabsf(l[i]) > pk) { pk = fabsf(l[i]); }
            if (fabsf(r[i]) > pk) { pk = fabsf(r[i]); }
            sum += (double)l[i] * (double)l[i] + (double)r[i] * (double)r[i];
        }
    }
    if (out_pk != NULL) { *out_pk = pk; }
    if (out_finite != NULL) { *out_finite = fin; }
    return sqrt(sum / (double)(blocks * A1_BLOCK * 2u));
}

static int test_8track_and_route_follow(void)
{
    fl_core_t *c = make_core();
    fl_track_telemetry_t t0, t1, t2;
    int fin = 1;
    float pk = 0.0f;
    double rms_both, rms_mute_t1, rms_solo_t0;

    if (c == NULL) { return 0; }
    fl_core_set_track_enabled(c, 1u, 1);
    fl_core_set_track_param(c, 1u, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_VAPRO);
    fl_core_set_track_mix(c, 0u, 0.7f, 0.0f, 0, 0);
    fl_core_set_track_mix(c, 1u, 0.7f, 0.0f, 0, 0);
    fl_core_note_on_track(c, 0u, 60u, 110u);
    fl_core_note_on_track(c, 1u, 67u, 110u);
    rms_both = render_rms(c, 4u, &pk, &fin);
    fl_core_get_track_telemetry(c, 0u, &t0);
    fl_core_get_track_telemetry(c, 1u, &t1);
    fl_core_get_track_telemetry(c, 2u, &t2);
    if (!fin || rms_both < 1e-3 || t0.active_voices == 0u || t1.active_voices == 0u ||
        t2.enabled != 0u || t2.active_voices != 0u || t2.peak_l > 0.0f) {
        fprintf(stderr, "FAIL: 8track basic (fin=%d rms=%.5f v0=%u v1=%u t2=%u/%u)\n",
                fin, rms_both, t0.active_voices, t1.active_voices, t2.enabled, t2.active_voices);
        fl_core_destroy(c);
        return 0;
    }

    /* Solo T0 & mute T1 should isolate T0 cleanly. */
    fl_core_set_track_mix(c, 1u, 0.7f, 0.0f, 1, 0);
    rms_mute_t1 = render_rms(c, 4u, &pk, &fin);
    fl_core_set_track_mix(c, 0u, 0.7f, 0.0f, 0, 1);
    rms_solo_t0 = render_rms(c, 4u, &pk, &fin);
    if (!fin || rms_mute_t1 < 1e-4 || rms_solo_t0 < 1e-4) {
        fprintf(stderr, "FAIL: mute/solo rms=%.5f/%.5f\n", rms_mute_t1, rms_solo_t0);
        fl_core_destroy(c);
        return 0;
    }

    /* ROUTE_FOLW: ch0 follows active_track=1. */
    fl_core_all_notes_off(c);
    (void)render_rms(c, 12u, NULL, NULL);
    fl_core_set_track_mix(c, 0u, 0.7f, 0.0f, 0, 0);
    fl_core_set_track_mix(c, 1u, 0.7f, 0.0f, 0, 0);
    fl_core_set_route_follow(c, 1);
    fl_core_set_active_track(c, 1u);
    fl_core_note_on_ch(c, 0u, 64u, 110u);
    (void)render_rms(c, 4u, &pk, &fin);
    fl_core_get_track_telemetry(c, 1u, &t1);
    if (t1.active_voices == 0u) {
        fprintf(stderr, "FAIL: ROUTE_FOLW did not route ch0 to T1\n");
        fl_core_destroy(c);
        return 0;
    }
    fl_core_destroy(c);
    return 1;
}

static int test_sss_seamless_switch(void)
{
    fl_core_t *c = make_core();
    float l[A1_BLOCK], r[A1_BLOCK];
    double tail_rms = 0.0;
    uint32_t i;

    if (c == NULL) { return 0; }
    fl_core_set_param(c, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_POLYBLEP);
    fl_core_set_param(c, FL_PARAM_ENV_RELEASE_MS, 400.0f);
    fl_core_note_on(c, 57u, 110u);
    (void)render_rms(c, 6u, NULL, NULL);

    /* Switch engine while note is actively ringing — SSS must preserve voice tail! */
    fl_core_set_param(c, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_VAPRO);
    fl_core_process(c, l, r, A1_BLOCK);
    for (i = 0u; i < A1_BLOCK; ++i) {
        if (!isfinite(l[i]) || !isfinite(r[i])) { fl_core_destroy(c); return 0; }
        tail_rms += (double)l[i] * l[i] + (double)r[i] * r[i];
    }
    tail_rms = sqrt(tail_rms / (double)(A1_BLOCK * 2u));
    if (tail_rms < 1e-3 || fl_core_active_voices(c) == 0u) {
        fprintf(stderr, "FAIL: SSS killed ringing voice (tail_rms=%.5f voices=%u)\n",
                tail_rms, fl_core_active_voices(c));
        fl_core_destroy(c);
        return 0;
    }
    fl_core_note_on(c, 64u, 110u);
    (void)render_rms(c, 4u, NULL, NULL);
    fl_core_destroy(c);
    return 1;
}

static int test_dual_engine_morph(void)
{
    double rms[3];
    float morphs[3] = { 0.0f, 0.5f, 1.0f };
    int k;
    for (k = 0; k < 3; ++k) {
        fl_core_t *c = make_core();
        int fin = 1;
        if (c == NULL) { return 0; }
        fl_core_set_param(c, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_POLYBLEP);
        fl_core_set_param(c, FL_PARAM_ENGINE_B_ID, (float)FL_ENGINE_VAPRO);
        fl_core_set_param(c, FL_PARAM_ENGINE_MORPH, morphs[k]);
        fl_core_note_on(c, 60u, 110u);
        rms[k] = render_rms(c, 6u, NULL, &fin);
        fl_core_destroy(c);
        if (!fin || rms[k] < 1e-3) {
            fprintf(stderr, "FAIL: dual-engine morph=%.1f rms=%.5f fin=%d\n", morphs[k], rms[k], fin);
            return 0;
        }
    }
    return 1;
}

static int test_dual_zdf_routing(void)
{
    double rms_mode[4];
    int rt;
    for (rt = 0; rt < 4; ++rt) {
        fl_core_t *c = make_core();
        int fin = 1;
        if (c == NULL) { return 0; }
        fl_core_set_param(c, FL_PARAM_FILTER_ENABLED, 1.0f);
        fl_core_set_param(c, FL_PARAM_FILTER_CUTOFF, 900.0f);
        fl_core_set_param(c, FL_PARAM_FILTER_MODE, (float)FL_ZDF_LADDER_4P);
        fl_core_set_param(c, FL_PARAM_FILTER2_ENABLED, 1.0f);
        fl_core_set_param(c, FL_PARAM_FILTER2_CUTOFF, 2400.0f);
        fl_core_set_param(c, FL_PARAM_FILTER2_MODE, (float)FL_ZDF_SVF_HP);
        fl_core_set_param(c, FL_PARAM_FILTER_ROUTING, (float)rt);
        fl_core_note_on(c, 48u, 115u);
        rms_mode[rt] = render_rms(c, 8u, NULL, &fin);
        fl_core_destroy(c);
        if (!fin || rms_mode[rt] < 1e-5) {
            fprintf(stderr, "FAIL: dual ZDF route=%d rms=%.5f fin=%d\n", rt, rms_mode[rt], fin);
            return 0;
        }
    }
    return 1;
}

static int test_smat40_and_mod_telemetry(void)
{
    fl_core_t *c = make_core();
    float dsts[FL_MOD_DST_COUNT];
    int ok, fin = 1;
    uint32_t i;

    if (c == NULL) { return 0; }
    ok = fl_core_set_smat_slot_ex(c, 0u, 39u, FL_MOD_SRC_LFO1, FL_MOD_DST_FILTER_CUTOFF,
                                  FL_MOD_SRC_NONE, 0.8f, FL_MOD_CURVE_EXP, FL_MOD_POL_UNI, 0);
    if (!ok) { fl_core_destroy(c); return 0; }
    fl_core_set_param(c, FL_PARAM_LFO1_RATE_HZ, 5.0f);
    fl_core_set_param(c, FL_PARAM_FILTER_ENABLED, 1.0f);
    fl_core_note_on(c, 60u, 110u);
    (void)render_rms(c, 8u, NULL, &fin);
    fl_core_get_mod_telemetry(c, 0u, dsts);
    if (!fin || dsts[FL_MOD_DST_FILTER_CUTOFF] <= 0.0f) {
        fprintf(stderr, "FAIL: SMAT 40 telemetry cut_mod=%.5f\n", dsts[FL_MOD_DST_FILTER_CUTOFF]);
        fl_core_destroy(c);
        return 0;
    }

    /* Bypassed slot must contribute zero. */
    (void)fl_core_set_smat_slot_ex(c, 0u, 39u, FL_MOD_SRC_LFO1, FL_MOD_DST_PAN,
                                   FL_MOD_SRC_NONE, 1.0f, FL_MOD_CURVE_STEP, FL_MOD_POL_ABS, 1);
    (void)render_rms(c, 4u, NULL, &fin);
    fl_core_get_mod_telemetry(c, 0u, dsts);
    if (fabsf(dsts[FL_MOD_DST_PAN]) > 1e-4f) {
        fprintf(stderr, "FAIL: bypassed SMAT slot leaked pan=%.5f\n", dsts[FL_MOD_DST_PAN]);
        fl_core_destroy(c);
        return 0;
    }
    /* Verify all 40 slots accept valid TLV round-trip. */
    {
        uint8_t tlv[4096];
        size_t n;
        for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
            (void)fl_core_set_smat_slot_ex(c, 0u, i, FL_MOD_SRC_LFO2, FL_MOD_DST_MACRO_0,
                                           FL_MOD_SRC_NONE, 0.25f, FL_MOD_CURVE_SCRV, FL_MOD_POL_GATE, 0);
        }
        n = fl_core_save_state(c, tlv, sizeof(tlv));
        if (n == 0u || fl_core_load_state(c, tlv, n) != FL_TLV_OK) {
            fprintf(stderr, "FAIL: SMAT 40 TLV roundtrip n=%zu\n", n);
            fl_core_destroy(c);
            return 0;
        }
    }
    fl_core_destroy(c);
    return 1;
}

static int test_mutate_undo_and_ab(void)
{
    fl_core_t *c = make_core();
    fl_mutate_config_t cfg;
    float orig_cut, orig_det, mut_cut;
    int i;

    if (c == NULL) { return 0; }
    orig_cut = fl_core_get_track_param(c, 0u, FL_PARAM_FILTER_CUTOFF);
    orig_det = fl_core_get_track_param(c, 0u, FL_PARAM_OSC_DETUNE_CENTS);
    fl_core_compare_capture_a(c, 0u);

    fl_mutate_config_default(&cfg);
    cfg.group_mask = FL_MUT_OSC | FL_MUT_FLT | FL_MUT_ENV;
    cfg.intensity = 0.6f;
    cfg.guardrails = FL_MUT_KEEP_PLAYABLE | FL_MUT_LOCK_PITCH;

    for (i = 0; i < 4; ++i) {
        cfg.seed = 0x1000u + (uint32_t)i * 77u;
        fl_core_mutate(c, 0u, &cfg);
    }
    if (fl_core_undo_depth(c, 0u) != 4u) {
        fprintf(stderr, "FAIL: expected undo depth 4, got %u\n", fl_core_undo_depth(c, 0u));
        fl_core_destroy(c);
        return 0;
    }
    if (fabsf(fl_core_get_track_param(c, 0u, FL_PARAM_OSC_DETUNE_CENTS) - orig_det) > 1e-4f) {
        fprintf(stderr, "FAIL: LOCK_PITCH did not hold detune\n");
        fl_core_destroy(c);
        return 0;
    }
    mut_cut = fl_core_get_track_param(c, 0u, FL_PARAM_FILTER_CUTOFF);
    /* Compare A/B flip restores A, then flips back to B. */
    if (!fl_core_compare_toggle_ab(c, 0u) ||
        fabsf(fl_core_get_track_param(c, 0u, FL_PARAM_FILTER_CUTOFF) - orig_cut) > 1e-3f) {
        fprintf(stderr, "FAIL: compare A/B did not restore A\n");
        fl_core_destroy(c);
        return 0;
    }
    if (fl_core_compare_toggle_ab(c, 0u) != 0 ||
        fabsf(fl_core_get_track_param(c, 0u, FL_PARAM_FILTER_CUTOFF) - mut_cut) > 1e-3f) {
        fprintf(stderr, "FAIL: compare A/B did not return to B\n");
        fl_core_destroy(c);
        return 0;
    }
    for (i = 0; i < 4; ++i) {
        if (!fl_core_undo_mutate(c, 0u)) { fl_core_destroy(c); return 0; }
    }
    if (fabsf(fl_core_get_track_param(c, 0u, FL_PARAM_FILTER_CUTOFF) - orig_cut) > 1e-3f) {
        fprintf(stderr, "FAIL: 4-step undo did not restore cutoff\n");
        fl_core_destroy(c);
        return 0;
    }
    fl_core_destroy(c);
    return 1;
}

static int test_fx_inserts_and_tp_limiter(void)
{
    fl_core_t *c = make_core();
    fl_fx_telemetry_t fx;
    fl_loudness_telemetry_t loud;
    float pk = 0.0f;
    int fin = 1;
    uint32_t n;

    if (c == NULL) { return 0; }
    fl_core_set_param(c, FL_PARAM_MASTER_GAIN, 1.0f);
    fl_core_set_param(c, FL_PARAM_FX_TYPE, (float)FL_FX_DISPR);
    fl_core_set_param(c, FL_PARAM_FX_MIX, 0.8f);
    fl_core_set_param(c, FL_PARAM_FX2_TYPE, (float)FL_FX_DYNEQ);
    fl_core_set_param(c, FL_PARAM_FX2_MIX, 0.8f);
    fl_core_set_param(c, FL_PARAM_FX2_P0, 0.9f);
    fl_core_set_param(c, FL_PARAM_FX3_TYPE, (float)FL_FX_TUBE_RACK);
    fl_core_set_param(c, FL_PARAM_FX3_MIX, 0.9f);
    fl_core_set_param(c, FL_PARAM_FX3_P1, 1.0f);
    fl_core_set_param(c, FL_PARAM_MASTER_LIMITER, 1.0f);

    /* Stack loud tracks/voices to force Master BS.1770-4 True-Peak limiter engagement. */
    fl_core_set_track_mix(c, 0u, 1.5f, 0.0f, 0, 0);
    fl_core_set_track_enabled(c, 1u, 1);
    fl_core_set_track_enabled(c, 2u, 1);
    fl_core_set_track_mix(c, 1u, 1.5f, 0.0f, 0, 0);
    fl_core_set_track_mix(c, 2u, 1.5f, 0.0f, 0, 0);
    for (n = 48u; n < 68u; n += 2u) {
        fl_core_note_on_track(c, 0u, (uint8_t)n, 127u);
        fl_core_note_on_track(c, 1u, (uint8_t)(n + 4u), 127u);
        fl_core_note_on_track(c, 2u, (uint8_t)(n + 7u), 127u);
    }
    (void)render_rms(c, 20u, &pk, &fin);
    fl_core_get_fx_telemetry(c, &fx);
    fl_core_get_loudness_telemetry(c, &loud);
    if (!fin || pk > 0.90f || fx.dispr_stages == 0u || fx.limiter_gr_db >= 0.0f) {
        fprintf(stderr, "FAIL: FX+Limiter fin=%d pk=%.4f stg=%u lim_gr=%.2f tp=%.2f\n",
                fin, pk, fx.dispr_stages, fx.limiter_gr_db, loud.true_peak_db);
        fl_core_destroy(c);
        return 0;
    }
    /* Preset FX DRY bypass check. */
    fl_core_set_param(c, FL_PARAM_PRESET_FX_MODE, 2.0f);
    (void)render_rms(c, 4u, &pk, &fin);
    if (!fin || pk > 0.90f) { fl_core_destroy(c); return 0; }
    fl_core_destroy(c);
    return 1;
}

static int test_hw_panel_12_encoders(void)
{
    fl_core_t *c = make_core();
    fl_seq_t *seq = fl_seq_create(A1_SR, 0xA1A1u);
    fl_hw_panel_t p;
    fl_hw_display_state_t d;

    if (c == NULL || seq == NULL) {
        fl_seq_destroy(seq);
        fl_core_destroy(c);
        return 0;
    }
    fl_hw_panel_init(&p);
    fl_core_set_track_enabled(c, 2u, 1);
    fl_hw_panel_turn_quad(&p, c, seq, FL_HW_QUAD_BPM, 5, 0);
    fl_hw_panel_turn_quad(&p, c, seq, FL_HW_QUAD_CUTOFF, -3, 0);
    fl_hw_panel_turn_quad(&p, c, seq, FL_HW_QUAD_RESO, 4, 0);
    fl_hw_panel_snapshot(&p, c, seq, &d);

    if (fabsf(fl_seq_get_bpm(seq) - 130.0f) > 0.5f ||
        (d.track_enabled_mask & (1u << 2)) == 0u ||
        strcmp(d.quad[FL_HW_QUAD_BPM].label, "BPM") != 0 ||
        strcmp(d.quad[FL_HW_QUAD_CUTOFF].label, "CUTOFF") != 0) {
        fprintf(stderr, "FAIL: hw_panel 12 enc bpm=%.1f mask=0x%02x\n",
                fl_seq_get_bpm(seq), (unsigned)d.track_enabled_mask);
        fl_seq_destroy(seq);
        fl_core_destroy(c);
        return 0;
    }
    fl_seq_destroy(seq);
    fl_core_destroy(c);
    return 1;
}

static int test_multi_instance_8track_isolation(void)
{
    fl_core_t *a = make_core();
    fl_core_t *b = make_core();
    double rms_a, rms_b;
    int fa = 1, fb = 1;

    if (a == NULL || b == NULL) {
        fl_core_destroy(a);
        fl_core_destroy(b);
        return 0;
    }
    fl_core_set_track_enabled(a, 3u, 1);
    fl_core_note_on_track(a, 3u, 60u, 120u);
    rms_a = render_rms(a, 6u, NULL, &fa);
    rms_b = render_rms(b, 6u, NULL, &fb);
    fl_core_destroy(a);
    fl_core_destroy(b);
    if (!fa || !fb || rms_a < 1e-3 || rms_b > 1e-6) {
        fprintf(stderr, "FAIL: multi-instance isolation rms_a=%.5f rms_b=%.5f\n", rms_a, rms_b);
        return 0;
    }
    return 1;
}

int main(void)
{
    if (!test_8track_and_route_follow())       { return 1; }
    if (!test_sss_seamless_switch())           { return 1; }
    if (!test_dual_engine_morph())             { return 1; }
    if (!test_dual_zdf_routing())              { return 1; }
    if (!test_smat40_and_mod_telemetry())      { return 1; }
    if (!test_mutate_undo_and_ab())            { return 1; }
    if (!test_fx_inserts_and_tp_limiter())     { return 1; }
    if (!test_hw_panel_12_encoders())          { return 1; }
    if (!test_multi_instance_8track_isolation()) { return 1; }
    printf("test_v2_workstation_a1: PASS (9/9 workstation A1 suites)\n");
    return 0;
}
