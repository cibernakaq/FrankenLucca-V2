/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 50: MODAL-BAR — 12-mode Euler-Bernoulli beam & bell resonators. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_MB_MODES 12u
#define FL_MB_TAU   6.28318530717958647692f

typedef struct fl_modal_bar_voice {
    float y1[FL_MB_MODES];
    float y2[FL_MB_MODES];
    float exc_env;
    uint32_t rng;
} fl_modal_bar_voice_t;

static float mb_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float mb_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x9E3779B9u; }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return (float)(int32_t)(x >> 8u) * (1.0f / 8388608.0f) - 1.0f;
}

static void mb_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_modal_bar_voice_t *v = (fl_modal_bar_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0x3C6EF372u;
}

static void mb_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_modal_bar_voice_t *v = (fl_modal_bar_voice_t *)state;
    (void)shared;
    (void)ctx;
    memset(v, 0, sizeof(*v));
    v->exc_env = 1.0f;
    v->rng = (seed != 0u) ? seed : 0x3C6EF372u;
}

static void mb_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    /* Free-free bar ratios vs circular bell ratios */
    static const float k_bar_ratios[FL_MB_MODES] = {
        1.000f, 2.756f, 5.404f, 8.933f, 13.344f, 18.636f,
        2.002f, 3.981f, 6.450f, 9.720f, 12.110f, 15.200f
    };
    static const float k_bell_ratios[FL_MB_MODES] = {
        1.000f, 1.504f, 2.000f, 2.426f, 3.001f, 3.858f,
        4.112f, 5.084f, 5.913f, 6.842f, 7.620f, 8.910f
    };
    fl_modal_bar_voice_t *v = (fl_modal_bar_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * mb_clamp01(ctx->velocity, 0.85f);
    float m0 = mb_clamp01(ctx->macro[0], 0.42f); /* Material bar->bell */
    float m1 = mb_clamp01(ctx->macro[1], 0.55f); /* Mallet hardness */
    float m2 = mb_clamp01(ctx->macro[2], 0.68f); /* Decay length */
    float m3 = mb_clamp01(ctx->macro[3], 0.30f); /* Inharmonicity */
    float m4 = mb_clamp01(ctx->macro[4], 0.28f); /* Strike position */
    float m5 = mb_clamp01(ctx->macro[5], 0.45f); /* Continuous shimmer */
    float m6 = mb_clamp01(ctx->macro[6], 0.25f); /* High damping */
    float m7 = mb_clamp01(ctx->macro[7], 0.72f); /* Stereo width */

    float a1[FL_MB_MODES], a2[FL_MB_MODES], gain[FL_MB_MODES];
    float exc_decay = expf(-inv_sr / (0.002f + 0.018f * (1.0f - m1)));
    float base_damp = 0.45f + 3.2f * (1.0f - m2);
    float shim_amt = 0.018f + 0.045f * m5;
    uint32_t k, i;
    (void)shared;

    for (k = 0u; k < FL_MB_MODES; ++k) {
        float ratio = k_bar_ratios[k] * (1.0f - m0) + k_bell_ratios[k] * m0;
        float f = fc * ratio * (1.0f + 0.018f * m3 * (float)(k * k));
        if (f >= (float)(sr * 0.44) || f < 20.0f) {
            a1[k] = 0.0f;
            a2[k] = 0.0f;
            gain[k] = 0.0f;
        } else {
            float w = FL_MB_TAU * f * inv_sr;
            float damp = base_damp * (1.0f + (0.35f + 1.8f * m6) * (float)k * 0.22f);
            float r = expf(-damp * inv_sr);
            float pos_w = fabsf(sinf(3.14159265f * (float)(k + 1u) * (0.08f + 0.40f * m4)));
            if (r > 0.99985f) { r = 0.99985f; }
            a1[k] = 2.0f * r * cosf(w);
            a2[k] = -(r * r);
            gain[k] = (0.28f / (1.0f + 0.35f * (float)k)) * (0.25f + 0.75f * pos_w);
        }
    }

    for (i = 0u; i < frames; ++i) {
        float n = mb_noise(&v->rng);
        float exc = v->exc_env * (0.65f + 0.35f * n) + n * shim_amt;
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        v->exc_env *= exc_decay;

        for (k = 0u; k < FL_MB_MODES; ++k) {
            if (gain[k] > 0.0f) {
                float y = gain[k] * exc + a1[k] * v->y1[k] + a2[k] * v->y2[k];
                if (y > 4.0f) { y = 4.0f; }
                if (y < -4.0f) { y = -4.0f; }
                v->y2[k] = v->y1[k];
                v->y1[k] = y;
                if ((k & 1u) == 0u) {
                    sum_l += y;
                    sum_r += y * (1.0f - m7 * 0.72f);
                } else {
                    sum_l += y * (1.0f - m7 * 0.72f);
                    sum_r += y;
                }
            }
        }
        {
            float sl = tanhf(sum_l * vel * 1.45f) * 0.72f;
            float sr_out = tanhf(sum_r * vel * 1.45f) * 0.72f;
            out_l[i] = isfinite(sl) ? sl : 0.0f;
            out_r[i] = isfinite(sr_out) ? sr_out : 0.0f;
        }
    }
}

const fl_engine_vtable_t fl_vtable_modal_bar = {
    FL_ENGINE_ABI_VERSION,
    "modal_bar",
    "MODAL-BAR",
    0u,
    sizeof(fl_modal_bar_voice_t),
    NULL,
    mb_voice_init,
    mb_note_on,
    mb_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_modal_bar_vtable(void)
{
    return &fl_vtable_modal_bar;
}
