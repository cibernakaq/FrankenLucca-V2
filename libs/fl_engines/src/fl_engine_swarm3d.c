/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 19: SWARM-3D — 8-agent 3D Boids flocking micro-swarm + Oberheim SEM ZDF. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_SW_BOIDS 8u
#define FL_SW_PI    3.14159265358979323846f
#define FL_SW_TAU   6.28318530717958647692f

typedef struct fl_swarm_voice {
    float           px[FL_SW_BOIDS];
    float           py[FL_SW_BOIDS];
    float           pz[FL_SW_BOIDS];
    float           vx[FL_SW_BOIDS];
    float           vy[FL_SW_BOIDS];
    float           vz[FL_SW_BOIDS];
    float           phase[FL_SW_BOIDS];
    uint32_t        tick;
    fl_zdf_filter_t sem_l;
    fl_zdf_filter_t sem_r;
} fl_swarm_voice_t;

static float sw_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static uint32_t sw_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x53573344u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static float sw_osc(float p, float morph)
{
    float s = sinf(FL_SW_TAU * p);
    float tri = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
    float saw = 2.0f * p - 1.0f;
    if (morph < 0.5f) {
        float t = morph * 2.0f;
        return s * (1.0f - t) + tri * t;
    }
    {
        float t = (morph - 0.5f) * 2.0f;
        return tri * (1.0f - t) + saw * t;
    }
}

static void sw_step_boids(fl_swarm_voice_t *v, float speed)
{
    float cx = 0.0f, cy = 0.0f, cz = 0.0f;
    float avx = 0.0f, avy = 0.0f, avz = 0.0f;
    float step = 0.004f + 0.032f * speed;
    uint32_t i, j;

    for (i = 0u; i < FL_SW_BOIDS; ++i) {
        cx += v->px[i]; cy += v->py[i]; cz += v->pz[i];
        avx += v->vx[i]; avy += v->vy[i]; avz += v->vz[i];
    }
    cx *= (1.0f / (float)FL_SW_BOIDS);
    cy *= (1.0f / (float)FL_SW_BOIDS);
    cz *= (1.0f / (float)FL_SW_BOIDS);
    avx *= (1.0f / (float)FL_SW_BOIDS);
    avy *= (1.0f / (float)FL_SW_BOIDS);
    avz *= (1.0f / (float)FL_SW_BOIDS);

    for (i = 0u; i < FL_SW_BOIDS; ++i) {
        float sx = 0.0f, sy = 0.0f, sz = 0.0f;
        float r2;
        for (j = 0u; j < FL_SW_BOIDS; ++j) {
            if (j == i) { continue; }
            {
                float dx = v->px[i] - v->px[j];
                float dy = v->py[i] - v->py[j];
                float dz = v->pz[i] - v->pz[j];
                float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 < 0.08f && d2 > 1e-6f) {
                    float inv = 0.015f / d2;
                    sx += dx * inv; sy += dy * inv; sz += dz * inv;
                }
            }
        }
        v->vx[i] += step * ((cx - v->px[i]) * 0.45f + (avx - v->vx[i]) * 0.30f + sx * 0.08f);
        v->vy[i] += step * ((cy - v->py[i]) * 0.45f + (avy - v->vy[i]) * 0.30f + sy * 0.08f);
        v->vz[i] += step * ((cz - v->pz[i]) * 0.45f + (avz - v->vz[i]) * 0.30f + sz * 0.08f);

        /* Soft speed clamp */
        r2 = v->vx[i] * v->vx[i] + v->vy[i] * v->vy[i] + v->vz[i] * v->vz[i];
        if (r2 > 1.0f) {
            float inv = 1.0f / sqrtf(r2);
            v->vx[i] *= inv; v->vy[i] *= inv; v->vz[i] *= inv;
        }
        v->px[i] += step * v->vx[i];
        v->py[i] += step * v->vy[i];
        v->pz[i] += step * v->vz[i];

        /* Unit bounding sphere containment */
        r2 = v->px[i] * v->px[i] + v->py[i] * v->py[i] + v->pz[i] * v->pz[i];
        if (r2 > 1.0f) {
            float inv = 1.0f / sqrtf(r2);
            v->px[i] *= inv; v->py[i] *= inv; v->pz[i] *= inv;
            v->vx[i] = -v->vx[i] * 0.7f;
            v->vy[i] = -v->vy[i] * 0.7f;
            v->vz[i] = -v->vz[i] * 0.7f;
        }
    }
}

static void sw_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_swarm_voice_t *v = (fl_swarm_voice_t *)state;
    uint32_t s = 0x53573344u;
    uint32_t i;
    (void)shared;
    memset(v, 0, sizeof(*v));
    for (i = 0u; i < FL_SW_BOIDS; ++i) {
        v->px[i] = ((float)(sw_rng(&s) >> 8u) * (1.0f / 8388608.0f) - 1.0f) * 0.8f;
        v->py[i] = ((float)(sw_rng(&s) >> 8u) * (1.0f / 8388608.0f) - 1.0f) * 0.8f;
        v->pz[i] = ((float)(sw_rng(&s) >> 8u) * (1.0f / 8388608.0f) - 1.0f) * 0.8f;
        v->vx[i] = ((float)(sw_rng(&s) >> 8u) * (1.0f / 8388608.0f) - 1.0f) * 0.6f;
        v->vy[i] = ((float)(sw_rng(&s) >> 8u) * (1.0f / 8388608.0f) - 1.0f) * 0.6f;
        v->vz[i] = ((float)(sw_rng(&s) >> 8u) * (1.0f / 8388608.0f) - 1.0f) * 0.6f;
        v->phase[i] = (float)i / (float)FL_SW_BOIDS;
    }
    fl_zdf_init(&v->sem_l, sample_rate, FL_ZDF_OBERHEIM_SEM);
    fl_zdf_init(&v->sem_r, sample_rate, FL_ZDF_OBERHEIM_SEM);
}

static void sw_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_swarm_voice_t *v = (fl_swarm_voice_t *)state;
    uint32_t s = seed ? seed : 0x53573344u;
    uint32_t i;
    (void)shared;
    (void)ctx;
    for (i = 0u; i < FL_SW_BOIDS; ++i) {
        v->vx[i] = ((float)(sw_rng(&s) >> 8u) * (1.0f / 8388608.0f) - 1.0f) * 0.7f;
        v->vy[i] = ((float)(sw_rng(&s) >> 8u) * (1.0f / 8388608.0f) - 1.0f) * 0.7f;
        v->phase[i] = (float)i / (float)FL_SW_BOIDS;
    }
    v->tick = 0u;
    fl_zdf_reset(&v->sem_l);
    fl_zdf_reset(&v->sem_r);
}

static void sw_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    static const float k_harm_sets[4][FL_SW_BOIDS] = {
        { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f },             /* unison */
        { 1.0f, 1.0f, 1.5f, 1.5f, 1.0f, 1.5f, 2.0f, 1.0f },             /* fifths */
        { 0.5f, 1.0f, 1.0f, 2.0f, 0.5f, 1.0f, 2.0f, 2.0f },             /* octaves */
        { 1.0f, 1.1892f, 1.4983f, 1.7818f, 2.0f, 1.0f, 1.4983f, 2.2449f } /* minor 9 */
    };
    fl_swarm_voice_t *v = (fl_swarm_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = sw_clamp01(ctx->macro[0], 0.35f);
    float m1 = sw_clamp01(ctx->macro[1], 0.45f);
    float m2 = sw_clamp01(ctx->macro[2], 0.0f);
    float m3 = sw_clamp01(ctx->macro[3], 0.65f);
    float m4 = sw_clamp01(ctx->macro[4], 0.62f);
    float m5 = sw_clamp01(ctx->macro[5], 0.15f);
    float m6 = sw_clamp01(ctx->macro[6], 0.25f);
    float m7 = sw_clamp01(ctx->macro[7], 0.70f);
    uint32_t h_idx = ((uint32_t)(m2 * 3.0f + 0.5f)) & 3u;
    float detune_semi = (2.0f + 63.0f * m0) * 0.01f;
    float cutoff = 180.0f + m4 * 11000.0f;
    uint32_t i, b;
    (void)shared;

    fl_zdf_set_params(&v->sem_l, cutoff, m6 * 0.85f, 1.0f + 0.8f * m3, m5);
    fl_zdf_set_params(&v->sem_r, cutoff * (1.0f + 0.08f * m7), m6 * 0.85f, 1.0f + 0.8f * m3, m5);

    for (i = 0u; i < frames; ++i) {
        float acc_l = 0.0f;
        float acc_r = 0.0f;
        if ((v->tick & 15u) == 0u) {
            sw_step_boids(v, m1);
        }
        v->tick++;

        for (b = 0u; b < FL_SW_BOIDS; ++b) {
            float semi = v->px[b] * detune_semi + v->vx[b] * 0.04f * m1;
            float ratio = k_harm_sets[h_idx][b] * powf(2.0f, semi / 12.0f);
            float dt = (fc * ratio) / (float)sr;
            float sig = sw_osc(v->phase[b], m3);
            float pan = 0.5f + 0.45f * m7 * v->px[b];
            float ang;
            if (pan < 0.05f) { pan = 0.05f; }
            if (pan > 0.95f) { pan = 0.95f; }
            ang = pan * (FL_SW_PI * 0.5f);
            acc_l += sig * cosf(ang);
            acc_r += sig * sinf(ang);

            v->phase[b] += dt;
            if (v->phase[b] >= 1.0f) { v->phase[b] -= floorf(v->phase[b]); }
        }
        acc_l *= (0.34f / sqrtf((float)FL_SW_BOIDS));
        acc_r *= (0.34f / sqrtf((float)FL_SW_BOIDS));
        out_l[i] = tanhf(fl_zdf_process_sample(&v->sem_l, acc_l) * 1.6f) * 0.72f;
        out_r[i] = tanhf(fl_zdf_process_sample(&v->sem_r, acc_r) * 1.6f) * 0.72f;
    }
}

const fl_engine_vtable_t fl_vtable_swarm3d = {
    FL_ENGINE_ABI_VERSION,
    "swarm3d",
    "SWARM-3D",
    0u,
    sizeof(fl_swarm_voice_t),
    NULL,
    sw_voice_init,
    sw_note_on,
    sw_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_swarm3d_vtable(void)
{
    return &fl_vtable_swarm3d;
}
