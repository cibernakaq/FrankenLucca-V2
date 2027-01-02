/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 51: VECTOR-4P — 4-corner bilinear X/Y vector synthesizer. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_V4P_TAU 6.28318530717958647692f

typedef struct fl_vector4p_voice {
    float ph_a;
    float ph_b;
    float ph_c;
    float ph_cm;
    float ph_d;
    float orb_ph;
    float lp_l, lp_r;
} fl_vector4p_voice_t;

static float v4p_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float v4p_blep(float t, float dt)
{
    if (dt <= 0.0f) { return 0.0f; }
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static void v4p_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_vector4p_voice_t *v = (fl_vector4p_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void v4p_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_vector4p_voice_t *v = (fl_vector4p_voice_t *)state;
    (void)shared;
    (void)ctx;
    (void)seed;
    memset(v, 0, sizeof(*v));
}

static void v4p_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_vector4p_voice_t *v = (fl_vector4p_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * v4p_clamp01(ctx->velocity, 0.85f);
    float m0 = v4p_clamp01(ctx->macro[0], 0.45f); /* Vector X */
    float m1 = v4p_clamp01(ctx->macro[1], 0.62f); /* Vector Y */
    float m2 = v4p_clamp01(ctx->macro[2], 0.32f); /* Orbit Hz */
    float m3 = v4p_clamp01(ctx->macro[3], 0.45f); /* Orbit Depth */
    float m4 = v4p_clamp01(ctx->macro[4], 0.28f); /* Detune */
    float m5 = v4p_clamp01(ctx->macro[5], 0.68f); /* Cutoff */
    float m6 = v4p_clamp01(ctx->macro[6], 0.40f); /* FM Bright */
    float m7 = v4p_clamp01(ctx->macro[7], 0.70f); /* Stereo width */

    float dt = (float)(fc / sr);
    float dt_b = dt * (1.0f + 0.004f * m4);
    float dt_c = dt * 2.0f;
    float dt_cm = dt * 5.0f;
    float dt_d = dt * (1.0f - 0.005f * m4);
    float orb_inc = (float)((0.15f + 3.8f * m2) / sr);
    float lp_hz = 220.0f * powf(80.0f, m5);
    float lp_c;
    uint32_t i;
    (void)shared;

    if (lp_hz > (float)(sr * 0.44)) { lp_hz = (float)(sr * 0.44); }
    lp_c = 1.0f - expf(-FL_V4P_TAU * lp_hz / (float)sr);

    for (i = 0u; i < frames; ++i) {
        float ox = sinf(FL_V4P_TAU * v->orb_ph) * (0.45f * m3);
        float oy = cosf(FL_V4P_TAU * v->orb_ph * 1.5f) * (0.45f * m3);
        float u_l = v4p_clamp01(m0 + ox, 0.5f);
        float v_l = v4p_clamp01(m1 + oy, 0.5f);
        float u_r = v4p_clamp01(m0 - ox * m7 + ox * (1.0f - m7), 0.5f);
        float v_r = v4p_clamp01(m1 + oy * (1.0f - 0.45f * m7), 0.5f);

        /* Corner A: Warm harmonic sine/tri stack */
        float c_a = 0.72f * sinf(FL_V4P_TAU * v->ph_a) +
                    0.28f * sinf(FL_V4P_TAU * v->ph_a * 2.0f);
        /* Corner B: Band-limited odd-harmonic square */
        float sq_p2 = v->ph_b - 0.5f;
        if (sq_p2 < 0.0f) { sq_p2 += 1.0f; }
        float c_b = (v->ph_b < 0.5f ? 0.8f : -0.8f) + v4p_blep(v->ph_b, dt_b) - v4p_blep(sq_p2, dt_b);
        /* Corner C: Glassy FM bell pair */
        float c_c = sinf(FL_V4P_TAU * v->ph_c + sinf(FL_V4P_TAU * v->ph_cm) * (1.2f + 2.4f * m6));
        /* Corner D: Bright PolyBLEP sawtooth */
        float c_d = (2.0f * v->ph_d - 1.0f) - v4p_blep(v->ph_d, dt_d);

        float ml = (1.0f - u_l) * (1.0f - v_l) * c_a + u_l * (1.0f - v_l) * c_b +
                   (1.0f - u_l) * v_l * c_c + u_l * v_l * c_d;
        float mr = (1.0f - u_r) * (1.0f - v_r) * c_a + u_r * (1.0f - v_r) * c_b +
                   (1.0f - u_r) * v_r * c_c + u_r * v_r * c_d;

        v->lp_l += (ml - v->lp_l) * lp_c;
        v->lp_r += (mr - v->lp_r) * lp_c;
        {
            float sl = tanhf(v->lp_l * vel * 1.15f) * 0.70f;
            float sr_out = tanhf(v->lp_r * vel * 1.15f) * 0.70f;
            out_l[i] = isfinite(sl) ? sl : 0.0f;
            out_r[i] = isfinite(sr_out) ? sr_out : 0.0f;
        }

        v->ph_a += dt;    if (v->ph_a >= 1.0f) { v->ph_a -= floorf(v->ph_a); }
        v->ph_b += dt_b;  if (v->ph_b >= 1.0f) { v->ph_b -= floorf(v->ph_b); }
        v->ph_c += dt_c;  if (v->ph_c >= 1.0f) { v->ph_c -= floorf(v->ph_c); }
        v->ph_cm += dt_cm;if (v->ph_cm >= 1.0f) { v->ph_cm -= floorf(v->ph_cm); }
        v->ph_d += dt_d;  if (v->ph_d >= 1.0f) { v->ph_d -= floorf(v->ph_d); }
        v->orb_ph += orb_inc; if (v->orb_ph >= 1.0f) { v->orb_ph -= floorf(v->orb_ph); }
    }
}

const fl_engine_vtable_t fl_vtable_vector4p = {
    FL_ENGINE_ABI_VERSION,
    "vector4p",
    "VECTOR-4P",
    0u,
    sizeof(fl_vector4p_voice_t),
    NULL,
    v4p_voice_init,
    v4p_note_on,
    v4p_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_vector4p_vtable(void)
{
    return &fl_vtable_vector4p;
}
