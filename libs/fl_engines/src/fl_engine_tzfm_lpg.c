/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 16: TZFM-LPG — Through-Zero Linear FM + Dual-RC Vactrol Sallen-Key LPG. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_TZFM_TAU 6.28318530717958647692f

typedef struct fl_tzfm_voice {
    float           c_phase;
    float           m_phase;
    float           sub_phase;
    float           vac_fast;
    float           vac_slow;
    float           dc_x1, dc_y1;
    fl_zdf_filter_t lpg_l;
    fl_zdf_filter_t lpg_r;
} fl_tzfm_voice_t;

static float tzfm_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float tzfm_wrap(float p)
{
    while (p < 0.0f) { p += 1.0f; }
    while (p >= 1.0f) { p -= 1.0f; }
    return p;
}

static float tzfm_fold(float x, float amt)
{
    float y = x * (1.0f + 2.8f * amt);
    while (y > 1.0f || y < -1.0f) {
        if (y > 1.0f) { y = 2.0f - y; }
        if (y < -1.0f) { y = -2.0f - y; }
    }
    return y;
}

static void tzfm_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_tzfm_voice_t *v = (fl_tzfm_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->lpg_l, sample_rate, FL_ZDF_SALLEN_KEY_LP);
    fl_zdf_init(&v->lpg_r, sample_rate, FL_ZDF_SALLEN_KEY_LP);
}

static void tzfm_note_on(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_tzfm_voice_t *v = (fl_tzfm_voice_t *)state;
    (void)shared;
    (void)seed;
    v->vac_fast = 0.25f + 0.75f * tzfm_clamp01(ctx->velocity, 0.8f);
    v->vac_slow = 0.20f + 0.80f * tzfm_clamp01(ctx->velocity, 0.8f);
    fl_zdf_reset(&v->lpg_l);
    fl_zdf_reset(&v->lpg_r);
}

static void tzfm_render(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx,
                        float *out_l, float *out_r, uint32_t frames)
{
    static const float k_ratios[8] = { 0.5f, 1.0f, 1.5f, 2.0f, 2.756f, 3.5f, 5.0f, 7.0f };
    fl_tzfm_voice_t *v = (fl_tzfm_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = tzfm_clamp01(ctx->macro[0], 0.35f);
    float m1 = tzfm_clamp01(ctx->macro[1], 0.45f);
    float m2 = tzfm_clamp01(ctx->macro[2], 0.25f);
    float m3 = tzfm_clamp01(ctx->macro[3], 0.65f);
    float m4 = tzfm_clamp01(ctx->macro[4], 0.45f);
    float m5 = tzfm_clamp01(ctx->macro[5], 0.25f);
    float m6 = tzfm_clamp01(ctx->macro[6], 0.35f);
    float m7 = tzfm_clamp01(ctx->macro[7], 0.40f);
    uint32_t r_idx = (uint32_t)(m0 * 7.0f + 0.5f);
    float ratio = k_ratios[r_idx & 7u];
    float fm_idx = m1 * 7.5f * (0.35f + 0.65f * tzfm_clamp01(ctx->mod_timbre + 0.5f, 0.5f));
    float dt_c = fc / (float)sr;
    float dt_m = (fc * ratio) / (float)sr;
    float c_fast = expf(-1.0f / ((0.015f + 0.08f * m4) * (float)sr));
    float c_slow = expf(-1.0f / ((0.18f + 1.25f * m4) * (float)sr));
    float drive = 1.0f + 1.8f * m2;
    float base_cut = 140.0f + m3 * 7200.0f;
    float gate_tgt = ctx->gate ? 0.55f : 0.0f;
    float ping_cut_l = base_cut * (0.18f + 1.35f * v->vac_fast);
    float ping_cut_r = ping_cut_l * (1.0f + 0.22f * m7);
    uint32_t i;
    (void)shared;

    fl_zdf_set_params(&v->lpg_l, ping_cut_l, m5 * 0.85f, drive, 0.0f);
    fl_zdf_set_params(&v->lpg_r, ping_cut_r, m5 * 0.85f, drive, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float mod = sinf(FL_TZFM_TAU * v->m_phase);
        /* True Through-Zero linear FM: negative dt_c wraps cleanly backwards */
        float inst_dt_c = dt_c * (1.0f + fm_idx * mod);
        float c_sig;
        float sub_sig;
        float sig_l, sig_r;
        float vac_mix;

        v->c_phase = tzfm_wrap(v->c_phase + inst_dt_c);
        v->m_phase = tzfm_wrap(v->m_phase + dt_m);
        v->sub_phase = tzfm_wrap(v->sub_phase + 0.5f * dt_c);

        c_sig = tzfm_fold(sinf(FL_TZFM_TAU * v->c_phase), m2);
        sub_sig = sinf(FL_TZFM_TAU * v->sub_phase) * (m6 * 0.65f);

        v->vac_fast = gate_tgt * (1.0f - c_fast) + v->vac_fast * c_fast;
        v->vac_slow = gate_tgt * (1.0f - c_slow) + v->vac_slow * c_slow;
        vac_mix = 0.28f + 0.42f * v->vac_fast + 0.55f * v->vac_slow;

        sig_l = c_sig + sub_sig;
        sig_r = tzfm_fold(sinf(FL_TZFM_TAU * tzfm_wrap(v->c_phase + 0.14f * m7 * mod)), m2) + sub_sig;

        sig_l = fl_zdf_process_sample(&v->lpg_l, sig_l) * vac_mix;
        sig_r = fl_zdf_process_sample(&v->lpg_r, sig_r) * vac_mix;

        /* DC guard */
        {
            float dc = sig_l - v->dc_x1 + 0.995f * v->dc_y1;
            v->dc_x1 = sig_l;
            v->dc_y1 = dc;
            sig_l = tanhf(dc * 0.95f) * 0.68f;
            sig_r = tanhf(sig_r * 0.95f) * 0.68f;
        }
        out_l[i] = isfinite(sig_l) ? sig_l : 0.0f;
        out_r[i] = isfinite(sig_r) ? sig_r : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_tzfm_lpg = {
    FL_ENGINE_ABI_VERSION,
    "tzfm_lpg",
    "TZFM-LPG",
    0u,
    sizeof(fl_tzfm_voice_t),
    NULL,
    tzfm_voice_init,
    tzfm_note_on,
    tzfm_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_tzfm_lpg_vtable(void)
{
    return &fl_vtable_tzfm_lpg;
}
