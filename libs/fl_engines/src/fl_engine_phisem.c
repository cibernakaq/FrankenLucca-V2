/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 22: PHISEM — Physically Informed Stochastic Event Modeling (Cook 1997). */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_PHISEM_TAU   6.28318530717958647692f
#define FL_PHISEM_MODES 4u

typedef struct fl_phisem_voice {
    float    y1[FL_PHISEM_MODES];
    float    y2[FL_PHISEM_MODES];
    float    sys_energy;
    float    snd_energy;   /* Cook (1997) secondary acoustic sound-decay envelope */
    float    core_phase;
    float    shake_phase;
    uint32_t rng;
    float    dc_xl, dc_yl;
    float    dc_xr, dc_yr;
} fl_phisem_voice_t;

static float phisem_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static uint32_t phisem_xorshift(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x2468ACE1u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void phisem_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_phisem_voice_t *v = (fl_phisem_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0x2468ACE1u;
}

static void phisem_note_on(void *state, const void *shared,
                           const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_phisem_voice_t *v = (fl_phisem_voice_t *)state;
    (void)shared;
    v->rng = (seed != 0u) ? seed : 0x2468ACE1u;
    v->sys_energy = 0.45f + 0.55f * phisem_clamp01(ctx->velocity, 0.85f);
    v->snd_energy = 0.0f;
    v->shake_phase = 0.0f;
}

static void phisem_render(void *state, const void *shared,
                          const fl_engine_render_ctx_t *ctx,
                          float *out_l, float *out_r, uint32_t frames)
{
    static const float k_ratios[8][FL_PHISEM_MODES] = {
        { 1.00f, 1.52f, 2.38f, 3.61f }, /* Maraca shell */
        { 1.00f, 2.00f, 2.76f, 4.18f }, /* Glass wind chime */
        { 1.00f, 1.34f, 2.12f, 3.29f }, /* Bamboo tubes */
        { 1.00f, 1.71f, 2.55f, 3.94f }, /* Sekere beads */
        { 1.00f, 1.41f, 2.83f, 4.47f }, /* Metallic tambourine */
        { 1.00f, 1.21f, 1.87f, 2.63f }, /* Ceramic rainstick */
        { 1.00f, 1.62f, 2.62f, 4.24f }, /* Golden-ratio sleigh */
        { 1.00f, 1.98f, 3.04f, 4.92f }  /* Pitched wooden blocks */
    };
    fl_phisem_voice_t *v = (fl_phisem_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = phisem_clamp01(ctx->macro[0], 0.25f); /* material selector */
    float m1 = phisem_clamp01(ctx->macro[1], 0.50f); /* particle density */
    float m2 = phisem_clamp01(ctx->macro[2], 0.55f); /* cavity resonance Q */
    float m3 = phisem_clamp01(ctx->macro[3], 0.45f); /* system energy decay */
    float m4 = phisem_clamp01(ctx->macro[4], 0.30f); /* shake LFO rate */
    float m5 = phisem_clamp01(ctx->macro[5], 0.55f); /* pitch harmonic core blend */
    float m6 = phisem_clamp01(ctx->macro[6], 0.35f); /* brilliance / shift */
    float m7 = phisem_clamp01(ctx->macro[7], 0.45f); /* stereo scatter width */

    uint32_t mat = (uint32_t)(m0 * 7.0f + 0.5f) & 7u;
    float a1[FL_PHISEM_MODES];
    float a2[FL_PHISEM_MODES];
    float fs_f = (float)sr;
    float prob = (0.004f + 0.095f * m1 * m1) * (48000.0f / fs_f);
    /* FS-invariant Cook (1997) dual-envelope decay rates (anchored to 48 kHz behavior) */
    float sys_tau_s = 0.0026f + 0.42f * m3 * m3;
    float sys_decay = expf(-1.0f / (sys_tau_s * fs_f));
    float snd_tau_s = 0.0018f + 0.018f * (0.25f + 0.75f * m2);
    float snd_decay = expf(-1.0f / (snd_tau_s * fs_f));
    float gate_smooth = expf(-1.0f / (0.026f * fs_f));
    float dc_r = expf(-FL_PHISEM_TAU * 38.0f / fs_f);
    float bw_hz = 20.0f + (1.0f - m2) * 440.0f;
    float dt_core = fc / fs_f;
    float dt_shake = (0.8f + 9.0f * m4) / fs_f;
    float max_f = 0.45f * fs_f;
    uint32_t m, i;
    (void)shared;

    if (prob > 0.45f) { prob = 0.45f; }

    for (m = 0u; m < FL_PHISEM_MODES; ++m) {
        float fm = fc * k_ratios[mat][m] * (1.0f + 0.9f * m6);
        float r;
        float w;
        if (fm > max_f) { fm = max_f; }
        /* Strict FS-invariant passive pole radius clamp r <= 0.9996 */
        r = expf(-3.14159265f * bw_hz / fs_f);
        if (r > 0.9996f) { r = 0.9996f; }
        if (r < 0.50f) { r = 0.50f; }
        w = FL_PHISEM_TAU * fm / fs_f;
        a1[m] = 2.0f * r * cosf(w);
        a2[m] = -r * r;
    }

    for (i = 0u; i < frames; ++i) {
        uint32_t rv = phisem_xorshift(&v->rng);
        float u01 = (float)(rv & 0xFFFFu) / 65536.0f;
        float bi = ((float)((rv >> 16) & 0xFFFFu) / 32767.5f) - 1.0f;
        float imp = 0.0f;
        float shake = 0.5f + 0.5f * sinf(FL_PHISEM_TAU * v->shake_phase);
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float core;
        float dcl, dcr;

        if (ctx->gate) {
            float target_e = 0.22f + 0.55f * shake;
            v->sys_energy = gate_smooth * v->sys_energy + (1.0f - gate_smooth) * target_e;
        } else {
            v->sys_energy *= sys_decay;
        }
        v->snd_energy *= snd_decay;
        if (u01 < prob * (0.4f + 0.8f * v->sys_energy)) {
            v->snd_energy += v->sys_energy;
            if (v->snd_energy > 2.5f) { v->snd_energy = 2.5f; }
        }
        imp = bi * v->snd_energy * 0.45f;

        for (m = 0u; m < FL_PHISEM_MODES; ++m) {
            float y = a1[m] * v->y1[m] + a2[m] * v->y2[m] + imp * 0.14f;
            if (!isfinite(y) || fabsf(y) < 1e-18f) { y = 0.0f; }
            if (y > 4.0f) { y = 4.0f; }
            if (y < -4.0f) { y = -4.0f; }
            v->y2[m] = v->y1[m];
            v->y1[m] = y;
            if ((m & 1u) == 0u) {
                sum_l += y;
                sum_r += y * (1.0f - 0.65f * m7);
            } else {
                sum_l += y * (1.0f - 0.65f * m7);
                sum_r += y;
            }
        }

        core = (0.72f * sinf(FL_PHISEM_TAU * v->core_phase) +
                0.28f * sinf(FL_PHISEM_TAU * 2.0f * v->core_phase)) *
               (0.18f + 0.65f * m5) * (0.35f + 0.65f * v->sys_energy);

        sum_l = sum_l * 0.45f + core;
        sum_r = sum_r * 0.45f + core * (0.94f + 0.06f * cosf(FL_PHISEM_TAU * v->shake_phase));

        /* FS-invariant DC blocker on BOTH stereo channels */
        dcl = sum_l - v->dc_xl + dc_r * v->dc_yl;
        v->dc_xl = sum_l;
        v->dc_yl = dcl;
        dcr = sum_r - v->dc_xr + dc_r * v->dc_yr;
        v->dc_xr = sum_r;
        v->dc_yr = dcr;

        sum_l = tanhf(dcl * 1.1f) * 0.72f;
        sum_r = tanhf(dcr * 1.1f) * 0.72f;
        out_l[i] = isfinite(sum_l) ? sum_l : 0.0f;
        out_r[i] = isfinite(sum_r) ? sum_r : 0.0f;

        v->core_phase += dt_core;
        if (v->core_phase >= 1.0f) { v->core_phase -= 1.0f; }
        v->shake_phase += dt_shake;
        if (v->shake_phase >= 1.0f) { v->shake_phase -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_phisem = {
    FL_ENGINE_ABI_VERSION,
    "phisem",
    "PHISEM",
    0u,
    sizeof(fl_phisem_voice_t),
    NULL,
    phisem_voice_init,
    phisem_note_on,
    phisem_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_phisem_vtable(void)
{
    return &fl_vtable_phisem;
}
