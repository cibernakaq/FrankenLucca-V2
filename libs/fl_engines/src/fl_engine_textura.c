/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 42: TEXTURA — Velvet-noise statistical texture & 6-band modal cloud. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_TX_BANDS 6u
#define FL_TX_TAU   6.28318530717958647692f

typedef struct fl_textura_voice {
    fl_zdf_filter_t bp[FL_TX_BANDS];
    float           lfo_ph;
    float           anchor_ph;
    float           vel_acc;
    uint32_t        rng;
} fl_textura_voice_t;

static const float k_tx_ratios[FL_TX_BANDS] = { 1.00f, 1.51f, 2.13f, 3.04f, 4.19f, 5.73f };

static float tx_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float tx_rand(uint32_t *st)
{
    uint32_t x = *st;
    if (x == 0u) { x = 0x4242BEEFu; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return (float)(x & 0xFFFFu) / 65535.0f;
}

static void tx_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_textura_voice_t *v = (fl_textura_voice_t *)state;
    uint32_t b;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = 0x4242BEEFu;
    for (b = 0u; b < FL_TX_BANDS; ++b) {
        fl_zdf_init(&v->bp[b], sample_rate, FL_ZDF_SVF_BP);
    }
}

static void tx_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_textura_voice_t *v = (fl_textura_voice_t *)state;
    uint32_t b;
    (void)shared;
    (void)ctx;
    v->rng = (seed != 0u) ? seed : 0x4242BEEFu;
    v->lfo_ph = 0.0f;
    v->anchor_ph = 0.0f;
    v->vel_acc = 1.0f; /* immediate burst on note_on for crisp staccato */
    for (b = 0u; b < FL_TX_BANDS; ++b) {
        fl_zdf_reset(&v->bp[b]);
    }
}

static void tx_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_textura_voice_t *v = (fl_textura_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * tx_clamp01(ctx->velocity, 0.85f);
    float m0 = tx_clamp01(ctx->macro[0], 0.35f); /* velvet pulse density */
    float m1 = tx_clamp01(ctx->macro[1], 0.30f); /* inharmonic stretch */
    float m2 = tx_clamp01(ctx->macro[2], 0.50f); /* resonator Q / decay */
    float m3 = tx_clamp01(ctx->macro[3], 0.30f); /* statistical envelope motion */
    float m4 = tx_clamp01(ctx->macro[4], 0.35f); /* tonal anchor blend */
    float m5 = tx_clamp01(ctx->macro[5], 0.45f); /* brightness tilt */
    float m6 = tx_clamp01(ctx->macro[6], 0.25f); /* breath noise floor */
    float m7 = tx_clamp01(ctx->macro[7], 0.65f); /* stereo cloud width */

    float density_hz = 280.0f + 2600.0f * m0;
    float prob_inc = density_hz * inv_sr;
    float q_norm = 0.48f + 0.42f * m2;
    float max_hz = (float)sr * 0.42f;
    float lfo_inc = FL_TX_TAU * (0.45f + 5.5f * m3) * inv_sr;
    uint32_t i, b;
    (void)shared;

    for (b = 0u; b < FL_TX_BANDS; ++b) {
        float ratio = k_tx_ratios[b] * (1.0f + (float)b * 0.22f * m1);
        float center = fc * ratio * (0.82f + 0.55f * m5);
        if (center < 80.0f) { center = 80.0f; }
        if (center > max_hz) { center = max_hz; }
        fl_zdf_set_params(&v->bp[b], center, q_norm, 1.0f, 0.0f);
    }

    for (i = 0u; i < frames; ++i) {
        float exc = 0.0f;
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float anchor, sl, sr_sig;

        v->vel_acc += prob_inc;
        if (v->vel_acc >= 1.0f) {
            v->vel_acc -= 1.0f;
            exc = (tx_rand(&v->rng) > 0.5f) ? 1.85f : -1.85f;
        }
        exc += (tx_rand(&v->rng) * 2.0f - 1.0f) * (0.12f + 0.35f * m6);

        v->lfo_ph += lfo_inc;
        if (v->lfo_ph > FL_TX_TAU) { v->lfo_ph -= FL_TX_TAU; }

        for (b = 0u; b < FL_TX_BANDS; ++b) {
            float env = 0.58f + 0.42f * sinf(v->lfo_ph + (float)b * 1.15f);
            float y = fl_zdf_process_sample(&v->bp[b], exc) * env;
            float pan = (b & 1u) ? (0.5f + 0.42f * m7) : (0.5f - 0.42f * m7);
            float wt = 0.52f - 0.04f * (float)b;
            sum_l += y * wt * (1.0f - pan);
            sum_r += y * wt * pan;
        }

        v->anchor_ph += FL_TX_TAU * fc * inv_sr;
        if (v->anchor_ph > FL_TX_TAU) { v->anchor_ph -= FL_TX_TAU; }
        anchor = (sinf(v->anchor_ph) + 0.35f * sinf(v->anchor_ph * 2.0f)) * (0.24f + 0.36f * m4);

        sl = tanhf((sum_l * 1.45f + anchor) * vel * 1.25f) * 0.72f;
        sr_sig = tanhf((sum_r * 1.45f + anchor) * vel * 1.25f) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_textura = {
    FL_ENGINE_ABI_VERSION,
    "textura",
    "TEXTURA",
    0u,
    sizeof(fl_textura_voice_t),
    NULL,
    tx_voice_init,
    tx_note_on,
    tx_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_textura_vtable(void)
{
    return &fl_vtable_textura;
}
