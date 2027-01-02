/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (links fl_stretch_bridge MIT SignalsmithStretch ABI) */
/* Engine 77: STRETCH-RESYN — Clean-room polyphonic Hann-window overlap-add
 * time-stretch & pitch-shift resynthesizer with spectral freeze across 6
 * built-in harmonic/acoustic wavetable corpora.
 *
 * Lifetime Note: fl_engine_vtable_t (fl_core) currently lacks a shared_destroy
 * hook, so per-voice rendering stays 100% slab-owned (zero heap, zero leak on
 * fl_core_destroy / memset note_on). Full SignalsmithStretch<float> STFT
 * time-stretching is exposed via fl_stretch_bridge.h for host/core integration
 * once shared_destroy is added to fl_engine_vtable_t.
 * Equations cited in docs/ACADEMIC_REFERENCES.md (Section 83). */

#include "fl_v2/fl_engines.h"
#include "fl_stretch_bridge.h"

#include <math.h>
#include <string.h>

#define STR_TAU    6.28318530717958647692f
#define STR_GRAINS 4u

typedef struct fl_stretch_grain {
    float phase;      /* [0..1] Hann envelope phase */
    float osc_ph;     /* Harmonic carrier phase */
    float src_pos;    /* Snapshot corpus position [0..1] */
    float pan;        /* [-1..+1] */
} fl_stretch_grain_t;

typedef struct fl_stretch_voice {
    fl_stretch_grain_t g[STR_GRAINS];
    float    cursor;
    float    lp_s[2];
    float    dc_x[2];
    float    dc_y[2];
    uint32_t rng;
} fl_stretch_voice_t;

static float str_c01(float v, float fb)
{
    if (!isfinite(v)) return fb;
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

/* 6 orthogonal harmonic/inharmonic procedural corpora evaluated continuously */
static float str_corpus(uint32_t corpus, float pos, float osc_ph)
{
    float p = osc_ph - floorf(osc_ph);
    float w1 = sinf(STR_TAU * p);
    float w2 = sinf(STR_TAU * p * 2.0f);
    float w3 = sinf(STR_TAU * p * 3.0f);
    float w4 = sinf(STR_TAU * p * 4.0f);
    float w5 = sinf(STR_TAU * p * 5.0f);
    float m = 0.5f + 0.5f * sinf(STR_TAU * pos);
    switch (corpus % 6u) {
    case 0u: /* Warm Bowed Glass */
        return w1 * 0.65f + w2 * (0.25f * m) + w3 * 0.22f + w5 * (0.12f * (1.0f - m));
    case 1u: /* Resonant Brass Morph */
        return tanhf((1.0f + 2.2f * m) * (w1 * 0.7f + w2 * 0.4f + w3 * 0.25f)) * 0.72f;
    case 2u: /* Choral Harmonic Sweep */
        return w1 * 0.5f + w2 * (0.38f * (1.0f - m)) + w4 * (0.32f * m) + sinf(STR_TAU * p * 6.0f) * 0.14f;
    case 3u: /* Bell / Metallic Inharmonic */
        return w1 * 0.45f + sinf(STR_TAU * p * (2.41f + 0.35f * m)) * 0.35f
             + sinf(STR_TAU * p * (4.12f - 0.5f * m)) * 0.24f;
    case 4u: /* Evolving Organ Pad */
        return w1 * 0.4f + w2 * 0.3f + w3 * (0.28f * m) + w4 * 0.2f + sinf(STR_TAU * p * 8.0f) * (0.18f * m);
    default: /* Deep Cello / Wood */
        return (w1 * 0.72f + w2 * 0.34f + w3 * 0.16f) * (0.8f + 0.25f * cosf(STR_TAU * pos * 2.0f));
    }
}

static void str_voice_init(void *state, const void *shared, double sr)
{
    uint32_t k;
    fl_stretch_voice_t *v = (fl_stretch_voice_t *)state;
    (void)shared; (void)sr;
    memset(v, 0, sizeof(*v));
    for (k = 0u; k < STR_GRAINS; ++k) {
        v->g[k].phase = (float)k / (float)STR_GRAINS;
        v->g[k].pan = ((k & 1u) == 0u) ? -0.65f : 0.65f;
    }
}

static void str_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    uint32_t k;
    fl_stretch_voice_t *v = (fl_stretch_voice_t *)state;
    (void)shared; (void)ctx;
    memset(v, 0, sizeof(*v));
    v->rng = (seed != 0u) ? seed : 0x573E7C11u;
    for (k = 0u; k < STR_GRAINS; ++k) {
        v->g[k].phase = (float)k / (float)STR_GRAINS;
        v->g[k].pan = ((k & 1u) == 0u) ? -0.65f : 0.65f;
    }
}

static void str_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_stretch_voice_t *v = (fl_stretch_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 25.0f) ? ctx->freq_hz : 220.0f;
    uint32_t corpus = (uint32_t)(str_c01(ctx->macro[0], 0.0f) * 5.99f);
    float base_pos = str_c01(ctx->macro[1], 0.35f);
    float speed = (str_c01(ctx->macro[2], 0.6f) - 0.5f) * 1.4f;
    float pitch_mul = fl_stretch_pitch_ratio((str_c01(ctx->macro[3], 0.5f) - 0.5f) * 24.0f);
    float grain_hz = 2.0f + (1.0f - str_c01(ctx->macro[4], 0.55f)) * 22.0f;
    float freeze = str_c01(ctx->macro[5], 0.0f);
    float tone = str_c01(ctx->macro[6], 0.65f);
    float width = str_c01(ctx->macro[7], 0.6f);
    float lp_c = 1.0f - expf(-STR_TAU * (450.0f + 7800.0f * tone * tone) / fs);
    float dc_r = expf(-STR_TAU * 30.0f / fs);
    float grain_dt = grain_hz / fs;
    float osc_dt = (f0 * pitch_mul) / fs;
    uint32_t i, k;
    (void)shared;

    if (osc_dt > 0.42f) osc_dt = 0.42f;

    for (i = 0u; i < frames; ++i) {
        float sum_l = 0.0f, sum_r = 0.0f;
        if (freeze < 0.5f) {
            v->cursor += (speed * 0.25f) / fs;
            if (v->cursor >= 1.0f) v->cursor -= floorf(v->cursor);
            if (v->cursor < 0.0f) v->cursor += 1.0f;
        }
        for (k = 0u; k < STR_GRAINS; ++k) {
            fl_stretch_grain_t *gr = &v->g[k];
            float win = fl_stretch_hann_win(gr->phase);
            float s = str_corpus(corpus, gr->src_pos, gr->osc_ph) * win;
            float p = gr->pan * width;
            sum_l += s * (0.5f - 0.35f * p);
            sum_r += s * (0.5f + 0.35f * p);
            gr->osc_ph += osc_dt;
            if (gr->osc_ph >= 1.0f) gr->osc_ph -= floorf(gr->osc_ph);
            gr->phase += grain_dt;
            if (gr->phase >= 1.0f) {
                gr->phase -= 1.0f;
                gr->src_pos = base_pos + v->cursor * (1.0f - freeze);
                gr->src_pos -= floorf(gr->src_pos);
                gr->osc_ph = (freeze > 0.5f) ? gr->osc_ph : 0.0f;
            }
        }
        v->lp_s[0] += (sum_l - v->lp_s[0]) * lp_c;
        v->lp_s[1] += (sum_r - v->lp_s[1]) * lp_c;
        {
            float yl = tanhf(v->lp_s[0] * 0.85f);
            float yr = tanhf(v->lp_s[1] * 0.85f);
            v->dc_y[0] = yl - v->dc_x[0] + dc_r * v->dc_y[0]; v->dc_x[0] = yl;
            v->dc_y[1] = yr - v->dc_x[1] + dc_r * v->dc_y[1]; v->dc_x[1] = yr;
            out_l[i] = v->dc_y[0] * 0.88f;
            out_r[i] = v->dc_y[1] * 0.88f;
        }
    }
}

const fl_engine_vtable_t fl_vtable_stretch_resyn = {
    FL_ENGINE_ABI_VERSION, "stretch_resyn", "STRETCH-RESYN",
    0u, sizeof(fl_stretch_voice_t),
    NULL, str_voice_init, str_note_on, str_render
};
