/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 48: TERRAIN-2D — 2D analytical wave-terrain synthesizer (2x OS). */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_T2D_TAU 6.28318530717958647692f

typedef struct fl_terrain2d_voice {
    float ph;
    float dc_x_l, dc_y_l;
    float dc_x_r, dc_y_r;
    float lp_l, lp_r;
} fl_terrain2d_voice_t;

static float t2d_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float t2d_surface(float x, float y, float terrain)
{
    float s0 = sinf(2.0f * x) * cosf(2.0f * y);
    float r2 = x * x + y * y;
    float s1 = cosf(6.0f * sqrtf(r2 + 1e-4f)) * expf(-0.35f * r2);
    float tx3 = 4.0f * x * x * x - 3.0f * x;
    float ty2 = 2.0f * y * y - 1.0f;
    float s2 = tanhf(0.45f * (tx3 * ty2 - 0.5f * sinf(x * y)));
    float s3 = tanhf(2.4f * sinf(2.5f * x + y) * cosf(2.5f * y - x));
    float p = terrain * 3.0f;
    if (p < 1.0f) {
        return s0 * (1.0f - p) + s1 * p;
    }
    if (p < 2.0f) {
        float u = p - 1.0f;
        return s1 * (1.0f - u) + s2 * u;
    }
    {
        float u = p - 2.0f;
        return s2 * (1.0f - u) + s3 * u;
    }
}

static void t2d_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_terrain2d_voice_t *v = (fl_terrain2d_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void t2d_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_terrain2d_voice_t *v = (fl_terrain2d_voice_t *)state;
    (void)shared;
    (void)ctx;
    (void)seed;
    memset(v, 0, sizeof(*v));
}

static void t2d_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_terrain2d_voice_t *v = (fl_terrain2d_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * t2d_clamp01(ctx->velocity, 0.85f);
    float m0 = t2d_clamp01(ctx->macro[0], 0.35f); /* Terrain morph */
    float m1 = t2d_clamp01(ctx->macro[1], 0.55f); /* Orbit radius */
    float m2 = t2d_clamp01(ctx->macro[2], 0.40f); /* Ratio K */
    float m3 = t2d_clamp01(ctx->macro[3], 0.52f); /* Center X */
    float m4 = t2d_clamp01(ctx->macro[4], 0.48f); /* Center Y */
    float m5 = t2d_clamp01(ctx->macro[5], 0.72f); /* Eccentricity */
    float m6 = t2d_clamp01(ctx->macro[6], 0.35f); /* LP tilt */
    float m7 = t2d_clamp01(ctx->macro[7], 0.65f); /* Stereo width */

    float inc = (float)(fc / sr);
    float r = 0.18f + 1.15f * m1;
    float k_ratio = 1.0f + floorf(m2 * 5.0f);
    float cx = (m3 - 0.5f) * 1.4f;
    float cy = (m4 - 0.5f) * 1.4f;
    float ecc = 0.25f + 1.15f * m5;
    float lp_c = 0.85f - 0.62f * m6;
    float phase_off = m7 * 0.22f;
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float acc_l = 0.0f;
        float acc_r = 0.0f;
        int os;
        for (os = 0; os < 2; ++os) {
            float p = v->ph + (float)os * 0.5f * inc;
            float ang_l = FL_T2D_TAU * p;
            float ang_r = FL_T2D_TAU * (p + phase_off);
            float xl = cx + r * cosf(ang_l);
            float yl = cy + r * ecc * sinf(k_ratio * ang_l);
            float xr = cx + r * cosf(ang_r);
            float yr = cy + r * ecc * sinf(k_ratio * ang_r);
            acc_l += t2d_surface(xl, yl, m0);
            acc_r += t2d_surface(xr, yr, m0);
        }
        acc_l *= 0.5f;
        acc_r *= 0.5f;

        /* DC blocker (R = 0.996) */
        {
            float dl = acc_l - v->dc_x_l + 0.996f * v->dc_y_l;
            float dr = acc_r - v->dc_x_r + 0.996f * v->dc_y_r;
            v->dc_x_l = acc_l;
            v->dc_y_l = dl;
            v->dc_x_r = acc_r;
            v->dc_y_r = dr;
            v->lp_l += (dl - v->lp_l) * lp_c;
            v->lp_r += (dr - v->lp_r) * lp_c;
        }
        {
            float sl = tanhf(v->lp_l * vel * 1.15f) * 0.68f;
            float sr_out = tanhf(v->lp_r * vel * 1.15f) * 0.68f;
            out_l[i] = isfinite(sl) ? sl : 0.0f;
            out_r[i] = isfinite(sr_out) ? sr_out : 0.0f;
        }
        v->ph += inc;
        if (v->ph >= 1.0f) { v->ph -= floorf(v->ph); }
    }
}

const fl_engine_vtable_t fl_vtable_terrain2d = {
    FL_ENGINE_ABI_VERSION,
    "terrain2d",
    "TERRAIN-2D",
    0u,
    sizeof(fl_terrain2d_voice_t),
    NULL,
    t2d_voice_init,
    t2d_note_on,
    t2d_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_terrain2d_vtable(void)
{
    return &fl_vtable_terrain2d;
}
