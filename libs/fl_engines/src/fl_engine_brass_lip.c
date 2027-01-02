/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 18: BRASS-LIP — Coupled lip-reed waveguide brass + bell mute ZDF blend. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_BL_DL_MAX 1024u
#define FL_BL_TAU    6.28318530717958647692f

typedef struct fl_brass_voice {
    float           dl[FL_BL_DL_MAX];
    uint32_t        wp;
    float           lip_y;
    float           lip_v;
    float           buzz_phase;
    float           vib_phase;
    float           atk_env;
    float           dc_x1, dc_y1;
    float           refl_lp;
    uint32_t        rng;
    fl_zdf_filter_t lp_l;
    fl_zdf_filter_t lp_r;
    fl_zdf_filter_t mute_bp;
} fl_brass_voice_t;

static float bl_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float bl_noise(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x42525353u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return (float)(x >> 8u) * (1.0f / 8388608.0f) - 1.0f;
}

static float bl_read_delay(const float *dl, uint32_t wp, float delay_samples)
{
    float d = delay_samples;
    int32_t i0;
    float t, y0, y1, y2, y3, c0, c1, c2, c3;
    uint32_t base;
    if (d < 3.0f) { d = 3.0f; }
    if (d > (float)(FL_BL_DL_MAX - 5u)) { d = (float)(FL_BL_DL_MAX - 5u); }
    i0 = (int32_t)d;
    t = d - (float)i0;
    base = (wp + FL_BL_DL_MAX - (uint32_t)i0) & (FL_BL_DL_MAX - 1u);
    /* 4-point cubic Hermite (Catmull-Rom) fractional delay interpolation */
    y0 = dl[(base + 1u) & (FL_BL_DL_MAX - 1u)];
    y1 = dl[base];
    y2 = dl[(base + FL_BL_DL_MAX - 1u) & (FL_BL_DL_MAX - 1u)];
    y3 = dl[(base + FL_BL_DL_MAX - 2u) & (FL_BL_DL_MAX - 1u)];
    c0 = y1;
    c1 = 0.5f * (y2 - y0);
    c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + c0;
}

static void bl_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_brass_voice_t *v = (fl_brass_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = 0x42525331u;
    fl_zdf_init(&v->lp_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->lp_r, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->mute_bp, sample_rate, FL_ZDF_SVF_BP);
}

static void bl_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_brass_voice_t *v = (fl_brass_voice_t *)state;
    (void)shared;
    (void)ctx;
    memset(v->dl, 0, sizeof(v->dl));
    v->lip_y = 0.0f;
    v->lip_v = 0.0f;
    v->atk_env = 1.0f;
    v->refl_lp = 0.0f;
    v->rng = seed ? seed : 0x42525331u;
    fl_zdf_reset(&v->lp_l);
    fl_zdf_reset(&v->lp_r);
    fl_zdf_reset(&v->mute_bp);
}

static void bl_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_brass_voice_t *v = (fl_brass_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 30.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = bl_clamp01(ctx->macro[0], 0.62f);
    float m1 = bl_clamp01(ctx->macro[1], 0.45f);
    float m2 = bl_clamp01(ctx->macro[2], 0.55f);
    float m3 = bl_clamp01(ctx->macro[3], 0.35f);
    float m4 = bl_clamp01(ctx->macro[4], 0.25f);
    float m5 = bl_clamp01(ctx->macro[5], 0.60f);
    float m6 = bl_clamp01(ctx->macro[6], 0.15f);
    float m7 = bl_clamp01(ctx->macro[7], 0.35f);
    float lip_ratio = 0.85f + m1 * 0.55f;
    float w_lip = FL_BL_TAU * fc * lip_ratio / (float)sr;
    float damp = 0.05f + 0.18f * (1.0f - m3);
    float pressure = (0.38f + 0.62f * m0) * (0.45f + 0.55f * bl_clamp01(ctx->velocity, 0.85f));
    float bell_cut = 520.0f + m2 * 7800.0f;
    float warmth_cut = 420.0f + m5 * 9500.0f;
    float atk_decay = expf(-1.0f / (0.045f * (float)sr));
    float lp_coeff = 1.0f - expf(-FL_BL_TAU * bell_cut / (float)sr);
    float dc_r = expf(-FL_BL_TAU * 35.0f / (float)sr);
    uint32_t i;
    (void)shared;

    fl_zdf_set_params(&v->lp_l, warmth_cut, 0.18f + 0.35f * m2, 1.0f + 1.4f * m0, 0.0f);
    fl_zdf_set_params(&v->lp_r, warmth_cut * (1.0f + 0.06f * m7), 0.18f + 0.35f * m2, 1.0f + 1.4f * m0, 0.0f);
    fl_zdf_set_params(&v->mute_bp, 950.0f + m6 * 2400.0f, 0.72f, 1.2f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float vib = sinf(FL_BL_TAU * v->vib_phase) * m3 * 0.012f;
        float inst_fc = fc * (1.0f + vib);
        float delay_s = (float)sr / inst_fc;
        float bore_ret = bl_read_delay(v->dl, v->wp, delay_s);
        float buzz;
        float delta_p;
        float flow;
        float nz;
        float bore_in;
        float bell;
        float muted;
        float sl, sr_out;

        v->buzz_phase += inst_fc / (float)sr;
        if (v->buzz_phase >= 1.0f) { v->buzz_phase -= 1.0f; }
        v->vib_phase += 5.2f / (float)sr;
        if (v->vib_phase >= 1.0f) { v->vib_phase -= 1.0f; }

        /* 2nd-order lip-reed oscillator coupled to bore pressure reflection */
        delta_p = pressure - 0.55f * bore_ret;
        v->lip_v += (delta_p * 0.35f - w_lip * w_lip * v->lip_y - damp * w_lip * v->lip_v);
        v->lip_y += v->lip_v;
        if (v->lip_y > 1.8f) { v->lip_y = 1.8f; v->lip_v *= -0.3f; }
        if (v->lip_y < -1.8f) { v->lip_y = -1.8f; v->lip_v *= -0.3f; }

        /* Calibrated lip-buzz + chiff transient ensures rapid reliable excitation */
        buzz = sinf(FL_BL_TAU * v->buzz_phase) +
               0.55f * m0 * sinf(FL_BL_TAU * 2.0f * v->buzz_phase) +
               0.35f * m0 * sinf(FL_BL_TAU * 3.0f * v->buzz_phase);
        nz = bl_noise(&v->rng) * (m4 * 0.25f + v->atk_env * 0.32f * (0.3f + 0.7f * m4));
        flow = tanhf(delta_p * (0.5f + 0.45f * v->lip_y) + 0.42f * buzz * pressure + nz);

        bore_in = tanhf(flow * 0.92f + 0.62f * v->refl_lp);
        v->dl[v->wp] = bore_in;
        v->wp = (v->wp + 1u) & (FL_BL_DL_MAX - 1u);

        v->refl_lp += lp_coeff * (bore_ret - v->refl_lp);
        v->atk_env *= atk_decay;

        /* FS-invariant DC blocker / bell radiation highpass */
        bell = bore_in - v->dc_x1 + dc_r * v->dc_y1;
        v->dc_x1 = bore_in;
        v->dc_y1 = bell;

        muted = fl_zdf_process_sample(&v->mute_bp, bell);
        bell = bell * (1.0f - 0.68f * m6) + muted * (0.95f * m6);

        sl = fl_zdf_process_sample(&v->lp_l, bell);
        sr_out = fl_zdf_process_sample(&v->lp_r, bell * (1.0f - 0.14f * m7) + v->refl_lp * (0.28f * m7));

        out_l[i] = isfinite(sl) ? tanhf(sl * 0.85f) * 0.68f : 0.0f;
        out_r[i] = isfinite(sr_out) ? tanhf(sr_out * 0.85f) * 0.68f : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_brass_lip = {
    FL_ENGINE_ABI_VERSION,
    "brass_lip",
    "BRASS-LIP",
    0u,
    sizeof(fl_brass_voice_t),
    NULL,
    bl_voice_init,
    bl_note_on,
    bl_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_brass_lip_vtable(void)
{
    return &fl_vtable_brass_lip;
}
