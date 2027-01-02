/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 55: CHORD-MEM — 4-note PolyBLEP chord memory with 12 voicings. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_CM_NOTES 4u
#define FL_CM_TAU   6.28318530717958647692f

typedef struct fl_chord_mem_voice {
    float ph[FL_CM_NOTES];
    float f_env;
    float ic1_l, ic2_l;
    float ic1_r, ic2_r;
} fl_chord_mem_voice_t;

static float cm_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float cm_blep(float t, float dt)
{
    if (dt <= 0.0f) { return 0.0f; }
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

static void cm_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_chord_mem_voice_t *v = (fl_chord_mem_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void cm_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_chord_mem_voice_t *v = (fl_chord_mem_voice_t *)state;
    (void)shared;
    (void)ctx;
    (void)seed;
    memset(v, 0, sizeof(*v));
    v->f_env = 1.0f;
}

static void cm_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    static const int8_t k_voicings[12][FL_CM_NOTES] = {
        { 0, 4, 7, 12 },   /* Major */
        { 0, 3, 7, 12 },   /* Minor */
        { 0, 4, 7, 11 },   /* Maj7 */
        { 0, 3, 7, 10 },   /* Min7 */
        { 0, 4, 7, 10 },   /* Dom7 */
        { 0, 5, 7, 12 },   /* Sus4 */
        { 0, 2, 7, 12 },   /* Sus2 */
        { 0, 7, 12, 19 },  /* Fifth+Oct */
        { 0, 3, 10, 14 },  /* Min9 */
        { 0, 4, 11, 14 },  /* Maj9 */
        { 0, 3, 6, 9 },    /* Dim7 */
        { 0, 7, 14, 19 }   /* Power+9 */
    };
    fl_chord_mem_voice_t *v = (fl_chord_mem_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * cm_clamp01(ctx->velocity, 0.85f);
    float m0 = cm_clamp01(ctx->macro[0], 0.25f); /* Voicing */
    float m1 = cm_clamp01(ctx->macro[1], 0.0f);  /* Inversion */
    float m2 = cm_clamp01(ctx->macro[2], 0.45f); /* Wave morph saw->pulse */
    float m3 = cm_clamp01(ctx->macro[3], 0.48f); /* Cutoff */
    float m4 = cm_clamp01(ctx->macro[4], 0.32f); /* Reso */
    float m5 = cm_clamp01(ctx->macro[5], 0.42f); /* Filter env */
    float m6 = cm_clamp01(ctx->macro[6], 0.35f); /* Detune */
    float m7 = cm_clamp01(ctx->macro[7], 0.72f); /* Width */

    uint32_t v_idx = (uint32_t)(m0 * 11.99f);
    uint32_t inv_n = (uint32_t)(m1 * 3.99f);
    float f_decay = expf(-inv_sr / 0.24f);
    float k_damp = 1.95f - 1.65f * m4;
    float dt_list[FL_CM_NOTES];
    uint32_t n, i;
    (void)shared;

    for (n = 0u; n < FL_CM_NOTES; ++n) {
        int semi = (int)k_voicings[v_idx][n];
        if (n < inv_n) { semi += 12; }
        {
            float spread = ((float)n - 1.5f) * (0.0025f + 0.0085f * m6);
            float nf = fc * powf(2.0f, (float)semi / 12.0f) * (1.0f + spread);
            float dt = nf * inv_sr;
            if (dt > 0.48f) { dt = 0.48f; }
            dt_list[n] = dt;
        }
    }

    for (i = 0u; i < frames; ++i) {
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float cut_hz;
        float g, a1, a2, a3;

        for (n = 0u; n < FL_CM_NOTES; ++n) {
            float p = v->ph[n];
            float dt = dt_list[n];
            float saw = (2.0f * p - 1.0f) - cm_blep(p, dt);
            float p2 = p - 0.5f;
            float sq, s;
            if (p2 < 0.0f) { p2 += 1.0f; }
            sq = (p < 0.5f ? 0.9f : -0.9f) + cm_blep(p, dt) - cm_blep(p2, dt);
            s = saw * (1.0f - m2) + sq * m2;
            if ((n & 1u) == 0u) {
                sum_l += s * 0.5f;
                sum_r += s * 0.5f * (1.0f - 0.65f * m7);
            } else {
                sum_l += s * 0.5f * (1.0f - 0.65f * m7);
                sum_r += s * 0.5f;
            }
            v->ph[n] += dt;
            if (v->ph[n] >= 1.0f) { v->ph[n] -= floorf(v->ph[n]); }
        }

        v->f_env *= f_decay;
        cut_hz = 160.0f * powf(85.0f, cm_clamp01(m3 + m5 * v->f_env, 0.5f));
        if (cut_hz > (float)(sr * 0.43)) { cut_hz = (float)(sr * 0.43); }
        g = tanf(3.14159265f * cut_hz * inv_sr);
        a1 = 1.0f / (1.0f + g * (g + k_damp));
        a2 = g * a1;
        a3 = g * a2;

        {
            float v3l = sum_l - v->ic2_l;
            float v1l = a1 * v->ic1_l + a2 * v3l;
            float v2l = v->ic2_l + a2 * v->ic1_l + a3 * v3l;
            float v3r = sum_r - v->ic2_r;
            float v1r = a1 * v->ic1_r + a2 * v3r;
            float v2r = v->ic2_r + a2 * v->ic1_r + a3 * v3r;
            float sl, sr_out;
            v->ic1_l = 2.0f * v1l - v->ic1_l;
            v->ic2_l = 2.0f * v2l - v->ic2_l;
            v->ic1_r = 2.0f * v1r - v->ic1_r;
            v->ic2_r = 2.0f * v2r - v->ic2_r;
            sl = tanhf(v2l * vel * 0.92f) * 0.68f;
            sr_out = tanhf(v2r * vel * 0.92f) * 0.68f;
            out_l[i] = isfinite(sl) ? sl : 0.0f;
            out_r[i] = isfinite(sr_out) ? sr_out : 0.0f;
        }
    }
}

const fl_engine_vtable_t fl_vtable_chord_mem = {
    FL_ENGINE_ABI_VERSION,
    "chord_mem",
    "CHORD-MEM",
    0u,
    sizeof(fl_chord_mem_voice_t),
    NULL,
    cm_voice_init,
    cm_note_on,
    cm_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_chord_mem_vtable(void)
{
    return &fl_vtable_chord_mem;
}
