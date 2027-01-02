/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 44: FRODHES — Electro-mechanical tine electric piano. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_FR_TAU 6.28318530717958647692f

typedef struct fl_frodhes_voice {
    float    ph_fund;
    float    ph_t1;
    float    ph_t2;
    float    ph_trem;
    float    tine_env;
    float    thump_env;
    float    body_env;
    uint32_t rng;
} fl_frodhes_voice_t;

static float fr_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float fr_noise(uint32_t *st)
{
    uint32_t x = *st;
    if (x == 0u) { x = 0x4444CAFEu; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static float fr_pickup(float x, float bias, float drive)
{
    float xd = x * drive + bias;
    float y = xd / (1.0f + fabsf(xd));
    float y0 = bias / (1.0f + fabsf(bias));
    return y - y0;
}

static void fr_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_frodhes_voice_t *v = (fl_frodhes_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0x4444CAFEu;
}

static void fr_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_frodhes_voice_t *v = (fl_frodhes_voice_t *)state;
    (void)shared;
    (void)ctx;
    v->ph_fund = 0.0f;
    v->ph_t1 = 0.0f;
    v->ph_t2 = 0.0f;
    v->tine_env = 1.0f;
    v->thump_env = 1.0f;
    v->body_env = 1.0f;
    v->rng = (seed != 0u) ? seed : 0x4444CAFEu;
}

static void fr_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_frodhes_voice_t *v = (fl_frodhes_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * fr_clamp01(ctx->velocity, 0.85f);
    float m0 = fr_clamp01(ctx->macro[0], 0.35f); /* tine bell brightness */
    float m1 = fr_clamp01(ctx->macro[1], 0.30f); /* pickup bark drive */
    float m2 = fr_clamp01(ctx->macro[2], 0.35f); /* pickup asymmetry bias */
    float m3 = fr_clamp01(ctx->macro[3], 0.35f); /* tine decay time */
    float m4 = fr_clamp01(ctx->macro[4], 0.30f); /* suitcase tremolo rate */
    float m5 = fr_clamp01(ctx->macro[5], 0.35f); /* suitcase tremolo depth */
    float m6 = fr_clamp01(ctx->macro[6], 0.25f); /* key thump transient */
    float m7 = fr_clamp01(ctx->macro[7], 0.45f); /* stereo autopan width */

    float max_hz = (float)sr * 0.44f;
    float g_t1 = (fc * 6.27f < max_hz) ? 1.0f : 0.0f;
    float g_t2 = (fc * 14.1f < max_hz) ? 1.0f : 0.0f;
    float inc_f = FL_FR_TAU * fc * inv_sr;
    float inc_t1 = FL_FR_TAU * (fc * 6.27f) * inv_sr;
    float inc_t2 = FL_FR_TAU * (fc * 14.1f) * inv_sr;
    float inc_trem = FL_FR_TAU * (1.8f + 7.2f * m4) * inv_sr;
    float tine_k = expf(-inv_sr / (0.045f + 0.28f * m3));
    float thump_k = expf(-inv_sr / 0.012f);
    float body_k = expf(-inv_sr / (1.8f + 1.5f * m3));
    float drive = 1.4f + 3.2f * m1;
    float bias = 0.14f + 0.52f * m2;
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float tonebar, tine, thump, sig, sat, pan_l, pan_r, sl, sr_sig;

        tonebar = sinf(v->ph_fund)
                + 0.22f * sinf(v->ph_fund * 2.0f)
                + 0.09f * sinf(v->ph_fund * 3.0f);
        tine = (g_t1 * sinf(v->ph_t1) * 0.72f + g_t2 * sinf(v->ph_t2) * 0.34f)
             * v->tine_env * (0.28f + 0.72f * m0);
        thump = fr_noise(&v->rng) * v->thump_env * (0.18f + 0.42f * m6);

        sig = tonebar * (0.38f + 0.42f * v->body_env) + tine + thump;
        sat = fr_pickup(sig * vel, bias, drive);

        pan_l = 1.0f - (0.18f + 0.55f * m5) * (0.5f + 0.5f * sinf(v->ph_trem));
        pan_r = 1.0f - (0.18f + 0.55f * m5) * (0.5f + 0.5f * sinf(v->ph_trem + 3.14159f * m7));

        sl = tanhf(sat * pan_l * 1.35f) * 0.72f;
        sr_sig = tanhf(sat * pan_r * 1.35f) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->ph_fund += inc_f; if (v->ph_fund > FL_FR_TAU) { v->ph_fund -= FL_FR_TAU; }
        v->ph_t1 += inc_t1;  if (v->ph_t1 > FL_FR_TAU) { v->ph_t1 -= FL_FR_TAU; }
        v->ph_t2 += inc_t2;  if (v->ph_t2 > FL_FR_TAU) { v->ph_t2 -= FL_FR_TAU; }
        v->ph_trem += inc_trem; if (v->ph_trem > FL_FR_TAU) { v->ph_trem -= FL_FR_TAU; }
        v->tine_env *= tine_k;
        v->thump_env *= thump_k;
        v->body_env *= body_k;
    }
}

const fl_engine_vtable_t fl_vtable_frodhes = {
    FL_ENGINE_ABI_VERSION,
    "frodhes",
    "FRODHES",
    0u,
    sizeof(fl_frodhes_voice_t),
    NULL,
    fr_voice_init,
    fr_note_on,
    fr_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_frodhes_vtable(void)
{
    return &fl_vtable_frodhes;
}
