/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 seeds_kernel.h) */
/* Waypoint tables, SIMD waveform generators, and ADAA2 tanh helper for SEEDS. */

#include "fl_seeds_internal.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

const fl_seeds_wp_t FL_SEEDS_WP[FL_SEEDS_TOPO_N][4] = {
    /* 0: ADD - Harmonic partial progression A -> B -> C -> D */
    {
        { { 1.00f, 0.50f, 2.00f, 3.00f }, { 0.85f, 0.48f, 0.22f, 0.10f }, 0.15f, 0.20f },
        { { 1.00f, 1.50f, 2.00f, 4.00f }, { 0.72f, 0.54f, 0.46f, 0.26f }, 0.35f, 0.45f },
        { { 1.00f, 3.00f, 5.00f, 7.00f }, { 0.62f, 0.52f, 0.40f, 0.28f }, 0.55f, 0.72f },
        { { 1.00f, 2.00f, 4.03f, 6.07f }, { 0.50f, 0.44f, 0.52f, 0.46f }, 0.80f, 0.95f }
    },
    /* 1: RM - Ring-modulated seed pairs A -> B -> C -> D */
    {
        { { 1.00f, 0.50f, 2.00f, 1.00f }, { 0.80f, 0.38f, 0.30f, 0.24f }, 0.25f, 0.22f },
        { { 1.00f, 1.50f, 2.00f, 3.00f }, { 0.64f, 0.58f, 0.44f, 0.42f }, 0.55f, 0.50f },
        { { 1.00f, 2.41f, 1.50f, 3.82f }, { 0.52f, 0.68f, 0.48f, 0.54f }, 0.78f, 0.76f },
        { { 1.00f, 0.71f, 2.00f, 5.13f }, { 0.42f, 0.76f, 0.46f, 0.68f }, 0.94f, 0.96f }
    },
    /* 2: FM - Phase/FM cascade S3 -> S2 -> S1 -> S0 across A -> B -> C -> D */
    {
        { { 1.00f, 2.00f, 1.00f, 4.00f }, { 0.90f, 0.28f, 0.16f, 0.10f }, 0.30f, 0.25f },
        { { 1.00f, 1.00f, 2.00f, 3.00f }, { 0.84f, 0.48f, 0.32f, 0.20f }, 0.68f, 0.52f },
        { { 1.00f, 3.00f, 5.00f, 7.00f }, { 0.78f, 0.64f, 0.46f, 0.34f }, 0.90f, 0.78f },
        { { 1.00f, 0.50f, 2.50f, 6.18f }, { 0.72f, 0.78f, 0.58f, 0.48f }, 1.10f, 0.98f }
    },
    /* 3: HYBRD - RM + FM + Phase-Sync hybrid matrix A -> B -> C -> D */
    {
        { { 1.00f, 1.35f, 2.00f, 0.50f }, { 0.78f, 0.55f, 0.28f, 0.25f }, 0.32f, 0.28f },
        { { 1.00f, 2.75f, 1.50f, 2.00f }, { 0.65f, 0.68f, 0.45f, 0.42f }, 0.62f, 0.55f },
        { { 1.00f, 3.80f, 2.00f, 3.00f }, { 0.54f, 0.74f, 0.58f, 0.54f }, 0.85f, 0.80f },
        { { 1.00f, 5.25f, 3.50f, 4.17f }, { 0.44f, 0.82f, 0.68f, 0.68f }, 0.90f, 0.98f }
    }
};

static fl_f32x4_t fl_seeds_ln_cosh4(fl_f32x4_t x)
{
    const fl_f32x4_t ln2 = fl_vsplat4(0.6931471805599453f);
    const fl_f32x4_t two = fl_vsplat4(2.0f);
    const fl_f32x4_t one = fl_vsplat4(1.0f);
    fl_f32x4_t ax = fl_vabs4(x);
    fl_f32x4_t e  = fl_vexp_4(fl_vmul4(fl_vsplat4(-2.0f), ax));
    fl_f32x4_t u  = fl_vdiv4(e, fl_vadd4(e, two));
    fl_f32x4_t u2 = fl_vmul4(u, u);
    fl_f32x4_t p  = fl_vsplat4(1.0f / 9.0f);
    fl_f32x4_t lp;
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 7.0f));
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 5.0f));
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 3.0f));
    p = fl_vfma4(p, u2, one);
    lp = fl_vmul4(fl_vadd4(u, u), p);
    return fl_vsub4(fl_vadd4(ax, lp), ln2);
}

void fl_seeds_tanh_adaa2_pair(float x0, float x1,
                              float *s_x1, float *s_x2,
                              float *s_F1_1, float *s_F1_2,
                              float *y_prev,
                              float *out0, float *out1)
{
    float px1 = *s_x1;
    FL_ALIGN16 float f1_in[4];
    FL_ALIGN16 float m_in[4];
    FL_ALIGN16 float f1_out[4];
    FL_ALIGN16 float m_out[4];
    float d0, y0, d1, y1;

    f1_in[0] = x0;
    f1_in[1] = x1;
    f1_in[2] = 0.0f;
    f1_in[3] = 0.0f;
    m_in[0] = 0.5f * (x0 + px1);
    m_in[1] = 0.5f * (x1 + x0);
    m_in[2] = 0.0f;
    m_in[3] = 0.0f;

    fl_vstore4(f1_out, fl_seeds_ln_cosh4(fl_vload4(f1_in)));
    fl_vstore4(m_out, fl_vfast_tanh4(fl_vload4(m_in)));

    d0 = x0 - px1;
    y0 = (fabsf(d0) < 1e-2f) ? m_out[0] : ((f1_out[0] - *s_F1_1) / d0);
    d1 = x1 - x0;
    y1 = (fabsf(d1) < 1e-2f) ? m_out[1] : ((f1_out[1] - f1_out[0]) / d1);

    *out0 = 0.5f * (y0 + *y_prev);
    *out1 = 0.5f * (y1 + y0);
    *y_prev = y1;
    *s_x2 = x0;
    *s_x1 = x1;
    *s_F1_2 = f1_out[0];
    *s_F1_1 = f1_out[1];
}

static float fl_seeds_blep(float p, float dt)
{
    if (dt <= 1e-6f || dt >= 0.45f) {
        return 0.0f;
    }
    if (p < dt) {
        float t = p / dt;
        return t + t - t * t - 1.0f;
    }
    if (p > 1.0f - dt) {
        float t = (p - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static fl_f32x4_t fl_seeds_blep4(fl_f32x4_t p, fl_f32x4_t dt)
{
    const fl_f32x4_t v0   = fl_vsplat4(0.0f);
    const fl_f32x4_t v1   = fl_vsplat4(1.0f);
    const fl_f32x4_t veps = fl_vsplat4(1e-6f);
    const fl_f32x4_t vhi  = fl_vsplat4(0.45f);
    fl_f32x4_t safe_dt = fl_vmax4(dt, veps);
    fl_f32x4_t inv_dt  = fl_vdiv4(v1, safe_dt);
    fl_f32x4_t t0      = fl_vmul4(p, inv_dt);
    fl_f32x4_t b0      = fl_vsub4(fl_vsub4(fl_vadd4(t0, t0), fl_vmul4(t0, t0)), v1);
    fl_f32x4_t t1      = fl_vmul4(fl_vsub4(p, v1), inv_dt);
    fl_f32x4_t b1      = fl_vadd4(fl_vfma4(t1, t1, fl_vadd4(t1, t1)), v1);
    fl_f32x4_t c       = fl_vselect_gt4(dt, p, b0,
                         fl_vselect_gt4(p, fl_vsub4(v1, dt), b1, v0));
    return fl_vselect_gt4(dt, veps, fl_vselect_gt4(vhi, dt, c, v0), v0);
}

static fl_f32x4_t fl_seeds_tri_blamp4(fl_f32x4_t p, fl_f32x4_t dt)
{
    const fl_f32x4_t v0   = fl_vsplat4(0.0f);
    const fl_f32x4_t v05  = fl_vsplat4(0.5f);
    const fl_f32x4_t v1   = fl_vsplat4(1.0f);
    const fl_f32x4_t v3   = fl_vsplat4(3.0f);
    const fl_f32x4_t v4   = fl_vsplat4(4.0f);
    const fl_f32x4_t v43  = fl_vsplat4(4.0f / 3.0f);
    const fl_f32x4_t veps = fl_vsplat4(1e-6f);
    fl_f32x4_t y_lo = fl_vsub4(fl_vmul4(v4, p), v1);
    fl_f32x4_t y_hi = fl_vsub4(v3, fl_vmul4(v4, p));
    fl_f32x4_t y    = fl_vselect_gt4(v05, p, y_lo, y_hi);
    fl_f32x4_t idt  = fl_vdiv4(v1, fl_vmax4(dt, veps));
    fl_f32x4_t k    = fl_vmul4(v43, dt);
    fl_f32x4_t d0   = fl_vselect_gt4(v05, p, p, fl_vsub4(v1, p));
    fl_f32x4_t d1   = fl_vselect_gt4(p, v05, fl_vsub4(p, v05), fl_vsub4(v05, p));
    fl_f32x4_t c0   = fl_vsub4(v1, fl_vmul4(d0, idt));
    fl_f32x4_t c1   = fl_vsub4(v1, fl_vmul4(d1, idt));
    fl_f32x4_t p0   = fl_vmul4(k, fl_vmul4(c0, fl_vmul4(c0, c0)));
    fl_f32x4_t p1   = fl_vmul4(k, fl_vmul4(c1, fl_vmul4(c1, c1)));
    fl_f32x4_t corr = fl_vsub4(fl_vselect_gt4(dt, d0, p0, v0),
                               fl_vselect_gt4(dt, d1, p1, v0));
    return fl_vselect_gt4(dt, v0, fl_vselect_gt4(v05, dt, fl_vadd4(y, corr), y), y);
}

fl_f32x4_t fl_seeds_wave4(fl_f32x4_t ph, fl_f32x4_t dt, uint32_t wave)
{
    fl_f32x4_t p = fl_vwrap01_4(ph);
    switch (wave) {
    default:
    case FL_SEEDS_WAVE_SINE:
        return fl_vsin_turns4(p);
    case FL_SEEDS_WAVE_TRI:
        return fl_seeds_tri_blamp4(p, dt);
    case FL_SEEDS_WAVE_SSAW: {
        fl_f32x4_t saw = fl_vsub4(fl_vsub4(fl_vadd4(p, p), fl_vsplat4(1.0f)),
                                  fl_seeds_blep4(p, dt));
        fl_f32x4_t s1  = fl_vsin_turns4(p);
        return fl_vfma4(fl_vsplat4(0.74f), saw, fl_vmul4(fl_vsplat4(0.26f), s1));
    }
    case FL_SEEDS_WAVE_HARM: {
        const fl_f32x4_t v0   = fl_vsplat4(0.0f);
        const fl_f32x4_t v1   = fl_vsplat4(1.0f);
        const fl_f32x4_t v042 = fl_vsplat4(0.42f);
        const fl_f32x4_t v046 = fl_vsplat4(0.46f);
        const fl_f32x4_t v25  = fl_vsplat4(25.0f);
        fl_f32x4_t dt2 = fl_vadd4(dt, dt);
        fl_f32x4_t dt3 = fl_vadd4(dt2, dt);
        fl_f32x4_t g2  = fl_vselect_gt4(v042, dt2, v1,
                         fl_vclamp4(fl_vmul4(fl_vsub4(v046, dt2), v25), v0, v1));
        fl_f32x4_t g3  = fl_vselect_gt4(v042, dt3, v1,
                         fl_vclamp4(fl_vmul4(fl_vsub4(v046, dt3), v25), v0, v1));
        fl_f32x4_t h1  = fl_vsin_turns4(p);
        fl_f32x4_t h2  = fl_vmul4(g2, fl_vsin_turns4(fl_vadd4(p, p)));
        fl_f32x4_t h3  = fl_vmul4(g3, fl_vsin_turns4(fl_vmul4(p, fl_vsplat4(3.0f))));
        fl_f32x4_t sum = fl_vfma4(fl_vsplat4(0.58f), h1,
                         fl_vfma4(fl_vsplat4(0.28f), h2, fl_vmul4(fl_vsplat4(0.16f), h3)));
        return fl_vmul4(sum, fl_vsplat4(1.04f));
    }
    }
}

float fl_seeds_wave_fast(float ph, float dt, uint32_t wave)
{
    float p = fl_seeds_wrap01(ph);
    switch (wave) {
    default:
    case FL_SEEDS_WAVE_SINE:
        return fl_seeds_sin_turns(p);
    case FL_SEEDS_WAVE_TRI:
        return flm_tri_blamp(p, dt);
    case FL_SEEDS_WAVE_SSAW: {
        float saw = (2.0f * p - 1.0f) - fl_seeds_blep(p, dt);
        float s1 = fl_seeds_sin_turns(p);
        return 0.74f * saw + 0.26f * s1;
    }
    case FL_SEEDS_WAVE_HARM: {
        float h1 = fl_seeds_sin_turns(p);
        float g2 = (dt * 2.0f < 0.42f) ? 1.0f : fl_seeds_clampf((0.46f - dt * 2.0f) * 25.0f, 0.0f, 1.0f);
        float g3 = (dt * 3.0f < 0.42f) ? 1.0f : fl_seeds_clampf((0.46f - dt * 3.0f) * 25.0f, 0.0f, 1.0f);
        float h2 = g2 * fl_seeds_sin_turns(p * 2.0f);
        float h3 = g3 * fl_seeds_sin_turns(p * 3.0f);
        return (0.58f * h1 + 0.28f * h2 + 0.16f * h3) * 1.04f;
    }
    }
}

void fl_seeds_cfg_default(fl_seeds_cfg_t *sc)
{
    uint32_t w;
    if (sc == NULL) {
        return;
    }
    memset(sc, 0, sizeof(*sc));
    sc->inited = 1u;
    sc->wp_loop = 1u;
    sc->seed_decay = 64u;
    sc->stereo_spread = 72u;
    for (w = 0u; w < 4u; ++w) {
        sc->wp[w] = FL_SEEDS_WP[FL_SEEDS_TOPO_ADD][w];
        sc->wp_ms[w] = (uint16_t)(360u + w * 120u);
    }
}

void fl_seeds_eval_wp_cfg(const fl_seeds_cfg_t *sc, uint32_t topo,
                          float morph01, fl_seeds_wp_t *out)
{
    float pos = fl_seeds_clampf(morph01, 0.0f, 1.0f) * 3.0f;
    uint32_t seg = (uint32_t)pos;
    float frac, t;
    const fl_seeds_wp_t *a, *b;
    uint32_t k;

    if (seg > 2u) {
        seg = 2u;
    }
    frac = pos - (float)seg;
    t = frac * frac * (3.0f - 2.0f * frac);
    if (sc != NULL && sc->custom_wp_en) {
        a = &sc->wp[seg];
        b = &sc->wp[seg + 1u];
    } else {
        a = &FL_SEEDS_WP[topo % FL_SEEDS_TOPO_N][seg];
        b = &FL_SEEDS_WP[topo % FL_SEEDS_TOPO_N][seg + 1u];
    }

    for (k = 0u; k < FL_SEEDS_OSC_N; ++k) {
        out->ratio[k] = a->ratio[k] + t * (b->ratio[k] - a->ratio[k]);
        out->amp[k]   = a->amp[k]   + t * (b->amp[k]   - a->amp[k]);
    }
    out->mod_depth = a->mod_depth + t * (b->mod_depth - a->mod_depth);
    out->color     = a->color     + t * (b->color     - a->color);
}
