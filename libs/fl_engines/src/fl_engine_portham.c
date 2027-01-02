/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 27: PORT-HAM — Symplectic Port-Hamiltonian Duffing resonator. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_PH_TAU 6.28318530717958647692f

typedef struct fl_portham_voice {
    float           q;
    float           p;
    float           drive_phase;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_portham_voice_t;

static float ph_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static void ph_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_portham_voice_t *v = (fl_portham_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void ph_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_portham_voice_t *v = (fl_portham_voice_t *)state;
    (void)shared;
    (void)seed;
    v->q = 0.25f + 0.65f * ph_clamp01(ctx->velocity, 0.85f);
    v->p = 0.0f;
    v->drive_phase = 0.0f;
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void ph_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_portham_voice_t *v = (fl_portham_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = ph_clamp01(ctx->macro[0], 0.45f); /* cubic stiffness alpha */
    float m1 = ph_clamp01(ctx->macro[1], 0.35f); /* resistive damping R */
    float m2 = ph_clamp01(ctx->macro[2], 0.50f); /* external drive force */
    float m3 = ph_clamp01(ctx->macro[3], 0.35f); /* position vs momentum stereo mix */
    float m4 = ph_clamp01(ctx->macro[4], 0.65f); /* filter cutoff */
    float m5 = ph_clamp01(ctx->macro[5], 0.20f); /* filter resonance */
    float m6 = ph_clamp01(ctx->macro[6], 0.25f); /* drive harmonicity */
    float m7 = ph_clamp01(ctx->macro[7], 0.45f); /* stereo q/p conjugate spread */

    float w0 = FL_PH_TAU * fc / (float)sr;
    float sub_steps_f = ceilf(w0 / 0.35f);
    uint32_t sub = (uint32_t)sub_steps_f;
    float dt;
    float damp;
    float alpha = 0.05f + 2.4f * m0 * m0;
    float drive_dt = (fc * (1.0f + 0.008f * m6)) / (float)sr;
    float drive_amp = (ctx->gate ? (0.04f + 0.28f * m2) : 0.0f);
    float cutoff = 260.0f + m4 * 10500.0f;
    /* 6 Port-Hamiltonian ODE topologies (mode 0 = Duffing default for m6 <= 0.35). */
    uint32_t ode_mode = (m6 <= 0.35f) ? 0u : (uint32_t)((m6 - 0.35f) / 0.13f);
    uint32_t i, s;
    (void)shared;
    if (ode_mode > 5u) { ode_mode = 5u; }

    if (sub < 2u) { sub = 2u; }
    if (sub > 8u) { sub = 8u; }
    dt = w0 / (float)sub;
    /* FS- and f0-invariant resistive damping (constant physical decay time in seconds) */
    {
        float gamma_s = 0.8f + 28.0f * m1 * m1;
        damp = expf(-0.5f * gamma_s / ((float)sr * (float)sub));
    }

    fl_zdf_set_params(&v->filt_l, cutoff, m5 * 0.85f, 1.0f + 0.8f * m5, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.08f * m7), m5 * 0.85f, 1.0f + 0.8f * m5, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float force = drive_amp * sinf(FL_PH_TAU * v->drive_phase);
        float q_out, p_out, sl, sr_sig;

        /* Symplectic Stormer-Verlet step across 6 Port-Hamiltonian potentials */
        for (s = 0u; s < sub; ++s) {
            float q_cur = v->q;
            float fq, p_half, q_next, fq_next, p_next;
            switch (ode_mode) {
            case 1u: fq = -(q_cur + alpha * q_cur * q_cur * q_cur) + 0.18f * (1.0f - q_cur * q_cur) * v->p + force; break; /* Van der Pol-Duffing */
            case 2u: fq = -(1.0f + 0.35f * alpha) * sinf(q_cur) + force; break;                                           /* Pendulum */
            case 3u: { float em = expf(-0.6f * q_cur); fq = -1.6f * (1.0f - em) * em + force; break; }                    /* Morse */
            case 4u: fq = 0.6f * q_cur - (0.6f + 0.7f * alpha) * q_cur * q_cur * q_cur + force; break;                    /* Double-Well */
            case 5u: fq = -(expf(0.8f * q_cur) - expf(-0.8f * q_cur)) * 0.625f + force; break;                            /* Toda lattice */
            default: fq = -(q_cur + alpha * q_cur * q_cur * q_cur) + force; break;                                        /* Duffing */
            }
            p_half = (v->p + 0.5f * dt * fq) * damp;
            q_next = q_cur + dt * p_half;

            if (q_next > 3.0f) { q_next = 3.0f; }
            if (q_next < -3.0f) { q_next = -3.0f; }
            switch (ode_mode) {
            case 1u: fq_next = -(q_next + alpha * q_next * q_next * q_next) + 0.18f * (1.0f - q_next * q_next) * p_half + force; break;
            case 2u: fq_next = -(1.0f + 0.35f * alpha) * sinf(q_next) + force; break;
            case 3u: { float em = expf(-0.6f * q_next); fq_next = -1.6f * (1.0f - em) * em + force; break; }
            case 4u: fq_next = 0.6f * q_next - (0.6f + 0.7f * alpha) * q_next * q_next * q_next + force; break;
            case 5u: fq_next = -(expf(0.8f * q_next) - expf(-0.8f * q_next)) * 0.625f + force; break;
            default: fq_next = -(q_next + alpha * q_next * q_next * q_next) + force; break;
            }
            p_next = (p_half + 0.5f * dt * fq_next) * damp;
            if (!isfinite(q_next) || !isfinite(p_next)) {
                q_next = 0.0f;
                p_next = 0.0f;
            }
            v->q = q_next;
            v->p = p_next;
        }

        q_out = tanhf(v->q * 0.9f);
        p_out = tanhf(v->p * 0.7f);
        sl = q_out * (1.0f - 0.5f * m3) + p_out * (0.5f * m3);
        sr_sig = sl * (1.0f - m7) + (p_out * (1.0f - 0.5f * m3) - q_out * (0.5f * m3)) * m7;

        sl = tanhf(fl_zdf_process_sample(&v->filt_l, sl) * 1.1f) * 0.70f;
        sr_sig = tanhf(fl_zdf_process_sample(&v->filt_r, sr_sig) * 1.1f) * 0.70f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->drive_phase += drive_dt;
        if (v->drive_phase >= 1.0f) { v->drive_phase -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_portham = {
    FL_ENGINE_ABI_VERSION,
    "port_ham",
    "PORT-HAM",
    0u,
    sizeof(fl_portham_voice_t),
    NULL,
    ph_voice_init,
    ph_note_on,
    ph_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_portham_vtable(void)
{
    return &fl_vtable_portham;
}
