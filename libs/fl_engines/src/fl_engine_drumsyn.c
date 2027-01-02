/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 30: DRUM-SYN — 6-model clean-room electronic percussion synthesizer. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_DRM_TAU 6.28318530717958647692f

typedef struct fl_drumsyn_voice {
    float           phase;
    float           mod_phase;
    float           hat_phase[6];
    float           env_amp;
    float           env_pitch;
    float           env_noise;
    uint32_t        rng;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_drumsyn_voice_t;

static float drm_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float drm_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0xD00D3030u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static void drm_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_drumsyn_voice_t *v = (fl_drumsyn_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = 0xD00D3030u;
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void drm_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_drumsyn_voice_t *v = (fl_drumsyn_voice_t *)state;
    (void)shared;
    v->rng = (seed != 0u) ? seed : 0xD00D3030u;
    v->env_amp = 0.45f + 0.55f * drm_clamp01(ctx->velocity, 0.9f);
    v->env_pitch = 1.0f;
    v->env_noise = 1.0f;
    v->phase = 0.0f;
    v->mod_phase = 0.0f;
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void drm_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_metal[6] = { 1.0f, 1.342f, 1.618f, 2.135f, 2.681f, 3.274f };
    fl_drumsyn_voice_t *v = (fl_drumsyn_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 110.0f;
    float m0 = drm_clamp01(ctx->macro[0], 0.0f);  /* 6-model drum selector */
    float m1 = drm_clamp01(ctx->macro[1], 0.55f); /* decay / sustain tail */
    float m2 = drm_clamp01(ctx->macro[2], 0.40f); /* pitch sweep / FM depth */
    float m3 = drm_clamp01(ctx->macro[3], 0.35f); /* noise / snappy click */
    float m4 = drm_clamp01(ctx->macro[4], 0.45f); /* drive / grit */
    float m5 = drm_clamp01(ctx->macro[5], 0.70f); /* filter cutoff */
    float m6 = drm_clamp01(ctx->macro[6], 0.55f); /* pitched body sustain blend */
    float m7 = drm_clamp01(ctx->macro[7], 0.35f); /* stereo spread */

    uint32_t model = (uint32_t)(m0 * 5.0f + 0.5f) % 6u;
    float amp_coef = expf(-1.0f / ((0.18f + 1.15f * m1) * (float)sr));
    float p_coef = expf(-1.0f / ((0.018f + 0.085f * m1) * (float)sr));
    float n_coef = expf(-1.0f / ((0.025f + 0.22f * m3) * (float)sr));
    float cutoff = 320.0f + m5 * 11500.0f;
    float drive = 1.0f + 2.2f * m4;
    uint32_t i, k;
    (void)shared;

    fl_zdf_set_params(&v->filt_l, cutoff, 0.15f + 0.35f * m4, drive, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.10f * m7), 0.15f + 0.35f * m4, drive, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float env_floor = ctx->gate ? (0.35f + 0.45f * m6) : 0.0f;
        float eff_env = (v->env_amp > env_floor) ? v->env_amp : env_floor;
        float n = drm_noise(&v->rng);
        float sig_l = 0.0f;
        float sig_r = 0.0f;
        float inst_f = fc * (1.0f + (1.2f + 2.8f * m2) * v->env_pitch);

        if (model == 0u) {
            /* Bridged-T Kick */
            float body = sinf(FL_DRM_TAU * v->phase);
            sig_l = body + 0.25f * m3 * n * v->env_noise;
            sig_r = body - 0.15f * m3 * n * v->env_noise * m7;
        } else if (model == 1u) {
            /* FM Membrane Tom/Snare */
            float mod = sinf(FL_DRM_TAU * v->mod_phase) * (1.5f + 4.5f * m2);
            float body = sinf(FL_DRM_TAU * v->phase + mod);
            sig_l = body + 0.45f * m3 * n * v->env_noise;
            sig_r = body + 0.45f * m3 * n * v->env_noise * (1.0f - 0.5f * m7);
        } else if (model == 2u) {
            /* 6-osc Metallic Hat/Cymbal + subtle tuned fundamental */
            float metal = 0.0f;
            for (k = 0u; k < 6u; ++k) {
                float fk = fc * 2.0f * k_metal[k];
                if (fk > 0.44f * (float)sr) { fk = 0.44f * (float)sr; }
                v->hat_phase[k] += fk / (float)sr;
                if (v->hat_phase[k] >= 1.0f) { v->hat_phase[k] -= 1.0f; }
                metal += (v->hat_phase[k] < 0.5f ? 0.25f : -0.25f);
            }
            sig_l = metal * 0.55f + 0.35f * m3 * n + 0.35f * m6 * sinf(FL_DRM_TAU * v->phase);
            sig_r = -metal * 0.45f * m7 + metal * 0.25f + 0.35f * m3 * n + 0.35f * m6 * sinf(FL_DRM_TAU * v->phase);
        } else if (model == 3u) {
            /* Multi-burst Clap + tuned body */
            float burst = (sinf(FL_DRM_TAU * v->mod_phase * 0.12f) > 0.0f) ? 1.0f : 0.45f;
            float core = 0.42f * m6 * sinf(FL_DRM_TAU * v->phase);
            sig_l = n * (0.35f + 0.65f * v->env_noise) * burst + core;
            sig_r = -n * (0.35f + 0.65f * v->env_noise) * burst * (0.4f + 0.6f * m7) + core;
        } else if (model == 4u) {
            /* Dual-mode Clave / Rim */
            float c1 = sinf(FL_DRM_TAU * v->phase);
            float c2 = sinf(FL_DRM_TAU * v->mod_phase);
            sig_l = 0.65f * c1 + 0.35f * c2;
            sig_r = 0.65f * c1 + 0.35f * c2 * (1.0f - 0.6f * m7);
        } else {
            /* Sub Impact */
            float sub = sinf(FL_DRM_TAU * v->phase) + 0.35f * sinf(FL_DRM_TAU * v->phase * 0.5f);
            sig_l = sub * 0.85f + 0.25f * m3 * n * v->env_noise;
            sig_r = sub * 0.85f + 0.25f * m3 * n * v->env_noise * (1.0f - 0.4f * m7);
        }

        sig_l = tanhf(fl_zdf_process_sample(&v->filt_l, sig_l * eff_env) * drive) * 0.72f;
        sig_r = tanhf(fl_zdf_process_sample(&v->filt_r, sig_r * eff_env) * drive) * 0.72f;
        out_l[i] = isfinite(sig_l) ? sig_l : 0.0f;
        out_r[i] = isfinite(sig_r) ? sig_r : 0.0f;

        v->phase += (model == 4u ? fc * 2.0f : inst_f) / (float)sr;
        if (v->phase >= 1.0f) { v->phase -= 1.0f; }
        v->mod_phase += (fc * (model == 4u ? 2.75f : 1.5f)) / (float)sr;
        if (v->mod_phase >= 1.0f) { v->mod_phase -= 1.0f; }
        v->env_amp *= amp_coef;
        v->env_pitch *= p_coef;
        v->env_noise *= n_coef;
    }
}

const fl_engine_vtable_t fl_vtable_drumsyn = {
    FL_ENGINE_ABI_VERSION,
    "drum_syn",
    "DRUM-SYN",
    0u,
    sizeof(fl_drumsyn_voice_t),
    NULL,
    drm_voice_init,
    drm_note_on,
    drm_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_drumsyn_vtable(void)
{
    return &fl_vtable_drumsyn;
}
