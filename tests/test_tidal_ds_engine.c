/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Dedicated verification suite for Engine #56 TIDAL-DS:
 *  - Multi-instance isolation (2 independent fl_core_t* contexts)
 *  - All 12 oscillator algorithms (including procedural WTBL & live AUDIN)
 *  - All 11 ZDF/TPT filter modes, 8 ADAA2 waveshapers, 8 filter routings
 *  - All 4 Dual-Scene modes (A, B, DUAL, SPLIT)
 *  - Sample-rate invariance (44.1 / 48 / 96 kHz), no-click release, low DC. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLOCK 256u
#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 0; } \
} while (0)

static double render_measure(fl_core_t *core, uint8_t note, uint32_t blocks,
                             double *out_dc, float *out_peak, float *out_max_step)
{
    float l[BLOCK], r[BLOCK];
    double sum = 0.0, sq = 0.0;
    float peak = 0.0f, prev = 0.0f, max_step = 0.0f;
    uint32_t b, i, total = blocks * BLOCK;

    fl_core_all_notes_off(core);
    fl_core_note_on(core, note, 112u);
    for (b = 0u; b < blocks; ++b) {
        if (b == blocks - 4u) {
            fl_core_note_off(core, note);
        }
        fl_core_process(core, l, r, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            float m;
            if (!isfinite(l[i]) || !isfinite(r[i])) {
                return -1.0;
            }
            m = 0.5f * (l[i] + r[i]);
            sum += (double)m;
            sq += (double)m * (double)m;
            if (fabsf(l[i]) > peak) { peak = fabsf(l[i]); }
            if (fabsf(r[i]) > peak) { peak = fabsf(r[i]); }
            if (b >= blocks - 4u) {
                float st = fabsf(m - prev);
                if (st > max_step) { max_step = st; }
            }
            prev = m;
        }
    }
    if (out_dc != NULL) { *out_dc = sum / (double)total; }
    if (out_peak != NULL) { *out_peak = peak; }
    if (out_max_step != NULL) { *out_max_step = max_step; }
    return sqrt(sq / (double)total);
}

static fl_core_t *make_tidal_core(double sr)
{
    fl_core_config_t cfg = fl_core_default_config(sr, BLOCK);
    fl_core_t *c;
    fl_engines_attach_config(&cfg);
    c = fl_core_create(&cfg);
    if (c == NULL) {
        return NULL;
    }
    fl_core_set_param(c, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_TIDAL_DS);
    fl_core_set_param(c, FL_PARAM_MASTER_GAIN, 0.55f);
    fl_core_set_param(c, FL_PARAM_ENV_ATTACK_MS, 2.0f);
    fl_core_set_param(c, FL_PARAM_ENV_DECAY_MS, 180.0f);
    fl_core_set_param(c, FL_PARAM_ENV_SUSTAIN, 0.85f);
    fl_core_set_param(c, FL_PARAM_ENV_RELEASE_MS, 80.0f);
    fl_core_set_param(c, FL_PARAM_FILTER_ENABLED, 0.0f);
    fl_core_set_param(c, FL_PARAM_FX_MIX, 0.0f);
    fl_core_set_param(c, FL_PARAM_MACRO_4, 0.72f);
    fl_core_set_param(c, FL_PARAM_MACRO_5, 0.28f);
    return c;
}

static int test_multi_instance_isolation(void)
{
    fl_core_t *a = make_tidal_core(48000.0);
    fl_core_t *b = make_tidal_core(48000.0);
    float la[BLOCK], ra[BLOCK], lb[BLOCK], rb[BLOCK];
    double diff_sq = 0.0;
    uint32_t blk, i;

    CHECK(a != NULL && b != NULL, "create 2 TIDAL-DS cores");
    fl_core_set_param(a, FL_PARAM_DS_OSC1_TYPE, 0.0f); /* CLSC */
    fl_core_set_param(a, FL_PARAM_DS_FLT1_TYPE, 0.0f); /* LP24 */
    fl_core_set_param(b, FL_PARAM_DS_OSC1_TYPE, 6.0f); /* FM3 */
    fl_core_set_param(b, FL_PARAM_DS_FLT1_TYPE, 7.0f); /* DIODE */
    fl_core_note_on(a, 48u, 112u);
    fl_core_note_on(b, 60u, 112u);

    for (blk = 0u; blk < 12u; ++blk) {
        fl_core_process(a, la, ra, BLOCK);
        fl_core_process(b, lb, rb, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            double d = (double)(la[i] - lb[i]);
            CHECK(isfinite(la[i]) && isfinite(lb[i]), "finite dual instance");
            diff_sq += d * d;
        }
    }
    CHECK(diff_sq > 1.0, "independent multi-instance outputs");
    fl_core_destroy(a);
    fl_core_destroy(b);
    return 1;
}

static int test_all_osc_flt_ws_routes(void)
{
    fl_core_t *c = make_tidal_core(48000.0);
    uint32_t i;
    double dc = 0.0;
    float peak = 0.0f, step = 0.0f;

    CHECK(c != NULL, "create core");
    CHECK(strcmp(fl_core_engine_name(c, (uint32_t)FL_ENGINE_TIDAL_DS), "TIDAL-DS") == 0, "engine name TIDAL-DS");

    /* 12 oscillator modes (with NULL external input for AUDIN fallback) */
    for (i = 0u; i < 12u; ++i) {
        double rms;
        fl_core_set_param(c, FL_PARAM_DS_SCENE_MODE, 0.0f); /* Scene A */
        fl_core_set_param(c, FL_PARAM_DS_OSC1_TYPE, (float)i);
        fl_core_set_param(c, FL_PARAM_DS_OSC2_TYPE, (float)i);
        fl_core_set_param(c, FL_PARAM_DS_OSC3_TYPE, (float)i);
        rms = render_measure(c, 57u, 12u, &dc, &peak, &step);
        CHECK(rms > 0.004, "osc mode audible");
        CHECK(fabs(dc) < 0.025, "osc mode low DC");
        CHECK(peak <= 1.5f, "osc mode bounded peak");
    }

    /* Live AUDIN injection via fl_core_process_with_input */
    {
        float in_l[BLOCK], in_r[BLOCK], out_l[BLOCK], out_r[BLOCK];
        double energy = 0.0;
        uint32_t b, s;
        fl_core_set_param(c, FL_PARAM_DS_SCENE_MODE, 0.0f);
        fl_core_set_param(c, FL_PARAM_DS_OSC1_TYPE, 11.0f);
        fl_core_set_param(c, FL_PARAM_DS_OSC2_TYPE, 11.0f);
        fl_core_set_param(c, FL_PARAM_DS_OSC3_TYPE, 11.0f);
        fl_core_set_param(c, FL_PARAM_DS_FLT1_TYPE, 1.0f); /* LP12 */
        fl_core_set_param(c, FL_PARAM_MACRO_4, 0.85f);
        fl_core_all_notes_off(c);
        fl_core_note_on(c, 60u, 115u);
        for (b = 0u; b < 8u; ++b) {
            for (s = 0u; s < BLOCK; ++s) {
                double ph = 6.28318530717958647692 * 440.0 * (double)(b * BLOCK + s) / 48000.0;
                in_l[s] = (float)(0.6 * sin(ph));
                in_r[s] = (float)(0.6 * cos(ph));
            }
            fl_core_process_with_input(c, in_l, in_r, out_l, out_r, BLOCK);
            for (s = 0u; s < BLOCK; ++s) {
                CHECK(isfinite(out_l[s]) && isfinite(out_r[s]), "AUDIN finite");
                energy += (double)(out_l[s] * out_l[s] + out_r[s] * out_r[s]);
            }
        }
        CHECK(sqrt(energy / (double)(8u * BLOCK * 2u)) > 0.02, "AUDIN passes injected signal");
    }

    /* 11 ZDF/TPT filter modes */
    fl_core_set_param(c, FL_PARAM_DS_OSC1_TYPE, 0.0f);
    fl_core_set_param(c, FL_PARAM_DS_OSC2_TYPE, 1.0f);
    fl_core_set_param(c, FL_PARAM_DS_OSC3_TYPE, 4.0f);
    for (i = 0u; i < 11u; ++i) {
        uint32_t f2 = (i + 3u) % 11u;
        int has_hp = (i == 2u || i == 3u || f2 == 2u || f2 == 3u);
        double rms;
        fl_core_set_param(c, FL_PARAM_MACRO_4, has_hp ? 0.32f : 0.72f);
        fl_core_set_param(c, FL_PARAM_DS_FLT1_TYPE, (float)i);
        fl_core_set_param(c, FL_PARAM_DS_FLT2_TYPE, (float)f2);
        rms = render_measure(c, 52u, 12u, &dc, &peak, &step);
        if (!(rms > 0.002)) {
            fprintf(stderr, "DIAG: flt1=%u flt2=%u rms=%.6f dc=%.6f peak=%.6f\n",
                    i, f2, rms, dc, peak);
        }
        CHECK(rms > 0.002, "filter mode audible");
        CHECK(fabs(dc) < 0.025, "filter mode low DC");
    }
    fl_core_set_param(c, FL_PARAM_MACRO_4, 0.72f);

    /* 8 ADAA2 waveshapers */
    fl_core_set_param(c, FL_PARAM_DS_FLT1_TYPE, 0.0f);
    fl_core_set_param(c, FL_PARAM_DS_FLT2_TYPE, 5.0f);
    for (i = 0u; i < 8u; ++i) {
        double rms;
        fl_core_set_param(c, FL_PARAM_DS_WS_TYPE, (float)i);
        fl_core_set_param(c, FL_PARAM_MACRO_6, 0.65f);
        rms = render_measure(c, 55u, 12u, &dc, &peak, &step);
        CHECK(rms > 0.003, "waveshaper audible");
        CHECK(fabs(dc) < 0.025, "waveshaper low DC");
    }

    /* 8 filter routing topologies */
    fl_core_set_param(c, FL_PARAM_DS_WS_TYPE, 1.0f);
    for (i = 0u; i < 8u; ++i) {
        double rms;
        fl_core_set_param(c, FL_PARAM_DS_FLT_ROUTE, (float)i);
        rms = render_measure(c, 57u, 12u, &dc, &peak, &step);
        CHECK(rms > 0.002, "routing mode audible");
        CHECK(fabs(dc) < 0.025, "routing mode low DC");
    }

    /* 4 Dual-Scene modes incl. SPLIT across C4 */
    for (i = 0u; i < 4u; ++i) {
        double rms;
        fl_core_set_param(c, FL_PARAM_DS_SCENE_MODE, (float)i);
        rms = render_measure(c, (i == 3u) ? 45u : 60u, 12u, &dc, &peak, &step);
        CHECK(rms > 0.003, "scene mode audible");
        if (i == 3u) {
            rms = render_measure(c, 72u, 12u, &dc, &peak, &step);
            CHECK(rms > 0.003, "split upper zone audible");
        }
    }

    fl_core_destroy(c);
    return 1;
}

static int test_multirate_and_presets(void)
{
    static const double k_srs[3] = { 44100.0, 48000.0, 96000.0 };
    uint32_t sri, pi;

    for (sri = 0u; sri < 3u; ++sri) {
        fl_core_t *c = make_tidal_core(k_srs[sri]);
        double dc = 0.0;
        float peak = 0.0f, step = 0.0f;
        double rms;
        CHECK(c != NULL, "multirate core create");
        rms = render_measure(c, 57u, 14u, &dc, &peak, &step);
        CHECK(rms > 0.004, "multirate audible");
        CHECK(fabs(dc) < 0.025, "multirate low DC");
        CHECK(step < 0.25f, "no severe click on release");
        fl_core_destroy(c);
    }

    /* Verify all 64 TIDAL-DS presets load, save TLV, and render cleanly */
    {
        fl_core_t *c = make_tidal_core(48000.0);
        uint8_t tlv[2048];
        CHECK(c != NULL, "preset core create");
        CHECK(fl_preset_count() == FL_PRESET_COUNT, "preset bank matches FL_PRESET_COUNT");
        for (pi = 1120u; pi < 1184u; ++pi) {
            const fl_preset_t *p = fl_preset_get(pi);
            double dc = 0.0, rms;
            float peak = 0.0f, step = 0.0f;
            size_t tlv_sz;
            CHECK(p != NULL && p->engine_id == (uint8_t)FL_ENGINE_TIDAL_DS, "preset belongs to TIDAL-DS");
            CHECK(fl_preset_apply(c, pi) == 1, "preset apply");
            tlv_sz = fl_core_save_state(c, tlv, sizeof(tlv));
            CHECK(tlv_sz > 0u && fl_core_load_state(c, tlv, tlv_sz) == FL_TLV_OK, "preset TLV round-trip");
            rms = render_measure(c, 57u, 16u, &dc, &peak, &step);
            CHECK(rms > 0.001, "preset audible");
            CHECK(peak <= 1.5f, "preset bounded peak");
            /* Isolate TIDAL-DS engine DC offset (independent of FX tube bias). */
            fl_core_set_param(c, FL_PARAM_FX_MIX, 0.0f);
            rms = render_measure(c, 57u, 24u, &dc, &peak, &step);
            if (!(rms > 0.001 && fabs(dc) < 0.025)) {
                fprintf(stderr, "DIAG: preset=%u '%s' (dry) rms=%.6f dc=%.6f peak=%.6f\n",
                        pi, p->name, rms, dc, peak);
            }
            CHECK(rms > 0.001, "preset dry audible");
            CHECK(fabs(dc) < 0.025, "preset dry DC bounded");
        }
        fl_core_destroy(c);
    }
    return 1;
}

int main(void)
{
    if (!test_multi_instance_isolation()) {
        fprintf(stderr, "FAIL: multi-instance isolation\n");
        return 1;
    }
    if (!test_all_osc_flt_ws_routes()) {
        fprintf(stderr, "FAIL: all 12 osc / 11 flt / 8 ws / 8 routes / 4 scenes\n");
        return 1;
    }
    if (!test_multirate_and_presets()) {
        fprintf(stderr, "FAIL: multirate invariance and 64 presets\n");
        return 1;
    }
    printf("PASS: test_tidal_ds_engine (12 osc, 11 ZDF, 8 ADAA2, 8 routes, 4 scenes, AUDIN, 64 presets)\n");
    return 0;
}
