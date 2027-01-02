/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 62: PROPHET-R4 — Clean-room dual-VCO polyphonic VA with Hard Sync,
 * Poly-Mod (Osc B + Env -> Pitch/PW/Cutoff), Curtis 4-pole ZDF ladder & slop.
 * Zero code copied from V1 GPL p5_dsp.c. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_P5_TAU 6.28318530717958647692f

typedef struct fl_prophet_voice {
    float           ph_a, ph_b;
    float           env_f;
    float           slop_cents;
    float           dc_x, dc_y;
    fl_zdf_filter_t flt_l;
    fl_zdf_filter_t flt_r;
    uint32_t        rng;
} fl_prophet_voice_t;

static float p5_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static float p5_blep(float t, float dt)
{
    if (dt <= 0.0f) { return 0.0f; }
    if (t < dt) { float x = t / dt; return x + x - x * x - 1.0f; }
    if (t > 1.0f - dt) { float x = (t - 1.0f) / dt; return x * x + x + x + 1.0f; }
    return 0.0f;
}

static uint32_t p5_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50523445u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static void p5_voice_init(void *state, const void *shared, double sr)
{
    fl_prophet_voice_t *v = (fl_prophet_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->flt_l, sr, FL_ZDF_LADDER_4P);
    fl_zdf_init(&v->flt_r, sr, FL_ZDF_LADDER_4P);
}

static void p5_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_prophet_voice_t *v = (fl_prophet_voice_t *)state;
    double sr = (ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = seed ? seed : 0x50523445u;
    v->ph_a = (float)(p5_rng(&v->rng) & 0xFFu) * (1.0f / 256.0f);
    v->ph_b = (float)(p5_rng(&v->rng) & 0xFFu) * (1.0f / 256.0f);
    v->slop_cents = (((float)(p5_rng(&v->rng) >> 8u) * (1.0f / 8388608.0f)) - 1.0f) * 14.0f;
    v->env_f = 1.0f;
    fl_zdf_init(&v->flt_l, sr, FL_ZDF_LADDER_4P);
    fl_zdf_init(&v->flt_r, sr, FL_ZDF_LADDER_4P);
}

static void p5_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_prophet_voice_t *v = (fl_prophet_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    float shape = p5_c01(ctx->macro[0], 0.25f);
    float detune = p5_c01(ctx->macro[1], 0.3f) * 0.020f;
    float sync_amt = p5_c01(ctx->macro[2], 0.0f);
    float polymod = p5_c01(ctx->macro[3], 0.15f);
    float cutoff = p5_c01(ctx->macro[4], 0.58f);
    float reso = p5_c01(ctx->macro[5], 0.28f);
    float noise_lvl = p5_c01(ctx->macro[6], 0.05f);
    float vintage = p5_c01(ctx->macro[7], 0.35f);
    float slop_mul = powf(2.0f, (v->slop_cents * vintage) / 1200.0f);
    float f_b = f0 * (1.0f + detune) * slop_mul;
    float pw_base = flm_clampf(ctx->pulse_width, 0.15f, 0.85f);
    float env_dec = expf(-1.0f / (fs * 0.42f));
    float dc_r = expf(-FL_P5_TAU * 20.0f / fs);
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float dt_b = flm_clampf(f_b / fs, 0.0001f, 0.42f);
        float saw_b = 2.0f * v->ph_b - 1.0f - p5_blep(v->ph_b, dt_b);
        float tri_b = 1.0f - 4.0f * fabsf(v->ph_b - 0.5f);
        float osc_b = saw_b * (1.0f - shape) + tri_b * shape;
        float pm_mod = (osc_b * 0.6f + v->env_f * 0.4f) * polymod;
        float f_a = f0 * slop_mul * (1.0f + sync_amt * 1.4f + pm_mod * 0.35f);
        float dt_a = flm_clampf(f_a / fs, 0.0001f, 0.42f);
        float pw_a = flm_clampf(pw_base + pm_mod * 0.25f, 0.12f, 0.88f);
        float p2 = v->ph_a + pw_a;
        float saw_a, pls_a, osc_a, nz, mix, fc, yl, yr, dc;

        if (p2 >= 1.0f) { p2 -= 1.0f; }
        saw_a = 2.0f * v->ph_a - 1.0f - p5_blep(v->ph_a, dt_a);
        pls_a = (v->ph_a < pw_a ? 1.0f : -1.0f) + p5_blep(v->ph_a, dt_a) - p5_blep(p2, dt_a) - (2.0f * pw_a - 1.0f);
        osc_a = saw_a * (1.0f - shape) + pls_a * shape;
        nz = ((float)(p5_rng(&v->rng) >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
        mix = tanhf((osc_a * 0.48f + osc_b * 0.42f + nz * noise_lvl * 0.25f) * 1.15f);

        if ((i & 7u) == 0u) {
            fc = 100.0f * powf(140.0f, p5_c01(cutoff + v->env_f * 0.25f + pm_mod * 0.20f, 0.55f));
            fl_zdf_set_params(&v->flt_l, flm_clampf(fc, 50.0f, 0.42f * fs), reso * 0.86f, 1.25f, 0.0f);
            fl_zdf_set_params(&v->flt_r, flm_clampf(fc * (1.0f + 0.04f * vintage), 50.0f, 0.42f * fs), reso * 0.86f, 1.25f, 0.0f);
        }
        yl = fl_zdf_process_sample(&v->flt_l, mix);
        yr = fl_zdf_process_sample(&v->flt_r, mix);
        dc = yl - v->dc_x + dc_r * v->dc_y;
        v->dc_x = yl; v->dc_y = dc;

        out_l[i] = tanhf(dc * 1.85f);
        out_r[i] = tanhf((yr - yl + dc) * 1.85f);

        v->ph_a += dt_a; if (v->ph_a >= 1.0f) { v->ph_a -= 1.0f; }
        v->ph_b += dt_b;
        if (v->ph_b >= 1.0f) {
            v->ph_b -= 1.0f;
            if (sync_amt > 0.05f) { v->ph_a = 0.0f; }
        }
        v->env_f *= env_dec;
    }
}

const fl_engine_vtable_t fl_vtable_prophet_r4 = {
    FL_ENGINE_ABI_VERSION, "prophet_r4", "PROPHET-R4",
    0u, sizeof(fl_prophet_voice_t),
    NULL, p5_voice_init, p5_note_on, p5_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_prophet_r4_vtable(void) { return &fl_vtable_prophet_r4; }
