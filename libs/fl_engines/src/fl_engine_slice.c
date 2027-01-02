/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 70: SLICE — Clean-room 16-slice transient beat/loop slicer inspired by
 * Bello et al. (IEEE TASLP 2005) spectral-flux/HFC onset partitioning. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_deep_parity.h"

#include <math.h>
#include <string.h>

#define FL_SLICE_TAU   6.28318530717958647692f
#define FL_SLICE_COUNT 16u

typedef struct fl_slice_voice {
    float    ph;
    float    env_ph;
    float    bp_z1;
    float    bp_z2;
    uint32_t slice_idx;
    uint32_t rng;
} fl_slice_voice_t;

static float slc_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static uint32_t slc_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x511CE001u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static void slc_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_slice_voice_t));
}

static void slc_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_slice_voice_t *v = (fl_slice_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = seed ? seed : 0x511CE001u;
    v->slice_idx = (uint32_t)((int)(ctx ? ctx->note : 60u) % (int)FL_SLICE_COUNT);
}

static void slc_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_slice_voice_t *v = (fl_slice_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 130.81f;
    float offset = slc_c01(ctx->macro[0], 0.0f);
    float speed = 0.5f + slc_c01(ctx->macro[1], 0.5f) * 1.5f;
    float decay = 0.04f + slc_c01(ctx->macro[2], 0.45f) * 0.45f;
    float punch = slc_c01(ctx->macro[3], 0.6f);
    float grit = slc_c01(ctx->macro[4], 0.2f);
    float rev = slc_c01(ctx->macro[5], 0.0f);
    float repeat_rate = 1.0f + floorf(slc_c01(ctx->macro[6], 0.0f) * 3.99f);
    float width = slc_c01(ctx->macro[7], 0.5f);
    const fl_slice_pro_cfg_t *sp = (ctx->deep_parity != NULL) ? &ctx->deep_parity->slice : NULL;
    uint32_t active_n = (sp != NULL && sp->active_slices >= 1u && sp->active_slices <= FL_SLICE_COUNT)
        ? (uint32_t)sp->active_slices : FL_SLICE_COUNT;
    float env_inc = ((sp != NULL && sp->time_lock) ? repeat_rate : (speed * repeat_rate)) / (decay * fs);
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        uint32_t eff_slc = (v->slice_idx + (uint32_t)(offset * (float)(active_n - 1u) + 0.5f)) % active_n;
        uint32_t role = eff_slc & 3u; /* 0:kick/sub, 1:hat/flux, 2:snare/body, 3:chord/chop */
        float slc_gain = 1.0f;
        float slc_pitch_mul = 1.0f;
        int slc_rev = (rev > 0.5f);
        float u, win, env, nz, s, side = 0.0f, freq;
        if (sp != NULL) {
            const fl_slice_item_t *it = &sp->slices[eff_slc & 15u];
            slc_gain = (float)it->gain_q7 * (1.0f / 110.0f);
            if (it->pitch_st != 0) {
                slc_pitch_mul = powf(2.0f, (float)it->pitch_st * (1.0f / 12.0f));
            }
            if (it->reverse) { slc_rev = !slc_rev; }
        }
        u = slc_rev ? (1.0f - v->env_ph) : v->env_ph;
        win = sinf(u * 3.14159265f);
        env = expf(-u * (3.2f - punch * 1.5f)) * (0.25f + 0.75f * win) * slc_gain;
        nz = ((float)(slc_rng(&v->rng) >> 8u) * (1.0f / 8388608.0f)) - 1.0f;

        if (role == 0u) {
            freq = f0 * slc_pitch_mul * (0.5f + 2.5f * expf(-u * 14.0f));
            s = sinf(v->ph * FL_SLICE_TAU) * env * 1.1f;
        } else if (role == 1u) {
            freq = f0 * slc_pitch_mul * 4.0f;
            v->bp_z1 = 0.65f * v->bp_z1 + 0.35f * nz;
            s = (nz - v->bp_z1) * env * 0.85f;
            side = (nz * 0.3f) * env * width;
        } else if (role == 2u) {
            freq = f0 * slc_pitch_mul * (1.5f + 1.2f * expf(-u * 10.0f));
            s = (0.6f * sinf(v->ph * FL_SLICE_TAU) + 0.65f * nz) * env;
            side = nz * 0.2f * env * width;
        } else {
            freq = f0 * slc_pitch_mul * (1.0f + 0.25f * (float)(eff_slc & 7u));
            s = (0.5f * sinf(v->ph * FL_SLICE_TAU) + 0.35f * sinf(v->ph * FL_SLICE_TAU * 1.5f) +
                 0.2f * sinf(v->ph * FL_SLICE_TAU * 2.0f)) * env;
            side = 0.25f * sinf(v->ph * FL_SLICE_TAU * 1.5f) * env * width;
        }

        if (grit > 0.01f) {
            s = tanhf(s * (1.0f + grit * 4.0f));
        }
        out_l[i] = tanhf((s + side) * 0.8f);
        out_r[i] = tanhf((s - side) * 0.8f);

        v->ph += (freq / fs);
        if (v->ph >= 1.0f) { v->ph -= floorf(v->ph); }
        v->env_ph += env_inc;
        if (v->env_ph >= 1.0f) {
            v->env_ph -= floorf(v->env_ph);
            v->slice_idx = (v->slice_idx + 1u) % active_n;
        }
    }
}

const fl_engine_vtable_t fl_vtable_slice = {
    FL_ENGINE_ABI_VERSION, "slice", "SLICE BeatChop",
    0u, sizeof(fl_slice_voice_t),
    NULL, slc_voice_init, slc_note_on, slc_render
};
