/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (links fl_stretch_bridge MIT SignalsmithStretch ABI) */
/* Engine 77: STRETCH-RESYN — Clean-room polyphonic Hann-window overlap-add
 * time-stretch & pitch-shift resynthesizer with spectral freeze across 6
 * built-in harmonic/acoustic wavetable corpora, backed by instance-owned
 * SignalsmithStretch<float> STFT phase-vocoder processing (fl_stretch_bridge.h)
 * with explicit shared_destroy cleanup and zero-latency dry warmup crossfade.
 * Equations cited in docs/ACADEMIC_REFERENCES.md (Section 83). */

#include "fl_v2/fl_engines.h"
#include "fl_stretch_bridge.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#define STR_TAU    6.28318530717958647692f
#define STR_GRAINS 4u
#define STR_CHUNK  256u
#define STR_XFADE_FRAMES 1024u

typedef struct fl_stretch_shared {
    fl_stretch_t *stretcher;
    float         sample_rate;
    int32_t       total_latency;
    uint32_t      warmup_frames;
    float         last_transpose_st;
    uint8_t       initialized_param;
    uint8_t       pad[3];
} fl_stretch_shared_t;

typedef struct fl_stretch_grain {
    float phase;       /* [0..1] Hann envelope phase */
    float osc_ph;      /* Harmonic carrier phase (pitched for dry) */
    float base_osc_ph; /* Un-transposed carrier phase (for STFT input) */
    float src_pos;     /* Snapshot corpus position [0..1] */
    float pan;         /* [-1..+1] */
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

static float str_ramp(uint32_t warmup_frames, int32_t total_latency)
{
    uint32_t lat = (total_latency > 0) ? (uint32_t)total_latency : 256u;
    if (warmup_frames <= lat) {
        return 0.0f;
    }
    if (warmup_frames >= lat + STR_XFADE_FRAMES) {
        return 1.0f;
    }
    return (float)(warmup_frames - lat) * (1.0f / (float)STR_XFADE_FRAMES);
}

static void str_shared_init(void *shared, double sample_rate)
{
    fl_stretch_shared_t *sh = (fl_stretch_shared_t *)shared;
    if (sh == NULL) {
        return;
    }
    memset(sh, 0, sizeof(*sh));
    sh->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0)
        ? (float)((sample_rate > 384000.0) ? 384000.0 : sample_rate)
        : 48000.0f;
    sh->stretcher = fl_stretch_create(2, sh->sample_rate, 1);
    if (sh->stretcher != NULL) {
        int in_lat = fl_stretch_input_latency(sh->stretcher);
        int out_lat = fl_stretch_output_latency(sh->stretcher);
        sh->total_latency = (in_lat > 0 ? in_lat : 0) + (out_lat > 0 ? out_lat : 0);
        if (sh->total_latency < 256) {
            sh->total_latency = 256;
        }
    }
    sh->warmup_frames = 0u;
    sh->last_transpose_st = 0.0f;
    sh->initialized_param = 0u;
}

static void str_shared_destroy(void *shared)
{
    fl_stretch_shared_t *sh = (fl_stretch_shared_t *)shared;
    if (sh == NULL) {
        return;
    }
    if (sh->stretcher != NULL) {
        fl_stretch_destroy(sh->stretcher);
        sh->stretcher = NULL;
    }
    sh->warmup_frames = 0u;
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
    /* Instance-owned opaque stretcher accessed sequentially on the single RT audio thread. */
    fl_stretch_shared_t *sh = (fl_stretch_shared_t *)(uintptr_t)shared;
    float fs, f0, base_pos, speed_n, speed, transpose_st, pitch_mul;
    float grain_hz, freeze, tone, width, lp_c, dc_r, grain_dt, osc_dt, base_osc_dt;
    float target_wet;
    uint32_t corpus, off;
    int run_stft, need_base_osc;

    if (v == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 25.0f) ? ctx->freq_hz : 220.0f;
    corpus = (uint32_t)(str_c01(ctx->macro[0], 0.0f) * 5.99f);
    base_pos = str_c01(ctx->macro[1], 0.35f);
    speed_n = str_c01(ctx->macro[2], 0.6f);
    speed = (speed_n - 0.5f) * 1.4f;
    transpose_st = (str_c01(ctx->macro[3], 0.5f) - 0.5f) * 24.0f;
    pitch_mul = fl_stretch_pitch_ratio(transpose_st);
    grain_hz = 2.0f + (1.0f - str_c01(ctx->macro[4], 0.55f)) * 22.0f;
    freeze = str_c01(ctx->macro[5], 0.0f);
    tone = str_c01(ctx->macro[6], 0.65f);
    width = str_c01(ctx->macro[7], 0.6f);
    lp_c = 1.0f - expf(-STR_TAU * (450.0f + 7800.0f * tone * tone) / fs);
    dc_r = expf(-STR_TAU * 30.0f / fs);
    grain_dt = grain_hz / fs;
    osc_dt = (f0 * pitch_mul) / fs;
    base_osc_dt = f0 / fs;
    if (osc_dt > 0.42f) { osc_dt = 0.42f; }
    if (base_osc_dt > 0.42f) { base_osc_dt = 0.42f; }

    /* Guard STFT to a single leader voice per instance so polyphony stays O(1) CPU
     * and never interleaves multiple voices into one phase-vocoder ring buffer. */
    run_stft = (sh != NULL && sh->stretcher != NULL &&
                (ctx->voice_index == 0u || ctx->active_voices <= 1u));
    need_base_osc = (run_stft && fabsf(transpose_st) > 0.01f);
    target_wet = (freeze >= 0.5f) ? 0.82f : (0.35f + 0.35f * speed_n);

    if (run_stft) {
        if (!sh->initialized_param || fabsf(transpose_st - sh->last_transpose_st) > 1.0e-4f) {
            fl_stretch_set_transpose_semitones(sh->stretcher, transpose_st, 0.0f);
            sh->last_transpose_st = transpose_st;
            sh->initialized_param = 1u;
        }
    }

    for (off = 0u; off < frames; off += STR_CHUNK) {
        uint32_t chunk = (frames - off > STR_CHUNK) ? STR_CHUNK : (frames - off);
        float dry_l[STR_CHUNK], dry_r[STR_CHUNK];
        float base_l[STR_CHUNK], base_r[STR_CHUNK];
        float wet_l[STR_CHUNK], wet_r[STR_CHUNK];
        uint32_t i, k;

        for (i = 0u; i < chunk; ++i) {
            float sum_l = 0.0f, sum_r = 0.0f;
            float bsum_l = 0.0f, bsum_r = 0.0f;
            if (freeze < 0.5f) {
                v->cursor += (speed * 0.25f) / fs;
                if (v->cursor >= 1.0f) { v->cursor -= floorf(v->cursor); }
                if (v->cursor < 0.0f) { v->cursor += 1.0f; }
            }
            for (k = 0u; k < STR_GRAINS; ++k) {
                fl_stretch_grain_t *gr = &v->g[k];
                float win = fl_stretch_hann_win(gr->phase);
                float s = str_corpus(corpus, gr->src_pos, gr->osc_ph) * win;
                float p = gr->pan * width;
                float gl = 0.5f - 0.35f * p;
                float grg = 0.5f + 0.35f * p;
                sum_l += s * gl;
                sum_r += s * grg;
                if (need_base_osc) {
                    float sb = str_corpus(corpus, gr->src_pos, gr->base_osc_ph) * win;
                    bsum_l += sb * gl;
                    bsum_r += sb * grg;
                }
                gr->osc_ph += osc_dt;
                if (gr->osc_ph >= 1.0f) { gr->osc_ph -= floorf(gr->osc_ph); }
                gr->base_osc_ph += base_osc_dt;
                if (gr->base_osc_ph >= 1.0f) { gr->base_osc_ph -= floorf(gr->base_osc_ph); }
                gr->phase += grain_dt;
                if (gr->phase >= 1.0f) {
                    gr->phase -= 1.0f;
                    gr->src_pos = base_pos + v->cursor * (1.0f - freeze);
                    gr->src_pos -= floorf(gr->src_pos);
                    gr->osc_ph = (freeze > 0.5f) ? gr->osc_ph : 0.0f;
                    gr->base_osc_ph = (freeze > 0.5f) ? gr->base_osc_ph : 0.0f;
                }
            }
            dry_l[i] = sum_l;
            dry_r[i] = sum_r;
            if (need_base_osc) {
                base_l[i] = bsum_l;
                base_r[i] = bsum_r;
            }
        }

        if (run_stft) {
            const float *in_l_ptr = need_base_osc ? base_l : dry_l;
            const float *in_r_ptr = need_base_osc ? base_r : dry_r;
            float w0, w1, inv_chunk;
            uint32_t warm_cap = ((sh->total_latency > 0) ? (uint32_t)sh->total_latency : 256u)
                                + STR_XFADE_FRAMES + 1024u;
            w0 = target_wet * str_ramp(sh->warmup_frames, sh->total_latency);
            fl_stretch_process_f32(sh->stretcher, in_l_ptr, in_r_ptr, (int)chunk,
                                   wet_l, wet_r, (int)chunk);
            if (sh->warmup_frames < warm_cap) {
                uint32_t next = sh->warmup_frames + chunk;
                sh->warmup_frames = (next > warm_cap || next < sh->warmup_frames) ? warm_cap : next;
            }
            w1 = target_wet * str_ramp(sh->warmup_frames, sh->total_latency);
            inv_chunk = (chunk > 0u) ? (1.0f / (float)chunk) : 0.0f;

            for (i = 0u; i < chunk; ++i) {
                float t = (float)i * inv_chunk;
                float wm = w0 + (w1 - w0) * t;
                float dm = (wm > 0.0f) ? sqrtf(1.0f - wm * wm) : 1.0f;
                float ml = dry_l[i] * dm + wet_l[i] * wm;
                float mr = dry_r[i] * dm + wet_r[i] * wm;
                float yl, yr;
                v->lp_s[0] += (ml - v->lp_s[0]) * lp_c;
                v->lp_s[1] += (mr - v->lp_s[1]) * lp_c;
                yl = tanhf(v->lp_s[0] * 0.85f);
                yr = tanhf(v->lp_s[1] * 0.85f);
                v->dc_y[0] = yl - v->dc_x[0] + dc_r * v->dc_y[0]; v->dc_x[0] = yl;
                v->dc_y[1] = yr - v->dc_x[1] + dc_r * v->dc_y[1]; v->dc_x[1] = yr;
                out_l[off + i] = v->dc_y[0] * 0.88f;
                out_r[off + i] = v->dc_y[1] * 0.88f;
            }
        } else {
            for (i = 0u; i < chunk; ++i) {
                float yl, yr;
                v->lp_s[0] += (dry_l[i] - v->lp_s[0]) * lp_c;
                v->lp_s[1] += (dry_r[i] - v->lp_s[1]) * lp_c;
                yl = tanhf(v->lp_s[0] * 0.85f);
                yr = tanhf(v->lp_s[1] * 0.85f);
                v->dc_y[0] = yl - v->dc_x[0] + dc_r * v->dc_y[0]; v->dc_x[0] = yl;
                v->dc_y[1] = yr - v->dc_x[1] + dc_r * v->dc_y[1]; v->dc_x[1] = yr;
                out_l[off + i] = v->dc_y[0] * 0.88f;
                out_r[off + i] = v->dc_y[1] * 0.88f;
            }
        }
    }
}

const fl_engine_vtable_t fl_vtable_stretch_resyn = {
    FL_ENGINE_ABI_VERSION, "stretch_resyn", "STRETCH-RESYN",
    sizeof(fl_stretch_shared_t), sizeof(fl_stretch_voice_t),
    str_shared_init, str_voice_init, str_note_on, str_render,
    str_shared_destroy
};
