/* SPDX-License-Identifier: Apache-2.0 */
/* Sprint 1.4 Stereo FX Rack & EBU R128 4x FIR True-Peak verification suite. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_fx.h"

#include <ebur128.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR     48000u
#define BLOCK  256u
#define TAU_D  6.28318530717958647692

static void fill_test_signal(float *l, float *r, uint32_t frames)
{
    uint32_t i;
    for (i = 0u; i < frames; ++i) {
        double t = (double)i / (double)SR;
        double s = 0.28 * sin(TAU_D * 226.0 * t)
                 + 0.16 * sin(TAU_D * 452.0 * t)
                 + 0.10 * sin(TAU_D * 1180.0 * t)
                 + 0.08 * sin(TAU_D * 5400.0 * t);
        if ((i % 12000u) < 4u) {
            s += 0.35;
        }
        l[i] = (float)s;
        r[i] = (float)(s * 0.90 + 0.08 * sin(TAU_D * 680.0 * t));
    }
}

static int test_bypass_bit_exact(void)
{
    fl_fx_rack_t *rack = (fl_fx_rack_t *)calloc(1u, sizeof(*rack));
    float dry_l[BLOCK], dry_r[BLOCK], io_l[BLOCK], io_r[BLOCK];
    if (rack == NULL) {
        return 0;
    }
    fl_fx_rack_init(rack, (double)SR);
    fill_test_signal(dry_l, dry_r, BLOCK);
    memcpy(io_l, dry_l, sizeof(dry_l));
    memcpy(io_r, dry_r, sizeof(dry_r));

    fl_fx_rack_process_stereo(rack, FL_FX_BYPASS, 1.0f, 0.5f, 0.5f, 0.5f, io_l, io_r, BLOCK);
    if (memcmp(io_l, dry_l, sizeof(dry_l)) != 0 || memcmp(io_r, dry_r, sizeof(dry_r)) != 0) {
        fprintf(stderr, "FAIL: FL_FX_BYPASS altered samples\n");
        free(rack);
        return 0;
    }
    free(rack);
    return 1;
}

static int test_all_fx_modules(void)
{
    static const float k_p[FL_FX_TYPE_COUNT][3] = {
        { 0.50f, 0.50f, 0.50f }, /*  0 BYPASS */
        { 0.55f, 0.72f, 0.65f }, /*  1 DISPR */
        { 0.85f, 0.42f, 0.60f }, /*  2 DYNEQ */
        { 0.45f, 0.78f, 0.55f }, /*  3 TUBE RACK */
        { 0.38f, 0.45f, 0.35f }, /*  4 FEM 3D */
        { 0.68f, 0.62f, 0.60f }, /*  5 SPFRZ */
        { 0.90f, 0.15f, 0.05f }, /*  6 HTUNE */
        { 0.25f, 0.60f, 0.75f }, /*  7 AMBI-VBAP */
        { 0.65f, 0.40f, 0.50f }, /*  8 FDN8 REV */
        { 0.15f, 0.45f, 0.65f }, /*  9 BBD MOD */
        { 0.45f, 0.55f, 0.60f }, /* 10 TAPE DLY */
        { 0.65f, 0.40f, 0.55f }, /* 11 OTT3B */
        { 0.25f, 0.40f, 0.60f }, /* 12 UPOLS CNV */
        { 0.72f, 0.35f, 0.68f }, /* 13 EQ 4-BAND */
        { 0.65f, 0.55f, 0.40f }, /* 14 BUS COMP */
        { 0.55f, 0.45f, 0.60f }, /* 15 BITCRUSH */
        { 0.35f, 0.75f, 0.65f }, /* 16 RING/HILB */
        { 0.80f, 0.30f, 0.70f }, /* 17 TRANSIENT */
        { 0.60f, 0.75f, 0.50f }, /* 18 ROTARY */
        { 0.85f, 0.60f, 0.45f }, /* 19 M-S WIDTH */
        { 0.45f, 0.80f, 0.60f }, /* 20 PHASER 8P */
        { 0.40f, 0.75f, 0.65f }, /* 21 TZ-FLANGE */
        { 0.45f, 0.70f, 0.65f }, /* 22 DIM CHORUS */
        { 0.35f, 0.60f, 0.55f }, /* 23 PING-PONG */
        { 0.65f, 0.55f, 0.50f }, /* 24 SHIMMER */
        { 0.70f, 0.60f, 0.55f }, /* 25 AIR-VERB */
        { 0.55f, 0.45f, 0.65f }, /* 26 VOCODER 24 */
        { 0.75f, 0.55f, 0.60f }, /* 27 WDF CLIP */
        { 0.25f, 0.70f, 0.55f }, /* 28 NN-PREAMP */
        { 0.75f, 0.50f, 0.45f }, /* 29 STRETCH */
        { 0.55f, 0.60f, 0.55f }, /* 30 GRAN CLOUD */
        { 0.55f, 0.60f, 0.50f }, /* 31 OVERDRIVE */
        { 0.60f, 0.50f, 0.60f }, /* 32 FUZZ */
        { 0.60f, 0.55f, 0.70f }, /* 33 WAVEFOLD */
        { 0.55f, 0.60f, 0.35f }, /* 34 AMP / CAB */
        { 0.45f, 0.65f, 0.55f }, /* 35 EXCITER */
        { 0.55f, 0.70f, 0.50f }, /* 36 SUB-BASS */
        { 0.50f, 0.60f, 0.65f }, /* 37 ADAA CLIP */
        { 0.55f, 0.45f, 0.50f }, /* 38 TAPE+ */
        { 0.70f, 0.60f, 0.35f }, /* 39 AUTO-WAH */
        { 0.35f, 0.50f, 0.65f }, /* 40 FORMANT */
        { 0.40f, 0.75f, 0.35f }, /* 41 COMB FLT */
        { 0.50f, 0.75f, 0.65f }, /* 42 PAN / TREM */
        { 0.45f, 0.65f, 0.50f }, /* 43 VIBRATO */
        { 0.35f, 0.55f, 0.35f }, /* 44 STEP GATE */
        { 0.62f, 0.25f, 0.30f }, /* 45 FREQ SHFT */
        { 0.55f, 0.50f, 0.45f }, /* 46 VINYL LOFI */
        { 0.35f, 0.80f, 0.80f }, /* 47 DE-ESSER */
        { 0.55f, 0.40f, 0.85f }, /* 48 NOISE GATE */
        { 0.55f, 0.60f, 0.65f }, /* 49 MB SAT */
        { 0.35f, 0.70f, 0.60f }, /* 50 PAR COMP */
        { 0.75f, 0.35f, 0.50f }, /* 51 TRANS PRO */
        { 0.85f, 0.45f, 0.35f }, /* 52 STEREO IMG */
        { 0.65f, 0.55f, 0.45f }, /* 53 SPRING REV */
        { 0.70f, 0.45f, 0.55f }, /* 54 PLATE DATT */
        { 0.35f, 0.60f, 0.40f }, /* 55 REV DELAY */
        { 0.65f, 0.75f, 0.35f }, /* 56 JUNO CHOR */
        { 0.45f, 0.65f, 0.40f }, /* 57 SPACE ECHO */
        { 0.40f, 0.65f, 0.45f }, /* 58 DUB DELAY */
        { 0.50f, 0.60f, 0.45f }, /* 59 914 F-BANK */
        { 0.45f, 0.60f, 0.65f }, /* 60 MB-SPLT LR */
        { 0.45f, 0.50f, 0.55f }  /* 61 MICRO-LOOP */
    };
    const uint32_t total = SR; /* 1 s */
    float *dry_l = (float *)malloc(total * sizeof(float));
    float *dry_r = (float *)malloc(total * sizeof(float));
    float *io_l  = (float *)malloc(total * sizeof(float));
    float *io_r  = (float *)malloc(total * sizeof(float));
    fl_fx_rack_t *rack = (fl_fx_rack_t *)calloc(1u, sizeof(*rack));
    uint32_t fx_i;

    if (dry_l == NULL || dry_r == NULL || io_l == NULL || io_r == NULL || rack == NULL) {
        free(dry_l); free(dry_r); free(io_l); free(io_r); free(rack);
        return 0;
    }
    fill_test_signal(dry_l, dry_r, total);

    for (fx_i = (uint32_t)FL_FX_DISPR; fx_i < (uint32_t)FL_FX_TYPE_COUNT; ++fx_i) {
        uint32_t pos = 0u, i;
        double sum_sq = 0.0, diff_sq = 0.0;
        double rms, diff_rms;

        fl_fx_rack_init(rack, (double)SR);
        memcpy(io_l, dry_l, total * sizeof(float));
        memcpy(io_r, dry_r, total * sizeof(float));

        while (pos < total) {
            uint32_t chunk = total - pos;
            if (chunk > BLOCK) { chunk = BLOCK; }
            fl_fx_rack_process_stereo(rack, (fl_fx_type_t)fx_i, 0.85f,
                                      k_p[fx_i][0], k_p[fx_i][1], k_p[fx_i][2],
                                      io_l + pos, io_r + pos, chunk);
            pos += chunk;
        }
        for (i = 0u; i < total; ++i) {
            if (!isfinite(io_l[i]) || !isfinite(io_r[i]) || fabsf(io_l[i]) > 2.0f || fabsf(io_r[i]) > 2.0f) {
                fprintf(stderr, "FAIL: FX %s non-finite or runaway sample at %u\n",
                        fl_fx_type_name((fl_fx_type_t)fx_i), i);
                free(dry_l); free(dry_r); free(io_l); free(io_r); free(rack);
                return 0;
            }
            sum_sq += (double)io_l[i] * io_l[i] + (double)io_r[i] * io_r[i];
            {
                double dl = (double)io_l[i] - (double)dry_l[i];
                double dr = (double)io_r[i] - (double)dry_r[i];
                diff_sq += dl * dl + dr * dr;
            }
        }
        rms = sqrt(sum_sq / (double)(total * 2u));
        diff_rms = sqrt(diff_sq / (double)(total * 2u));
        printf("INFO: fx[%u] %-9s rms=%.4f diff_rms=%.4f\n",
               fx_i, fl_fx_type_name((fl_fx_type_t)fx_i), rms, diff_rms);
        if (rms < 1e-4 || diff_rms < 1e-3) {
            fprintf(stderr, "FAIL: FX %s silent or ineffective (rms=%.6f, diff=%.6f)\n",
                    fl_fx_type_name((fl_fx_type_t)fx_i), rms, diff_rms);
            free(dry_l); free(dry_r); free(io_l); free(io_r); free(rack);
            return 0;
        }
    }

    /* VBAP 2D/3D unit-norm gain invariants */
    {
        float g1 = 0.0f, g2 = 0.0f, g3[3] = { 0.0f, 0.0f, 0.0f };
        const float p3[3] = { 0.5f, 0.3f, 0.4f };
        const float l1[3] = { 1.0f, 0.0f, 0.0f };
        const float l2[3] = { 0.0f, 1.0f, 0.0f };
        const float l3[3] = { 0.0f, 0.0f, 1.0f };
        float n2, n3;
        if (!fl_vbap_2d(0.6f, 0.8f, 1.0f, 0.0f, 0.0f, 1.0f, &g1, &g2)) {
            fprintf(stderr, "FAIL: fl_vbap_2d failed\n");
            free(dry_l); free(dry_r); free(io_l); free(io_r); free(rack);
            return 0;
        }
        n2 = g1 * g1 + g2 * g2;
        if (fabsf(n2 - 1.0f) > 1e-4f) {
            fprintf(stderr, "FAIL: fl_vbap_2d norm=%.6f\n", (double)n2);
            free(dry_l); free(dry_r); free(io_l); free(io_r); free(rack);
            return 0;
        }
        if (!fl_vbap_3d(p3, l1, l2, l3, g3)) {
            fprintf(stderr, "FAIL: fl_vbap_3d failed\n");
            free(dry_l); free(dry_r); free(io_l); free(io_r); free(rack);
            return 0;
        }
        n3 = g3[0] * g3[0] + g3[1] * g3[1] + g3[2] * g3[2];
        if (fabsf(n3 - 1.0f) > 1e-4f) {
            fprintf(stderr, "FAIL: fl_vbap_3d norm=%.6f\n", (double)n3);
            free(dry_l); free(dry_r); free(io_l); free(io_r); free(rack);
            return 0;
        }
    }

    free(dry_l); free(dry_r); free(io_l); free(io_r); free(rack);
    return 1;
}

static int test_ebur128_parity(void)
{
    fl_lufs_state_t *fl_st = (fl_lufs_state_t *)calloc(1u, sizeof(*fl_st));
    ebur128_state *eb = ebur128_init(2u, SR, EBUR128_MODE_I | EBUR128_MODE_TRUE_PEAK);
    const uint32_t total = SR * 2u;
    const double amp_1k = pow(10.0, -18.0 / 20.0); /* -18 dBFS */
    float l[BLOCK], r[BLOCK], inter[BLOCK * 2u];
    double eb_lufs = 0.0, eb_tp_l = 0.0, eb_tp_r = 0.0, eb_tp_db;
    uint32_t pos = 0u, i;

    if (fl_st == NULL || eb == NULL) {
        free(fl_st);
        if (eb != NULL) { ebur128_destroy(&eb); }
        return 0;
    }
    fl_lufs_init(fl_st, SR);

    while (pos < total) {
        uint32_t chunk = total - pos;
        if (chunk > BLOCK) { chunk = BLOCK; }
        for (i = 0u; i < chunk; ++i) {
            double t = (double)(pos + i) / (double)SR;
            float s = (float)(amp_1k * sin(TAU_D * 1000.0 * t));
            if (pos + i >= SR && pos + i < SR + 2048u) {
                /* Add a brief 12 kHz burst to exercise 4x inter-sample True-Peak */
                s = (float)(0.5 * sin(TAU_D * 12000.0 * t + 0.785398163));
            }
            l[i] = s;
            r[i] = s;
            inter[i * 2u] = s;
            inter[i * 2u + 1u] = s;
        }
        fl_lufs_process_stereo_f32(fl_st, l, r, chunk);
        if (ebur128_add_frames_float(eb, inter, chunk) != EBUR128_SUCCESS) {
            free(fl_st); ebur128_destroy(&eb);
            return 0;
        }
        pos += chunk;
    }

    if (ebur128_loudness_global(eb, &eb_lufs) != EBUR128_SUCCESS ||
        ebur128_true_peak(eb, 0u, &eb_tp_l) != EBUR128_SUCCESS ||
        ebur128_true_peak(eb, 1u, &eb_tp_r) != EBUR128_SUCCESS) {
        free(fl_st); ebur128_destroy(&eb);
        return 0;
    }
    eb_tp_db = 20.0 * log10(eb_tp_l > eb_tp_r ? eb_tp_l : eb_tp_r);
    printf("INFO: EBU R128 parity fl=(%.2f LUFS, %.2f dBTP) libebur128=(%.2f LUFS, %.2f dBTP)\n",
           (double)fl_st->integrated_lufs, (double)fl_st->true_peak_hold_db, eb_lufs, eb_tp_db);

    if (fabs((double)fl_st->integrated_lufs - eb_lufs) > 0.5 ||
        fabs((double)fl_st->true_peak_hold_db - eb_tp_db) > 0.5) {
        fprintf(stderr, "FAIL: EBU R128 / 4x TP parity exceeded 0.5 dB tolerance\n");
        free(fl_st); ebur128_destroy(&eb);
        return 0;
    }

    free(fl_st);
    ebur128_destroy(&eb);
    return 1;
}

static int test_core_multi_instance_and_tlv(void)
{
    fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
    fl_core_t *a, *b, *c;
    float la[BLOCK], ra[BLOCK], lb[BLOCK], rb[BLOCK];
    fl_loudness_telemetry_t ta, tb;
    double diff_sq = 0.0;
    uint32_t blk, i;
    uint8_t state_buf[4096];
    size_t st_len;

    fl_engines_attach_config(&cfg);
    a = fl_core_create(&cfg);
    b = fl_core_create(&cfg);
    c = fl_core_create(&cfg);
    if (a == NULL || b == NULL || c == NULL) {
        fl_core_destroy(a); fl_core_destroy(b); fl_core_destroy(c);
        return 0;
    }

    fl_core_set_param(a, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_VAPRO);
    fl_core_set_param(a, FL_PARAM_FX_TYPE, (float)FL_FX_TUBE_RACK);
    fl_core_set_param(a, FL_PARAM_FX_MIX, 0.72f);
    fl_core_set_param(a, FL_PARAM_FX_P0, 0.65f);
    fl_core_set_param(a, FL_PARAM_FX_P1, 0.85f);
    fl_core_set_param(a, FL_PARAM_FX_P2, 0.55f);

    fl_core_set_param(b, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_VAPRO);
    fl_core_set_param(b, FL_PARAM_FX_TYPE, (float)FL_FX_BYPASS);

    fl_core_note_on(a, 57u, 112u);
    fl_core_note_on(b, 57u, 112u);

    for (blk = 0u; blk < 120u; ++blk) {
        fl_core_process(a, la, ra, BLOCK);
        fl_core_process(b, lb, rb, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            double dl = (double)la[i] - (double)lb[i];
            double dr = (double)ra[i] - (double)rb[i];
            diff_sq += dl * dl + dr * dr;
        }
    }

    fl_core_get_loudness_telemetry(a, &ta);
    fl_core_get_loudness_telemetry(b, &tb);
    printf("INFO: core tel A(TUBE)=(%.2f LUFS, %.2f dBTP) B(BYPASS)=(%.2f LUFS, %.2f dBTP)\n",
           (double)ta.momentary_lufs, (double)ta.true_peak_db,
           (double)tb.momentary_lufs, (double)tb.true_peak_db);

    if (diff_sq < 1e-2 || ta.momentary_lufs <= -40.0f || tb.momentary_lufs <= -40.0f ||
        ta.true_peak_db <= -40.0f || tb.true_peak_db <= -40.0f) {
        fprintf(stderr, "FAIL: core FX separation or loudness telemetry failed\n");
        fl_core_destroy(a); fl_core_destroy(b); fl_core_destroy(c);
        return 0;
    }

    st_len = fl_core_save_state(a, state_buf, sizeof(state_buf));
    if (st_len == 0u || fl_core_load_state(c, state_buf, st_len) != FL_TLV_OK) {
        fprintf(stderr, "FAIL: TLV round-trip with FX params failed\n");
        fl_core_destroy(a); fl_core_destroy(b); fl_core_destroy(c);
        return 0;
    }
    if ((int)fl_core_get_param(c, FL_PARAM_FX_TYPE) != (int)FL_FX_TUBE_RACK ||
        fabsf(fl_core_get_param(c, FL_PARAM_FX_MIX) - 0.72f) > 1e-5f ||
        fabsf(fl_core_get_param(c, FL_PARAM_FX_P0) - 0.65f) > 1e-5f ||
        fabsf(fl_core_get_param(c, FL_PARAM_FX_P1) - 0.85f) > 1e-5f ||
        fabsf(fl_core_get_param(c, FL_PARAM_FX_P2) - 0.55f) > 1e-5f) {
        fprintf(stderr, "FAIL: TLV FX param mismatch after load\n");
        fl_core_destroy(a); fl_core_destroy(b); fl_core_destroy(c);
        return 0;
    }

    fl_core_destroy(a);
    fl_core_destroy(b);
    fl_core_destroy(c);
    return 1;
}

int main(void)
{
    if (!test_bypass_bit_exact()) { return 1; }
    if (!test_all_fx_modules()) { return 1; }
    if (!test_ebur128_parity()) { return 1; }
    if (!test_core_multi_instance_and_tlv()) { return 1; }
    printf("PASS: test_fx_rack (bypass, 30 stereo FX, VBAP, EBU R128 4x TP parity, core+TLV)\n");
    return 0;
}
