/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 29: SUBHARM — Mixtur-Trautonium 4-voice subharmonic divider bank. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_deep_parity.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_SUB_TAU    6.28318530717958647692f
#define FL_SUB_VOICES 4u

typedef struct fl_subharm_voice {
    float           phase[FL_SUB_VOICES];
    float           saw_phase;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_subharm_voice_t;

static float sub_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float sub_polyblep(float t, float dt)
{
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static void sub_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_subharm_voice_t *v = (fl_subharm_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void sub_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_subharm_voice_t *v = (fl_subharm_voice_t *)state;
    uint32_t k;
    (void)shared;
    (void)ctx;
    (void)seed;
    for (k = 0u; k < FL_SUB_VOICES; ++k) { v->phase[k] = 0.0f; }
    v->saw_phase = 0.0f;
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void sub_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_presets[8][FL_SUB_VOICES] = {
        { 1.0f, 2.0f, 3.0f, 4.0f },  /* Major-ish sub series */
        { 1.0f, 2.0f, 4.0f, 8.0f },  /* Deep octaves */
        { 1.0f, 3.0f, 5.0f, 7.0f },  /* Odd Trautonium */
        { 1.0f, 2.0f, 3.0f, 6.0f },  /* Fifth/octave stack */
        { 1.0f, 4.0f, 5.0f, 6.0f },  /* Minor triad sub */
        { 1.0f, 2.0f, 5.0f, 10.0f }, /* Sub tenth */
        { 1.0f, 3.0f, 4.0f, 9.0f },  /* Quartal sub */
        { 1.0f, 2.0f, 7.0f, 14.0f }  /* Dark brass drone */
    };
    fl_subharm_voice_t *v = (fl_subharm_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = sub_clamp01(ctx->macro[0], 0.0f);  /* subharmonic ratio chord preset */
    float m1 = sub_clamp01(ctx->macro[1], 0.55f); /* subharmonic mix depth */
    float m2 = sub_clamp01(ctx->macro[2], 0.35f); /* wave shape: sine <-> saw */
    float m3 = sub_clamp01(ctx->macro[3], 0.25f); /* slight detune spread */
    float m4 = sub_clamp01(ctx->macro[4], 0.60f); /* filter cutoff */
    float m5 = sub_clamp01(ctx->macro[5], 0.25f); /* filter resonance */
    float m6 = sub_clamp01(ctx->macro[6], 0.20f); /* octave lift on sub */
    float m7 = sub_clamp01(ctx->macro[7], 0.45f); /* stereo divider panning */

    uint32_t preset = (uint32_t)(m0 * 7.0f + 0.5f) & 7u;
    float dt_sub[FL_SUB_VOICES];
    float dt_saw = fc / (float)sr;
    float mult = (m6 > 0.5f) ? 2.0f : 1.0f;
    float cutoff = 220.0f + m4 * 10500.0f;
    const fl_subh_div_cfg_t *shd = (ctx->deep_parity != NULL && ctx->deep_parity->subh.custom_en != 0u)
        ? &ctx->deep_parity->subh : NULL;
    uint32_t k, i;
    (void)shared;

    for (k = 0u; k < FL_SUB_VOICES; ++k) {
        float div = (shd != NULL && shd->div[k] >= 1u) ? (float)shd->div[k] : k_presets[preset][k];
        float fk = (fc * mult) / div;
        if (fk < 24.0f) { fk *= 2.0f; }
        fk *= (1.0f + 0.004f * m3 * (float)((int)k - 1));
        dt_sub[k] = fk / (float)sr;
    }

    fl_zdf_set_params(&v->filt_l, cutoff, m5 * 0.85f, 1.0f + 0.9f * m5, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.10f * m7), m5 * 0.85f, 1.0f + 0.9f * m5, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float main_saw = (2.0f * v->saw_phase - 1.0f) - sub_polyblep(v->saw_phase, dt_saw);
        float main_sig = (1.0f - m2) * sinf(FL_SUB_TAU * v->saw_phase) + m2 * main_saw;

        for (k = 0u; k < FL_SUB_VOICES; ++k) {
            float saw = (2.0f * v->phase[k] - 1.0f) - sub_polyblep(v->phase[k], dt_sub[k]);
            float osc = (1.0f - m2) * sinf(FL_SUB_TAU * v->phase[k]) + m2 * saw;
            float w = (shd != NULL)
                ? (((float)shd->lvl[k] * (1.0f / 127.0f)) * 0.45f * (0.35f + 0.65f * m1))
                : ((k == 0u) ? 0.45f : (0.35f * m1 / (float)(k)));
            float pan = ((k & 1u) == 0u) ? (0.5f - 0.35f * m7) : (0.5f + 0.35f * m7);
            sum_l += osc * w * (1.0f - pan) * 1.6f;
            sum_r += osc * w * pan * 1.6f;
            v->phase[k] += dt_sub[k];
            if (v->phase[k] >= 1.0f) { v->phase[k] -= 1.0f; }
        }

        sum_l = fl_zdf_process_sample(&v->filt_l, sum_l + 0.45f * main_sig);
        sum_r = fl_zdf_process_sample(&v->filt_r, sum_r + 0.45f * main_sig);

        sum_l = tanhf(sum_l * 1.05f) * 0.70f;
        sum_r = tanhf(sum_r * 1.05f) * 0.70f;
        out_l[i] = isfinite(sum_l) ? sum_l : 0.0f;
        out_r[i] = isfinite(sum_r) ? sum_r : 0.0f;

        v->saw_phase += dt_saw;
        if (v->saw_phase >= 1.0f) { v->saw_phase -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_subharm = {
    FL_ENGINE_ABI_VERSION,
    "subharm",
    "SUBHARM",
    0u,
    sizeof(fl_subharm_voice_t),
    NULL,
    sub_voice_init,
    sub_note_on,
    sub_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_subharm_vtable(void)
{
    return &fl_vtable_subharm;
}
