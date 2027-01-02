/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fl_orig/kernels/additive64_kernel.h by sole author cibernakaq) */
/* Engine 57: ADDITIVE-64 — 64-partial harmonic/inharmonic SIMD additive synth. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_simd.h"

#include <math.h>
#include <string.h>

#define FL_A64_N   64u
#define FL_A64_TAU 6.28318530717958647692f

typedef struct fl_add64_voice {
    float    c[FL_A64_N];
    float    s[FL_A64_N];
    float    cw[FL_A64_N];
    float    sw[FL_A64_N];
    float    amp[FL_A64_N];
    float    dec[FL_A64_N];
    float    env[FL_A64_N];
    float    dc_lx, dc_ly, dc_rx, dc_ry;
    float    last_f0;
    float    last_m[8];
    uint32_t renorm_ctr;
    uint8_t  built;
} fl_add64_voice_t;

static float a64_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static void a64_rebuild(fl_add64_voice_t *v, float f0, float fs, const float m[8], int reset_ph)
{
    static const float k_bell[12] = { 0.500f, 1.000f, 1.189f, 1.500f, 2.000f, 2.514f, 3.000f, 3.742f, 4.205f, 5.146f, 6.082f, 7.210f };
    static const float k_metl[12] = { 1.000f, 1.593f, 2.136f, 2.295f, 2.653f, 2.756f, 3.155f, 3.647f, 5.404f, 6.512f, 8.933f, 11.41f };
    static const float k_prsm[12] = { 1.000f, 1.618f, 2.618f, 3.236f, 4.236f, 5.236f, 6.854f, 8.090f, 9.708f, 11.09f, 13.71f, 16.18f };
    static const float k_mask[12] = { 1.0f, 0.85f, 0.6f, 0.9f, 0.15f, 0.55f, 0.1f, 0.7f, 0.08f, 0.2f, 0.06f, 0.4f };

    uint32_t shape = (uint32_t)(a64_clamp01(m[0], 0.0f) * 7.99f);
    float tilt = a64_clamp01(m[1], 0.6f);
    float oddev = a64_clamp01(m[2], 0.5f);
    float stretch = a64_clamp01(m[3], 0.0f);
    float comb = a64_clamp01(m[4], 0.0f);
    float warp = a64_clamp01(m[5], 0.5f);
    float decay = a64_clamp01(m[6], 0.7f);
    float nyq = fs * 0.44f;
    float slope = 0.55f + (1.0f - tilt) * 1.45f;
    float st_b = stretch * stretch * 0.025f;
    float warp_exp = (warp >= 0.5f) ? (1.0f + (warp - 0.5f) * 2.0f) : (0.55f + warp * 0.90f);
    float sum_sq = 0.0f;
    uint32_t k;

    for (k = 0u; k < FL_A64_N; ++k) {
        float h = (float)(k + 1u);
        float h_phys = h;
        float h_base, h_eff, fk, a, odd_g, d_rate, norm_fade;

        if (shape == 3u) {
            float pr = (k < 12u) ? k_bell[k] : (0.5f + 0.58f * h);
            h_phys = h + stretch * (pr - h);
        } else if (shape == 6u) {
            float pr = (k < 12u) ? k_metl[k] : (h * (1.0f + 0.045f * stretch * h));
            h_phys = h + stretch * (pr - h);
        } else if (shape == 7u) {
            float hp = (float)((k >> 1u) + 1u);
            h_phys = hp * ((k & 1u) ? (1.0f + 0.012f * stretch) : (1.0f - 0.008f * stretch));
        } else if (shape == 5u) {
            float pr = (k < 12u) ? k_prsm[k] : (h * 1.12f);
            h_phys = h + 0.65f * stretch * (pr - h);
        }
        h_base = (k > 0u) ? powf(h_phys > 0.25f ? h_phys : 0.25f, warp_exp) : h_phys;
        h_eff = h_base * sqrtf(1.0f + st_b * h * h);
        fk = f0 * (h_eff > 0.25f ? h_eff : 0.25f);

        if (fk >= nyq || fk < 10.0f) {
            v->cw[k] = 1.0f; v->sw[k] = 0.0f; v->amp[k] = 0.0f; v->dec[k] = 1.0f;
            continue;
        }
        norm_fade = (fk > nyq * 0.85f) ? ((nyq - fk) / (nyq * 0.15f)) : 1.0f;
        {
            float w = FL_A64_TAU * fk / fs;
            v->cw[k] = cosf(w);
            v->sw[k] = sinf(w);
        }
        a = powf(h, -slope);
        switch (shape) {
        case 1u: a *= ((k & 1u) == 0u) ? 1.0f : 0.12f; break;
        case 2u: a *= (k == 0u) ? 1.0f : (0.5f + 0.5f * cosf((float)k * 0.85f)); break;
        case 4u: a *= (k < 12u) ? k_mask[k] : 0.25f; break;
        case 5u: a *= (0.4f + 0.6f * fabsf(sinf((float)k * 1.13f))); break;
        default: break;
        }
        odd_g = ((k & 1u) == 0u) ? (1.0f - 0.55f * oddev) : (0.25f + 0.95f * oddev);
        a *= odd_g * norm_fade;
        if (comb > 0.01f) {
            a *= (0.15f + 0.85f * (0.5f + 0.5f * cosf(comb * 18.0f * log2f(h + 0.5f))));
        }
        d_rate = (decay > 0.92f) ? 1.0f : expf(-(1.0f - decay) * (0.4f + 0.18f * h) / fs);
        v->amp[k] = a;
        v->dec[k] = d_rate;
        sum_sq += a * a;
        if (reset_ph) {
            float ph0 = (float)k * 0.61803399f;
            ph0 -= floorf(ph0);
            v->c[k] = cosf(ph0 * FL_A64_TAU);
            v->s[k] = sinf(ph0 * FL_A64_TAU);
            v->env[k] = 1.0f;
        }
    }
    if (sum_sq > 1e-6f) {
        float norm = 0.42f / sqrtf(sum_sq);
        for (k = 0u; k < FL_A64_N; ++k) { v->amp[k] *= norm; }
    }
    v->last_f0 = f0;
    memcpy(v->last_m, m, sizeof(v->last_m));
    v->built = 1u;
}

static void a64_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_add64_voice_t));
}

static void a64_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_add64_voice_t *v = (fl_add64_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    (void)shared; (void)seed;
    memset(v, 0, sizeof(*v));
    a64_rebuild(v, f0, fs, ctx->macro, 1);
}

static void a64_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_add64_voice_t *v = (fl_add64_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    float width = a64_clamp01(ctx->macro[7], 0.5f);
    float dc_r = expf(-FL_A64_TAU * 20.0f / fs);
    uint32_t i, k;
    int dirty = !v->built || (fabsf(f0 - v->last_f0) > f0 * 0.004f);
    (void)shared;

    for (k = 0u; k < 7u && !dirty; ++k) {
        if (fabsf(ctx->macro[k] - v->last_m[k]) > 0.015f) { dirty = 1; }
    }
    if (dirty) {
        a64_rebuild(v, f0, fs, ctx->macro, !v->built);
    }

    for (i = 0u; i < frames; ++i) {
        float sl = 0.0f, sr_v = 0.0f;
        int do_renorm = ((++v->renorm_ctr & 63u) == 0u);
        for (k = 0u; k < FL_A64_N; ++k) {
            float cn = v->c[k], sn = v->s[k];
            float c1 = cn * v->cw[k] - sn * v->sw[k];
            float s1 = sn * v->cw[k] + cn * v->sw[k];
            float g;
            if (do_renorm) {
                float r = 1.5f - 0.5f * (c1 * c1 + s1 * s1);
                c1 *= r; s1 *= r;
            }
            v->c[k] = c1; v->s[k] = s1;
            v->env[k] = v->env[k] * v->dec[k] + (1.0f - v->dec[k]) * 0.12f;
            g = v->amp[k] * v->env[k];
            if ((k & 1u) == 0u) {
                sl += s1 * g;
                sr_v += (s1 * (1.0f - width) + c1 * width) * g;
            } else {
                sr_v += s1 * g;
                sl += (s1 * (1.0f - width) - c1 * width) * g;
            }
        }
        {
            float dl = sl - v->dc_lx + dc_r * v->dc_ly;
            float dr = sr_v - v->dc_rx + dc_r * v->dc_ry;
            v->dc_lx = sl; v->dc_ly = dl;
            v->dc_rx = sr_v; v->dc_ry = dr;
            out_l[i] = tanhf(dl * 1.15f);
            out_r[i] = tanhf(dr * 1.15f);
        }
    }
}

const fl_engine_vtable_t fl_vtable_add64 = {
    FL_ENGINE_ABI_VERSION, "add64", "ADDITIVE-64",
    0u, sizeof(fl_add64_voice_t),
    NULL, a64_voice_init, a64_note_on, a64_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_add64_vtable(void) { return &fl_vtable_add64; }
