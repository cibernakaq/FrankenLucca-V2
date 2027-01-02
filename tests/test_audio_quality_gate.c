/* SPDX-License-Identifier: Apache-2.0 */
/* Sprint 1.3 Audio Quality Gate:
 *  1. Multi-engine registry & live zero-malloc switching across 2 instances (16 engines).
 *  2. ITU-R BS.1770-4 Dual-Regime loudness (sustained + staccato) & True Peak.
 *  3. 20-dim MFCC timbre diversity across all 16 engines (120 pairs) + 10 macro sweeps.
 *  4. 4096-pt 4-term Blackman-Harris SFDR at C6 (1046.5 Hz, 48 kHz). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <ebur128.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR          48000u
#define BLOCK       256u
#define PI_D        3.14159265358979323846
#define TAU_D       (2.0 * PI_D)
#define MFCC_FFT_N  2048u
#define MFCC_BINS   (MFCC_FFT_N / 2u + 1u)
#define MEL_BANDS   26u
#define MFCC_DIM    20u
#define SFDR_FFT_N  4096u
#define NUM_ENG     78u

static void radix2_fft(double *re, double *im, uint32_t n)
{
    uint32_t i, j = 0u, len;
    for (i = 1u; i < n; ++i) {
        uint32_t bit = n >> 1u;
        for (; (j & bit) != 0u; bit >>= 1u) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            double tr = re[i], ti = im[i];
            re[i] = re[j]; im[i] = im[j];
            re[j] = tr;    im[j] = ti;
        }
    }
    for (len = 2u; len <= n; len <<= 1u) {
        double ang = -TAU_D / (double)len;
        double wlen_r = cos(ang);
        double wlen_i = sin(ang);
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

static double hz_to_mel(double hz)
{
    return 2595.0 * log10(1.0 + hz / 700.0);
}

static double mel_to_hz(double mel)
{
    return 700.0 * (pow(10.0, mel / 2595.0) - 1.0);
}

static void compute_mfcc20(const float *mono, uint32_t total_len, double out_c[MFCC_DIM])
{
    double re[MFCC_FFT_N];
    double im[MFCC_FFT_N];
    double pwr[MFCC_BINS];
    double mel_pts[MEL_BANDS + 2u];
    double bin_pts[MEL_BANDS + 2u];
    double mel_e[MEL_BANDS];
    double mel_min = hz_to_mel(50.0);
    double mel_max = hz_to_mel(16000.0);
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
        double sum = 0.0;
        double f0 = bin_pts[m];
        double f1 = bin_pts[m + 1u];
        double f2 = bin_pts[m + 2u];
        for (i = 0u; i < MFCC_BINS; ++i) {
            double di = (double)i;
            double wt = 0.0;
            if (di >= f0 && di <= f1 && f1 > f0) {
                wt = (di - f0) / (f1 - f0);
            } else if (di > f1 && di <= f2 && f2 > f1) {
                wt = (f2 - di) / (f2 - f1);
            }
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

static double mfcc_dist_1_19(const double a[MFCC_DIM], const double b[MFCC_DIM])
{
    double sum = 0.0;
    uint32_t k;
    for (k = 1u; k < MFCC_DIM; ++k) {
        double d = a[k] - b[k];
        sum += d * d;
    }
    return sqrt(sum);
}

static void configure_engine_macros(fl_core_t *core, uint32_t eng, float macro_override)
{
    static const float k_def[NUM_ENG][8] = {
        { 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f }, /* 0: PolyBLEP */
        { 0.25f, 0.35f, 0.20f, 0.72f, 0.35f, 0.25f, 0.40f, 0.50f }, /* 1: VA PRO */
        { 0.40f, 0.55f, 0.35f, 0.45f, 0.30f, 0.50f, 0.60f, 0.45f }, /* 2: COLLIDE-NL */
        { 0.55f, 0.62f, 0.60f, 0.45f, 0.35f, 0.80f, 0.30f, 0.40f }, /* 3: SEEDS */
        { 0.35f, 0.55f, 0.50f, 0.38f, 0.78f, 0.25f, 0.45f, 0.35f }, /* 4: HYPER8 */
        { 0.32f, 0.88f, 0.72f, 0.25f, 0.40f, 0.62f, 0.78f, 0.28f }, /* 5: VITALIS (PADsynth) */
        { 0.05f, 0.35f, 0.40f, 0.68f, 0.42f, 0.28f, 0.35f, 0.10f }, /* 6: TAPE-TRON (Violins/Choir) */
        { 0.42f, 0.78f, 0.35f, 0.52f, 0.45f, 0.50f, 0.22f, 0.65f }, /* 7: ADDITIVE-512 (Bell/Harm) */
        { 0.08f, 0.62f, 0.74f, 0.48f, 0.66f, 0.35f, 0.68f, 0.42f }, /* 8: MODULAR-X (Buchla LPG) */
        { 0.22f, 0.36f, 0.18f, 0.25f, 0.54f, 0.18f, 0.15f, 0.65f }, /* 9: VOX PRO (AUTO-SATB) */
        { 0.26f, 0.62f, 0.38f, 0.55f, 0.72f, 0.35f, 0.50f, 0.60f }, /* 10: MOSAIC (Concatenative) */
        { 0.28f, 0.65f, 0.32f, 0.50f, 0.70f, 0.30f, 0.42f, 0.55f }, /* 11: RAVE-AI (Neural Latent) */
        { 0.55f, 0.25f, 0.42f, 0.48f, 0.60f, 0.82f, 0.62f, 0.50f }, /* 12: GENDYN (Stochastic) */
        { 0.10f, 0.62f, 0.35f, 0.28f, 0.65f, 0.55f, 0.18f, 0.72f }, /* 13: PIANO-PM (Stiff String) */
        { 0.25f, 0.55f, 0.20f, 0.38f, 0.72f, 0.42f, 0.62f, 0.55f }, /* 14: PLATE-2D (Kirchhoff FDTD) */
        { 0.85f, 0.74f, 0.45f, 0.35f, 0.30f, 0.64f, 0.58f, 0.25f }, /* 15: WIND-BOW (Helmholtz Bow) */
        { 0.42f, 0.64f, 0.38f, 0.76f, 0.52f, 0.30f, 0.28f, 0.58f }, /* 16: TZFM-LPG (Through-Zero FM) */
        { 0.48f, 0.62f, 0.35f, 0.14f, 0.78f, 0.36f, 0.18f, 0.62f }, /* 17: PULSAR (Formant Burst) */
        { 0.78f, 0.52f, 0.72f, 0.38f, 0.26f, 0.78f, 0.22f, 0.46f }, /* 18: BRASS-LIP (Waveguide Lip) */
        { 0.44f, 0.58f, 1.00f, 0.72f, 0.66f, 0.18f, 0.32f, 0.86f }, /* 19: SWARM-3D (Boids SEM) */
        [48] = { 0.38f, 0.62f, 0.45f, 0.54f, 0.46f, 0.76f, 0.32f, 0.68f }, /* 48: TERRAIN-2D */
        [49] = { 0.62f, 0.78f, 0.74f, 0.20f, 0.28f, 0.36f, 0.28f, 0.84f }, /* 49: SUPERSAW-7 */
        [50] = { 0.46f, 0.58f, 0.72f, 0.26f, 0.30f, 0.52f, 0.24f, 0.70f }, /* 50: MODAL-BAR */
        [51] = { 0.48f, 0.64f, 0.34f, 0.52f, 0.32f, 0.72f, 0.46f, 0.76f }, /* 51: VECTOR-4P */
        [52] = { 0.36f, 0.62f, 0.52f, 0.38f, 0.34f, 0.58f, 0.32f, 0.60f }, /* 52: MEMBRANE-DR */
        [53] = { 0.68f, 0.32f, 0.82f, 0.62f, 0.30f, 0.48f, 0.58f, 0.76f }, /* 53: SYMP-SITAR */
        [54] = { 0.44f, 0.78f, 0.28f, 0.48f, 0.42f, 0.28f, 0.52f, 0.82f }, /* 54: FBM-DRONE */
        [55] = { 0.28f, 0.14f, 0.46f, 0.52f, 0.32f, 0.42f, 0.36f, 0.74f }, /* 55: CHORD-MEM */
        [56] = { 0.50f, 0.25f, 0.35f, 0.65f, 0.68f, 0.28f, 0.30f, 0.72f }, /* 56: TIDAL-DS */
        [68] = { 0.05f, 0.72f, 0.45f, 0.20f, 0.50f, 0.38f, 0.55f, 0.30f }, /* 68: ROMPLER-SF */
        [73] = { 0.08f, 0.30f, 0.52f, 0.18f, 0.40f, 0.65f, 0.35f, 0.58f }, /* 73: VOXSING-G2P */
        [74] = { 0.48f, 0.55f, 0.72f, 0.58f, 0.60f, 0.28f, 0.45f, 0.50f }, /* 74: X0X-KIT */
        [75] = { 0.16f, 0.35f, 0.22f, 0.00f, 0.76f, 0.42f, 0.32f, 0.52f }, /* 75: SID-8580 */
        [76] = { 0.68f, 0.42f, 0.24f, 0.84f, 0.42f, 0.60f, 0.36f, 0.86f }, /* 76: STRING-BBD */
        [77] = { 0.25f, 0.48f, 0.50f, 0.20f, 0.45f, 0.62f, 0.30f, 0.58f }  /* 77: STRETCH-RESYN */
    };
    uint32_t m;
    fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)eng);
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, (eng == 0u) ? 0.35f : 0.45f);
    fl_core_set_param(core, FL_PARAM_OSC_WAVEFORM, (eng == 0u) ? 0.0f : 1.0f);
    for (m = 0u; m < 8u; ++m) {
        float val = k_def[eng][m];
        if (macro_override >= 0.0f && (m == 0u || m == 3u || m == 4u)) {
            val = macro_override;
        }
        fl_core_set_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + m), val);
    }
}

static int render_measure_regime(uint32_t eng, int staccato, float macro_override,
                                 double *out_lufs, double *out_tp_db,
                                 float *mono_capture, uint32_t capture_cap)
{
    fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
    fl_core_t *core;
    ebur128_state *eb;
    float l[BLOCK], r[BLOCK], inter[BLOCK * 2u];
    double tp_l = 0.0, tp_r = 0.0, tp_max;
    uint32_t total_frames = SR * 2u;
    uint32_t total_blocks = total_frames / BLOCK;
    uint32_t b, i, cap_pos = 0u;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) {
        return 0;
    }
    eb = ebur128_init(2u, SR, EBUR128_MODE_I | EBUR128_MODE_TRUE_PEAK);
    if (eb == NULL) {
        fl_core_destroy(core);
        return 0;
    }

    configure_engine_macros(core, eng, macro_override);
    fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, 6.0f);
    fl_core_set_param(core, FL_PARAM_ENV_DECAY_MS, 180.0f);
    fl_core_set_param(core, FL_PARAM_ENV_SUSTAIN, 0.80f);
    fl_core_set_param(core, FL_PARAM_ENV_RELEASE_MS, 140.0f);

    if (!staccato) {
        fl_core_note_on(core, 48u, 110u);
        fl_core_note_on(core, 55u, 108u);
        fl_core_note_on(core, 64u, 106u);
    }

    for (b = 0u; b < total_blocks; ++b) {
        if (staccato) {
            uint32_t step = (b * BLOCK) % (SR / 2u); /* 2 hits/sec */
            if (step < BLOCK) {
                fl_core_note_on(core, 60u, 118u);
            } else if (step >= (SR / 8u) && step < (SR / 8u) + BLOCK) {
                fl_core_note_off(core, 60u);
            }
        }
        fl_core_process(core, l, r, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            if (!isfinite(l[i]) || !isfinite(r[i]) || fabsf(l[i]) > 1.5f || fabsf(r[i]) > 1.5f) {
                fprintf(stderr, "FAIL: eng %u non-finite or runaway sample at blk %u\n", eng, b);
                ebur128_destroy(&eb);
                fl_core_destroy(core);
                return 0;
            }
            inter[i * 2u] = l[i];
            inter[i * 2u + 1u] = r[i];
            if (mono_capture != NULL && cap_pos < capture_cap) {
                mono_capture[cap_pos++] = 0.5f * (l[i] + r[i]);
            }
        }
        if (ebur128_add_frames_float(eb, inter, BLOCK) != EBUR128_SUCCESS) {
            ebur128_destroy(&eb);
            fl_core_destroy(core);
            return 0;
        }
    }

    if (ebur128_loudness_global(eb, out_lufs) != EBUR128_SUCCESS ||
        ebur128_true_peak(eb, 0u, &tp_l) != EBUR128_SUCCESS ||
        ebur128_true_peak(eb, 1u, &tp_r) != EBUR128_SUCCESS) {
        ebur128_destroy(&eb);
        fl_core_destroy(core);
        return 0;
    }

    tp_max = (tp_l > tp_r) ? tp_l : tp_r;
    *out_tp_db = (tp_max > 0.0) ? (20.0 * log10(tp_max)) : -120.0;
    ebur128_destroy(&eb);
    fl_core_destroy(core);
    return 1;
}

static int test_registry_and_live_switch(void)
{
    fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
    fl_core_t *a, *b;
    float la[BLOCK], ra[BLOCK], lb[BLOCK], rb[BLOCK];
    uint32_t e, i;

    fl_engines_attach_config(&cfg);
    a = fl_core_create(&cfg);
    b = fl_core_create(&cfg);
    if (a == NULL || b == NULL) {
        fl_core_destroy(a);
        fl_core_destroy(b);
        return 0;
    }
    if (fl_core_engine_count(a) != NUM_ENG || fl_core_engine_count(b) != NUM_ENG) {
        fprintf(stderr, "FAIL: expected %u engines, got %u\n", NUM_ENG, fl_core_engine_count(a));
        fl_core_destroy(a);
        fl_core_destroy(b);
        return 0;
    }
    for (e = 0u; e < NUM_ENG; ++e) {
        if (fl_core_engine_name(a, e) == NULL) {
            fprintf(stderr, "FAIL: engine %u has NULL name\n", e);
            fl_core_destroy(a);
            fl_core_destroy(b);
            return 0;
        }
    }

    configure_engine_macros(b, FL_ENGINE_VAPRO, -1.0f);
    fl_core_note_on(b, 57u, 110u);
    fl_core_note_on(a, 60u, 110u);
    for (e = 0u; e < NUM_ENG; ++e) {
        configure_engine_macros(a, e, -1.0f);
        fl_core_process(a, la, ra, BLOCK);
        fl_core_process(b, lb, rb, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            if (!isfinite(la[i]) || !isfinite(ra[i]) || !isfinite(lb[i]) || !isfinite(rb[i])) {
                fprintf(stderr, "FAIL: live switch to engine %u produced non-finite output\n", e);
                fl_core_destroy(a);
                fl_core_destroy(b);
                return 0;
            }
        }
    }
    if ((uint32_t)fl_core_get_param(b, FL_PARAM_ENGINE_ID) != (uint32_t)FL_ENGINE_VAPRO) {
        fprintf(stderr, "FAIL: cross-talk detected on instance B engine id\n");
        fl_core_destroy(a);
        fl_core_destroy(b);
        return 0;
    }
    fl_core_destroy(a);
    fl_core_destroy(b);
    return 1;
}

static double measure_sfdr_db(uint32_t eng, float osc_wave, float macro_shape, float macro_cut, int exclude_harmonics)
{
    fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
    fl_core_t *core;
    float l[BLOCK], r[BLOCK];
    double re[SFDR_FFT_N], im[SFDR_FFT_N];
    double peak_fund = -300.0, peak_spur = -300.0;
    const double f0 = 1046.50226;
    uint32_t fund_bin = (uint32_t)(f0 * (double)SFDR_FFT_N / (double)SR + 0.5);
    uint32_t i, b, pos = 0u;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) {
        return -999.0;
    }
    configure_engine_macros(core, eng, -1.0f);
    fl_core_set_param(core, FL_PARAM_OSC_WAVEFORM, osc_wave);
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, 2.0f);
    fl_core_set_param(core, FL_PARAM_ENV_SUSTAIN, 1.0f);
    if (eng == FL_ENGINE_VAPRO) {
        fl_core_set_param(core, FL_PARAM_MACRO_0, macro_shape);
        fl_core_set_param(core, FL_PARAM_MACRO_1, 0.0f); /* single pure VCO */
        fl_core_set_param(core, FL_PARAM_MACRO_2, 0.0f); /* no sub/noise */
        fl_core_set_param(core, FL_PARAM_MACRO_3, macro_cut);
        fl_core_set_param(core, FL_PARAM_MACRO_4, 0.0f); /* zero reso */
        fl_core_set_param(core, FL_PARAM_MACRO_6, 0.0f); /* min drive */
    }
    fl_core_note_on(core, 84u, 112u); /* C6 = 1046.5 Hz */

    /* Skip 2048 samples of attack transient */
    for (b = 0u; b < 8u; ++b) {
        fl_core_process(core, l, r, BLOCK);
    }
    while (pos < SFDR_FFT_N) {
        fl_core_process(core, l, r, BLOCK);
        for (i = 0u; i < BLOCK && pos < SFDR_FFT_N; ++i, ++pos) {
            double w = 0.35875
                     - 0.48829 * cos(TAU_D * (double)pos / (double)(SFDR_FFT_N - 1u))
                     + 0.14128 * cos(2.0 * TAU_D * (double)pos / (double)(SFDR_FFT_N - 1u))
                     - 0.01168 * cos(3.0 * TAU_D * (double)pos / (double)(SFDR_FFT_N - 1u));
            re[pos] = (double)(0.5f * (l[i] + r[i])) * w;
            im[pos] = 0.0;
        }
    }
    fl_core_destroy(core);

    radix2_fft(re, im, SFDR_FFT_N);
    for (i = 4u; i < SFDR_FFT_N / 2u; ++i) {
        double mag2 = re[i] * re[i] + im[i] * im[i];
        double db = 10.0 * log10(mag2 > 1e-24 ? mag2 : 1e-24);
        if (i + 6u >= fund_bin && i <= fund_bin + 6u) {
            if (db > peak_fund) { peak_fund = db; }
        } else {
            int is_harm = 0;
            if (exclude_harmonics) {
                uint32_t h;
                for (h = 2u; h <= 22u; ++h) {
                    double h_hz = f0 * (double)h;
                    uint32_t h_bin;
                    if (h_hz >= (double)SR * 0.5) { break; }
                    h_bin = (uint32_t)(h_hz * (double)SFDR_FFT_N / (double)SR + 0.5);
                    if (i + 6u >= h_bin && i <= h_bin + 6u) {
                        is_harm = 1;
                        break;
                    }
                }
            }
            if (!is_harm && db > peak_spur) {
                peak_spur = db;
            }
        }
    }
    return peak_fund - peak_spur;
}

int main(void)
{
    double mfcc[NUM_ENG][MFCC_DIM];
    float *mono = (float *)malloc(SR * 2u * sizeof(float));
    uint32_t e, j;
    double sfdr_sine, sfdr_vapro;

    if (mono == NULL) {
        return 1;
    }

    if (!test_registry_and_live_switch()) {
        free(mono);
        return 1;
    }

    for (e = 0u; e < NUM_ENG; ++e) {
        double lufs_sus = 0.0, tp_sus = 0.0;
        double lufs_stac = 0.0, tp_stac = 0.0;
        if (!render_measure_regime(e, 0, -1.0f, &lufs_sus, &tp_sus, mono, SR * 2u)) {
            free(mono);
            return 1;
        }
        compute_mfcc20(mono, SR * 2u, mfcc[e]);
        if (!render_measure_regime(e, 1, -1.0f, &lufs_stac, &tp_stac, NULL, 0u)) {
            free(mono);
            return 1;
        }
        printf("INFO: eng[%u] sus=(%.2f LUFS, %.2f dBTP) stac=(%.2f LUFS, %.2f dBTP)\n",
               e, lufs_sus, tp_sus, lufs_stac, tp_stac);
        if (!isfinite(lufs_sus) || lufs_sus < -27.5 || lufs_sus > -14.0 || tp_sus > 0.5) {
            fprintf(stderr, "FAIL: eng %u sustained BS.1770-4 out of bounds (%.2f LUFS, %.2f dBTP)\n",
                    e, lufs_sus, tp_sus);
            free(mono);
            return 1;
        }
        if (!isfinite(lufs_stac) || lufs_stac < -33.0 || lufs_stac > -14.0 || tp_stac > 0.5) {
            fprintf(stderr, "FAIL: eng %u staccato BS.1770-4 out of bounds (%.2f LUFS, %.2f dBTP)\n",
                    e, lufs_stac, tp_stac);
            free(mono);
            return 1;
        }
    }

    for (e = 0u; e < NUM_ENG; ++e) {
        for (j = e + 1u; j < NUM_ENG; ++j) {
            double d = mfcc_dist_1_19(mfcc[e], mfcc[j]);
            if (d <= 0.5) {
                fprintf(stderr, "FAIL: MFCC diversity too low between eng %u and %u (d=%.3f)\n", e, j, d);
                free(mono);
                return 1;
            }
        }
    }

    /* Macro sweep shift verification across 10 engines */
    {
        static const uint32_t k_sweep_eng[10] = {
            FL_ENGINE_VAPRO, FL_ENGINE_HYPER8, FL_ENGINE_VITALIS,
            FL_ENGINE_MODULAR_X, FL_ENGINE_VOXPRO,
            FL_ENGINE_MOSAIC, FL_ENGINE_RAVE_AI, FL_ENGINE_GENDYN,
            FL_ENGINE_PLATE_2D, FL_ENGINE_WIND_BOW
        };
        static const char *const k_sweep_name[10] = {
            "VA_PRO", "HYPER8", "VITALIS", "MODULAR_X", "VOX_PRO",
            "MOSAIC", "RAVE_AI", "GENDYN", "PLATE_2D", "WIND_BOW"
        };
        double lufs_tmp = 0.0, tp_tmp = 0.0;
        double mfcc_hi[MFCC_DIM];
        uint32_t si;
        for (si = 0u; si < 10u; ++si) {
            uint32_t se = k_sweep_eng[si];
            double d;
            if (!render_measure_regime(se, 0, 0.92f, &lufs_tmp, &tp_tmp, mono, SR * 2u)) {
                free(mono);
                return 1;
            }
            compute_mfcc20(mono, SR * 2u, mfcc_hi);
            d = mfcc_dist_1_19(mfcc[se], mfcc_hi);
            printf("INFO: macro-sweep MFCC shift %s=%.3f\n", k_sweep_name[si], d);
            if (d <= 0.5) {
                fprintf(stderr, "FAIL: macro sweep did not shift timbre on %s (d=%.3f)\n",
                        k_sweep_name[si], d);
                free(mono);
                return 1;
            }
        }
    }

    sfdr_sine = measure_sfdr_db(FL_ENGINE_POLYBLEP, 0.0f, 0.0f, 0.0f, 0);
    sfdr_vapro = measure_sfdr_db(FL_ENGINE_VAPRO, 0.0f, 0.0f, 0.95f, 1);
    printf("INFO: SFDR PolyBLEP_Sine=%.2f dB, VA_PRO_Saw_LP=%.2f dB\n", sfdr_sine, sfdr_vapro);
    if (sfdr_sine < 55.0 || sfdr_vapro < 32.0) {
        fprintf(stderr, "FAIL: SFDR below threshold (sine=%.2f, vapro=%.2f)\n", sfdr_sine, sfdr_vapro);
        free(mono);
        return 1;
    }

    free(mono);
    printf("PASS: test_audio_quality_gate (78 engines, live switch, BS.1770-4 dual-regime, MFCC-20, SFDR)\n");
    return 0;
}
