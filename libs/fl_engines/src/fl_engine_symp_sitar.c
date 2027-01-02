/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 53: SYMP-SITAR — Fractional-delay waveguide + jawari + 4 drones. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_SIT_LEN  2048u
#define FL_SIT_MASK (FL_SIT_LEN - 1u)
#define FL_SIT_TAU  6.28318530717958647692f

typedef struct fl_symp_sitar_voice {
    float buf[FL_SIT_LEN];
    uint32_t wr;
    float damp_z;
    float dc_x, dc_y;
    float symp_y1[4];
    float symp_y2[4];
    float drone_ph;
    float exc_env;
    float out_dc_x[2];
    float out_dc_y[2];
    uint32_t rng;
} fl_symp_sitar_voice_t;

static float sit_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float sit_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x5A827999u; }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return (float)(int32_t)(x >> 8u) * (1.0f / 8388608.0f) - 1.0f;
}

static void sit_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_symp_sitar_voice_t *v = (fl_symp_sitar_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0x5A827999u;
}

static void sit_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_symp_sitar_voice_t *v = (fl_symp_sitar_voice_t *)state;
    (void)shared;
    (void)ctx;
    memset(v, 0, sizeof(*v));
    v->exc_env = 1.0f;
    v->rng = (seed != 0u) ? seed : 0x5A827999u;
}

static void sit_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_symp_ratios[4] = { 1.0f, 1.4983f, 2.0f, 2.9966f };
    fl_symp_sitar_voice_t *v = (fl_symp_sitar_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * sit_clamp01(ctx->velocity, 0.85f);
    float m0 = sit_clamp01(ctx->macro[0], 0.64f); /* Jawari graze */
    float m1 = sit_clamp01(ctx->macro[1], 0.32f); /* Pluck pos */
    float m2 = sit_clamp01(ctx->macro[2], 0.78f); /* Sustain fb */
    float m3 = sit_clamp01(ctx->macro[3], 0.58f); /* Symp mix */
    float m4 = sit_clamp01(ctx->macro[4], 0.34f); /* Damp */
    float m5 = sit_clamp01(ctx->macro[5], 0.42f); /* Drone hum */
    float m6 = sit_clamp01(ctx->macro[6], 0.55f); /* Bright */
    float m7 = sit_clamp01(ctx->macro[7], 0.74f); /* Stereo width */

    float d_samp = (float)(sr / fc);
    float fb = 0.965f + 0.031f * m2;
    float damp_c = 0.16f + 0.62f * (1.0f - m4);
    float exc_decay = expf(-inv_sr / (0.006f + 0.014f * m1));
    float jaw_gain = 0.6f + 3.2f * m0;
    float sa1[4], sa2[4];
    uint32_t k, i;
    (void)shared;

    if (d_samp < 4.0f) { d_samp = 4.0f; }
    if (d_samp > (float)(FL_SIT_LEN - 4u)) { d_samp = (float)(FL_SIT_LEN - 4u); }

    for (k = 0u; k < 4u; ++k) {
        float sf = fc * k_symp_ratios[k];
        if (sf >= (float)(sr * 0.44)) {
            sa1[k] = 0.0f;
            sa2[k] = 0.0f;
        } else {
            float w = FL_SIT_TAU * sf * inv_sr;
            float r = 0.99935f;
            sa1[k] = 2.0f * r * cosf(w);
            sa2[k] = -(r * r);
        }
    }

    for (i = 0u; i < frames; ++i) {
        float n = sit_noise(&v->rng);
        float rp = (float)v->wr - d_samp;
        int32_t ri;
        float frac, y0, y1, dl_out, jaw, dc, exc;
        float symp_l = 0.0f, symp_r = 0.0f;
        float drone;

        while (rp < 0.0f) { rp += (float)FL_SIT_LEN; }
        ri = (int32_t)rp;
        frac = rp - (float)ri;
        y0 = v->buf[(uint32_t)ri & FL_SIT_MASK];
        y1 = v->buf[(uint32_t)(ri + 1) & FL_SIT_MASK];
        dl_out = y0 + (y1 - y0) * frac;

        /* Loop damping filter */
        v->damp_z += (dl_out - v->damp_z) * damp_c;

        /* Parabolic jawari bridge grazing nonlinearity */
        jaw = v->damp_z;
        if (jaw > 0.08f) {
            float over = jaw - 0.08f;
            jaw += jaw_gain * over * over / (1.0f + fabsf(jaw));
        }

        /* DC block inside waveguide loop */
        dc = jaw - v->dc_x + 0.995f * v->dc_y;
        v->dc_x = jaw;
        v->dc_y = dc;

        /* Exciter: short plucked burst + soft continuous tanpura shimmer */
        drone = (0.35f * sinf(FL_SIT_TAU * v->drone_ph) + 0.2f * sinf(FL_SIT_TAU * v->drone_ph * 1.5f)) * (0.04f + 0.14f * m5);
        exc = n * v->exc_env * (0.45f + 0.45f * m6) + drone * 0.4f;
        v->exc_env *= exc_decay;

        {
            float in_val = exc + dc * fb;
            if (in_val > 1.5f) { in_val = 1.5f; }
            if (in_val < -1.5f) { in_val = -1.5f; }
            v->buf[v->wr & FL_SIT_MASK] = isfinite(in_val) ? in_val : 0.0f;
        }
        v->wr = (v->wr + 1u) & FL_SIT_MASK;

        /* 4 passive sympathetic drone resonators */
        for (k = 0u; k < 4u; ++k) {
            float sy = (dc * 0.08f + n * 0.002f) + sa1[k] * v->symp_y1[k] + sa2[k] * v->symp_y2[k];
            if (sy > 2.5f) { sy = 2.5f; }
            if (sy < -2.5f) { sy = -2.5f; }
            v->symp_y2[k] = v->symp_y1[k];
            v->symp_y1[k] = sy;
            if ((k & 1u) == 0u) {
                symp_l += sy * 0.22f;
                symp_r += sy * 0.22f * (1.0f - 0.65f * m7);
            } else {
                symp_l += sy * 0.22f * (1.0f - 0.65f * m7);
                symp_r += sy * 0.22f;
            }
        }

        {
            float raw_l = tanhf((dc * 0.85f + symp_l * m3 + drone) * vel * 1.35f) * 0.72f;
            float raw_r = tanhf((dc * 0.85f + symp_r * m3 + drone) * vel * 1.35f) * 0.72f;
            float sl = raw_l - v->out_dc_x[0] + 0.997f * v->out_dc_y[0];
            float sr_out = raw_r - v->out_dc_x[1] + 0.997f * v->out_dc_y[1];
            v->out_dc_x[0] = raw_l;
            v->out_dc_y[0] = isfinite(sl) ? sl : 0.0f;
            v->out_dc_x[1] = raw_r;
            v->out_dc_y[1] = isfinite(sr_out) ? sr_out : 0.0f;
            out_l[i] = v->out_dc_y[0];
            out_r[i] = v->out_dc_y[1];
        }

        v->drone_ph += (fc * 0.5f) * inv_sr;
        if (v->drone_ph >= 1.0f) { v->drone_ph -= floorf(v->drone_ph); }
    }
}

const fl_engine_vtable_t fl_vtable_symp_sitar = {
    FL_ENGINE_ABI_VERSION,
    "symp_sitar",
    "SYMP-SITAR",
    0u,
    sizeof(fl_symp_sitar_voice_t),
    NULL,
    sit_voice_init,
    sit_note_on,
    sit_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_symp_sitar_vtable(void)
{
    return &fl_vtable_symp_sitar;
}
