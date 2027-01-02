/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fl_orig/kernels/bs2_kernel.h by sole author cibernakaq) */
/* Engine 58: BS-MONO — Dual PolyBLEP/BLAMP DCO + Sub + Filter FM + OTA/303 ZDF + wobble. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_BS2_TAU 6.28318530717958647692f

typedef struct fl_bs2_voice {
    float           ph1, ph2, sub_ph, lfo_ph;
    float           env_f;
    float           dc_x, dc_y;
    fl_zdf_filter_t flt_l;
    fl_zdf_filter_t flt_r;
    uint32_t        last_mode;
} fl_bs2_voice_t;

static float bs2_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static float bs2_blep(float p, float dt)
{
    if (dt <= 0.0f) { return 0.0f; }
    if (p < dt) { float x = p / dt; return x + x - x * x - 1.0f; }
    if (p > 1.0f - dt) { float x = (p - 1.0f) / dt; return x * x + x + x + 1.0f; }
    return 0.0f;
}

static float bs2_wave(float p, float dt, float shp01, float pw)
{
    float saw = 2.0f * p - 1.0f - bs2_blep(p, dt);
    float p2 = p + pw;
    float pls;
    if (p2 >= 1.0f) { p2 -= 1.0f; }
    pls = (p < pw ? 1.0f : -1.0f) + bs2_blep(p, dt) - bs2_blep(p2, dt) - (2.0f * pw - 1.0f);
    return saw * (1.0f - shp01) + pls * shp01;
}

static void bs2_voice_init(void *state, const void *shared, double sr)
{
    fl_bs2_voice_t *v = (fl_bs2_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->flt_l, sr, FL_ZDF_LADDER_4P);
    fl_zdf_init(&v->flt_r, sr, FL_ZDF_LADDER_4P);
}

static void bs2_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_bs2_voice_t *v = (fl_bs2_voice_t *)state;
    double sr = (ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->ph1 = (float)(seed & 0xFFu) * (1.0f / 256.0f);
    v->ph2 = v->ph1 * 0.5f;
    v->env_f = 1.0f;
    fl_zdf_init(&v->flt_l, sr, FL_ZDF_LADDER_4P);
    fl_zdf_init(&v->flt_r, sr, FL_ZDF_LADDER_4P);
}

static void bs2_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_bs2_voice_t *v = (fl_bs2_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 110.0f;
    float shape = bs2_c01(ctx->macro[0], 0.25f);
    float sub_lvl = bs2_c01(ctx->macro[1], 0.45f);
    float fm_amt = bs2_c01(ctx->macro[2], 0.08f);
    float cutoff = bs2_c01(ctx->macro[3], 0.62f);
    float reso = bs2_c01(ctx->macro[4], 0.35f);
    float drive = 1.0f + bs2_c01(ctx->macro[5], 0.3f) * 3.5f;
    float wobble = bs2_c01(ctx->macro[6], 0.0f);
    uint32_t use_diode = (bs2_c01(ctx->macro[7], 0.0f) >= 0.5f) ? 1u : 0u;
    float dt1 = flm_clampf(f0 / fs, 0.0001f, 0.42f);
    float dt2 = flm_clampf((f0 * 1.005f) / fs, 0.0001f, 0.42f);
    float dt_sub = flm_clampf((f0 * 0.5f) / fs, 0.0001f, 0.42f);
    float dc_r = expf(-FL_BS2_TAU * 32.0f / fs);
    float env_dec = expf(-1.0f / (fs * 0.28f));
    float lfo_inc = (1.5f + wobble * 10.5f) / fs;
    float pw = flm_clampf(ctx->pulse_width, 0.15f, 0.85f);
    uint32_t i;
    (void)shared;

    if (use_diode != v->last_mode) {
        v->flt_l.mode = use_diode ? FL_ZDF_DIODE_303 : FL_ZDF_LADDER_4P;
        v->flt_r.mode = v->flt_l.mode;
        v->last_mode = use_diode;
    }

    for (i = 0u; i < frames; ++i) {
        float o1 = bs2_wave(v->ph1, dt1, shape, pw);
        float o2 = bs2_wave(v->ph2, dt2, 1.0f - shape * 0.5f, 1.0f - pw);
        float sub = sinf(v->sub_ph * FL_BS2_TAU);
        float lfo = sinf(v->lfo_ph * FL_BS2_TAU) * wobble;
        float mix = o1 * 0.48f + o2 * 0.36f + sub * sub_lvl * 0.55f;
        float fc = 180.0f * powf(85.0f, bs2_c01(cutoff + v->env_f * 0.28f + lfo * 0.28f + o2 * fm_amt * 0.20f, 0.62f));
        float sat, yl, yr, dc;

        if ((i & 7u) == 0u) {
            fl_zdf_set_params(&v->flt_l, flm_clampf(fc, 60.0f, 0.42f * fs), reso * 0.85f, drive, 0.0f);
            fl_zdf_set_params(&v->flt_r, flm_clampf(fc * 1.02f, 60.0f, 0.42f * fs), reso * 0.85f, drive, 0.0f);
        }
        sat = tanhf(mix * (1.1f + 0.5f * drive));
        yl = fl_zdf_process_sample(&v->flt_l, sat);
        yr = fl_zdf_process_sample(&v->flt_r, sat);
        dc = yl - v->dc_x + dc_r * v->dc_y;
        v->dc_x = yl; v->dc_y = dc;

        out_l[i] = tanhf(dc * 2.4f);
        out_r[i] = tanhf((yr - yl + dc) * 2.4f);

        v->ph1 += dt1; if (v->ph1 >= 1.0f) { v->ph1 -= 1.0f; }
        v->ph2 += dt2; if (v->ph2 >= 1.0f) { v->ph2 -= 1.0f; }
        v->sub_ph += dt_sub; if (v->sub_ph >= 1.0f) { v->sub_ph -= 1.0f; }
        v->lfo_ph += lfo_inc; if (v->lfo_ph >= 1.0f) { v->lfo_ph -= 1.0f; }
        v->env_f *= env_dec;
    }
}

const fl_engine_vtable_t fl_vtable_bs2 = {
    FL_ENGINE_ABI_VERSION, "bs_mono", "BS-MONO",
    0u, sizeof(fl_bs2_voice_t),
    NULL, bs2_voice_init, bs2_note_on, bs2_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_bs2_vtable(void) { return &fl_vtable_bs2; }
