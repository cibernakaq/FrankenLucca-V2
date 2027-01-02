/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 46: VOSIM-FOF — Kaegi VOSIM & Rodet FOF time-domain formant synth. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_VF_TAU 6.28318530717958647692f
#define FL_VF_PI  3.14159265358979323846f

typedef struct fl_vosim_fof_voice {
    float pitch_ph;
    float t_since_trig;
} fl_vosim_fof_voice_t;

static float vf_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float vf_eval_formant(float t, float fc, float damp, float fof_mix, float n_pulses)
{
    float cyc = t * fc;
    float k = floorf(cyc);
    float s, vosim, skirt, fof;

    if (k < 0.0f || k >= n_pulses + 4.0f) {
        return 0.0f;
    }
    s = sinf(FL_VF_PI * cyc);
    vosim = (s * s) * powf(damp, k);
    skirt = (t < 0.0012f) ? (0.5f * (1.0f - cosf(FL_VF_PI * (t / 0.0012f)))) : 1.0f;
    fof = skirt * expf(-t * (65.0f + 220.0f * (1.0f - damp))) * cosf(FL_VF_TAU * fc * t);
    return vosim * (1.0f - fof_mix) + fof * fof_mix;
}

static void vf_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_vosim_fof_voice_t *v = (fl_vosim_fof_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void vf_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_vosim_fof_voice_t *v = (fl_vosim_fof_voice_t *)state;
    (void)shared;
    (void)ctx;
    (void)seed;
    v->pitch_ph = 0.0f;
    v->t_since_trig = 0.0f;
}

static void vf_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_vosim_fof_voice_t *v = (fl_vosim_fof_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * vf_clamp01(ctx->velocity, 0.85f);
    float m0 = vf_clamp01(ctx->macro[0], 0.35f); /* VOSIM -> FOF crossfade */
    float m1 = vf_clamp01(ctx->macro[1], 0.35f); /* F1 center */
    float m2 = vf_clamp01(ctx->macro[2], 0.45f); /* F2 center */
    float m3 = vf_clamp01(ctx->macro[3], 0.45f); /* damping / bandwidth */
    float m4 = vf_clamp01(ctx->macro[4], 0.40f); /* pulse burst count N */
    float m5 = vf_clamp01(ctx->macro[5], 0.55f); /* F2 balance */
    float m6 = vf_clamp01(ctx->macro[6], 0.25f); /* pitch tracking ratio */
    float m7 = vf_clamp01(ctx->macro[7], 0.55f); /* stereo F1/F2 spread */

    float max_hz = (float)sr * 0.42f;
    float track = (1.0f - m6) + m6 * (fc / 220.0f);
    float f1 = (420.0f + 980.0f * m1) * track;
    float f2 = (1150.0f + 2250.0f * m2) * track;
    float damp = 0.42f + 0.50f * m3;
    float n_pulses = 2.0f + 8.0f * m4;
    float inc = fc * inv_sr;
    uint32_t i;
    (void)shared;

    if (f1 < 180.0f) { f1 = 180.0f; }
    if (f1 > max_hz) { f1 = max_hz; }
    if (f2 < 400.0f) { f2 = 400.0f; }
    if (f2 > max_hz) { f2 = max_hz; }

    for (i = 0u; i < frames; ++i) {
        float y1, y2, sl, sr_sig;
        v->pitch_ph += inc;
        if (v->pitch_ph >= 1.0f) {
            v->pitch_ph -= floorf(v->pitch_ph);
            v->t_since_trig = 0.0f;
        }
        y1 = vf_eval_formant(v->t_since_trig, f1, damp, m0, n_pulses);
        y2 = vf_eval_formant(v->t_since_trig, f2, damp * 0.92f, m0, n_pulses) * (0.35f + 0.55f * m5);
        v->t_since_trig += inv_sr;

        sl = tanhf((y1 + y2 * (1.0f - 0.55f * m7)) * vel * 1.15f) * 0.72f;
        sr_sig = tanhf((y1 * (1.0f - 0.45f * m7) + y2) * vel * 1.15f) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_vosim_fof = {
    FL_ENGINE_ABI_VERSION,
    "vosim_fof",
    "VOSIM-FOF",
    0u,
    sizeof(fl_vosim_fof_voice_t),
    NULL,
    vf_voice_init,
    vf_note_on,
    vf_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_vosim_fof_vtable(void)
{
    return &fl_vtable_vosim_fof;
}
