/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 37: ACID-303 — PolyBLEP saw/square + accent diode ladder bassline. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

typedef struct fl_acid303_voice {
    float           phase;
    float           env;
    float           accent_env;
    fl_zdf_filter_t diode_l;
    fl_zdf_filter_t diode_r;
} fl_acid303_voice_t;

static float a303_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float a303_polyblep(float t, float dt)
{
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static void a303_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_acid303_voice_t *v = (fl_acid303_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->diode_l, sample_rate, FL_ZDF_DIODE_303);
    fl_zdf_init(&v->diode_r, sample_rate, FL_ZDF_DIODE_303);
}

static void a303_note_on(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_acid303_voice_t *v = (fl_acid303_voice_t *)state;
    float vel = a303_clamp01(ctx->velocity, 0.85f);
    (void)shared;
    (void)seed;
    v->env = 1.0f;
    v->accent_env = (vel > 0.65f) ? ((vel - 0.65f) / 0.35f) : 0.25f;
    fl_zdf_reset(&v->diode_l);
    fl_zdf_reset(&v->diode_r);
}

static void a303_render(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx,
                        float *out_l, float *out_r, uint32_t frames)
{
    fl_acid303_voice_t *v = (fl_acid303_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 110.0f;
    float m0 = a303_clamp01(ctx->macro[0], 0.0f);  /* saw <-> hollow square */
    float m1 = a303_clamp01(ctx->macro[1], 0.35f); /* base cutoff */
    float m2 = a303_clamp01(ctx->macro[2], 0.65f); /* diode resonance */
    float m3 = a303_clamp01(ctx->macro[3], 0.55f); /* env mod depth */
    float m4 = a303_clamp01(ctx->macro[4], 0.40f); /* filter decay */
    float m5 = a303_clamp01(ctx->macro[5], 0.45f); /* accent intensity */
    float m6 = a303_clamp01(ctx->macro[6], 0.40f); /* overdrive grit */
    float m7 = a303_clamp01(ctx->macro[7], 0.30f); /* stereo filter spread */

    float dt = fc / (float)sr;
    float env_coef = expf(-1.0f / ((0.06f + 0.65f * m4) * (float)sr));
    float acc_coef = expf(-1.0f / (0.14f * (float)sr));
    float cut_base = 420.0f + m1 * 3800.0f;
    float cut_mod = cut_base + (m3 * 7200.0f + m5 * 3600.0f * v->accent_env) * v->env;
    float drive = 1.45f + 3.0f * m6 + 0.8f * m5 * v->accent_env;
    float reso = m2 * 0.94f;
    uint32_t i;
    (void)shared;

    fl_zdf_set_params(&v->diode_l, cut_mod, reso, drive, 0.0f);
    fl_zdf_set_params(&v->diode_r, cut_mod * (1.0f + 0.16f * m7), reso, drive, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float saw = (2.0f * v->phase - 1.0f) - a303_polyblep(v->phase, dt);
        float p2 = v->phase + 0.5f;
        float sq;
        float osc;
        float sl, sr_sig;

        if (p2 >= 1.0f) { p2 -= 1.0f; }
        sq = (v->phase < 0.5f ? 1.0f : -1.0f) + a303_polyblep(v->phase, dt) - a303_polyblep(p2, dt);
        osc = (saw * (1.0f - m0) + sq * m0) * 1.65f;

        sl = tanhf(fl_zdf_process_sample(&v->diode_l, osc) * (2.6f + 1.1f * m6)) * 0.72f;
        sr_sig = tanhf(fl_zdf_process_sample(&v->diode_r, osc) * (2.6f + 1.1f * m6)) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->phase += dt;
        if (v->phase >= 1.0f) { v->phase -= 1.0f; }
        v->env *= env_coef;
        v->accent_env *= acc_coef;
    }
}

const fl_engine_vtable_t fl_vtable_acid303 = {
    FL_ENGINE_ABI_VERSION,
    "acid_303",
    "ACID-303",
    0u,
    sizeof(fl_acid303_voice_t),
    NULL,
    a303_voice_init,
    a303_note_on,
    a303_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_acid303_vtable(void)
{
    return &fl_vtable_acid303;
}
