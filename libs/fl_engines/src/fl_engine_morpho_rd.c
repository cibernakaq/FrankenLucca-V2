/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 28: MORPHO-RD — 1D Gray-Scott Reaction-Diffusion scanner. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_MRD_N   64u
#define FL_MRD_TAU 6.28318530717958647692f

typedef struct fl_morpho_rd_voice {
    float           u[FL_MRD_N];
    float           v[FL_MRD_N];
    float           ut[FL_MRD_N];
    float           vt[FL_MRD_N];
    float           scan_phase;
    uint32_t        sub_cnt;
    float           dc_x1_l, dc_y1_l;
    float           dc_x1_r, dc_y1_r;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_morpho_rd_voice_t;

static float mrd_clamp01(float x, float fb)
{
    if (!isfinite(x)) { return fb; }
    if (x < 0.0f) { return 0.0f; }
    if (x > 1.0f) { return 1.0f; }
    return x;
}

static float mrd_hermite(const float *buf, float phase01, float mean)
{
    float p = phase01;
    uint32_t i1, i0, i2, i3;
    float f, y0, y1, y2, y3, c0, c1, c2, c3;
    while (p < 0.0f) { p += 1.0f; }
    while (p >= 1.0f) { p -= 1.0f; }
    f = p * (float)FL_MRD_N;
    i1 = (uint32_t)f;
    f -= (float)i1;
    i1 &= (FL_MRD_N - 1u);
    i0 = (i1 + FL_MRD_N - 1u) & (FL_MRD_N - 1u);
    i2 = (i1 + 1u) & (FL_MRD_N - 1u);
    i3 = (i1 + 2u) & (FL_MRD_N - 1u);

    y0 = buf[i0] - mean;
    y1 = buf[i1] - mean;
    y2 = buf[i2] - mean;
    y3 = buf[i3] - mean;
    c0 = y1;
    c1 = 0.5f * (y2 - y0);
    c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + c0;
}

static void mrd_step_pde(fl_morpho_rd_voice_t *s, float du, float dv, float feed, float kill, float dt)
{
    uint32_t i;
    for (i = 0u; i < FL_MRD_N; ++i) {
        uint32_t im = (i + FL_MRD_N - 1u) & (FL_MRD_N - 1u);
        uint32_t ip = (i + 1u) & (FL_MRD_N - 1u);
        float u = s->u[i];
        float v = s->v[i];
        float lap_u = s->u[im] - 2.0f * u + s->u[ip];
        float lap_v = s->v[im] - 2.0f * v + s->v[ip];
        float uvv = u * v * v;
        float nu = u + dt * (du * lap_u - uvv + feed * (1.0f - u));
        float nv = v + dt * (dv * lap_v + uvv - (feed + kill) * v);
        s->ut[i] = mrd_clamp01(nu, 1.0f);
        s->vt[i] = mrd_clamp01(nv, 0.0f);
    }
    memcpy(s->u, s->ut, sizeof(s->u));
    memcpy(s->v, s->vt, sizeof(s->v));
}

static void mrd_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_morpho_rd_voice_t *s = (fl_morpho_rd_voice_t *)state;
    (void)shared;
    memset(s, 0, sizeof(*s));
    fl_zdf_init(&s->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&s->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void mrd_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_morpho_rd_voice_t *s = (fl_morpho_rd_voice_t *)state;
    float m0 = mrd_clamp01(ctx->macro[0], 0.35f);
    uint32_t i;
    (void)shared;
    s->sub_cnt = 0u;
    s->scan_phase = 0.0f;
    for (i = 0u; i < FL_MRD_N; ++i) {
        float x = (float)i / (float)FL_MRD_N;
        float lobes = 1.0f + floorf(m0 * 3.0f);
        float pat = 0.5f + 0.5f * sinf(FL_MRD_TAU * lobes * x + (float)(seed & 7u));
        s->u[i] = 1.0f - 0.5f * pat;
        s->v[i] = 0.25f + 0.55f * pat * pat;
    }
    fl_zdf_reset(&s->filt_l);
    fl_zdf_reset(&s->filt_r);
}

static void mrd_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_morpho_rd_voice_t *s = (fl_morpho_rd_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m1 = mrd_clamp01(ctx->macro[1], 0.45f); /* feed rate F */
    float m2 = mrd_clamp01(ctx->macro[2], 0.45f); /* kill rate k */
    float m3 = mrd_clamp01(ctx->macro[3], 0.45f); /* diffusion Du */
    float m4 = mrd_clamp01(ctx->macro[4], 0.50f); /* carrier core blend */
    float m5 = mrd_clamp01(ctx->macro[5], 0.65f); /* filter cutoff */
    float m6 = mrd_clamp01(ctx->macro[6], 0.25f); /* filter resonance */
    float m7 = mrd_clamp01(ctx->macro[7], 0.45f); /* stereo scan offset */

    /* Strict CFL clamps for 1D Gray-Scott PDE */
    float du = 0.08f + 0.12f * m3;
    float dv = 0.04f + 0.06f * m3;
    float feed = 0.020f + 0.045f * m1;
    float kill = 0.045f + 0.022f * m2;
    float mean_v = 0.0f;
    float dt_scan = fc / (float)sr;
    float cutoff = 260.0f + m5 * 10000.0f;
    uint32_t i;
    (void)shared;

    for (i = 0u; i < FL_MRD_N; ++i) { mean_v += s->v[i]; }
    mean_v /= (float)FL_MRD_N;

    fl_zdf_set_params(&s->filt_l, cutoff, m6 * 0.82f, 1.0f + 0.6f * m6, 0.0f);
    fl_zdf_set_params(&s->filt_r, cutoff * (1.0f + 0.10f * m7), m6 * 0.82f, 1.0f + 0.6f * m6, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float rl, rr, core, sl, sr_sig, dcl, dcr;
        if ((s->sub_cnt & 31u) == 0u) {
            mrd_step_pde(s, du, dv, feed, kill, 0.65f);
        }
        s->sub_cnt++;

        rl = mrd_hermite(s->v, s->scan_phase, mean_v) * 2.8f;
        rr = mrd_hermite(s->v, s->scan_phase + 0.04f + 0.28f * m7, mean_v) * 2.8f;
        core = sinf(FL_MRD_TAU * s->scan_phase) * (0.35f + 0.45f * m4);

        sl = fl_zdf_process_sample(&s->filt_l, rl + core);
        sr_sig = fl_zdf_process_sample(&s->filt_r, rr + core);

        dcl = sl - s->dc_x1_l + 0.995f * s->dc_y1_l;
        s->dc_x1_l = sl;
        s->dc_y1_l = dcl;

        dcr = sr_sig - s->dc_x1_r + 0.995f * s->dc_y1_r;
        s->dc_x1_r = sr_sig;
        s->dc_y1_r = dcr;

        dcl = tanhf(dcl * 1.1f) * 0.70f;
        dcr = tanhf(dcr * 1.1f) * 0.70f;
        out_l[i] = isfinite(dcl) ? dcl : 0.0f;
        out_r[i] = isfinite(dcr) ? dcr : 0.0f;

        s->scan_phase += dt_scan;
        if (s->scan_phase >= 1.0f) { s->scan_phase -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_morpho_rd = {
    FL_ENGINE_ABI_VERSION,
    "morpho_rd",
    "MORPHO-RD",
    0u,
    sizeof(fl_morpho_rd_voice_t),
    NULL,
    mrd_voice_init,
    mrd_note_on,
    mrd_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_morpho_rd_vtable(void)
{
    return &fl_vtable_morpho_rd;
}
