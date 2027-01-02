/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 75: SID-8580 — Clean-room 3-oscillator chiptune synthesizer modeled after
 * MOS 6581/8580 architecture: Tri/Saw/Pulse/LFSR-23 noise, combined waveforms,
 * oscillator hard sync, ring mod, 50/60 Hz rapid arpeggio table & nonlinear SVF.
 * Equations cited in docs/ACADEMIC_REFERENCES.md (Section 81). */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define SID_TAU 6.28318530717958647692f

typedef struct fl_sid_voice {
    float    ph[3];
    uint32_t lfsr;
    float    noise_val;
    float    arp_acc;
    uint32_t arp_step;
    float    svf_ic1;
    float    svf_ic2;
    float    svf_ic1_r;
    float    svf_ic2_r;
    float    dc_x[2];
    float    dc_y[2];
} fl_sid_voice_t;

static const int8_t k_sid_arp[5][4] = {
    { 0, 0, 0, 0 },
    { 0, 4, 7, 12 },   /* Major */
    { 0, 3, 7, 12 },   /* Minor */
    { 0, 7, 12, 19 },  /* Fifths */
    { 0, 12, 0, 12 }   /* Octave */
};

static float sid_c01(float v, float fb)
{
    if (!isfinite(v)) return fb;
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static float sid_osc_sample(uint32_t wave, float ph, float pw, float noise_v)
{
    float tri = 1.0f - 4.0f * fabsf(ph - 0.5f);
    float saw = 2.0f * ph - 1.0f;
    float pls = (ph < pw) ? 0.9f : -0.9f;
    switch (wave & 7u) {
    case 0u: return saw;
    case 1u: return pls;
    case 2u: return tri;
    case 3u: return (saw * pls) * 0.9f + 0.25f * saw; /* Saw+Pulse combined */
    case 4u: return (tri > 0.0f ? tri : 0.0f) * saw;  /* Tri+Saw combined */
    case 5u: return (tri * pls);                       /* Tri+Pulse combined */
    case 6u: return noise_v;
    default: return (saw + pls * 0.6f + tri * 0.4f) * 0.55f;
    }
}

static float sid_svf_lp(float *ic1, float *ic2, float x, float fc, float reso, float drive, float fs)
{
    float safe_fc = (fc < 45.0f) ? 45.0f : (fc > fs * 0.42f ? fs * 0.42f : fc);
    float g = tanf(3.14159265f * safe_fc / fs);
    float k = 1.85f - 1.65f * reso;
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float in = tanhf(x * drive);
    float v3 = in - *ic2;
    float v1 = a1 * *ic1 + a2 * v3;
    float v2 = *ic2 + a2 * *ic1 + a3 * v3;
    *ic1 = 2.0f * v1 - *ic1;
    *ic2 = 2.0f * v2 - *ic2;
    if (!isfinite(*ic1) || !isfinite(*ic2)) { *ic1 = 0.0f; *ic2 = 0.0f; return 0.0f; }
    return v2;
}

static void sid_voice_init(void *state, const void *shared, double sr)
{
    fl_sid_voice_t *v = (fl_sid_voice_t *)state;
    (void)shared; (void)sr;
    memset(v, 0, sizeof(*v));
    v->lfsr = 0x7FFFF8u;
}

static void sid_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_sid_voice_t *v = (fl_sid_voice_t *)state;
    (void)shared; (void)ctx;
    memset(v, 0, sizeof(*v));
    v->lfsr = (seed != 0u) ? ((seed & 0x7FFFFFu) | 1u) : 0x7FFFF8u;
}

static void sid_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_sid_voice_t *v = (fl_sid_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 25.0f) ? ctx->freq_hz : 220.0f;
    uint32_t wave = (uint32_t)(sid_c01(ctx->macro[0], 0.14f) * 7.99f);
    float pw = 0.10f + 0.80f * sid_c01(ctx->macro[1], 0.5f);
    float sync_ring = sid_c01(ctx->macro[2], 0.25f);
    uint32_t arp_tbl = (uint32_t)(sid_c01(ctx->macro[3], 0.0f) * 4.99f);
    float cutoff = 180.0f * powf(80.0f, sid_c01(ctx->macro[4], 0.65f));
    float reso = sid_c01(ctx->macro[5], 0.35f);
    float drive = 0.9f + 2.4f * sid_c01(ctx->macro[6], 0.25f);
    float width = sid_c01(ctx->macro[7], 0.45f);
    float dc_r = expf(-SID_TAU * 35.0f / fs);
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float semi = (float)k_sid_arp[arp_tbl][v->arp_step & 3u];
        float f_a = f0 * powf(2.0f, semi / 12.0f);
        float f_b = f_a * (sync_ring > 0.5f ? 1.503f : (1.004f + 0.25f * sync_ring));
        float f_c = f_a * 0.5005f;
        float dt_a = f_a / fs, dt_b = f_b / fs, dt_c = f_c / fs;
        float o1, o2, o3, mix, yl, yr;

        if (dt_a > 0.43f) dt_a = 0.43f;
        if (dt_b > 0.43f) dt_b = 0.43f;
        v->ph[0] += dt_a;
        if (v->ph[0] >= 1.0f) {
            v->ph[0] -= floorf(v->ph[0]);
            /* 23-bit LFSR noise step */
            {
                uint32_t bit = ((v->lfsr >> 22u) ^ (v->lfsr >> 17u)) & 1u;
                v->lfsr = ((v->lfsr << 1u) | bit) & 0x7FFFFFu;
                v->noise_val = ((float)(v->lfsr & 0xFFu) / 128.0f) - 1.0f;
            }
            if (sync_ring > 0.5f) v->ph[1] = 0.0f; /* Hard sync */
        }
        v->ph[1] += dt_b; if (v->ph[1] >= 1.0f) v->ph[1] -= floorf(v->ph[1]);
        v->ph[2] += dt_c; if (v->ph[2] >= 1.0f) v->ph[2] -= floorf(v->ph[2]);

        o1 = sid_osc_sample(wave, v->ph[0], pw, v->noise_val);
        o2 = sid_osc_sample((wave + 1u) & 7u, v->ph[1], 1.0f - pw, v->noise_val);
        o3 = sid_osc_sample(2u, v->ph[2], 0.5f, v->noise_val);
        if (sync_ring > 0.15f && sync_ring <= 0.5f) {
            o2 = o1 * o2; /* Ring modulation */
        }
        mix = (o1 * 0.48f + o2 * 0.32f + o3 * 0.28f);
        yl = sid_svf_lp(&v->svf_ic1, &v->svf_ic2, mix + (o1 - o2) * 0.22f * width, cutoff, reso, drive, fs);
        yr = sid_svf_lp(&v->svf_ic1_r, &v->svf_ic2_r, mix - (o1 - o2) * 0.22f * width, cutoff * (1.0f + 0.06f * width), reso, drive, fs);

        yl = tanhf(yl * 0.80f);
        yr = tanhf(yr * 0.80f);
        v->dc_y[0] = yl - v->dc_x[0] + dc_r * v->dc_y[0]; v->dc_x[0] = yl;
        v->dc_y[1] = yr - v->dc_x[1] + dc_r * v->dc_y[1]; v->dc_x[1] = yr;
        out_l[i] = v->dc_y[0] * 0.85f;
        out_r[i] = v->dc_y[1] * 0.85f;

        if (arp_tbl > 0u) {
            v->arp_acc += 50.0f / fs; /* PAL 50 Hz chiptune arpeggio tick */
            if (v->arp_acc >= 1.0f) {
                v->arp_acc -= 1.0f;
                v->arp_step = (v->arp_step + 1u) & 3u;
            }
        }
    }
}

const fl_engine_vtable_t fl_vtable_sid8580 = {
    FL_ENGINE_ABI_VERSION, "sid8580", "SID-8580",
    0u, sizeof(fl_sid_voice_t),
    NULL, sid_voice_init, sid_note_on, sid_render,
    NULL
};
