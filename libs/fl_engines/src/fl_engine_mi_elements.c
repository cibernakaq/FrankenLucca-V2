/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 67: MI-ELEMENTS — Clean-room coupled Blow/Bow/Strike exciter
 * feeding a 12-mode stereo passive modal resonator bank (FS-invariant). */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <string.h>

#define FL_ELM_MODES 12u
#define FL_ELM_TAU   6.28318530717958647692f

typedef struct fl_elements_voice {
    float    y1[FL_ELM_MODES];
    float    y2[FL_ELM_MODES];
    float    a1[FL_ELM_MODES];
    float    a2[FL_ELM_MODES];
    float    b0[FL_ELM_MODES];
    float    bow_ph;
    float    strike_env;
    float    dc_l, dc_r, dc_xl, dc_xr;
    float    last_f0, last_geom, last_damp, last_bright;
    uint32_t rng;
    uint8_t  built;
} fl_elements_voice_t;

static float elm_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static uint32_t elm_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x454C454Du;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static void elm_cfg_modes(fl_elements_voice_t *v, float f0, float fs,
                          float geom, float damp, float bright)
{
    static const float k_string[12] = { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f };
    static const float k_bell[12]   = { 1.0f, 1.593f, 2.136f, 2.756f, 3.155f, 3.647f, 4.205f, 5.404f, 6.512f, 7.210f, 8.933f, 10.2f };
    uint32_t k;
    for (k = 0u; k < FL_ELM_MODES; ++k) {
        float ratio = k_string[k] + geom * (k_bell[k] - k_string[k]);
        float fc = f0 * ratio;
        if (fc >= 0.43f * fs || fc < 20.0f) {
            v->a1[k] = 0.0f; v->a2[k] = 0.0f; v->b0[k] = 0.0f;
        } else {
            float bw = (1.5f + (1.0f - damp) * 35.0f) * (1.0f + 0.12f * (float)k);
            float r = expf(-3.14159265f * bw / fs);
            float w = FL_ELM_TAU * fc / fs;
            if (r > 0.9994f) { r = 0.9994f; }
            v->a1[k] = 2.0f * r * cosf(w);
            v->a2[k] = -r * r;
            v->b0[k] = (1.0f - r) * powf((float)(k + 1u), -(1.2f - bright * 0.95f));
        }
    }
    v->last_f0 = f0; v->last_geom = geom; v->last_damp = damp; v->last_bright = bright;
    v->built = 1u;
}

static void elm_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_elements_voice_t));
}

static void elm_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_elements_voice_t *v = (fl_elements_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = seed ? seed : 0x454C454Du;
    v->strike_env = 1.0f;
    elm_cfg_modes(v, f0, fs, elm_c01(ctx->macro[3], 0.35f),
                  elm_c01(ctx->macro[5], 0.68f), elm_c01(ctx->macro[4], 0.6f));
}

static void elm_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_elements_voice_t *v = (fl_elements_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    float blow = elm_c01(ctx->macro[0], 0.25f);
    float bow = elm_c01(ctx->macro[1], 0.45f);
    float strike = elm_c01(ctx->macro[2], 0.65f);
    float geom = elm_c01(ctx->macro[3], 0.35f);
    float bright = elm_c01(ctx->macro[4], 0.6f);
    float damp = elm_c01(ctx->macro[5], 0.68f);
    float width = elm_c01(ctx->macro[7], 0.6f);
    float st_dec = expf(-1.0f / (fs * 0.014f));
    float dc_r = expf(-FL_ELM_TAU * 20.0f / fs);
    uint32_t i, k;
    (void)shared;

    if (!v->built || fabsf(f0 - v->last_f0) > f0 * 0.005f ||
        fabsf(geom - v->last_geom) > 0.02f || fabsf(damp - v->last_damp) > 0.02f ||
        fabsf(bright - v->last_bright) > 0.02f) {
        elm_cfg_modes(v, f0, fs, geom, damp, bright);
    }

    for (i = 0u; i < frames; ++i) {
        float nz = ((float)(elm_rng(&v->rng) >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
        float ex = (nz * blow * 0.14f) +
                   (sinf(v->bow_ph * FL_ELM_TAU) * (0.20f + 0.55f * bow)) +
                   (v->strike_env * strike * (0.65f + 0.35f * nz));
        float sl = 0.0f, sr_v = 0.0f;
        for (k = 0u; k < FL_ELM_MODES; ++k) {
            float y = v->a1[k] * v->y1[k] + v->a2[k] * v->y2[k] + v->b0[k] * ex;
            if (!isfinite(y) || fabsf(y) < 1e-20f) { y = 0.0f; }
            if (y > 4.0f) { y = 4.0f; } else if (y < -4.0f) { y = -4.0f; }
            v->y2[k] = v->y1[k];
            v->y1[k] = y;
            if ((k & 1u) == 0u) { sl += y; } else { sr_v += y; }
        }
        {
            float outl = sl * (1.0f - 0.35f * width) + sr_v * (0.35f * width);
            float outr = sr_v * (1.0f - 0.35f * width) + sl * (0.35f * width);
            float dl = outl - v->dc_xl + dc_r * v->dc_l;
            float dr = outr - v->dc_xr + dc_r * v->dc_r;
            v->dc_xl = outl; v->dc_l = dl;
            v->dc_xr = outr; v->dc_r = dr;
            out_l[i] = tanhf(dl * 1.1f);
            out_r[i] = tanhf(dr * 1.1f);
        }
        v->bow_ph += flm_clampf(f0 / fs, 0.0001f, 0.42f);
        if (v->bow_ph >= 1.0f) { v->bow_ph -= 1.0f; }
        v->strike_env *= st_dec;
    }
}

const fl_engine_vtable_t fl_vtable_mi_elements = {
    FL_ENGINE_ABI_VERSION, "mi_elements", "MI-ELEMENTS",
    0u, sizeof(fl_elements_voice_t),
    NULL, elm_voice_init, elm_note_on, elm_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_mi_elements_vtable(void) { return &fl_vtable_mi_elements; }
