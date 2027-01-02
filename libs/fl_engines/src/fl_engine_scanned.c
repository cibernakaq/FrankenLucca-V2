/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 20: SCANNED — 64-mass damped ring Scanned Synthesis (Verplank/Mathews/Shaw). */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_SCAN_N   64u
#define FL_SCAN_TAU 6.28318530717958647692f

typedef struct fl_scanned_voice {
    float           pos[FL_SCAN_N];
    float           vel[FL_SCAN_N];
    float           tmp[FL_SCAN_N];
    float           scan_phase;
    float           excite_env;
    float           lfo_phase;
    uint32_t        sub_cnt;
    uint32_t        rng;
    float           dc_x1_l, dc_y1_l;
    float           dc_x1_r, dc_y1_r;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_scanned_voice_t;

static float scan_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float scan_rand_bi(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x9E3779B9u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static float scan_hermite_read(const float *buf, float phase01)
{
    float p = phase01;
    uint32_t i1;
    uint32_t i0, i2, i3;
    float f, y0, y1, y2, y3, c0, c1, c2, c3;

    while (p < 0.0f) { p += 1.0f; }
    while (p >= 1.0f) { p -= 1.0f; }
    f = p * (float)FL_SCAN_N;
    i1 = (uint32_t)f;
    f -= (float)i1;
    i1 &= (FL_SCAN_N - 1u);
    i0 = (i1 + FL_SCAN_N - 1u) & (FL_SCAN_N - 1u);
    i2 = (i1 + 1u) & (FL_SCAN_N - 1u);
    i3 = (i1 + 2u) & (FL_SCAN_N - 1u);

    y0 = buf[i0];
    y1 = buf[i1];
    y2 = buf[i2];
    y3 = buf[i3];
    c0 = y1;
    c1 = 0.5f * (y2 - y0);
    c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + c0;
}

static void scan_step_ring(fl_scanned_voice_t *v, float k_stiff, float k_center,
                           float damp, float force_amt, float drive_phase)
{
    uint32_t i;
    float center_idx = drive_phase * (float)FL_SCAN_N;

    for (i = 0u; i < FL_SCAN_N; ++i) {
        uint32_t im = (i + FL_SCAN_N - 1u) & (FL_SCAN_N - 1u);
        uint32_t ip = (i + 1u) & (FL_SCAN_N - 1u);
        float lap = v->pos[im] - 2.0f * v->pos[i] + v->pos[ip];
        float d = (float)i - center_idx;
        float dist;
        float ext = 0.0f;
        float nv;

        if (d > (float)(FL_SCAN_N / 2u)) { d -= (float)FL_SCAN_N; }
        if (d < -(float)(FL_SCAN_N / 2u)) { d += (float)FL_SCAN_N; }
        dist = d * d;
        ext = force_amt * expf(-dist * 0.08f) * sinf(FL_SCAN_TAU * drive_phase * 2.0f);

        nv = (1.0f - damp) * v->vel[i] + k_stiff * lap - k_center * v->pos[i] + ext;
        if (!isfinite(nv)) { nv = 0.0f; }
        if (nv > 1.5f) { nv = 1.5f; }
        if (nv < -1.5f) { nv = -1.5f; }
        v->vel[i] = nv;
        v->tmp[i] = tanhf((v->pos[i] + nv) * 0.85f) * 1.18f;
    }
    memcpy(v->pos, v->tmp, sizeof(v->pos));
}

static void scan_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_scanned_voice_t *v = (fl_scanned_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = 0x5CA1E020u;
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void scan_note_on(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_scanned_voice_t *v = (fl_scanned_voice_t *)state;
    float vel = scan_clamp01(ctx->velocity, 0.8f);
    float m0 = scan_clamp01(ctx->macro[0], 0.35f);
    float m1 = scan_clamp01(ctx->macro[1], 0.45f);
    uint32_t i;
    uint32_t shape = (uint32_t)(m0 * 3.0f + 0.5f) & 3u;
    (void)shared;

    v->rng = (seed != 0u) ? seed : 0x5CA1E020u;
    v->excite_env = 0.45f + 0.55f * vel;
    v->sub_cnt = 0u;
    v->scan_phase = 0.0f;

    for (i = 0u; i < FL_SCAN_N; ++i) {
        float u = (float)i / (float)FL_SCAN_N;
        float init = 0.0f;
        if (shape == 0u) {
            init = sinf(FL_SCAN_TAU * u) + 0.45f * sinf(FL_SCAN_TAU * 2.0f * u);
        } else if (shape == 1u) {
            float d = fabsf(u - 0.5f);
            init = 1.0f - 4.0f * d;
        } else if (shape == 2u) {
            init = (u < 0.5f) ? (1.0f - 4.0f * u) : (-1.0f + 4.0f * (u - 0.5f));
        } else {
            init = 0.65f * sinf(FL_SCAN_TAU * u) + 0.45f * scan_rand_bi(&v->rng);
        }
        init += 0.25f * m1 * sinf(FL_SCAN_TAU * 3.0f * u);
        v->pos[i] = tanhf(init * 0.8f);
        v->vel[i] = 0.08f * m1 * cosf(FL_SCAN_TAU * 2.0f * u);
    }
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void scan_render(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx,
                        float *out_l, float *out_r, uint32_t frames)
{
    fl_scanned_voice_t *v = (fl_scanned_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m1 = scan_clamp01(ctx->macro[1], 0.40f);
    float m2 = scan_clamp01(ctx->macro[2], 0.35f);
    float m3 = scan_clamp01(ctx->macro[3], 0.45f);
    float m4 = scan_clamp01(ctx->macro[4], 0.30f);
    float m5 = scan_clamp01(ctx->macro[5], 0.65f);
    float m6 = scan_clamp01(ctx->macro[6], 0.25f);
    float m7 = scan_clamp01(ctx->macro[7], 0.40f);

    /* Strict CFL stability bounds for 1D mass-spring ring */
    float k_stiff = 0.02f + 0.22f * m1;
    float k_center = 0.005f + 0.145f * m2;
    float damp = 0.002f + 0.12f * (1.0f - m3);
    float force_base = 0.015f + 0.12f * m4;
    float cutoff = 260.0f + m5 * 9500.0f * (0.4f + 0.6f * scan_clamp01(ctx->mod_timbre + 0.5f, 0.5f));
    float stereo_off = 0.02f + 0.28f * m7;
    float dt_scan = fc / (float)sr;
    float dt_lfo = (0.35f + 4.5f * m4) / (float)sr;
    uint32_t i;
    (void)shared;

    fl_zdf_set_params(&v->filt_l, cutoff, m6 * 0.85f, 1.0f + 0.8f * m6, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.12f * m7), m6 * 0.85f, 1.0f + 0.8f * m6, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float sl, sr_sig, dcl, dcr;
        v->lfo_phase += dt_lfo;
        if (v->lfo_phase >= 1.0f) { v->lfo_phase -= 1.0f; }

        if ((v->sub_cnt & 31u) == 0u) {
            float f_amt = ctx->gate ? force_base : (force_base * 0.15f);
            scan_step_ring(v, k_stiff, k_center, damp, f_amt * (0.65f + 0.35f * v->excite_env),
                           v->lfo_phase);
            v->excite_env *= 0.996f;
        }
        v->sub_cnt++;

        sl = scan_hermite_read(v->pos, v->scan_phase);
        sr_sig = scan_hermite_read(v->pos, v->scan_phase + stereo_off);
        v->scan_phase += dt_scan;
        if (v->scan_phase >= 1.0f) { v->scan_phase -= 1.0f; }

        /* Gentle fundamental anchor keeps low notes focused */
        {
            float anchor = sinf(FL_SCAN_TAU * v->scan_phase) * 0.24f;
            sl = fl_zdf_process_sample(&v->filt_l, sl * 0.85f + anchor);
            sr_sig = fl_zdf_process_sample(&v->filt_r, sr_sig * 0.85f + anchor);
        }

        dcl = sl - v->dc_x1_l + 0.995f * v->dc_y1_l;
        v->dc_x1_l = sl;
        v->dc_y1_l = dcl;

        dcr = sr_sig - v->dc_x1_r + 0.995f * v->dc_y1_r;
        v->dc_x1_r = sr_sig;
        v->dc_y1_r = dcr;

        dcl = tanhf(dcl * 1.15f) * 0.72f;
        dcr = tanhf(dcr * 1.15f) * 0.72f;
        out_l[i] = isfinite(dcl) ? dcl : 0.0f;
        out_r[i] = isfinite(dcr) ? dcr : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_scanned = {
    FL_ENGINE_ABI_VERSION,
    "scanned",
    "SCANNED",
    0u,
    sizeof(fl_scanned_voice_t),
    NULL,
    scan_voice_init,
    scan_note_on,
    scan_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_scanned_vtable(void)
{
    return &fl_vtable_scanned;
}
