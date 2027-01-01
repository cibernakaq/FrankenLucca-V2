/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 69: WSEQ — Clean-room 8-step Wave Sequencer with equal-power
 * cosine/sine crossfade, per-step harmonic shape, pitch offset & stereo spread. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_WSEQ_TAU   6.28318530717958647692f
#define FL_WSEQ_PI_2  1.57079632679489661923f
#define FL_WSEQ_STEPS 8u

typedef struct fl_wseq_voice {
    float ph_a;
    float ph_b;
    float step_pos;
    float dc_x;
    float dc_y;
    uint32_t cur_step;
} fl_wseq_voice_t;

static float wseq_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static float wseq_wave(uint32_t idx, float ph, float timbre)
{
    float p = ph - floorf(ph);
    float t = wseq_c01(timbre, 0.5f);
    switch (idx & 7u) {
    case 0u: return sinf(FL_WSEQ_TAU * p);
    case 1u: return 2.0f * p - 1.0f;
    case 2u: return (p < 0.2f + 0.6f * t) ? 0.85f : -0.85f;
    case 3u: return 1.0f - 4.0f * fabsf(p - 0.5f);
    case 4u: return 0.6f * sinf(FL_WSEQ_TAU * p) + 0.35f * sinf(2.0f * FL_WSEQ_TAU * p) + 0.2f * sinf(3.0f * FL_WSEQ_TAU * p);
    case 5u: return sinf(FL_WSEQ_TAU * p + (1.0f + t * 2.4f) * sinf(3.0f * FL_WSEQ_TAU * p));
    case 6u: return sinf(FL_WSEQ_TAU * p) * (0.5f + 0.5f * cosf((2.0f + floorf(t * 5.0f)) * FL_WSEQ_TAU * p));
    default: return tanhf((1.5f + t * 4.0f) * sinf(FL_WSEQ_TAU * p));
    }
}

static const float k_wseq_semi_major[FL_WSEQ_STEPS] = { 0.0f, 7.0f, 12.0f, 4.0f, 0.0f, 5.0f, 7.0f, 12.0f };
static const float k_wseq_semi_minor[FL_WSEQ_STEPS] = { 0.0f, 3.0f, 7.0f, 10.0f, 12.0f, 7.0f, 3.0f, -5.0f };

static void wseq_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_wseq_voice_t));
}

static void wseq_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_wseq_voice_t *v = (fl_wseq_voice_t *)state;
    (void)shared; (void)ctx; (void)seed;
    memset(v, 0, sizeof(*v));
}

static void wseq_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                        float *out_l, float *out_r, uint32_t frames)
{
    fl_wseq_voice_t *v = (fl_wseq_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    float rate_hz = 0.35f + wseq_c01(ctx->macro[0], 0.35f) * 11.65f;
    float xfade = wseq_c01(ctx->macro[1], 0.65f);
    float wave_base = wseq_c01(ctx->macro[2], 0.1f) * 7.99f;
    float timbre = wseq_c01(ctx->macro[3], 0.5f);
    float pitch_amt = wseq_c01(ctx->macro[4], 0.4f);
    uint32_t scale_sel = (wseq_c01(ctx->macro[5], 0.5f) > 0.5f) ? 1u : 0u;
    uint32_t n_steps = 2u + (uint32_t)(wseq_c01(ctx->macro[6], 0.85f) * 6.99f);
    float width = wseq_c01(ctx->macro[7], 0.5f);
    float step_inc = rate_hz / fs;
    float dc_r = expf(-FL_WSEQ_TAU * 20.0f / fs);
    uint32_t i;
    (void)shared;

    if (n_steps > FL_WSEQ_STEPS) { n_steps = FL_WSEQ_STEPS; }
    for (i = 0u; i < frames; ++i) {
        uint32_t s_a = v->cur_step % n_steps;
        uint32_t s_b = (s_a + 1u) % n_steps;
        float semi_a = (scale_sel ? k_wseq_semi_minor[s_a] : k_wseq_semi_major[s_a]) * pitch_amt;
        float semi_b = (scale_sel ? k_wseq_semi_minor[s_b] : k_wseq_semi_major[s_b]) * pitch_amt;
        float fa = f0 * powf(2.0f, semi_a / 12.0f);
        float fb = f0 * powf(2.0f, semi_b / 12.0f);
        float dta = fa / fs;
        float dtb = fb / fs;
        float pos = v->step_pos;
        float fade_start = 1.0f - (0.05f + 0.90f * xfade);
        float u = (pos > fade_start) ? ((pos - fade_start) / (1.0f - fade_start)) : 0.0f;
        float ga, gb, wa, wb, s, side, yl, yr;

        if (u < 0.0f) { u = 0.0f; }
        if (u > 1.0f) { u = 1.0f; }
        ga = cosf(u * FL_WSEQ_PI_2);
        gb = sinf(u * FL_WSEQ_PI_2);
        if (dta > 0.44f) { dta = 0.44f; }
        if (dtb > 0.44f) { dtb = 0.44f; }
        wa = wseq_wave((uint32_t)wave_base + s_a, v->ph_a, timbre);
        wb = wseq_wave((uint32_t)wave_base + s_b, v->ph_b, timbre);
        s = ga * wa + gb * wb;
        side = (gb * wb - ga * wa) * 0.45f * width;

        v->dc_y = s - v->dc_x + dc_r * v->dc_y;
        v->dc_x = s;
        if (!isfinite(v->dc_y)) { v->dc_y = 0.0f; }

        yl = tanhf(0.75f * (v->dc_y + side));
        yr = tanhf(0.75f * (v->dc_y - side));
        out_l[i] = yl * 0.85f;
        out_r[i] = yr * 0.85f;

        v->ph_a += dta; if (v->ph_a >= 1.0f) { v->ph_a -= floorf(v->ph_a); }
        v->ph_b += dtb; if (v->ph_b >= 1.0f) { v->ph_b -= floorf(v->ph_b); }
        v->step_pos += step_inc;
        if (v->step_pos >= 1.0f) {
            v->step_pos -= floorf(v->step_pos);
            v->cur_step = (v->cur_step + 1u) % n_steps;
        }
    }
}

const fl_engine_vtable_t fl_vtable_wseq = {
    FL_ENGINE_ABI_VERSION, "wseq", "WSEQ WaveSeq",
    0u, sizeof(fl_wseq_voice_t),
    NULL, wseq_voice_init, wseq_note_on, wseq_render
};
