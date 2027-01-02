/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 72: USER-DSP — First-class registry slot for sandboxed WASM3 UserDSP
 * chips (clean harmonic carrier fallback when no custom .wasm is loaded). */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_UDSP_TAU 6.28318530717958647692f

typedef struct fl_userdsp_voice {
    float ph;
    float ph_sub;
    float ph_mod;
} fl_userdsp_voice_t;

static float ud_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static void ud_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_userdsp_voice_t));
}

static void ud_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    (void)shared; (void)ctx; (void)seed;
    memset(state, 0, sizeof(fl_userdsp_voice_t));
}

static void ud_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_userdsp_voice_t *v = (fl_userdsp_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    float p0 = ud_c01(ctx->macro[0], 0.5f);
    float p1 = ud_c01(ctx->macro[1], 0.35f);
    float p2 = ud_c01(ctx->macro[2], 0.2f);
    float p3 = ud_c01(ctx->macro[3], 0.4f);
    float ratio = 1.0f + floorf(ud_c01(ctx->macro[4], 0.25f) * 3.99f);
    float fold = 1.0f + ud_c01(ctx->macro[5], 0.1f) * 3.5f;
    float width = ud_c01(ctx->macro[7], 0.5f);
    float dt = f0 / fs;
    uint32_t i;
    (void)shared;

    if (dt > 0.42f) { dt = 0.42f; }
    for (i = 0u; i < frames; ++i) {
        float mod = sinf(v->ph_mod * FL_UDSP_TAU) * (p1 * 2.2f);
        float car = sinf(v->ph * FL_UDSP_TAU + mod);
        float sub = sinf(v->ph_sub * FL_UDSP_TAU) * p2;
        float h = (2.0f * v->ph - 1.0f) * p3 * 0.4f;
        float s = sinf(fold * (car * (0.5f + 0.5f * p0) + sub + h));
        float side = 0.22f * sinf(v->ph_mod * FL_UDSP_TAU) * width;
        out_l[i] = tanhf((s + side) * 0.78f);
        out_r[i] = tanhf((s - side) * 0.78f);
        v->ph += dt; if (v->ph >= 1.0f) { v->ph -= floorf(v->ph); }
        v->ph_sub += dt * 0.5f; if (v->ph_sub >= 1.0f) { v->ph_sub -= floorf(v->ph_sub); }
        v->ph_mod += dt * ratio; if (v->ph_mod >= 1.0f) { v->ph_mod -= floorf(v->ph_mod); }
    }
}

const fl_engine_vtable_t fl_vtable_userdsp = {
    FL_ENGINE_ABI_VERSION, "user_dsp", "USER-DSP WASM",
    0u, sizeof(fl_userdsp_voice_t),
    NULL, ud_voice_init, ud_note_on, ud_render,
    NULL
};
