/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 66: MI-PLAITS — Clean-room 16-paradigm FS-invariant macro oscillator
 * (VA, Waveshaper, 2-op FM, Formant, Harmonic, WT, Chords, Vowel, Granular,
 * Noise, Particle, String, Modal, Kick, Snare, Hi-Hat w/ melodic pitch core). */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_PLT_TAU 6.28318530717958647692f

typedef struct fl_plaits_voice {
    float           ph, ph2, ph3, env;
    float           svf_s1, svf_s2;
    float           dc_x, dc_y;
    uint32_t        rng;
} fl_plaits_voice_t;

static float plt_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static uint32_t plt_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x706C6169u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static void plt_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_plaits_voice_t));
}

static void plt_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_plaits_voice_t *v = (fl_plaits_voice_t *)state;
    (void)shared; (void)ctx;
    memset(v, 0, sizeof(*v));
    v->rng = seed ? seed : 0x706C6169u;
    v->env = 1.0f;
}

static float plt_svf_bp(float x, float g, float k, float *s1, float *s2)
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

static void plt_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_plaits_voice_t *v = (fl_plaits_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    uint32_t model = (uint32_t)(plt_c01(ctx->macro[0], 0.0f) * 15.99f);
    float harm = plt_c01(ctx->macro[1], 0.5f);
    float timbre = plt_c01(ctx->macro[2], 0.5f);
    float morph = plt_c01(ctx->macro[3], 0.45f);
    float damp = plt_c01(ctx->macro[4], 0.65f);
    float width = plt_c01(ctx->macro[7], 0.5f);
    float dt = flm_clampf(f0 / fs, 0.0001f, 0.42f);
    float dc_r = expf(-FL_PLT_TAU * 20.0f / fs);
    float env_dec = expf(-1.0f / (fs * (0.06f + damp * 0.85f)));
    float g_fmt = tanf(3.14159265f * flm_clampf(220.0f + timbre * 3800.0f, 120.0f, 0.42f * fs) / fs);
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float nz = ((float)(plt_rng(&v->rng) >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
        float s = 0.0f, side = 0.0f;

        switch (model & 15u) {
        case 0u: /* VA */
            s = (2.0f * v->ph - 1.0f) * (1.0f - morph) + (v->ph < (0.2f + 0.6f * timbre) ? 0.8f : -0.8f) * morph;
            side = (2.0f * v->ph2 - 1.0f) * 0.45f;
            break;
        case 1u: /* Waveshaper / folder */
            s = sinf((1.0f + timbre * 6.0f) * sinf(v->ph * FL_PLT_TAU) + harm * 1.5f);
            side = sinf((1.0f + morph * 5.0f) * cosf(v->ph * FL_PLT_TAU));
            break;
        case 2u: /* 2-op FM */
            s = sinf(v->ph * FL_PLT_TAU + sinf(v->ph * FL_PLT_TAU * (1.0f + floorf(harm * 7.0f))) * (0.3f + timbre * 3.5f));
            side = s * 0.6f + 0.4f * sinf(v->ph2 * FL_PLT_TAU);
            break;
        case 3u: /* Formant */ {
            float w = expf(-v->ph * (1.0f + morph * 6.0f));
            s = sinf(v->ph * FL_PLT_TAU * (2.0f + timbre * 8.0f)) * w;
            side = sinf(v->ph * FL_PLT_TAU * (3.0f + harm * 6.0f)) * w;
            break;
        }
        case 4u: /* Harmonic additive */
            s = 0.45f * sinf(v->ph * FL_PLT_TAU) + 0.30f * sinf(v->ph * FL_PLT_TAU * (2.0f + harm)) +
                0.20f * timbre * sinf(v->ph * FL_PLT_TAU * 3.0f) + 0.15f * morph * sinf(v->ph * FL_PLT_TAU * 5.0f);
            side = 0.45f * cosf(v->ph * FL_PLT_TAU) + 0.25f * sinf(v->ph * FL_PLT_TAU * 4.0f);
            break;
        case 5u: /* Wavetable */
            s = tanhf((1.0f + timbre * 3.0f) * (sinf(v->ph * FL_PLT_TAU) + harm * sinf(v->ph * FL_PLT_TAU * 3.0f) * 0.5f));
            side = sinf(v->ph * FL_PLT_TAU * 2.0f) * 0.5f;
            break;
        case 6u: /* Chords */
            s = 0.35f * (sinf(v->ph * FL_PLT_TAU) + sinf(v->ph2 * FL_PLT_TAU) + sinf(v->ph3 * FL_PLT_TAU));
            side = 0.35f * (cosf(v->ph * FL_PLT_TAU) - sinf(v->ph2 * FL_PLT_TAU) + sinf(v->ph3 * FL_PLT_TAU));
            break;
        case 7u: /* Vowel/Speech */
            s = plt_svf_bp(2.0f * v->ph - 1.0f + nz * 0.15f * morph, g_fmt, 0.20f, &v->svf_s1, &v->svf_s2) * 1.4f;
            side = s * 0.8f;
            break;
        case 8u: /* Granular cloud */ {
            float env_g = 0.5f * (1.0f - cosf(v->ph * FL_PLT_TAU));
            s = sinf(v->ph2 * FL_PLT_TAU * (1.0f + timbre * 3.0f)) * env_g + nz * 0.08f * morph;
            side = cosf(v->ph3 * FL_PLT_TAU * (1.0f + harm * 2.0f)) * env_g;
            break;
        }
        case 9u: /* Filtered noise + pitch core */
            s = plt_svf_bp(nz * 0.7f, g_fmt, 0.16f + (1.0f - morph) * 0.4f, &v->svf_s1, &v->svf_s2) +
                0.32f * sinf(v->ph * FL_PLT_TAU);
            side = s * 0.7f + 0.3f * sinf(v->ph2 * FL_PLT_TAU);
            break;
        case 10u: /* Particle */ {
            float imp = (fabsf(nz) > (0.94f - 0.10f * harm)) ? nz : 0.0f;
            s = plt_svf_bp(imp * 2.5f, g_fmt, 0.10f, &v->svf_s1, &v->svf_s2) + 0.35f * sinf(v->ph * FL_PLT_TAU);
            side = s * 0.8f;
            break;
        }
        case 11u: /* String-like harmonic decay */
            s = (0.55f * sinf(v->ph * FL_PLT_TAU) + 0.30f * v->env * sinf(v->ph * FL_PLT_TAU * 2.0f) +
                 0.20f * v->env * timbre * sinf(v->ph * FL_PLT_TAU * 4.0f));
            side = s * 0.9f;
            break;
        case 12u: /* Modal resonator */
            s = 0.45f * sinf(v->ph * FL_PLT_TAU) + 0.32f * sinf(v->ph * FL_PLT_TAU * 2.756f) * (0.3f + 0.7f * v->env) +
                0.22f * sinf(v->ph * FL_PLT_TAU * 5.404f) * v->env;
            side = 0.4f * cosf(v->ph * FL_PLT_TAU) + 0.3f * sinf(v->ph * FL_PLT_TAU * 3.15f) * v->env;
            break;
        case 13u: /* Analog kick + melodic body */
            s = sinf(v->ph * FL_PLT_TAU + v->env * (2.5f + timbre * 4.0f)) * (0.35f + 0.65f * v->env);
            side = s;
            break;
        case 14u: /* Analog snare + pitch body */
            s = 0.45f * sinf(v->ph * FL_PLT_TAU) * (0.35f + 0.65f * v->env) +
                plt_svf_bp(nz, g_fmt, 0.35f, &v->svf_s1, &v->svf_s2) * (0.25f + 0.75f * v->env);
            side = s * 0.85f;
            break;
        default: /* Hi-hat metallic + tonal core */
            s = (0.30f * sinf(v->ph * FL_PLT_TAU) + 0.25f * sinf(v->ph * FL_PLT_TAU * 1.447f) +
                 0.25f * sinf(v->ph * FL_PLT_TAU * 2.136f) + nz * 0.25f * v->env);
            side = s * 0.85f;
            break;
        }
        {
            float sl = s * 0.65f;
            float sr_v = (s * (1.0f - width) + side * width) * 0.65f;
            float dl = sl - v->dc_x + dc_r * v->dc_y;
            v->dc_x = sl; v->dc_y = dl;
            out_l[i] = tanhf(dl);
            out_r[i] = tanhf(sr_v);
        }
        v->ph += dt; if (v->ph >= 1.0f) { v->ph -= 1.0f; }
        v->ph2 += flm_clampf(dt * 1.4983f, 0.0001f, 0.42f); if (v->ph2 >= 1.0f) { v->ph2 -= 1.0f; }
        v->ph3 += flm_clampf(dt * 1.1892f, 0.0001f, 0.42f); if (v->ph3 >= 1.0f) { v->ph3 -= 1.0f; }
        v->env *= env_dec;
    }
}

const fl_engine_vtable_t fl_vtable_mi_plaits = {
    FL_ENGINE_ABI_VERSION, "mi_plaits", "MI-PLAITS",
    0u, sizeof(fl_plaits_voice_t),
    NULL, plt_voice_init, plt_note_on, plt_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_mi_plaits_vtable(void) { return &fl_vtable_mi_plaits; }
