/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 32: LYRIC-VOX — 3-formant diphthong vocal tract + LF glottal pulse. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_LVX_TAU 6.28318530717958647692f

typedef struct fl_lyric_vox_voice {
    float           phase;
    float           vib_phase;
    float           morph_env;
    float           cons_env;
    uint32_t        rng;
    fl_zdf_filter_t f1_l, f2_l, f3_l, f4_l, f5_l, fs_l; /* F1..F5 + Sundberg singer's formant */
    fl_zdf_filter_t f1_r, f2_r, f3_r, f4_r, f5_r, fs_r;
} fl_lyric_vox_voice_t;

static float lvx_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float lvx_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x1A2B3C32u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static void lvx_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_lyric_vox_voice_t *v = (fl_lyric_vox_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = 0x1A2B3C32u;
    fl_zdf_init(&v->f1_l, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f2_l, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f3_l, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f4_l, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f5_l, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->fs_l, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f1_r, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f2_r, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f3_r, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f4_r, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->f5_r, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->fs_r, sample_rate, FL_ZDF_SVF_BP);
}

static void lvx_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_lyric_vox_voice_t *v = (fl_lyric_vox_voice_t *)state;
    (void)shared;
    (void)ctx;
    v->rng = (seed != 0u) ? seed : 0x1A2B3C32u;
    v->morph_env = 0.0f;
    v->cons_env = 1.0f;
    v->vib_phase = 0.0f;
    fl_zdf_reset(&v->f1_l); fl_zdf_reset(&v->f2_l); fl_zdf_reset(&v->f3_l);
    fl_zdf_reset(&v->f4_l); fl_zdf_reset(&v->f5_l); fl_zdf_reset(&v->fs_l);
    fl_zdf_reset(&v->f1_r); fl_zdf_reset(&v->f2_r); fl_zdf_reset(&v->f3_r);
    fl_zdf_reset(&v->f4_r); fl_zdf_reset(&v->f5_r); fl_zdf_reset(&v->fs_r);
}

static void lvx_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_vowels[5][3] = {
        { 730.0f, 1090.0f, 2440.0f }, /* A */
        { 530.0f, 1840.0f, 2480.0f }, /* E */
        { 270.0f, 2290.0f, 3010.0f }, /* I */
        { 570.0f,  840.0f, 2410.0f }, /* O */
        { 300.0f,  870.0f, 2240.0f }  /* U */
    };
    fl_lyric_vox_voice_t *v = (fl_lyric_vox_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = lvx_clamp01(ctx->macro[0], 0.0f);  /* start vowel */
    float m1 = lvx_clamp01(ctx->macro[1], 0.50f); /* target vowel */
    float m2 = lvx_clamp01(ctx->macro[2], 0.40f); /* diphthong speed */
    float m3 = lvx_clamp01(ctx->macro[3], 0.30f); /* consonant burst / breath */
    float m4 = lvx_clamp01(ctx->macro[4], 0.45f); /* formant resonance Q */
    float m5 = lvx_clamp01(ctx->macro[5], 0.50f); /* vocal tract length scale */
    float m6 = lvx_clamp01(ctx->macro[6], 0.30f); /* vibrato depth */
    float m7 = lvx_clamp01(ctx->macro[7], 0.45f); /* stereo formant width */

    uint32_t v0 = (uint32_t)(m0 * 4.0f + 0.5f) % 5u;
    uint32_t v1 = (uint32_t)(m1 * 4.0f + 0.5f) % 5u;
    float t = v->morph_env;
    float scale = 0.72f + 0.65f * m5;
    float max_f = 0.44f * (float)sr;
    float f1 = (k_vowels[v0][0] * (1.0f - t) + k_vowels[v1][0] * t) * scale;
    float f2 = (k_vowels[v0][1] * (1.0f - t) + k_vowels[v1][1] * t) * scale;
    float f3 = (k_vowels[v0][2] * (1.0f - t) + k_vowels[v1][2] * t) * scale;
    float q = 0.45f + 0.42f * m4;
    float m_rate = (0.35f + 4.5f * m2) / (float)sr;
    float cons_coef = expf(-1.0f / ((0.015f + 0.06f * m3) * (float)sr));
    float dt_vib = 5.4f / (float)sr;
    uint32_t i;
    (void)shared;

    float f4 = 3300.0f * scale;
    float f5 = 4200.0f * scale;
    float fsing = 2950.0f * (0.94f + 0.12f * m5); /* Sundberg singer's formant cluster */
    float singer_g = 0.06f + 0.16f * m4;
    if (f1 > max_f) { f1 = max_f; }
    if (f2 > max_f) { f2 = max_f; }
    if (f3 > max_f) { f3 = max_f; }
    if (f4 > max_f) { f4 = max_f; }
    if (f5 > max_f) { f5 = max_f; }
    if (fsing > max_f) { fsing = max_f; }
    fl_zdf_set_params(&v->f1_l, f1, q, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f2_l, f2, q, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f3_l, f3, q, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f4_l, f4, q * 0.90f, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f5_l, f5, q * 0.85f, 1.0f, 0.0f);
    fl_zdf_set_params(&v->fs_l, fsing, 0.78f, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f1_r, f1 * (1.0f + 0.04f * m7), q, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f2_r, f2 * (1.0f - 0.07f * m7), q, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f3_r, f3 * (1.0f + 0.08f * m7), q, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f4_r, f4 * (1.0f - 0.05f * m7), q * 0.90f, 1.0f, 0.0f);
    fl_zdf_set_params(&v->f5_r, f5 * (1.0f + 0.06f * m7), q * 0.85f, 1.0f, 0.0f);
    fl_zdf_set_params(&v->fs_r, fsing * (1.0f - 0.03f * m7), 0.78f, 1.0f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float vib = sinf(FL_LVX_TAU * v->vib_phase) * 0.014f * m6;
        float dt = (fc * (1.0f + vib)) / (float)sr;
        /* Soft LF-style glottal pulse */
        float glot = (v->phase < 0.62f)
            ? sinf(3.14159265f * v->phase / 0.62f)
            : -0.45f * sinf(3.14159265f * (v->phase - 0.62f) / 0.38f);
        float n = lvx_noise(&v->rng) * (0.08f + 0.48f * v->cons_env) * m3;
        float exc = tanhf((glot + 0.35f * sinf(FL_LVX_TAU * v->phase) + n) * 1.1f);
        float sl = 0.50f * fl_zdf_process_sample(&v->f1_l, exc) +
                   0.34f * fl_zdf_process_sample(&v->f2_l, exc) +
                   0.20f * fl_zdf_process_sample(&v->f3_l, exc) +
                   0.12f * fl_zdf_process_sample(&v->f4_l, exc) +
                   0.08f * fl_zdf_process_sample(&v->f5_l, exc) +
                   singer_g * fl_zdf_process_sample(&v->fs_l, exc) +
                   0.24f * exc;
        float sr_sig = 0.50f * fl_zdf_process_sample(&v->f1_r, exc) +
                       0.34f * fl_zdf_process_sample(&v->f2_r, exc) +
                       0.20f * fl_zdf_process_sample(&v->f3_r, exc) +
                       0.12f * fl_zdf_process_sample(&v->f4_r, exc) +
                       0.08f * fl_zdf_process_sample(&v->f5_r, exc) +
                       singer_g * fl_zdf_process_sample(&v->fs_r, exc) +
                       0.24f * exc;

        sl = tanhf(sl * 1.25f) * 0.72f;
        sr_sig = tanhf(sr_sig * 1.25f) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->phase += dt;
        if (v->phase >= 1.0f) { v->phase -= 1.0f; }
        v->vib_phase += dt_vib;
        if (v->vib_phase >= 1.0f) { v->vib_phase -= 1.0f; }
        v->morph_env += m_rate;
        if (v->morph_env > 1.0f) { v->morph_env = 1.0f; }
        v->cons_env *= cons_coef;
    }
}

const fl_engine_vtable_t fl_vtable_lyric_vox = {
    FL_ENGINE_ABI_VERSION,
    "lyric_vox",
    "LYRIC-VOX",
    0u,
    sizeof(fl_lyric_vox_voice_t),
    NULL,
    lvx_voice_init,
    lvx_note_on,
    lvx_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_lyric_vox_vtable(void)
{
    return &fl_vtable_lyric_vox;
}
