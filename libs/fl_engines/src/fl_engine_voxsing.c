/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 73: VOXSING-G2P — Clean-room singing vocal synthesizer with
 * Liljencrants-Fant glottal excitation, 5-band parallel Klatt formant bank,
 * singer's formant boost, G2P vowel/syllable stepper & stereo choir drift.
 * Equations cited in docs/ACADEMIC_REFERENCES.md (Section 80). */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define VS_TAU 6.28318530717958647692f

typedef struct vs_biquad {
    float s1;
    float s2;
} vs_biquad_t;

typedef struct fl_voxsing_voice {
    float ph;
    float ph2;
    float vib_ph;
    float syll_pos;
    uint32_t syll_idx;
    uint32_t rng;
    vs_biquad_t f[5];
    vs_biquad_t f_r[5];
    float dc_x[2];
    float dc_y[2];
    float cur_f[5];
    float cur_bw[5];
} fl_voxsing_voice_t;

/* Standard sung vowel targets (Klatt / Fant): A, E, I, O, U, AE, AH, ER */
static const float k_vs_f[8][5] = {
    { 730.0f, 1090.0f, 2440.0f, 3200.0f, 2900.0f }, /* A */
    { 530.0f, 1840.0f, 2480.0f, 3300.0f, 2950.0f }, /* E */
    { 270.0f, 2290.0f, 3010.0f, 3500.0f, 3050.0f }, /* I */
    { 570.0f,  840.0f, 2410.0f, 3200.0f, 2850.0f }, /* O */
    { 300.0f,  870.0f, 2240.0f, 3150.0f, 2800.0f }, /* U */
    { 660.0f, 1720.0f, 2410.0f, 3350.0f, 2900.0f }, /* AE */
    { 640.0f, 1190.0f, 2390.0f, 3250.0f, 2900.0f }, /* AH */
    { 490.0f, 1350.0f, 1690.0f, 3200.0f, 2850.0f }  /* ER */
};

static const float k_vs_bw[5] = { 65.0f, 95.0f, 130.0f, 190.0f, 220.0f };
static const float k_vs_g[5]  = { 1.00f, 0.58f, 0.34f, 0.16f, 0.28f };

/* Simple G2P syllable sequences for expressive vocal lines */
static const uint8_t k_vs_phrases[4][8] = {
    { 0u, 1u, 2u, 3u, 4u, 3u, 1u, 0u },
    { 0u, 4u, 0u, 2u, 1u, 3u, 0u, 4u },
    { 3u, 0u, 1u, 4u, 2u, 3u, 5u, 6u },
    { 2u, 7u, 0u, 3u, 4u, 1u, 5u, 0u }
};

static float vs_c01(float v, float fb)
{
    if (!isfinite(v)) return fb;
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static float vs_noise(uint32_t *rng)
{
    uint32_t x = (*rng != 0u) ? *rng : 0x51A7F00Du;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *rng = x;
    return ((float)(x & 0xFFFFu) / 32768.0f) - 1.0f;
}

static float vs_bp_zdf(vs_biquad_t *b, float x, float fc, float bw, float fs)
{
    float safe_fc = (fc < 60.0f) ? 60.0f : (fc > fs * 0.43f ? fs * 0.43f : fc);
    float q = safe_fc / ((bw < 25.0f) ? 25.0f : bw);
    float g = tanf(3.14159265f * safe_fc / fs);
    float k = 1.0f / ((q < 0.7f) ? 0.7f : q);
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float v3 = x - b->s2;
    float v1 = a1 * b->s1 + a2 * v3;
    float v2 = b->s2 + a2 * b->s1 + a3 * v3;
    b->s1 = 2.0f * v1 - b->s1;
    b->s2 = 2.0f * v2 - b->s2;
    if (!isfinite(b->s1) || !isfinite(b->s2)) {
        b->s1 = 0.0f; b->s2 = 0.0f;
        return 0.0f;
    }
    return v1 * k;
}

/* Soft Liljencrants-Fant-inspired glottal flow derivative pulse */
static float vs_glottal(float ph, float open_q)
{
    float oq = 0.38f + 0.32f * open_q;
    if (ph < oq) {
        float u = ph / oq;
        return 0.85f * sinf(3.14159265f * u) - 0.35f * sinf(VS_TAU * u);
    }
    return -0.25f * expf(-(ph - oq) * 14.0f);
}

static void vs_voice_init(void *state, const void *shared, double sr)
{
    fl_voxsing_voice_t *v = (fl_voxsing_voice_t *)state;
    uint32_t k;
    (void)shared; (void)sr;
    memset(v, 0, sizeof(*v));
    for (k = 0u; k < 5u; ++k) {
        v->cur_f[k] = k_vs_f[0][k];
        v->cur_bw[k] = k_vs_bw[k];
    }
}

static void vs_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_voxsing_voice_t *v = (fl_voxsing_voice_t *)state;
    uint32_t k;
    (void)shared; (void)ctx;
    memset(v, 0, sizeof(*v));
    v->rng = (seed != 0u) ? seed : 0xBEEF2027u;
    for (k = 0u; k < 5u; ++k) {
        v->cur_f[k] = k_vs_f[0][k];
        v->cur_bw[k] = k_vs_bw[k];
    }
}

static void vs_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_voxsing_voice_t *v = (fl_voxsing_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 25.0f) ? ctx->freq_hz : 220.0f;
    float vowel_pos = vs_c01(ctx->macro[0], 0.0f) * 6.999f;
    float syll_rate = vs_c01(ctx->macro[1], 0.0f) * 6.5f;
    float fmt_shift = powf(2.0f, (vs_c01(ctx->macro[2], 0.5f) - 0.5f) * 1.4f);
    float breath = vs_c01(ctx->macro[3], 0.18f);
    float vib_amt = vs_c01(ctx->macro[4], 0.35f);
    float singer_boost = vs_c01(ctx->macro[5], 0.45f);
    float choir = vs_c01(ctx->macro[6], 0.3f);
    float width = vs_c01(ctx->macro[7], 0.55f);
    float dc_r = expf(-VS_TAU * 45.0f / fs);
    float lerp_c = 1.0f - expf(-VS_TAU * 18.0f / fs);
    uint32_t phrase_id = (uint32_t)(vs_c01(ctx->macro[1], 0.0f) * 3.99f);
    uint32_t i, k;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        uint32_t v0, v1;
        float frac, vib, pitch_l, pitch_r, src_l, src_r, sum_l = 0.0f, sum_r = 0.0f;
        float cons_env = 0.0f;
        float n = vs_noise(&v->rng);

        if (syll_rate > 0.25f) {
            v->syll_pos += syll_rate / fs;
            if (v->syll_pos >= 1.0f) {
                v->syll_pos -= floorf(v->syll_pos);
                v->syll_idx = (v->syll_idx + 1u) & 7u;
            }
            v0 = k_vs_phrases[phrase_id][v->syll_idx];
            v1 = k_vs_phrases[phrase_id][(v->syll_idx + 1u) & 7u];
            frac = v->syll_pos * 0.25f;
            if (v->syll_pos < 0.08f) cons_env = (1.0f - v->syll_pos / 0.08f) * 0.42f;
        } else {
            v0 = (uint32_t)vowel_pos;
            v1 = (v0 + 1u) & 7u;
            frac = vowel_pos - (float)v0;
        }

        vib = sinf(VS_TAU * v->vib_ph) * (vib_amt * 0.022f);
        pitch_l = f0 * (1.0f + vib);
        pitch_r = f0 * (1.0f + vib + choir * 0.0085f);
        if (pitch_l > fs * 0.42f) pitch_l = fs * 0.42f;
        if (pitch_r > fs * 0.42f) pitch_r = fs * 0.42f;

        src_l = vs_glottal(v->ph, breath) + n * (breath * 0.22f + cons_env);
        src_r = vs_glottal(v->ph2, breath) * (0.4f + 0.6f * choir) + src_l * (0.6f - 0.6f * choir)
              + n * (breath * 0.20f + cons_env);

        for (k = 0u; k < 5u; ++k) {
            float tgt = (k_vs_f[v0][k] * (1.0f - frac) + k_vs_f[v1][k] * frac) * fmt_shift;
            float gain = k_vs_g[k] * (k == 4u ? (0.3f + 1.5f * singer_boost) : 1.0f);
            v->cur_f[k] += (tgt - v->cur_f[k]) * lerp_c;
            sum_l += vs_bp_zdf(&v->f[k], src_l, v->cur_f[k], v->cur_bw[k], fs) * gain;
            sum_r += vs_bp_zdf(&v->f_r[k], src_r, v->cur_f[k] * (1.0f + 0.015f * width), v->cur_bw[k], fs) * gain;
        }

        sum_l = tanhf((sum_l + src_l * 0.14f) * 2.6f);
        sum_r = tanhf((sum_r + src_r * 0.14f) * 2.6f);
        v->dc_y[0] = sum_l - v->dc_x[0] + dc_r * v->dc_y[0]; v->dc_x[0] = sum_l;
        v->dc_y[1] = sum_r - v->dc_x[1] + dc_r * v->dc_y[1]; v->dc_x[1] = sum_r;
        out_l[i] = v->dc_y[0] * 0.90f;
        out_r[i] = v->dc_y[1] * 0.90f;

        v->ph += pitch_l / fs; if (v->ph >= 1.0f) v->ph -= floorf(v->ph);
        v->ph2 += pitch_r / fs; if (v->ph2 >= 1.0f) v->ph2 -= floorf(v->ph2);
        v->vib_ph += (4.8f + vib_amt * 1.9f) / fs;
        if (v->vib_ph >= 1.0f) v->vib_ph -= 1.0f;
    }
}

const fl_engine_vtable_t fl_vtable_voxsing = {
    FL_ENGINE_ABI_VERSION, "voxsing", "VOXSING-G2P",
    0u, sizeof(fl_voxsing_voice_t),
    NULL, vs_voice_init, vs_note_on, vs_render,
    NULL
};
