/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 35: SPECTRA-SMS — Sinusoidal tracks + stochastic noise residual. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_SMS_TRACKS 10u
#define FL_SMS_TAU    6.28318530717958647692f

typedef struct fl_spectra_sms_voice {
    float           phase[FL_SMS_TRACKS];
    float           vib_phase;
    uint32_t        rng;
    fl_zdf_filter_t res_l;
    fl_zdf_filter_t res_r;
} fl_spectra_sms_voice_t;

static float sms_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float sms_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x53533535u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static void sms_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_spectra_sms_voice_t *v = (fl_spectra_sms_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = 0x53533535u;
    fl_zdf_init(&v->res_l, sample_rate, FL_ZDF_SVF_BP);
    fl_zdf_init(&v->res_r, sample_rate, FL_ZDF_SVF_BP);
}

static void sms_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_spectra_sms_voice_t *v = (fl_spectra_sms_voice_t *)state;
    (void)shared;
    (void)ctx;
    v->rng = (seed != 0u) ? seed : 0x53533535u;
    fl_zdf_reset(&v->res_l);
    fl_zdf_reset(&v->res_r);
}

static void sms_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_spectra_sms_voice_t *v = (fl_spectra_sms_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = sms_clamp01(ctx->macro[0], 0.45f); /* sinusoidal harmonic tilt */
    float m1 = sms_clamp01(ctx->macro[1], 0.20f); /* inharmonicity */
    float m2 = sms_clamp01(ctx->macro[2], 0.35f); /* residual noise balance */
    float m3 = sms_clamp01(ctx->macro[3], 0.50f); /* residual center freq */
    float m4 = sms_clamp01(ctx->macro[4], 0.45f); /* residual resonance Q */
    float m5 = sms_clamp01(ctx->macro[5], 0.25f); /* vibrato depth */
    float m6 = sms_clamp01(ctx->macro[6], 0.35f); /* partial decay slope */
    float m7 = sms_clamp01(ctx->macro[7], 0.50f); /* stereo spread */

    float dt[FL_SMS_TRACKS];
    float amp[FL_SMS_TRACKS];
    float norm_sq = 0.0f;
    float inv_norm;
    float max_f = 0.44f * (float)sr;
    float res_f = 220.0f + m3 * 8800.0f;
    float dt_vib = 5.0f / (float)sr;
    uint32_t k, i;
    (void)shared;

    if (res_f > max_f) { res_f = max_f; }
    fl_zdf_set_params(&v->res_l, res_f, 0.2f + 0.65f * m4, 1.0f, 0.0f);
    fl_zdf_set_params(&v->res_r, res_f * (1.0f + 0.16f * m7), 0.2f + 0.65f * m4, 1.0f, 0.0f);

    for (k = 0u; k < FL_SMS_TRACKS; ++k) {
        float kf = (float)(k + 1u);
        float fk = fc * kf * sqrtf(1.0f + 0.015f * m1 * kf * kf);
        float nyq = (fk >= max_f) ? 0.0f : (fk > 0.36f * (float)sr ? (max_f - fk) / (0.08f * (float)sr) : 1.0f);
        float slope = powf(kf, -(1.7f - 1.3f * m0));
        dt[k] = fk / (float)sr;
        amp[k] = slope * nyq * (1.0f - 0.04f * m6 * (float)k);
        if (k == 0u) { amp[k] += 0.40f; }
        norm_sq += amp[k] * amp[k];
    }
    inv_norm = (norm_sq > 1e-6f) ? (1.0f / sqrtf(norm_sq)) : 1.0f;
    for (k = 0u; k < FL_SMS_TRACKS; ++k) { amp[k] *= inv_norm; }

    for (i = 0u; i < frames; ++i) {
        float vib = 1.0f + 0.012f * m5 * sinf(FL_SMS_TAU * v->vib_phase);
        float det_l = 0.0f;
        float det_r = 0.0f;
        float nl = fl_zdf_process_sample(&v->res_l, sms_noise(&v->rng) * 0.9f);
        float nr = fl_zdf_process_sample(&v->res_r, sms_noise(&v->rng) * 0.9f);
        float sl, sr_sig;

        for (k = 0u; k < FL_SMS_TRACKS; ++k) {
            if (amp[k] > 1e-5f) {
                float s = amp[k] * sinf(FL_SMS_TAU * v->phase[k]);
                det_l += s;
                det_r += s * (((k & 1u) == 0u) ? 1.0f : (1.0f - 0.5f * m7));
            }
            v->phase[k] += dt[k] * vib;
            if (v->phase[k] >= 1.0f) { v->phase[k] -= 1.0f; }
        }
        v->vib_phase += dt_vib;
        if (v->vib_phase >= 1.0f) { v->vib_phase -= 1.0f; }

        sl = tanhf((det_l * (1.0f - 0.45f * m2) + nl * (0.65f * m2)) * 1.1f) * 0.70f;
        sr_sig = tanhf((det_r * (1.0f - 0.45f * m2) + nr * (0.65f * m2)) * 1.1f) * 0.70f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_spectra_sms = {
    FL_ENGINE_ABI_VERSION,
    "spectra_sms",
    "SPECTRA-SMS",
    0u,
    sizeof(fl_spectra_sms_voice_t),
    NULL,
    sms_voice_init,
    sms_note_on,
    sms_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_spectra_sms_vtable(void)
{
    return &fl_vtable_spectra_sms;
}
