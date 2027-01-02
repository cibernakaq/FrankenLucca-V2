/* SPDX-License-Identifier: Apache-2.0 */
/* Sprint 1.6+ Factory Preset Bank Audit:
 *  - Structural integrity across all 480 presets (20 x 24 engines, 8 categories).
 *  - TLV export/load round-trip across all 24 engines.
 *  - ITU-R BS.1770-4 Dual-Regime loudness & intra-engine MFCC-20 diversity
 *    (default: 96 stratified presets; --full-480: all 480 presets). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_presets.h"

#include <ebur128.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR          48000u
#define BLOCK       256u
#define RENDER_LEN  SR /* 1.0 s per regime */
#define PI_D        3.14159265358979323846
#define TAU_D       (2.0 * PI_D)
#define MFCC_FFT_N  2048u
#define MFCC_BINS   (MFCC_FFT_N / 2u + 1u)
#define MEL_BANDS   26u
#define MFCC_DIM    20u
#define NUM_ENG     FL_ENGINE_REGISTRY_COUNT

static void radix2_fft(double *re, double *im, uint32_t n)
{
    uint32_t i, j = 0u, len;
    for (i = 1u; i < n; ++i) {
        uint32_t bit = n >> 1u;
        for (; (j & bit) != 0u; bit >>= 1u) { j ^= bit; }
        j ^= bit;
        if (i < j) {
            double tr = re[i], ti = im[i];
            re[i] = re[j]; im[i] = im[j];
            re[j] = tr;    im[j] = ti;
        }
    }
    for (len = 2u; len <= n; len <<= 1u) {
        double ang = -TAU_D / (double)len;
        double wlen_r = cos(ang), wlen_i = sin(ang);
        uint32_t half = len >> 1u;
        for (i = 0u; i < n; i += len) {
            double wr = 1.0, wi = 0.0;
            uint32_t k;
            for (k = 0u; k < half; ++k) {
                double ur = re[i + k], ui = im[i + k];
                double vr = re[i + k + half] * wr - im[i + k + half] * wi;
                double vi = re[i + k + half] * wi + im[i + k + half] * wr;
                double nwr;
                re[i + k]        = ur + vr;
                im[i + k]        = ui + vi;
                re[i + k + half] = ur - vr;
                im[i + k + half] = ui - vi;
                nwr = wr * wlen_r - wi * wlen_i;
                wi = wr * wlen_i + wi * wlen_r;
                wr = nwr;
            }
        }
    }
}

static double hz_to_mel(double hz) { return 2595.0 * log10(1.0 + hz / 700.0); }
static double mel_to_hz(double mel) { return 700.0 * (pow(10.0, mel / 2595.0) - 1.0); }

static void compute_mfcc20(const float *mono, uint32_t total_len, double out_c[MFCC_DIM])
{
    double re[MFCC_FFT_N], im[MFCC_FFT_N], pwr[MFCC_BINS];
    double mel_pts[MEL_BANDS + 2u], bin_pts[MEL_BANDS + 2u], mel_e[MEL_BANDS];
    double mel_min = hz_to_mel(50.0), mel_max = hz_to_mel(16000.0);
    uint32_t start = (total_len > MFCC_FFT_N) ? ((total_len - MFCC_FFT_N) / 2u) : 0u;
    uint32_t i, m, k;

    for (i = 0u; i < MFCC_FFT_N; ++i) {
        double w = 0.5 * (1.0 - cos(TAU_D * (double)i / (double)(MFCC_FFT_N - 1u)));
        double s = (start + i < total_len) ? (double)mono[start + i] : 0.0;
        re[i] = s * w;
        im[i] = 0.0;
    }
    radix2_fft(re, im, MFCC_FFT_N);
    for (i = 0u; i < MFCC_BINS; ++i) {
        pwr[i] = re[i] * re[i] + im[i] * im[i];
    }
    for (m = 0u; m < MEL_BANDS + 2u; ++m) {
        mel_pts[m] = mel_min + (mel_max - mel_min) * ((double)m / (double)(MEL_BANDS + 1u));
        bin_pts[m] = mel_to_hz(mel_pts[m]) * (double)MFCC_FFT_N / (double)SR;
    }
    for (m = 0u; m < MEL_BANDS; ++m) {
        double sum = 0.0, f0 = bin_pts[m], f1 = bin_pts[m + 1u], f2 = bin_pts[m + 2u];
        for (i = 0u; i < MFCC_BINS; ++i) {
            double di = (double)i, wt = 0.0;
            if (di >= f0 && di <= f1 && f1 > f0) { wt = (di - f0) / (f1 - f0); }
            else if (di > f1 && di <= f2 && f2 > f1) { wt = (f2 - di) / (f2 - f1); }
            sum += pwr[i] * wt;
        }
        mel_e[m] = log(sum > 1e-12 ? sum : 1e-12);
    }
    for (k = 0u; k < MFCC_DIM; ++k) {
        double acc = 0.0;
        for (m = 0u; m < MEL_BANDS; ++m) {
            acc += mel_e[m] * cos(PI_D * (double)k * ((double)m + 0.5) / (double)MEL_BANDS);
        }
        out_c[k] = acc * sqrt(2.0 / (double)MEL_BANDS);
    }
}

static double mfcc_dist(const double a[MFCC_DIM], const double b[MFCC_DIM])
{
    double sum = 0.0;
    uint32_t k;
    for (k = 1u; k < MFCC_DIM; ++k) {
        double d = a[k] - b[k];
        sum += d * d;
    }
    return sqrt(sum);
}

static int test_structural_and_tlv(void)
{
    uint32_t eng_cnt[NUM_ENG];
    uint32_t cat_cnt[FL_CAT_COUNT];
    uint32_t i, j, e;
    fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
    fl_core_t *core;

    memset(eng_cnt, 0, sizeof(eng_cnt));
    memset(cat_cnt, 0, sizeof(cat_cnt));
    if (fl_preset_count() != FL_PRESET_COUNT) {
        fprintf(stderr, "FAIL: preset count %u != %u\n", fl_preset_count(), FL_PRESET_COUNT);
        return 0;
    }

    for (i = 0u; i < FL_PRESET_COUNT; ++i) {
        const fl_preset_t *p = fl_preset_get(i);
        uint32_t m;
        if (p == NULL || p->name == NULL || p->name[0] == '\0' || p->id != i) {
            fprintf(stderr, "FAIL: invalid preset header at %u\n", i);
            return 0;
        }
        if (p->engine_id >= NUM_ENG || p->category >= FL_CAT_COUNT || p->fx_type >= (uint8_t)FL_FX_TYPE_COUNT || p->osc_wave > 2u) {
            fprintf(stderr, "FAIL: enum out of range on preset %u (%s)\n", i, p->name);
            return 0;
        }
        if (!isfinite(p->master_gain) || p->master_gain < 0.06f || p->master_gain > 2.00f ||
            !isfinite(p->env_attack_ms) || !isfinite(p->env_decay_ms) ||
            !isfinite(p->env_sustain) || !isfinite(p->env_release_ms) ||
            !isfinite(p->fx_mix) || p->fx_mix < 0.0f || p->fx_mix > 0.8f) {
            fprintf(stderr, "FAIL: float out of bounds on preset %u (%s)\n", i, p->name);
            return 0;
        }
        for (m = 0u; m < 8u; ++m) {
            if (!isfinite(p->macro[m]) || p->macro[m] < 0.0f || p->macro[m] > 1.0f) {
                fprintf(stderr, "FAIL: macro[%u] invalid on preset %u (%s)\n", m, i, p->name);
                return 0;
            }
        }
        for (j = i + 1u; j < FL_PRESET_COUNT; ++j) {
            const fl_preset_t *q = fl_preset_get(j);
            if (q != NULL && strcmp(p->name, q->name) == 0) {
                fprintf(stderr, "FAIL: duplicate preset name '%s' (%u and %u)\n", p->name, i, j);
                return 0;
            }
        }
        eng_cnt[p->engine_id]++;
        cat_cnt[p->category]++;
    }

    for (e = 0u; e < NUM_ENG; ++e) {
        uint32_t expected = (e == (uint32_t)FL_ENGINE_TIDAL_DS) ? FL_TIDAL_DS_PRESET_COUNT : FL_PRESETS_PER_ENGINE;
        if (eng_cnt[e] < expected) {
            fprintf(stderr, "FAIL: engine %u has %u presets (expected >= %u)\n",
                    e, eng_cnt[e], expected);
            return 0;
        }
    }
    for (i = 0u; i < (uint32_t)FL_CAT_COUNT; ++i) {
        if (cat_cnt[i] == 0u) {
            fprintf(stderr, "FAIL: category %u (%s) has 0 presets\n",
                    i, fl_preset_category_name((fl_preset_category_t)i));
            return 0;
        }
    }

    if (fl_preset_find_by_name(fl_preset_get(0u)->name) == NULL ||
        fl_preset_find_by_name(fl_preset_get(155u)->name) == NULL ||
        fl_preset_find_by_name(fl_preset_get(319u)->name) == NULL) {
        fprintf(stderr, "FAIL: fl_preset_find_by_name failed\n");
        return 0;
    }

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) { return 0; }
    for (e = 0u; e < NUM_ENG; ++e) {
        uint32_t idx = e * FL_PRESETS_PER_ENGINE + (e % 10u);
        const fl_preset_t *p = fl_preset_get(idx);
        uint8_t buf[2048];
        size_t sz = fl_preset_export_tlv(idx, (double)SR, buf, sizeof(buf));
        if (sz == 0u || fl_core_load_state(core, buf, sz) != FL_TLV_OK) {
            fprintf(stderr, "FAIL: TLV round-trip failed for preset %u (%s)\n", idx, p->name);
            fl_core_destroy(core);
            return 0;
        }
        if ((uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_ID) != (uint32_t)p->engine_id ||
            (uint32_t)fl_core_get_param(core, FL_PARAM_FX_TYPE) != (uint32_t)p->fx_type ||
            fabsf(fl_core_get_param(core, FL_PARAM_MASTER_GAIN) - 0.66f) > 1e-4f ||
            fabsf(fl_core_get_param(core, FL_PARAM_ENV_DECAY_MS) - p->env_decay_ms) > 1e-2f) {
            fprintf(stderr, "FAIL: TLV mismatch on preset %u (%s)\n", idx, p->name);
            fl_core_destroy(core);
            return 0;
        }
    }
    fl_core_destroy(core);
    return 1;
}

static int render_preset_regime(uint32_t preset_idx, int staccato,
                                double *out_lufs, double *out_tp_db,
                                float *mono_cap, uint32_t cap_len)
{
    fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
    fl_core_t *core;
    ebur128_state *eb;
    float l[BLOCK], r[BLOCK], inter[BLOCK * 2u];
    double tp_l = 0.0, tp_r = 0.0, tp_max;
    uint32_t total_blocks = RENDER_LEN / BLOCK;
    uint32_t b, i, cap_pos = 0u;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) { return 0; }
    eb = ebur128_init(2u, SR, EBUR128_MODE_I | EBUR128_MODE_TRUE_PEAK);
    if (eb == NULL) { fl_core_destroy(core); return 0; }

    if (!fl_preset_apply(core, preset_idx)) {
        ebur128_destroy(&eb); fl_core_destroy(core);
        return 0;
    }

    if (!staccato) {
        fl_core_note_on(core, 48u, 110u);
        fl_core_note_on(core, 55u, 108u);
        fl_core_note_on(core, 64u, 106u);
    }

    for (b = 0u; b < total_blocks; ++b) {
        if (staccato) {
            uint32_t step = (b * BLOCK) % (SR / 4u); /* 4 hits/sec */
            if (step < BLOCK) {
                fl_core_note_on(core, 60u, 118u);
            } else if (step >= (SR / 10u) && step < (SR / 10u) + BLOCK) {
                fl_core_note_off(core, 60u);
            }
        }
        fl_core_process(core, l, r, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            if (!isfinite(l[i]) || !isfinite(r[i]) || fabsf(l[i]) > 1.8f || fabsf(r[i]) > 1.8f) {
                fprintf(stderr, "FAIL: preset %u (%s) non-finite/runaway at blk %u\n",
                        preset_idx, fl_preset_get(preset_idx)->name, b);
                ebur128_destroy(&eb); fl_core_destroy(core);
                return 0;
            }
            inter[i * 2u] = l[i];
            inter[i * 2u + 1u] = r[i];
            if (mono_cap != NULL && cap_pos < cap_len) {
                mono_cap[cap_pos++] = 0.5f * (l[i] + r[i]);
            }
        }
        if (ebur128_add_frames_float(eb, inter, BLOCK) != EBUR128_SUCCESS) {
            ebur128_destroy(&eb); fl_core_destroy(core);
            return 0;
        }
    }

    if (ebur128_loudness_global(eb, out_lufs) != EBUR128_SUCCESS ||
        ebur128_true_peak(eb, 0u, &tp_l) != EBUR128_SUCCESS ||
        ebur128_true_peak(eb, 1u, &tp_r) != EBUR128_SUCCESS) {
        ebur128_destroy(&eb); fl_core_destroy(core);
        return 0;
    }
    tp_max = (tp_l > tp_r) ? tp_l : tp_r;
    *out_tp_db = (tp_max > 0.0) ? (20.0 * log10(tp_max)) : -120.0;
    ebur128_destroy(&eb);
    fl_core_destroy(core);
    return 1;
}

int main(int argc, char **argv)
{
    int full_320 = 0;
    int dump_lufs = 0;
    float *mono;
    uint32_t e, audited = 0u, failed = 0u;
    double min_lufs = 999.0, max_lufs = -999.0, max_tp = -999.0;

    if (argc > 1 && strcmp(argv[1], "--dump-lufs") == 0) {
        dump_lufs = 1;
        full_320 = 1;
    } else if (argc > 1 && (strcmp(argv[1], "--full-1184") == 0 ||
                     strcmp(argv[1], "--full-1120") == 0 ||
                     strcmp(argv[1], "--full-960") == 0 ||
                     strcmp(argv[1], "--full-800") == 0 ||
                     strcmp(argv[1], "--full-640") == 0 ||
                     strcmp(argv[1], "--full-480") == 0 ||
                     strcmp(argv[1], "--full-400") == 0 ||
                     strcmp(argv[1], "--full-320") == 0 ||
                     strcmp(argv[1], "--full") == 0)) {
        full_320 = 1;
    }
    if (!test_structural_and_tlv()) {
        return 1;
    }

    mono = (float *)malloc(RENDER_LEN * sizeof(float));
    if (mono == NULL) {
        return 1;
    }

    if (dump_lufs) {
        uint32_t idx;
        for (idx = 0u; idx < FL_PRESET_COUNT; ++idx) {
            const fl_preset_t *p = fl_preset_get(idx);
            double lufs_sus = 0.0, tp_sus = 0.0;
            if (p == NULL || !render_preset_regime(idx, 0, &lufs_sus, &tp_sus, NULL, 0u)) {
                free(mono);
                return 1;
            }
            printf("PRESET_LUFS %u %u %.2f %.2f\n", idx, p->engine_id, lufs_sus, tp_sus);
            fflush(stdout);
            audited++;
        }
        free(mono);
        printf("INFO: dumped=%u\n", audited);
        return 0;
    }

    for (e = 0u; e < NUM_ENG; ++e) {
        uint32_t e_cnt = (e == (uint32_t)FL_ENGINE_TIDAL_DS) ? FL_TIDAL_DS_PRESET_COUNT : FL_PRESETS_PER_ENGINE;
        uint32_t base_idx = (e == (uint32_t)FL_ENGINE_TIDAL_DS) ? FL_PRESET_BASE_COUNT :
                            (e > (uint32_t)FL_ENGINE_TIDAL_DS)
                                ? (FL_PRESET_BASE_COUNT + FL_TIDAL_DS_PRESET_COUNT + (e - ((uint32_t)FL_ENGINE_TIDAL_DS + 1u)) * FL_PRESETS_PER_ENGINE)
                                : (e * FL_PRESETS_PER_ENGINE);
        uint32_t step = full_320 ? 1u : (e_cnt / 4u);
        uint32_t sub, n_sub = 0u;
        double mfcc_samples[4][MFCC_DIM];
        uint32_t m_cnt = 0u;

        for (sub = 0u; sub < e_cnt; sub += step) {
            uint32_t idx = base_idx + sub;
            const fl_preset_t *p = fl_preset_get(idx);
            double lufs_sus = 0.0, tp_sus = 0.0, lufs_stac = 0.0, tp_stac = 0.0;
            int cap = (!full_320 || (sub % (e_cnt / 4u) == 0u)) && (m_cnt < 4u);

            if (!render_preset_regime(idx, 0, &lufs_sus, &tp_sus, cap ? mono : NULL, cap ? RENDER_LEN : 0u)) {
                free(mono);
                return 1;
            }
            if (cap) {
                compute_mfcc20(mono, RENDER_LEN, mfcc_samples[m_cnt++]);
            }
            if (!render_preset_regime(idx, 1, &lufs_stac, &tp_stac, NULL, 0u)) {
                free(mono);
                return 1;
            }

            if (lufs_sus < min_lufs) { min_lufs = lufs_sus; }
            if (lufs_stac < min_lufs) { min_lufs = lufs_stac; }
            if (lufs_sus > max_lufs) { max_lufs = lufs_sus; }
            if (lufs_stac > max_lufs) { max_lufs = lufs_stac; }
            if (tp_sus > max_tp) { max_tp = tp_sus; }
            if (tp_stac > max_tp) { max_tp = tp_stac; }

            if (dump_lufs) {
                printf("PRESET_LUFS %u %u %.2f %.2f\n", idx, p->engine_id, lufs_sus, tp_sus);
            }
            if (!dump_lufs) {
                double lo = (p->engine_id == (uint8_t)FL_ENGINE_MI_RINGS) ? -48.0 : -42.0;
                double hi = (p->engine_id == (uint8_t)FL_ENGINE_MI_RINGS) ? -6.0 : -9.5;
                double tp_lim = (p->engine_id == (uint8_t)FL_ENGINE_MI_RINGS) ? 1.0 : 0.75;
                if (!isfinite(lufs_sus) || lufs_sus < lo || lufs_sus > hi || tp_sus > tp_lim ||
                    !isfinite(lufs_stac) || lufs_stac < lo || lufs_stac > hi || tp_stac > tp_lim) {
                    fprintf(stderr, "FAIL: preset[%u] '%s' eng=%u fx=%u sus=(%.2f,%.2f) stac=(%.2f,%.2f)\n",
                            idx, p->name, p->engine_id, p->fx_type, lufs_sus, tp_sus, lufs_stac, tp_stac);
                    failed++;
                }
            }
            audited++;
            n_sub++;
        }

        if (m_cnt >= 4u) {
            uint32_t a, b, pairs = 0u;
            double sum_d = 0.0, max_d = 0.0, mean_d;
            for (a = 0u; a < m_cnt; ++a) {
                for (b = a + 1u; b < m_cnt; ++b) {
                    double d = mfcc_dist(mfcc_samples[a], mfcc_samples[b]);
                    sum_d += d;
                    if (d > max_d) { max_d = d; }
                    pairs++;
                }
            }
            mean_d = sum_d / (double)pairs;
            if (mean_d <= 0.5 || max_d <= 1.0) {
                fprintf(stderr, "FAIL: eng %u low intra-engine MFCC-20 diversity (mean=%.3f max=%.3f)\n",
                        e, mean_d, max_d);
                failed++;
            }
            printf("INFO: eng[%2u] presets=%2u mfcc_mean=%.2f mfcc_max=%.2f\n",
                   e, n_sub, mean_d, max_d);
        }
    }

    {
        uint32_t idx;
        for (idx = 1604u; idx < FL_PRESET_COUNT; idx += (full_320 ? 1u : 10u)) {
            const fl_preset_t *p = fl_preset_get(idx);
            double lufs_sus = 0.0, tp_sus = 0.0, lufs_stac = 0.0, tp_stac = 0.0;
            if (p == NULL ||
                !render_preset_regime(idx, 0, &lufs_sus, &tp_sus, NULL, 0u) ||
                !render_preset_regime(idx, 1, &lufs_stac, &tp_stac, NULL, 0u)) {
                free(mono);
                return 1;
            }
            if (lufs_sus < min_lufs) { min_lufs = lufs_sus; }
            if (lufs_stac < min_lufs) { min_lufs = lufs_stac; }
            if (lufs_sus > max_lufs) { max_lufs = lufs_sus; }
            if (lufs_stac > max_lufs) { max_lufs = lufs_stac; }
            if (tp_sus > max_tp) { max_tp = tp_sus; }
            if (tp_stac > max_tp) { max_tp = tp_stac; }
            {
                double lo = (p->engine_id == (uint8_t)FL_ENGINE_MI_RINGS) ? -48.0 : -42.0;
                double hi = (p->engine_id == (uint8_t)FL_ENGINE_MI_RINGS) ? -6.0 : -9.5;
                double tp_lim = (p->engine_id == (uint8_t)FL_ENGINE_MI_RINGS) ? 1.0 : 0.75;
                if (!isfinite(lufs_sus) || lufs_sus < lo || lufs_sus > hi || tp_sus > tp_lim ||
                    !isfinite(lufs_stac) || lufs_stac < lo || lufs_stac > hi || tp_stac > tp_lim) {
                    fprintf(stderr, "FAIL: preset[%u] '%s' eng=%u fx=%u sus=(%.2f,%.2f) stac=(%.2f,%.2f)\n",
                            idx, p->name, p->engine_id, p->fx_type, lufs_sus, tp_sus, lufs_stac, tp_stac);
                    failed++;
                }
            }
            audited++;
        }
    }

    free(mono);
    printf("INFO: audited=%u failed=%u LUFS=[%.2f, %.2f] max_TP=%.2f dBTP\n",
           audited, failed, min_lufs, max_lufs, max_tp);
    if (failed != 0u) {
        return 1;
    }
    printf("PASS: test_preset_bank_audit (%u/%u presets, TLV, BS.1770-4 dual-regime, MFCC-20)\n",
           audited, audited);
    return 0;
}
