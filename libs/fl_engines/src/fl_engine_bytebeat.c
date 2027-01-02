/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 38: BYTEBEAT — Anti-aliased pitch-tracked bitwise expressions. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

typedef struct fl_bytebeat_voice {
    double          t_acc;
    float           dc_x1, dc_y1;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_bytebeat_voice_t;

static float bb_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static uint32_t bb_eval(uint32_t formula, uint32_t t, uint32_t p1, uint32_t p2)
{
    switch (formula & 7u) {
    case 0u: return (t * ((t >> (5u + (p1 & 3u))) | (t >> (8u - (p2 & 3u))))) >> 2u;
    case 1u: return t * (42u + p1) & (t >> (4u + (p2 & 3u)));
    case 2u: return (t >> 1u) ^ (t >> (3u + (p1 & 3u))) ^ (t * (1u + (p2 & 3u)));
    case 3u: return ((t * (t >> (4u + (p1 & 3u)))) | (t >> (2u + (p2 & 3u))));
    case 4u: return (t * (5u + p1) & (t >> 3u)) | (t * (3u + p2) & (t >> 5u));
    case 5u: return (t ^ (t >> (2u + (p1 & 3u)))) * (1u + (p2 & 7u));
    case 6u: return (t * (1u + (p1 & 7u))) & ((t >> 2u) + (t >> (4u + (p2 & 3u))));
    default: return (t | (t >> (3u + (p1 & 3u)))) ^ (t * (2u + (p2 & 5u)));
    }
}

static void bb_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_bytebeat_voice_t *v = (fl_bytebeat_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void bb_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_bytebeat_voice_t *v = (fl_bytebeat_voice_t *)state;
    (void)shared;
    (void)ctx;
    v->t_acc = (double)(seed & 255u);
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void bb_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_bytebeat_voice_t *v = (fl_bytebeat_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 110.0f;
    float m0 = bb_clamp01(ctx->macro[0], 0.0f);  /* formula selector (0..7) */
    float m1 = bb_clamp01(ctx->macro[1], 0.35f); /* shift param A */
    float m2 = bb_clamp01(ctx->macro[2], 0.35f); /* shift param B */
    float m3 = bb_clamp01(ctx->macro[3], 0.30f); /* clock octave */
    float m4 = bb_clamp01(ctx->macro[4], 0.55f); /* AA filter cutoff */
    float m5 = bb_clamp01(ctx->macro[5], 0.25f); /* AA filter resonance */
    float m6 = bb_clamp01(ctx->macro[6], 0.45f); /* tonal core anchor blend */
    float m7 = bb_clamp01(ctx->macro[7], 0.45f); /* stereo bit offset */

    uint32_t formula = (uint32_t)(m0 * 7.0f + 0.5f) & 7u;
    uint32_t p1 = (uint32_t)(m1 * 7.0f + 0.5f);
    uint32_t p2 = (uint32_t)(m2 * 7.0f + 0.5f);
    float oct_mul = (m3 > 0.66f) ? 64.0f : (m3 > 0.33f ? 32.0f : 16.0f);
    double dt_os = ((double)fc * (double)oct_mul) / (sr * 4.0);
    float cutoff = 280.0f + m4 * 6200.0f;
    uint32_t max_cut = (uint32_t)(0.36f * (float)sr);
    uint32_t i, s;
    (void)shared;

    if (cutoff > (float)max_cut) { cutoff = (float)max_cut; }
    fl_zdf_set_params(&v->filt_l, cutoff, m5 * 0.78f, 1.0f, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.12f * m7), m5 * 0.78f, 1.0f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float acc_l = 0.0f;
        float acc_r = 0.0f;
        float anchor;
        float dc, sl, sr_sig;

        /* 4x boxcar oversampling suppresses harsh foldover */
        for (s = 0u; s < 4u; ++s) {
            uint32_t ti = (uint32_t)v->t_acc;
            uint32_t vl = bb_eval(formula, ti, p1, p2) & 255u;
            uint32_t vr = bb_eval(formula, ti + (uint32_t)(m7 * 6.0f), p1, p2) & 255u;
            acc_l += ((float)vl / 127.5f) - 1.0f;
            acc_r += ((float)vr / 127.5f) - 1.0f;
            v->t_acc += dt_os;
        }
        acc_l *= 0.25f;
        acc_r *= 0.25f;

        anchor = sinf(6.2831853f * (float)fmod(v->t_acc / (double)oct_mul, 1.0)) * (0.28f + 0.42f * m6);
        sl = acc_l * (0.65f - 0.25f * m6) + anchor;
        sr_sig = acc_r * (0.65f - 0.25f * m6) + anchor;

        dc = sl - v->dc_x1 + 0.995f * v->dc_y1;
        v->dc_x1 = sl;
        v->dc_y1 = dc;

        sl = tanhf(fl_zdf_process_sample(&v->filt_l, dc) * 1.0f) * 0.68f;
        sr_sig = tanhf(fl_zdf_process_sample(&v->filt_r, sr_sig) * 1.0f) * 0.68f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_bytebeat = {
    FL_ENGINE_ABI_VERSION,
    "bytebeat",
    "BYTEBEAT",
    0u,
    sizeof(fl_bytebeat_voice_t),
    NULL,
    bb_voice_init,
    bb_note_on,
    bb_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_bytebeat_vtable(void)
{
    return &fl_vtable_bytebeat;
}
