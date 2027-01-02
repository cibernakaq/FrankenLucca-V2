/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 24: FAUNA — Bioacoustic syrinx labia oscillator & trachea formant. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_FAUNA_TAU 6.28318530717958647692f

typedef struct fl_fauna_voice {
    float           phase;
    float           phase2;
    float           trill_phase;
    float           chirp_env;
    uint32_t        rng;
    fl_zdf_filter_t trachea_l;
    fl_zdf_filter_t trachea_r;
    fl_zdf_filter_t beak_l;
    fl_zdf_filter_t beak_r;
} fl_fauna_voice_t;

static float fauna_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float fauna_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0xFA0A2400u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static void fauna_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_fauna_voice_t *v = (fl_fauna_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = 0xFA0A2400u;
    fl_zdf_init(&v->trachea_l, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->trachea_r, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->beak_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->beak_r, sample_rate, FL_ZDF_SVF_LP);
}

static void fauna_note_on(void *state, const void *shared,
                          const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_fauna_voice_t *v = (fl_fauna_voice_t *)state;
    (void)shared;
    v->rng = (seed != 0u) ? seed : 0xFA0A2400u;
    v->chirp_env = 0.35f + 0.65f * fauna_clamp01(ctx->velocity, 0.85f);
    v->trill_phase = 0.0f;
    fl_zdf_reset(&v->trachea_l);
    fl_zdf_reset(&v->trachea_r);
    fl_zdf_reset(&v->beak_l);
    fl_zdf_reset(&v->beak_r);
}

static void fauna_render(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx,
                         float *out_l, float *out_r, uint32_t frames)
{
    fl_fauna_voice_t *v = (fl_fauna_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = fauna_clamp01(ctx->macro[0], 0.35f); /* syrinx tension / harmonicity */
    float m1 = fauna_clamp01(ctx->macro[1], 0.40f); /* two-voice syrinx detune */
    float m2 = fauna_clamp01(ctx->macro[2], 0.30f); /* trill FM depth */
    float m3 = fauna_clamp01(ctx->macro[3], 0.45f); /* trill rate */
    float m4 = fauna_clamp01(ctx->macro[4], 0.25f); /* breath turbulence */
    float m5 = fauna_clamp01(ctx->macro[5], 0.55f); /* trachea formant */
    float m6 = fauna_clamp01(ctx->macro[6], 0.60f); /* beak opening LP */
    float m7 = fauna_clamp01(ctx->macro[7], 0.45f); /* stereo dual-syrinx width */

    float max_f = 0.44f * (float)sr;
    float trach_f = fc * (1.2f + 3.8f * m5);
    float beak_f = 300.0f + m6 * 9200.0f;
    float dt_trill = (2.0f + 24.0f * m3) / (float)sr;
    float chirp_coef = expf(-1.0f / (0.11f * (float)sr));
    float ratio2 = 1.0f + 0.015f * m1 + (m1 > 0.65f ? 0.485f * (m1 - 0.65f) : 0.0f);
    uint32_t i;
    (void)shared;

    if (trach_f > max_f) { trach_f = max_f; }
    if (beak_f > max_f) { beak_f = max_f; }
    fl_zdf_set_params(&v->trachea_l, trach_f, 0.35f + 0.50f * m5, 1.0f + 0.5f * m0, 0.0f);
    fl_zdf_set_params(&v->trachea_r, trach_f * (1.0f + 0.14f * m7), 0.35f + 0.50f * m5, 1.0f + 0.5f * m0, 0.0f);
    fl_zdf_set_params(&v->beak_l, beak_f, 0.18f + 0.35f * m6, 1.0f, 0.0f);
    fl_zdf_set_params(&v->beak_r, beak_f, 0.18f + 0.35f * m6, 1.0f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float trill = sinf(FL_FAUNA_TAU * v->trill_phase);
        float pitch_mod = 1.0f + 0.18f * m2 * trill + 0.14f * m0 * v->chirp_env;
        float dt1 = (fc * pitch_mod) / (float)sr;
        float dt2 = (fc * ratio2 * (1.0f - 0.10f * m2 * trill)) / (float)sr;
        float lab1 = sinf(FL_FAUNA_TAU * v->phase);
        float lab2 = sinf(FL_FAUNA_TAU * v->phase2);
        float n = fauna_noise(&v->rng) * m4 * 0.45f;
        float src_l = tanhf((lab1 * (1.0f + 1.6f * m0) + 0.45f * m1 * lab2 + n) * 1.15f);
        float src_r = tanhf((lab2 * (1.0f + 1.6f * m0) + 0.45f * m1 * lab1 + n) * 1.15f);
        float bl = fl_zdf_process_sample(&v->trachea_l, src_l) * 0.55f + src_l * 0.55f;
        float br = fl_zdf_process_sample(&v->trachea_r, src_r) * 0.55f + src_r * 0.55f;
        float sl = fl_zdf_process_sample(&v->beak_l, bl) * (0.78f - 0.22f * m7) +
                   br * (0.22f * (1.0f - m7));
        float sr_sig = fl_zdf_process_sample(&v->beak_r, br) * (0.78f - 0.22f * m7) +
                       bl * (0.22f * (1.0f - m7));

        sl = tanhf(sl * 1.1f) * 0.70f;
        sr_sig = tanhf(sr_sig * 1.1f) * 0.70f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->phase += dt1;
        if (v->phase >= 1.0f) { v->phase -= 1.0f; }
        v->phase2 += dt2;
        if (v->phase2 >= 1.0f) { v->phase2 -= 1.0f; }
        v->trill_phase += dt_trill;
        if (v->trill_phase >= 1.0f) { v->trill_phase -= 1.0f; }
        v->chirp_env *= chirp_coef;
    }
}

const fl_engine_vtable_t fl_vtable_fauna = {
    FL_ENGINE_ABI_VERSION,
    "fauna",
    "FAUNA",
    0u,
    sizeof(fl_fauna_voice_t),
    NULL,
    fauna_voice_init,
    fauna_note_on,
    fauna_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_fauna_vtable(void)
{
    return &fl_vtable_fauna;
}
