/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 70: SLICE — Clean-room 16-slice transient beat/loop slicer inspired by
 * Bello et al. (IEEE TASLP 2005) spectral-flux/HFC onset partitioning. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_deep_parity.h"
#include "fl_stretch_bridge.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#define FL_SLICE_TAU          6.28318530717958647692f
#define FL_SLICE_COUNT        16u
#define FL_SLICE_CHUNK        256u
#define FL_SLICE_XFADE_FRAMES 1024u

typedef struct fl_slice_shared {
    fl_stretch_t *stretcher;
    float         sample_rate;
    int32_t       total_latency;
    uint32_t      warmup_frames;
    float         last_transpose_st;
    uint8_t       initialized_param;
    uint8_t       was_time_lock;
    uint8_t       pad[2];
} fl_slice_shared_t;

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

static float slc_ramp(uint32_t warmup_frames, int32_t total_latency)
{
    uint32_t lat = (total_latency > 0) ? (uint32_t)total_latency : 256u;
    if (warmup_frames <= lat) {
        return 0.0f;
    }
    if (warmup_frames >= lat + FL_SLICE_XFADE_FRAMES) {
        return 1.0f;
    }
    return (float)(warmup_frames - lat) * (1.0f / (float)FL_SLICE_XFADE_FRAMES);
}

static void slc_shared_init(void *shared, double sample_rate)
{
    fl_slice_shared_t *sh = (fl_slice_shared_t *)shared;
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
    sh->was_time_lock = 0u;
}

static void slc_shared_destroy(void *shared)
{
    fl_slice_shared_t *sh = (fl_slice_shared_t *)shared;
    if (sh == NULL) {
        return;
    }
    if (sh->stretcher != NULL) {
        fl_stretch_destroy(sh->stretcher);
        sh->stretcher = NULL;
    }
    sh->warmup_frames = 0u;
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
    /* Instance-owned opaque stretcher accessed sequentially on the single RT audio thread. */
    fl_slice_shared_t *sh = (fl_slice_shared_t *)(uintptr_t)shared;
    float fs, f0, offset, speed, decay, punch, grit, rev, repeat_rate, width, env_inc;
    const fl_slice_pro_cfg_t *sp;
    uint32_t active_n, off;
    int time_lock, is_leader, run_stft;

    if (v == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 130.81f;
    offset = slc_c01(ctx->macro[0], 0.0f);
    speed = 0.5f + slc_c01(ctx->macro[1], 0.5f) * 1.5f;
    decay = 0.04f + slc_c01(ctx->macro[2], 0.45f) * 0.45f;
    punch = slc_c01(ctx->macro[3], 0.6f);
    grit = slc_c01(ctx->macro[4], 0.2f);
    rev = slc_c01(ctx->macro[5], 0.0f);
    repeat_rate = 1.0f + floorf(slc_c01(ctx->macro[6], 0.0f) * 3.99f);
    width = slc_c01(ctx->macro[7], 0.5f);
    sp = (ctx->deep_parity != NULL) ? &ctx->deep_parity->slice : NULL;
    time_lock = (sp != NULL && sp->time_lock != 0);
    active_n = (sp != NULL && sp->active_slices >= 1u && sp->active_slices <= FL_SLICE_COUNT)
        ? (uint32_t)sp->active_slices : FL_SLICE_COUNT;
    env_inc = (time_lock ? repeat_rate : (speed * repeat_rate)) / (decay * fs);

    is_leader = (sh != NULL && sh->stretcher != NULL &&
                 (ctx->voice_index == 0u || ctx->active_voices <= 1u));
    if (is_leader) {
        if (time_lock && !sh->was_time_lock) {
            fl_stretch_reset(sh->stretcher);
            sh->warmup_frames = 0u;
            sh->initialized_param = 0u;
            sh->was_time_lock = 1u;
        } else if (!time_lock && sh->was_time_lock) {
            sh->was_time_lock = 0u;
            sh->warmup_frames = 0u;
        }
    }
    run_stft = (time_lock && is_leader);
    if (run_stft) {
        float transpose_st = 12.0f * log2f((speed > 0.25f) ? speed : 0.25f);
        if (transpose_st < -24.0f) { transpose_st = -24.0f; }
        if (transpose_st > 24.0f) { transpose_st = 24.0f; }
        if (!sh->initialized_param || fabsf(transpose_st - sh->last_transpose_st) > 1.0e-4f) {
            fl_stretch_set_transpose_semitones(sh->stretcher, transpose_st, 0.0f);
            sh->last_transpose_st = transpose_st;
            sh->initialized_param = 1u;
        }
    }

    if (!run_stft) {
        uint32_t i;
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
        return;
    }

    for (off = 0u; off < frames; off += FL_SLICE_CHUNK) {
        uint32_t chunk = (frames - off > FL_SLICE_CHUNK) ? FL_SLICE_CHUNK : (frames - off);
        float dry_l[FL_SLICE_CHUNK], dry_r[FL_SLICE_CHUNK];
        float wet_l[FL_SLICE_CHUNK], wet_r[FL_SLICE_CHUNK];
        float w0, w1, inv_chunk;
        uint32_t i;
        uint32_t warm_cap = ((sh->total_latency > 0) ? (uint32_t)sh->total_latency : 256u)
                            + FL_SLICE_XFADE_FRAMES + 1024u;

        for (i = 0u; i < chunk; ++i) {
            uint32_t eff_slc = (v->slice_idx + (uint32_t)(offset * (float)(active_n - 1u) + 0.5f)) % active_n;
            uint32_t role = eff_slc & 3u;
            float slc_gain = 1.0f;
            float slc_pitch_mul = 1.0f;
            int slc_rev = (rev > 0.5f);
            float u, win, env, nz, s, side = 0.0f, freq;
            const fl_slice_item_t *it = &sp->slices[eff_slc & 15u];
            slc_gain = (float)it->gain_q7 * (1.0f / 110.0f);
            if (it->pitch_st != 0) {
                slc_pitch_mul = powf(2.0f, (float)it->pitch_st * (1.0f / 12.0f));
            }
            if (it->reverse) { slc_rev = !slc_rev; }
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
            dry_l[i] = s + side;
            dry_r[i] = s - side;

            v->ph += (freq / fs);
            if (v->ph >= 1.0f) { v->ph -= floorf(v->ph); }
            v->env_ph += env_inc;
            if (v->env_ph >= 1.0f) {
                v->env_ph -= floorf(v->env_ph);
                v->slice_idx = (v->slice_idx + 1u) % active_n;
            }
        }

        w0 = 0.85f * slc_ramp(sh->warmup_frames, sh->total_latency);
        fl_stretch_process_f32(sh->stretcher, dry_l, dry_r, (int)chunk,
                               wet_l, wet_r, (int)chunk);
        if (sh->warmup_frames < warm_cap) {
            uint32_t next = sh->warmup_frames + chunk;
            sh->warmup_frames = (next > warm_cap || next < sh->warmup_frames) ? warm_cap : next;
        }
        w1 = 0.85f * slc_ramp(sh->warmup_frames, sh->total_latency);
        inv_chunk = (chunk > 0u) ? (1.0f / (float)chunk) : 0.0f;

        for (i = 0u; i < chunk; ++i) {
            float t = (float)i * inv_chunk;
            float wm = w0 + (w1 - w0) * t;
            float dm = (wm > 0.0f) ? sqrtf(1.0f - wm * wm) : 1.0f;
            out_l[off + i] = tanhf((dry_l[i] * dm + wet_l[i] * wm) * 0.8f);
            out_r[off + i] = tanhf((dry_r[i] * dm + wet_r[i] * wm) * 0.8f);
        }
    }
}

const fl_engine_vtable_t fl_vtable_slice = {
    FL_ENGINE_ABI_VERSION, "slice", "SLICE BeatChop",
    sizeof(fl_slice_shared_t), sizeof(fl_slice_voice_t),
    slc_shared_init, slc_voice_init, slc_note_on, slc_render,
    slc_shared_destroy
};
