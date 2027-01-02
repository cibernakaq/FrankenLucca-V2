/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fl_orig/kernels/grimm_kernel.h by sole author cibernakaq) */
/* Engine 59: GRIMM — Dark ambient / dungeon synth with ghost-choir formants,
 * vinyl dust, tape wow/saturation & compact 4-line Hadamard FDN (<= 16 KB/voice). */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <string.h>

#define FL_GRM_TAU  6.28318530717958647692f
#define FL_GRM_L0   433u
#define FL_GRM_L1   617u
#define FL_GRM_L2   829u
#define FL_GRM_L3   1091u
#define FL_GRM_FDN  (FL_GRM_L0 + FL_GRM_L1 + FL_GRM_L2 + FL_GRM_L3)

typedef struct fl_grimm_voice {
    float    ph1, ph2, sub_ph, wow_ph;
    float    fmt_s1[3], fmt_s2[3];
    float    fdn[FL_GRM_FDN];
    float    lp[4];
    uint32_t wp[4];
    float    dc_l, dc_r, dc_xl, dc_xr;
    uint32_t rng;
} fl_grimm_voice_t;

static float grm_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static uint32_t grm_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6752494Du;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static float grm_svf_bp(float x, float g, float k, float *s1, float *s2)
{
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float v3 = x - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = 2.0f * v1 - (*s1);
    *s2 = 2.0f * v2 - (*s2);
    if (!isfinite(*s1) || fabsf(*s1) < 1e-20f) { *s1 = 0.0f; }
    if (!isfinite(*s2) || fabsf(*s2) < 1e-20f) { *s2 = 0.0f; }
    return v1;
}

static void grm_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_grimm_voice_t));
}

static void grm_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_grimm_voice_t *v = (fl_grimm_voice_t *)state;
    (void)shared; (void)ctx;
    memset(v, 0, sizeof(*v));
    v->rng = seed ? seed : 0x6752494Du;
    v->ph1 = (float)(grm_rng(&v->rng) & 0xFFu) * (1.0f / 256.0f);
    v->ph2 = v->ph1 * 0.5f;
}

static void grm_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_fmt[5][3] = {
        { 300.0f,  820.0f, 2240.0f },
        { 410.0f,  760.0f, 2320.0f },
        { 620.0f, 1080.0f, 2450.0f },
        { 530.0f, 1520.0f, 2560.0f },
        { 340.0f, 1980.0f, 2780.0f }
    };
    static const uint32_t k_lens[4] = { FL_GRM_L0, FL_GRM_L1, FL_GRM_L2, FL_GRM_L3 };
    static const uint32_t k_offs[4] = { 0u, FL_GRM_L0, FL_GRM_L0 + FL_GRM_L1, FL_GRM_L0 + FL_GRM_L1 + FL_GRM_L2 };

    fl_grimm_voice_t *v = (fl_grimm_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 110.0f;
    float detune = grm_c01(ctx->macro[0], 0.35f) * 0.025f;
    float sub_lvl = grm_c01(ctx->macro[1], 0.5f);
    float choir_amt = grm_c01(ctx->macro[2], 0.45f);
    float vowel_pos = grm_c01(ctx->macro[3], 0.25f) * 4.0f;
    float dust_amt = grm_c01(ctx->macro[4], 0.15f);
    float wow_amt = grm_c01(ctx->macro[5], 0.25f);
    float rev_amt = grm_c01(ctx->macro[6], 0.5f);
    float sat_amt = 1.0f + grm_c01(ctx->macro[7], 0.35f) * 2.5f;
    uint32_t vi0 = (uint32_t)vowel_pos;
    uint32_t vi1 = (vi0 < 4u) ? (vi0 + 1u) : 4u;
    float vf = vowel_pos - (float)vi0;
    float g_fmt[3];
    float dc_r = expf(-FL_GRM_TAU * 20.0f / fs);
    float lp_a = 1.0f - expf(-FL_GRM_TAU * 2600.0f / fs);
    float fb = 0.25f + rev_amt * 0.52f;
    uint32_t i, k;
    (void)shared;

    for (k = 0u; k < 3u; ++k) {
        float fc = k_fmt[vi0][k] + vf * (k_fmt[vi1][k] - k_fmt[vi0][k]);
        g_fmt[k] = tanf(3.14159265f * flm_clampf(fc, 120.0f, 0.42f * fs) / fs);
    }

    for (i = 0u; i < frames; ++i) {
        float wow = sinf(v->wow_ph * FL_GRM_TAU) * wow_amt * 0.012f;
        float dt1 = flm_clampf((f0 * (1.0f + detune + wow)) / fs, 0.0001f, 0.4f);
        float dt2 = flm_clampf((f0 * (1.0f - detune + wow)) / fs, 0.0001f, 0.4f);
        float dt_s = flm_clampf((f0 * 0.5f) / fs, 0.0001f, 0.4f);
        float o1 = 2.0f * v->ph1 - 1.0f;
        float o2 = (v->ph2 < 0.5f) ? 0.85f : -0.85f;
        float sub = sinf(v->sub_ph * FL_GRM_TAU);
        float r_u = (float)(grm_rng(&v->rng) >> 8u) * (1.0f / 8388608.0f) - 1.0f;
        float dust = r_u * dust_amt * 0.04f;
        float base = (o1 * 0.35f + o2 * 0.25f + sub * sub_lvl * 0.45f) + dust;
        float choir = 0.0f;
        float d[4], sum = 0.0f, sl, sr_v;

        for (k = 0u; k < 3u; ++k) {
            choir += grm_svf_bp(base, g_fmt[k], 0.28f, &v->fmt_s1[k], &v->fmt_s2[k]);
        }
        base = tanhf((base * (1.0f - 0.5f * choir_amt) + choir * choir_amt * 0.7f) * sat_amt);

        for (k = 0u; k < 4u; ++k) {
            uint32_t idx = k_offs[k] + v->wp[k];
            d[k] = v->fdn[idx];
            v->lp[k] += lp_a * (d[k] - v->lp[k]);
            d[k] = v->lp[k];
            sum += d[k];
        }
        for (k = 0u; k < 4u; ++k) {
            float mix = d[k] - 0.5f * sum;
            v->fdn[k_offs[k] + v->wp[k]] = tanhf(base * 0.45f + mix * fb);
            v->wp[k] = (v->wp[k] + 1u) % k_lens[k];
        }
        sl = base * (1.0f - 0.4f * rev_amt) + (d[0] + d[2]) * 0.45f * rev_amt;
        sr_v = base * (1.0f - 0.4f * rev_amt) + (d[1] + d[3]) * 0.45f * rev_amt;
        {
            float dl = sl - v->dc_xl + dc_r * v->dc_l;
            float dr = sr_v - v->dc_xr + dc_r * v->dc_r;
            v->dc_xl = sl; v->dc_l = dl;
            v->dc_xr = sr_v; v->dc_r = dr;
            out_l[i] = tanhf(dl * 0.85f);
            out_r[i] = tanhf(dr * 0.85f);
        }
        v->ph1 += dt1; if (v->ph1 >= 1.0f) { v->ph1 -= 1.0f; }
        v->ph2 += dt2; if (v->ph2 >= 1.0f) { v->ph2 -= 1.0f; }
        v->sub_ph += dt_s; if (v->sub_ph >= 1.0f) { v->sub_ph -= 1.0f; }
        v->wow_ph += 0.65f / fs; if (v->wow_ph >= 1.0f) { v->wow_ph -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_grimm = {
    FL_ENGINE_ABI_VERSION, "grimm", "GRIMM",
    0u, sizeof(fl_grimm_voice_t),
    NULL, grm_voice_init, grm_note_on, grm_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_grimm_vtable(void) { return &fl_vtable_grimm; }
