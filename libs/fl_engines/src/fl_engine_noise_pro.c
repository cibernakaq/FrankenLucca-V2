/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 43: NOISE-PRO — Colored 1/f^a noise + passive pitch-comb workstation. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_NP_LEN 2048u

typedef struct fl_noise_pro_voice {
    float           comb_l[FL_NP_LEN];
    float           comb_r[FL_NP_LEN];
    uint32_t        wpos;
    float           b0l, b1l, b2l, prev_l;
    float           b0r, b1r, b2r, prev_r;
    float           sh_acc, sh_l, sh_r;
    uint32_t        rng_l, rng_r;
    uint16_t        lfsr;
    fl_zdf_filter_t bp1, bp2;
} fl_noise_pro_voice_t;

static float np_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float np_white(uint32_t *st)
{
    uint32_t x = *st;
    if (x == 0u) { x = 0x4343CAFEu; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static float np_color(float w, float tilt, float *b0, float *b1, float *b2, float *prev)
{
    float pink, blue, out;
    *b0 = 0.997f * (*b0) + w * 0.02904f;
    *b1 = 0.985f * (*b1) + w * 0.03253f;
    *b2 = 0.950f * (*b2) + w * 0.04809f;
    pink = (*b0 + *b1 + *b2 + w * 0.1848f) * 2.2f;
    blue = (w - *prev) * 0.707f;
    *prev = w;
    if (tilt < 0.5f) {
        float t = tilt * 2.0f;
        out = pink * (1.0f - t) + w * t;
    } else {
        float t = (tilt - 0.5f) * 2.0f;
        out = w * (1.0f - t) + blue * t;
    }
    return isfinite(out) ? out : 0.0f;
}

static void np_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_noise_pro_voice_t *v = (fl_noise_pro_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng_l = 0x4343CAFEu;
    v->rng_r = 0x91234567u;
    v->lfsr = 0xACE1u;
    fl_zdf_init(&v->bp1, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->bp2, sample_rate, FL_ZDF_SVF_BP);
}

static void np_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_noise_pro_voice_t *v = (fl_noise_pro_voice_t *)state;
    (void)shared;
    (void)ctx;
    memset(v->comb_l, 0, sizeof(v->comb_l));
    memset(v->comb_r, 0, sizeof(v->comb_r));
    v->wpos = 0u;
    v->rng_l = (seed != 0u) ? seed : 0x4343CAFEu;
    v->rng_r = v->rng_l ^ 0x5A5A3C3Cu;
    v->lfsr = (uint16_t)(0xACE1u ^ (seed & 0x7FFFu));
    if (v->lfsr == 0u) { v->lfsr = 1u; }
    fl_zdf_reset(&v->bp1);
    fl_zdf_reset(&v->bp2);
}

static void np_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_noise_pro_voice_t *v = (fl_noise_pro_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * np_clamp01(ctx->velocity, 0.85f);
    float m0 = np_clamp01(ctx->macro[0], 0.35f); /* spectral tilt (pink..white..blue) */
    float m1 = np_clamp01(ctx->macro[1], 0.45f); /* pitch-comb feedback */
    float m2 = np_clamp01(ctx->macro[2], 0.40f); /* BP1 ratio offset */
    float m3 = np_clamp01(ctx->macro[3], 0.50f); /* BP2 ratio offset */
    float m4 = np_clamp01(ctx->macro[4], 0.20f); /* LFSR metallic blend */
    float m5 = np_clamp01(ctx->macro[5], 0.15f); /* sample-hold crush */
    float m6 = np_clamp01(ctx->macro[6], 0.55f); /* dual BP formant mix */
    float m7 = np_clamp01(ctx->macro[7], 0.60f); /* stereo decorrelation */

    uint32_t lag = (uint32_t)(sr / (double)fc);
    float fb = 0.45f + 0.46f * m1; /* strictly <= 0.91 passive */
    float max_cut = (float)sr * 0.40f;
    float f1 = fc * (1.2f + 2.8f * m2);
    float f2 = fc * (2.5f + 4.5f * m3);
    float sh_step = 1.0f - 0.85f * m5;
    uint32_t i;
    (void)shared;

    if (lag < 8u) { lag = 8u; }
    if (lag > FL_NP_LEN - 4u) { lag = FL_NP_LEN - 4u; }
    if (f1 > max_cut) { f1 = max_cut; }
    if (f2 > max_cut) { f2 = max_cut; }
    fl_zdf_set_params(&v->bp1, f1, 0.55f + 0.32f * m1, 1.0f, 0.0f);
    fl_zdf_set_params(&v->bp2, f2, 0.55f + 0.32f * m1, 1.0f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        uint32_t rp = (v->wpos + FL_NP_LEN - lag) & (FL_NP_LEN - 1u);
        uint32_t bit;
        float nl, nr, lfsr_sig, cl, cr, form_l, form_r, sl, sr_sig;

        v->sh_acc += sh_step;
        if (v->sh_acc >= 1.0f) {
            v->sh_acc -= 1.0f;
            v->sh_l = np_color(np_white(&v->rng_l), m0, &v->b0l, &v->b1l, &v->b2l, &v->prev_l);
            v->sh_r = np_color(np_white(&v->rng_r), m0, &v->b0r, &v->b1r, &v->b2r, &v->prev_r);
            bit = ((v->lfsr >> 0u) ^ (v->lfsr >> 2u) ^ (v->lfsr >> 3u) ^ (v->lfsr >> 5u)) & 1u;
            v->lfsr = (uint16_t)((v->lfsr >> 1u) | (bit << 15u));
        }
        lfsr_sig = (v->lfsr & 1u) ? 0.5f : -0.5f;
        nl = v->sh_l * (1.0f - m4 * 0.55f) + lfsr_sig * (m4 * 0.55f);
        nr = (v->sh_r * m7 + v->sh_l * (1.0f - m7)) * (1.0f - m4 * 0.55f) + lfsr_sig * (m4 * 0.55f);

        cl = nl * 0.55f + v->comb_l[rp] * fb;
        cr = nr * 0.55f + v->comb_r[rp] * fb;
        v->comb_l[v->wpos] = tanhf(cl);
        v->comb_r[v->wpos] = tanhf(cr);
        v->wpos = (v->wpos + 1u) & (FL_NP_LEN - 1u);

        form_l = fl_zdf_process_sample(&v->bp1, cl);
        form_r = fl_zdf_process_sample(&v->bp2, cr);
        sl = tanhf((cl * (1.0f - 0.55f * m6) + form_l * (0.75f + 0.55f * m6)) * vel * 1.15f) * 0.68f;
        sr_sig = tanhf((cr * (1.0f - 0.55f * m6) + form_r * (0.75f + 0.55f * m6)) * vel * 1.15f) * 0.68f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_noise_pro = {
    FL_ENGINE_ABI_VERSION,
    "noise_pro",
    "NOISE-PRO",
    0u,
    sizeof(fl_noise_pro_voice_t),
    NULL,
    np_voice_init,
    np_note_on,
    np_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_noise_pro_vtable(void)
{
    return &fl_vtable_noise_pro;
}
