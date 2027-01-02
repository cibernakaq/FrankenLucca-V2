/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 71: MI-BEADS — Clean-room polyphonic granular texture oscillator
 * inspired by Roads (2001) Microsound with attenurandomizer, stereo grain
 * cloud, pitch scatter & soft-saturated tape/scorched feedback. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_BEADS_TAU    6.28318530717958647692f
#define FL_BEADS_GRAINS 4u

typedef struct fl_bead_grain {
    float ph;
    float env_ph;
    float ratio;
    float pitch_slope; /* per-grain pitch trajectory (semitones over grain life) */
    float env_skew;    /* 0.15 = percussive, 0.5 = Hann, 0.85 = reverse swell */
    float lp_g;        /* per-grain 1-pole TPT brightness coeff */
    float lp_z;        /* per-grain 1-pole filter state */
    float pan;
} fl_bead_grain_t;

typedef struct fl_beads_voice {
    fl_bead_grain_t g[FL_BEADS_GRAINS];
    float           fb_l;
    float           fb_r;
    uint32_t        rng;
} fl_beads_voice_t;

static float bd_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static uint32_t bd_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xBEA05001u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static float bd_rand_uni(uint32_t *s)
{
    return (float)(bd_rng(s) >> 8u) * (1.0f / 16777216.0f);
}

static void bd_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_beads_voice_t));
}

static void bd_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_beads_voice_t *v = (fl_beads_voice_t *)state;
    uint32_t k;
    (void)shared; (void)ctx;
    memset(v, 0, sizeof(*v));
    v->rng = seed ? seed : 0xBEA05001u;
    for (k = 0u; k < FL_BEADS_GRAINS; ++k) {
        v->g[k].env_ph = (float)k / (float)FL_BEADS_GRAINS;
        v->g[k].ratio = 1.0f;
        v->g[k].pitch_slope = 0.0f;
        v->g[k].env_skew = 0.5f;
        v->g[k].lp_g = 0.45f;
        v->g[k].lp_z = 0.0f;
        v->g[k].pan = ((k & 1u) ? 0.7f : 0.3f);
    }
}

static void bd_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_beads_voice_t *v = (fl_beads_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    float density = 0.5f + bd_c01(ctx->macro[0], 0.5f) * 3.5f;
    float grain_ms = 22.0f + bd_c01(ctx->macro[1], 0.45f) * 180.0f;
    float texture = bd_c01(ctx->macro[2], 0.55f);
    float pitch_rnd = bd_c01(ctx->macro[3], 0.25f);
    float feedback = bd_c01(ctx->macro[4], 0.3f) * 0.78f;
    float color = bd_c01(ctx->macro[5], 0.5f);
    float seed_lock = bd_c01(ctx->macro[6], 0.0f);
    float width = bd_c01(ctx->macro[7], 0.7f);
    float env_inc = density / (grain_ms * 0.001f * fs);
    uint32_t i, k;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float sum_l = 0.0f, sum_r = 0.0f;
        for (k = 0u; k < FL_BEADS_GRAINS; ++k) {
            fl_bead_grain_t *gr = &v->g[k];
            float sk = (gr->env_skew < 0.12f) ? 0.12f : ((gr->env_skew > 0.88f) ? 0.88f : gr->env_skew);
            float wp = (gr->env_ph < sk) ? (gr->env_ph / sk) : ((1.0f - gr->env_ph) / (1.0f - sk));
            float win = 0.5f * (1.0f - cosf(wp * 3.14159265358979f));
            float raw = sinf(gr->ph * FL_BEADS_TAU + (0.4f + texture * 2.4f) * sinf(gr->ph * FL_BEADS_TAU * (1.0f + color * 2.0f)));
            float sig_in = raw + feedback * ((k & 1u) ? v->fb_r : v->fb_l);
            float sig;
            float pan_l = 1.0f - width * gr->pan;
            float pan_r = 1.0f - width * (1.0f - gr->pan);
            float g_ratio = gr->ratio * powf(2.0f, (gr->pitch_slope * gr->env_ph) / 12.0f);
            float dt = (f0 * g_ratio) / fs;
            if (dt > 0.42f) { dt = 0.42f; }

            /* Independent per-grain 1-pole lowpass */
            gr->lp_z += gr->lp_g * (sig_in - gr->lp_z);
            sig = gr->lp_z * win;

            sum_l += sig * pan_l;
            sum_r += sig * pan_r;
            gr->ph += dt;
            if (gr->ph >= 1.0f) { gr->ph -= floorf(gr->ph); }
            gr->env_ph += env_inc;
            if (gr->env_ph >= 1.0f) {
                gr->env_ph -= floorf(gr->env_ph);
                if (seed_lock < 0.8f) {
                    float off = (bd_rand_uni(&v->rng) - 0.5f) * 24.0f * pitch_rnd;
                    gr->ratio = powf(2.0f, off / 12.0f);
                    gr->pitch_slope = (bd_rand_uni(&v->rng) - 0.5f) * 6.0f * pitch_rnd;
                    gr->env_skew = 0.18f + 0.64f * bd_rand_uni(&v->rng);
                    gr->lp_g = bd_c01(0.18f + 0.72f * (color + (bd_rand_uni(&v->rng) - 0.5f) * 0.4f), 0.5f);
                    gr->pan = bd_rand_uni(&v->rng);
                }
            }
        }
        v->fb_l = tanhf(sum_l * 0.42f);
        v->fb_r = tanhf(sum_r * 0.42f);
        out_l[i] = v->fb_l;
        out_r[i] = v->fb_r;
    }
}

const fl_engine_vtable_t fl_vtable_mi_beads = {
    FL_ENGINE_ABI_VERSION, "mi_beads", "MI-BEADS Cloud",
    0u, sizeof(fl_beads_voice_t),
    NULL, bd_voice_init, bd_note_on, bd_render,
    NULL
};
