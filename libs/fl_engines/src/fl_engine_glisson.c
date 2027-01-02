/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 40: GLISSON — Microsound granular pitch-trajectory synthesizer. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_GL_TAU    6.28318530717958647692f
#define FL_GL_GRAINS 4u

typedef struct fl_glisson_grain {
    float phase;
    float age;
    float dur;
    float start_hz;
    float end_hz;
    float pan;
    int   active;
} fl_glisson_grain_t;

typedef struct fl_glisson_voice {
    fl_glisson_grain_t g[FL_GL_GRAINS];
    float              trig_acc;
    float              core_ph;
    uint32_t           next_g;
    uint32_t           rng;
} fl_glisson_voice_t;

static float gl_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float gl_rand(uint32_t *st)
{
    uint32_t x = *st;
    if (x == 0u) { x = 0x4040CAFEu; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return (float)(x & 0xFFFFu) / 65535.0f;
}

static void gl_spawn(fl_glisson_voice_t *v, float fc, float dur_s,
                     float glide_semi, float spread_semi, float width)
{
    fl_glisson_grain_t *gr = &v->g[v->next_g];
    float j0 = (gl_rand(&v->rng) - 0.5f) * 2.0f * spread_semi;
    float sign = ((v->next_g & 1u) == 0u) ? 1.0f : -1.0f;
    gr->phase = 0.0f;
    gr->age = 0.0f;
    gr->dur = (dur_s > 0.015f) ? dur_s : 0.015f;
    gr->start_hz = fc * powf(2.0f, j0 / 12.0f);
    gr->end_hz = gr->start_hz * powf(2.0f, (glide_semi * sign * 0.35f + glide_semi * 0.65f) / 12.0f);
    gr->pan = 0.5f + sign * 0.42f * width;
    gr->active = 1;
    v->next_g = (v->next_g + 1u) & (FL_GL_GRAINS - 1u);
}

static void gl_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_glisson_voice_t *v = (fl_glisson_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0x4040CAFEu;
}

static void gl_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_glisson_voice_t *v = (fl_glisson_voice_t *)state;
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m1 = gl_clamp01(ctx->macro[1], 0.35f);
    float m2 = gl_clamp01(ctx->macro[2], 0.0f);
    float m3 = gl_clamp01(ctx->macro[3], 0.25f);
    float m7 = gl_clamp01(ctx->macro[7], 0.65f);
    float dur_s = 0.055f + 0.115f * m1;
    float glide = (m2 - 0.5f) * 24.0f;
    (void)shared;

    memset(v, 0, sizeof(*v));
    v->rng = (seed != 0u) ? seed : 0x4040CAFEu;
    /* Spawn grain 0 immediately for crisp staccato onset */
    gl_spawn(v, fc, dur_s, glide, 3.0f * m3, 0.35f + 0.65f * m7);
    v->trig_acc = 0.0f;
}

static void gl_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_glisson_voice_t *v = (fl_glisson_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * gl_clamp01(ctx->velocity, 0.85f);
    float m0 = gl_clamp01(ctx->macro[0], 0.20f); /* grain density rate */
    float m1 = gl_clamp01(ctx->macro[1], 0.35f); /* grain duration */
    float m2 = gl_clamp01(ctx->macro[2], 0.0f);  /* glissando semitones (-12..+12) */
    float m3 = gl_clamp01(ctx->macro[3], 0.25f); /* pitch scatter */
    float m4 = gl_clamp01(ctx->macro[4], 0.35f); /* harmonic brightness */
    float m5 = gl_clamp01(ctx->macro[5], 0.25f); /* sub-core anchor */
    float m6 = gl_clamp01(ctx->macro[6], 0.20f); /* gliss FM shimmer */
    float m7 = gl_clamp01(ctx->macro[7], 0.65f); /* stereo spread */

    float rate_hz = 22.0f + 68.0f * m0;
    float trig_inc = rate_hz * inv_sr;
    float dur_s = 0.055f + 0.115f * m1;
    float glide = (m2 - 0.5f) * 24.0f;
    float spread = 0.8f + 7.0f * m3;
    float width = 0.35f + 0.65f * m7;
    float max_hz = (float)sr * 0.44f;
    uint32_t i, k;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float core;
        float sl, sr_sig;

        v->trig_acc += trig_inc;
        if (v->trig_acc >= 1.0f) {
            v->trig_acc -= 1.0f;
            gl_spawn(v, fc, dur_s, glide, spread, width);
        }

        for (k = 0u; k < FL_GL_GRAINS; ++k) {
            fl_glisson_grain_t *gr = &v->g[k];
            float u, win, hz, s, fm;
            if (!gr->active) { continue; }
            u = gr->age / gr->dur;
            if (u >= 1.0f) {
                gr->active = 0;
                continue;
            }
            win = 0.5f * (1.0f - cosf(FL_GL_TAU * u));
            hz = gr->start_hz + (gr->end_hz - gr->start_hz) * u;
            if (hz < 25.0f) { hz = 25.0f; }
            if (hz > max_hz) { hz = max_hz; }
            fm = sinf(gr->phase * 2.0f) * (0.35f + 1.15f * m6);
            s = sinf(gr->phase + fm) + (0.28f + 0.35f * m4) * sinf(gr->phase * 2.0f);
            s *= win * 0.38f;
            sum_l += s * (1.0f - gr->pan);
            sum_r += s * gr->pan;
            gr->phase += FL_GL_TAU * hz * inv_sr;
            if (gr->phase > FL_GL_TAU * 16.0f) {
                gr->phase = fmodf(gr->phase, FL_GL_TAU);
            }
            gr->age += inv_sr;
        }

        v->core_ph += FL_GL_TAU * fc * inv_sr;
        if (v->core_ph > FL_GL_TAU) { v->core_ph -= FL_GL_TAU; }
        core = sinf(v->core_ph) * (0.14f + 0.28f * m5);

        sl = tanhf((sum_l + core) * vel * 1.45f) * 0.72f;
        sr_sig = tanhf((sum_r + core) * vel * 1.45f) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_glisson = {
    FL_ENGINE_ABI_VERSION,
    "glisson",
    "GLISSON",
    0u,
    sizeof(fl_glisson_voice_t),
    NULL,
    gl_voice_init,
    gl_note_on,
    gl_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_glisson_vtable(void)
{
    return &fl_vtable_glisson;
}
