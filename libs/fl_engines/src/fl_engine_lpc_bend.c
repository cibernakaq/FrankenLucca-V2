/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 33: LPC-BEND — Schur-Cohn stable 4-stage all-pole lattice LPC synth. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_LPC_ORDER 4u
#define FL_LPC_TAU   6.28318530717958647692f

typedef struct fl_lpc_bend_voice {
    float    b_l[FL_LPC_ORDER + 1u];
    float    b_r[FL_LPC_ORDER + 1u];
    float    phase;
    float    crush_acc;
    float    held_exc;
    uint32_t rng;
} fl_lpc_bend_voice_t;

static float lpc_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float lpc_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x71C0B333u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static float lpc_lattice_step(float x, const float *k, float *b)
{
    float f = x;
    int m;
    for (m = (int)FL_LPC_ORDER - 1; m >= 0; --m) {
        f -= k[m] * b[m];
        if (!isfinite(f)) { f = 0.0f; }
        if (f > 4.0f) { f = 4.0f; }
        if (f < -4.0f) { f = -4.0f; }
        b[m + 1] = b[m] + k[m] * f;
        if (!isfinite(b[m + 1])) { b[m + 1] = 0.0f; }
        if (b[m + 1] > 4.0f) { b[m + 1] = 4.0f; }
        if (b[m + 1] < -4.0f) { b[m + 1] = -4.0f; }
    }
    b[0] = f;
    return f;
}

static void lpc_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_lpc_bend_voice_t *v = (fl_lpc_bend_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0x71C0B333u;
}

static void lpc_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_lpc_bend_voice_t *v = (fl_lpc_bend_voice_t *)state;
    (void)shared;
    (void)ctx;
    v->rng = (seed != 0u) ? seed : 0x71C0B333u;
    memset(v->b_l, 0, sizeof(v->b_l));
    memset(v->b_r, 0, sizeof(v->b_r));
}

static void lpc_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_frames[6][FL_LPC_ORDER] = {
        { -0.78f,  0.42f, -0.22f,  0.12f }, /* AA */
        { -0.84f,  0.66f, -0.44f,  0.22f }, /* EE */
        { -0.62f,  0.24f,  0.18f, -0.14f }, /* OO */
        {  0.45f, -0.52f,  0.38f, -0.18f }, /* Metallic */
        { -0.88f,  0.72f,  0.32f, -0.28f }, /* Nasal */
        {  0.62f,  0.48f, -0.54f,  0.32f }  /* Bent Robot */
    };
    fl_lpc_bend_voice_t *v = (fl_lpc_bend_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = lpc_clamp01(ctx->macro[0], 0.0f);  /* LPC frame selector */
    float m1 = lpc_clamp01(ctx->macro[1], 0.35f); /* reflection bend warp */
    float m2 = lpc_clamp01(ctx->macro[2], 0.25f); /* unvoiced breath/noise */
    float m3 = lpc_clamp01(ctx->macro[3], 0.15f); /* clock-crush rate reducer */
    float m4 = lpc_clamp01(ctx->macro[4], 0.45f); /* voiced saw/pulse mix */
    float m5 = lpc_clamp01(ctx->macro[5], 0.55f); /* gain / brightness */
    float m6 = lpc_clamp01(ctx->macro[6], 0.35f); /* lattice pole tightness */
    float m7 = lpc_clamp01(ctx->macro[7], 0.45f); /* stereo reflection skew */

    uint32_t fi = (uint32_t)(m0 * 5.0f + 0.5f) % 6u;
    float kl[FL_LPC_ORDER];
    float kr[FL_LPC_ORDER];
    float dt = fc / (float)sr;
    float crush_step = 1.0f - 0.88f * m3;
    uint32_t m, i;
    (void)shared;

    for (m = 0u; m < FL_LPC_ORDER; ++m) {
        float bend = (m1 - 0.5f) * 0.72f * ((m & 1u) ? -1.0f : 1.0f);
        float base = (k_frames[fi][m] + bend) * (0.55f + 0.45f * m6);
        /* Strict Schur-Cohn reflection coefficient clamp |k_m| <= 0.92 */
        float l = base - 0.12f * m7;
        float r = base + 0.12f * m7;
        if (l > 0.92f) { l = 0.92f; }
        if (l < -0.92f) { l = -0.92f; }
        if (r > 0.92f) { r = 0.92f; }
        if (r < -0.92f) { r = -0.92f; }
        kl[m] = l;
        kr[m] = r;
    }

    for (i = 0u; i < frames; ++i) {
        float saw = 2.0f * v->phase - 1.0f;
        float pulse = (v->phase < 0.25f) ? 0.8f : -0.25f;
        float voiced = saw * m4 + pulse * (1.0f - m4);
        float raw = voiced * 0.35f + lpc_noise(&v->rng) * m2 * 0.32f;
        float sl, sr_sig;

        v->crush_acc += crush_step;
        if (v->crush_acc >= 1.0f) {
            v->crush_acc -= 1.0f;
            v->held_exc = raw;
        }
        sl = lpc_lattice_step(v->held_exc, kl, v->b_l);
        sr_sig = lpc_lattice_step(v->held_exc, kr, v->b_r);

        sl = tanhf((sl * (0.55f + 0.8f * m5) + 0.22f * sinf(FL_LPC_TAU * v->phase))) * 0.70f;
        sr_sig = tanhf((sr_sig * (0.55f + 0.8f * m5) + 0.22f * sinf(FL_LPC_TAU * v->phase))) * 0.70f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->phase += dt;
        if (v->phase >= 1.0f) { v->phase -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_lpc_bend = {
    FL_ENGINE_ABI_VERSION,
    "lpc_bend",
    "LPC-BEND",
    0u,
    sizeof(fl_lpc_bend_voice_t),
    NULL,
    lpc_voice_init,
    lpc_note_on,
    lpc_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_lpc_bend_vtable(void)
{
    return &fl_vtable_lpc_bend;
}
