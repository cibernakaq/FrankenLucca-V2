/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 26: ATTRACTOR — RK4 3D chaotic ODEs (Lorenz/Rossler/Chua/Halvorsen). */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_ATT_TAU 6.28318530717958647692f

typedef struct fl_attractor_voice {
    float           x, y, z;
    float           c_phase;
    float           dc_x1, dc_y1;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_attractor_voice_t;

static float att_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static void att_deriv(uint32_t mode, float x, float y, float z, float param,
                      float *dx, float *dy, float *dz)
{
    if (mode == 0u) {
        /* Lorenz */
        float rho = 22.0f + 12.0f * param;
        *dx = 10.0f * (y - x);
        *dy = x * (rho - z) - y;
        *dz = x * y - 2.6666667f * z;
    } else if (mode == 1u) {
        /* Rossler */
        float c = 4.2f + 2.8f * param;
        *dx = -y - z;
        *dy = x + 0.2f * y;
        *dz = 0.2f + z * (x - c);
    } else if (mode == 2u) {
        /* Chua double-scroll */
        float m0 = -1.143f;
        float m1 = -0.714f;
        float h = m1 * x + 0.5f * (m0 - m1) * (fabsf(x + 1.0f) - fabsf(x - 1.0f));
        float alpha = 12.0f + 6.0f * param;
        *dx = alpha * (y - x - h);
        *dy = x - y + z;
        *dz = -28.0f * y;
    } else {
        /* Halvorsen cyclic */
        float a = 1.4f + 0.45f * param;
        *dx = -a * x - 4.0f * y - 4.0f * z - y * y;
        *dy = -a * y - 4.0f * z - 4.0f * x - z * z;
        *dz = -a * z - 4.0f * x - 4.0f * y - x * x;
    }
}

static void att_rk4_step(fl_attractor_voice_t *v, uint32_t mode, float dt, float param)
{
    float k1x, k1y, k1z, k2x, k2y, k2z, k3x, k3y, k3z, k4x, k4y, k4z;
    float r2;
    att_deriv(mode, v->x, v->y, v->z, param, &k1x, &k1y, &k1z);
    att_deriv(mode, v->x + 0.5f * dt * k1x, v->y + 0.5f * dt * k1y, v->z + 0.5f * dt * k1z,
              param, &k2x, &k2y, &k2z);
    att_deriv(mode, v->x + 0.5f * dt * k2x, v->y + 0.5f * dt * k2y, v->z + 0.5f * dt * k2z,
              param, &k3x, &k3y, &k3z);
    att_deriv(mode, v->x + dt * k3x, v->y + dt * k3y, v->z + dt * k3z,
              param, &k4x, &k4y, &k4z);

    v->x += (dt / 6.0f) * (k1x + 2.0f * k2x + 2.0f * k3x + k4x);
    v->y += (dt / 6.0f) * (k1y + 2.0f * k2y + 2.0f * k3y + k4y);
    v->z += (dt / 6.0f) * (k1z + 2.0f * k2z + 2.0f * k3z + k4z);

    r2 = v->x * v->x + v->y * v->y + v->z * v->z;
    if (!isfinite(r2)) {
        v->x = 0.25f; v->y = -0.15f; v->z = 0.35f;
    } else if (r2 > 1600.0f) {
        float sc = 40.0f / sqrtf(r2);
        v->x *= sc; v->y *= sc; v->z *= sc;
    }
}

static void att_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_attractor_voice_t *v = (fl_attractor_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->x = 0.3f; v->y = 0.2f; v->z = 0.5f;
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void att_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_attractor_voice_t *v = (fl_attractor_voice_t *)state;
    float s = (float)(seed & 255u) / 255.0f;
    (void)shared;
    (void)ctx;
    v->x = 0.25f + 0.5f * s;
    v->y = -0.3f + 0.4f * s;
    v->z = 0.45f;
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void att_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_norm_div[4] = { 18.0f, 10.0f, 2.5f, 10.0f };
    fl_attractor_voice_t *v = (fl_attractor_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = att_clamp01(ctx->macro[0], 0.0f);  /* attractor system selector */
    float m1 = att_clamp01(ctx->macro[1], 0.45f); /* chaos parameter */
    float m2 = att_clamp01(ctx->macro[2], 0.35f); /* integration speed */
    float m3 = att_clamp01(ctx->macro[3], 0.45f); /* PM coupling depth */
    float m4 = att_clamp01(ctx->macro[4], 0.35f); /* raw chaos vs carrier blend */
    float m5 = att_clamp01(ctx->macro[5], 0.65f); /* filter cutoff */
    float m6 = att_clamp01(ctx->macro[6], 0.25f); /* filter resonance */
    float m7 = att_clamp01(ctx->macro[7], 0.50f); /* stereo X/Y axis spread */

    uint32_t mode = (uint32_t)(m0 * 3.0f + 0.5f) & 3u;
    float ode_dt = (mode == 2u) ? (0.002f + 0.008f * m2) : (0.003f + 0.012f * m2);
    float dt_c = fc / (float)sr;
    float cutoff = 240.0f + m5 * 9800.0f;
    float inv_n = 1.0f / k_norm_div[mode];
    uint32_t i;
    (void)shared;

    fl_zdf_set_params(&v->filt_l, cutoff, m6 * 0.85f, 1.0f + 0.8f * m6, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.14f * m7), m6 * 0.85f, 1.0f + 0.8f * m6, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float nx, ny, pm, cl, cr, sl, sr_sig, dc;
        if ((i & 1u) == 0u) {
            att_rk4_step(v, mode, ode_dt, m1);
        }
        nx = tanhf(v->x * inv_n);
        ny = tanhf(v->y * inv_n);
        pm = m3 * 1.4f * nx;
        cl = sinf(FL_ATT_TAU * v->c_phase + pm);
        cr = sinf(FL_ATT_TAU * v->c_phase + pm * (1.0f - m7) + m3 * 1.4f * ny * m7);

        sl = cl * (1.0f - 0.55f * m4) + nx * (0.55f * m4);
        sr_sig = cr * (1.0f - 0.55f * m4) + (nx * (1.0f - m7) + ny * m7) * (0.55f * m4);

        dc = sl - v->dc_x1 + 0.995f * v->dc_y1;
        v->dc_x1 = sl;
        v->dc_y1 = dc;

        sl = tanhf(fl_zdf_process_sample(&v->filt_l, dc) * 1.05f) * 0.68f;
        sr_sig = tanhf(fl_zdf_process_sample(&v->filt_r, sr_sig) * 1.05f) * 0.68f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->c_phase += dt_c;
        if (v->c_phase >= 1.0f) { v->c_phase -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_attractor = {
    FL_ENGINE_ABI_VERSION,
    "attractor",
    "ATTRACTOR",
    0u,
    sizeof(fl_attractor_voice_t),
    NULL,
    att_voice_init,
    att_note_on,
    att_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_attractor_vtable(void)
{
    return &fl_vtable_attractor;
}
