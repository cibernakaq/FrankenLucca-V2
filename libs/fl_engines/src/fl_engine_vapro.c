/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 vapro_kernel.h) */
/* #56 VA PRO: 3 PolyBLEP/PolyBLAMP VCOs + Sub + Pink/White Noise + Thermal Drift
 * + 2x HIIR elliptic oversampling + NR2 nonlinear ZDF filters + cubic ADAA2. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_orig_wdf.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_VAPRO_FLT_N 8u

typedef struct fl_vapro_state {
    uint32_t      ph1, ph2, ph3, sub_ph;
    uint32_t      rng;
    float         pink_b0, pink_b1, pink_b2;
    float         drift_pit1, drift_pit2, drift_pit3, drift_cut;
    float         sync_next_blep;
    float         flt_s1, flt_s2, flt_s3, flt_s4;
    float         flt_fb1, flt_fb2, flt_fb3;
    float         rms_sq;
    float         agc_g;
    float         agc_tgt;
    float         dc_x, dc_y;
    flm_adaa2_t   adaa_out;
    flm_hiir_2x_t hiir_up;
    flm_hiir_2x_t hiir_dn;
} fl_vapro_state_t;

typedef struct fl_vapro_params {
    uint32_t inc1, inc2, inc3, sub_inc;
    float    dt1, dt2, dt3, dts;
    float    shp01, pw;
    float    shp2_01, pw2;
    float    shp3_01, pw3;
    float    v1_w, v2_w, v3_w, tri_norm;
    float    fm_amt, rm_amt;
    float    sub_lvl, sub_sq, nz_lvl;
    uint8_t  sync_on;
    uint8_t  vco3_active;
} fl_vapro_params_t;

static uint32_t fl_vapro_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6D2B79F5u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static float fl_vapro_polyblep(float p, float dt)
{
    if (dt <= 1e-6f) {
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

static float fl_vapro_pulse_blep(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = p - pw;
    if (p2 < 0.0f) {
        p2 += 1.0f;
    }
    s += fl_vapro_polyblep(p, dt);
    s -= fl_vapro_polyblep(p2, dt);
    return s;
}

static float fl_vapro_eval_vco(float p, float dt, float shp01, float pw)
{
    if (shp01 <= 0.5f) {
        float t = shp01 * 2.0f;
        float tri = flm_tri_blamp(p, dt);
        float saw;
        if (t <= 0.002f) {
            return tri;
        }
        saw = (2.0f * p - 1.0f) - fl_vapro_polyblep(p, dt);
        return tri + t * (saw - tri);
    }
    {
        float u = (shp01 - 0.5f) * 2.0f;
        float mix_p = fl_vp_clampf(u * 2.5f, 0.0f, 1.0f);
        float pulse = fl_vapro_pulse_blep(p, dt, pw);
        float saw;
        if (mix_p >= 0.998f) {
            return pulse;
        }
        saw = (2.0f * p - 1.0f) - fl_vapro_polyblep(p, dt);
        return saw + mix_p * (pulse - saw);
    }
}

static uint32_t fl_vapro_dt_to_inc(float dt)
{
    float d = fl_vp_clampf(dt, 1e-6f, 0.48f);
    return (uint32_t)(d * 4294967296.0f);
}

static float fl_vapro_osc_tick(fl_vapro_state_t *st, const fl_vapro_params_t *p, float *vco3_out)
{
    uint32_t ph1_cur = st->ph1;
    uint32_t ph2_cur = st->ph2;
    float p1 = (float)ph1_cur * (1.0f / 4294967296.0f);
    float p2 = (float)ph2_cur * (1.0f / 4294967296.0f);
    float vco3 = 0.0f;
    float p1_eff;
    float vco1;
    float vco2;
    uint32_t ph1_next;
    uint32_t ph2_next;
    float sig;

    if (p->vco3_active) {
        float p3 = (float)st->ph3 * (1.0f / 4294967296.0f);
        vco3 = fl_vapro_eval_vco(p3, p->dt3, p->shp3_01, p->pw3);
        st->ph3 += p->inc3;
    }

    p1_eff = p1;
    if (p->fm_amt > 0.0f) {
        p1_eff += vco3 * (p->fm_amt * 0.42f);
        if (p1_eff < 0.0f) { p1_eff += 1.0f; }
        if (p1_eff >= 1.0f) { p1_eff -= 1.0f; }
    }
    vco1 = fl_vapro_eval_vco(p1_eff, p->dt1, p->shp01, p->pw);
    if (p->rm_amt > 0.0f) {
        vco1 = vco1 + p->rm_amt * (vco1 * vco3 - vco1);
    }

    if (p->sync_on) {
        vco2 = fl_vapro_eval_vco(p2, p->dt2, p->shp2_01, p->pw2) + st->sync_next_blep;
        st->sync_next_blep = 0.0f;
    } else {
        vco2 = fl_vapro_eval_vco(p2, p->dt2, p->shp2_01, p->pw2);
    }

    ph1_next = ph1_cur + p->inc1;
    ph2_next = ph2_cur + p->inc2;

    if (p->sync_on && ph1_next < ph1_cur) {
        float frac = (float)ph1_next / (float)(p->inc1 ? p->inc1 : 1u);
        float remain = 1.0f - frac;
        uint32_t ph2_at = ph2_cur + (uint32_t)(remain * (float)p->inc2);
        float v_before = fl_vapro_eval_vco((float)ph2_at * (1.0f / 4294967296.0f), 0.0f, p->shp2_01, p->pw2);
        float v_after  = fl_vapro_eval_vco(0.0f, 0.0f, p->shp2_01, p->pw2);
        float jump = (v_after - v_before) * 0.5f;
        vco2 += jump * flm_blep_before(-remain);
        st->sync_next_blep = jump * flm_blep_after(frac);
        ph2_next = (uint32_t)(frac * (float)p->inc2);
    }

    st->ph1 = ph1_next;
    st->ph2 = ph2_next;

    sig = (p->v1_w * vco1 + p->v2_w * vco2 + p->v3_w * vco3) * p->tri_norm;

    if (p->sub_lvl > 0.001f) {
        float ps = (float)st->sub_ph * (1.0f / 4294967296.0f);
        float st_tri = flm_tri_blamp(ps, p->dts);
        float sq = (p->sub_sq > 0.001f) ? fl_vapro_pulse_blep(ps, p->dts, 0.5f) : st_tri;
        sig += p->sub_lvl * (st_tri + p->sub_sq * (sq - st_tri));
        st->sub_ph += p->sub_inc;
    }

    if (p->nz_lvl > 0.001f) {
        float wn = (float)((int32_t)(fl_vapro_rng(&st->rng) >> 16u) - 32768) * (1.0f / 32768.0f);
        float pink;
        st->pink_b0 = 0.99765f * st->pink_b0 + wn * 0.0990460f;
        st->pink_b1 = 0.96300f * st->pink_b1 + wn * 0.2965164f;
        st->pink_b2 = 0.57000f * st->pink_b2 + wn * 1.0526913f;
        pink = (st->pink_b0 + st->pink_b1 + st->pink_b2 + wn * 0.1848f) * 0.22f;
        sig += p->nz_lvl * (pink * 0.72f + wn * 0.28f);
    }

    if (vco3_out != NULL) {
        *vco3_out = vco3;
    }
    return sig;
}

static float fl_vapro_filter_step(fl_vapro_state_t *st, uint32_t model,
                                  float in, float g, float reso, float drive)
{
    switch (model) {
    case 0u:
        return fl_nr2_ladder_tick(&st->flt_s1, &st->flt_s2, &st->flt_s3, &st->flt_s4,
                                  in, g, reso, drive, 0.65f);
    case 1u:
        return fl_nr2_diode_tick(&st->flt_s1, &st->flt_s2, &st->flt_s3, &st->flt_s4,
                                 &st->flt_fb1, &st->flt_fb2, &st->flt_fb3,
                                 in, g, reso, drive, 0.18f);
    case 2u:
        return fl_nr2_k35_tick(&st->flt_s1, &st->flt_s2, &st->flt_s3,
                               in, g, reso, drive, 0.12f, 0u);
    default:
        return fl_nr2_sem_tick(&st->flt_s1, &st->flt_s2, in, g, reso, 0.0f, 0);
    }
}

static void vapro_v_init(void *state, const void *shared, double sample_rate)
{
    fl_vapro_state_t *st = (fl_vapro_state_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(st, 0, sizeof(*st));
    st->rng = 0x12345679u;
    st->rms_sq = 0.045f;
    st->agc_g = 1.0f;
    st->agc_tgt = 1.0f;
    flm_adaa2_init(&st->adaa_out);
    flm_hiir_2x_init(&st->hiir_up);
    flm_hiir_2x_init(&st->hiir_dn);
}

static void vapro_v_note_on(void *state, const void *shared,
                            const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_vapro_state_t *st = (fl_vapro_state_t *)state;
    uint32_t ph0 = seed * 0x9E3779B9u;
    (void)shared;
    (void)ctx;
    if (st == NULL) {
        return;
    }
    st->ph1 = ph0;
    st->ph2 = ph0 + 0x40000000u;
    st->ph3 = ph0 + 0x80000000u;
    st->sub_ph = ph0 >> 1u;
    st->rng = seed ? seed : 0x12345679u;
    st->sync_next_blep = 0.0f;
    st->flt_s1 = st->flt_s2 = st->flt_s3 = st->flt_s4 = 0.0f;
    st->flt_fb1 = st->flt_fb2 = st->flt_fb3 = 0.0f;
    st->rms_sq = 0.045f;
    st->agc_g = 1.0f;
    st->agc_tgt = 1.0f;
    st->dc_x = st->dc_y = 0.0f;
    flm_adaa2_init(&st->adaa_out);
    flm_hiir_2x_init(&st->hiir_up);
    flm_hiir_2x_init(&st->hiir_dn);
}

static void vapro_v_render(void *state, const void *shared,
                           const fl_engine_render_ctx_t *ctx,
                           float *out_l, float *out_r, uint32_t frames)
{
    fl_vapro_state_t *st = (fl_vapro_state_t *)state;
    fl_vapro_params_t p;
    float fs;
    float f1_hz;
    float f2_hz;
    float m_shape, m_detune, m_subnz, m_cut, m_res, m_mdl, m_drv, m_pwm;
    float cut_hz;
    float g;
    float reso;
    float drive;
    uint32_t model;
    float dc_x;
    float dc_y;
    float agc;
    float dagc;
    float blk_sq = 0.0f;
    float inv_n;
    uint32_t i;
    (void)shared;

    if (st == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    m_shape  = ctx->macro[0];
    m_detune = ctx->macro[1];
    m_subnz  = ctx->macro[2];
    m_cut    = fl_vp_clampf(ctx->macro[3] + ctx->mod_cutoff, 0.0f, 1.0f);
    m_res    = ctx->macro[4];
    m_mdl    = ctx->macro[5];
    m_drv    = ctx->macro[6];
    m_pwm    = ctx->macro[7];

    memset(&p, 0, sizeof(p));
    f1_hz = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));
    p.dt1 = fl_vp_clampf(f1_hz / fs, 1e-6f, 0.44f);
    f2_hz = f1_hz * flm_exp2f((m_detune * 18.0f) * (1.0f / 1200.0f));
    p.dt2 = fl_vp_clampf(f2_hz / fs, 1e-6f, 0.44f);
    p.dt3 = fl_vp_clampf((f1_hz * 0.5f) / fs, 1e-6f, 0.44f);
    p.dts = fl_vp_clampf((f1_hz * 0.5f) / fs, 1e-6f, 0.44f);
    p.inc1 = fl_vapro_dt_to_inc(p.dt1);
    p.inc2 = fl_vapro_dt_to_inc(p.dt2);
    p.inc3 = fl_vapro_dt_to_inc(p.dt3);
    p.sub_inc = fl_vapro_dt_to_inc(p.dts);

    p.shp01 = m_shape;
    p.shp2_01 = m_shape;
    p.shp3_01 = 0.0f;
    p.pw = fl_vp_clampf(0.5f + (m_pwm - 0.5f) * 0.72f, 0.12f, 0.88f);
    p.pw2 = p.pw;
    p.pw3 = 0.5f;

    p.v1_w = 0.65f;
    p.v2_w = (m_detune > 0.01f) ? 0.55f : 0.0f;
    p.v3_w = 0.0f;
    p.tri_norm = 1.0f / (p.v1_w + p.v2_w);
    p.sync_on = (m_detune > 0.85f) ? 1u : 0u;
    p.vco3_active = 0u;
    p.sub_lvl = fl_vp_clampf(m_subnz * 0.5f, 0.0f, 0.5f);
    p.sub_sq = 0.35f;
    p.nz_lvl = (m_subnz > 0.6f) ? ((m_subnz - 0.6f) * 0.45f) : 0.0f;

    cut_hz = 80.0f * flm_exp2f(m_cut * 7.6f); /* 80 Hz .. ~15.5 kHz */
    if (cut_hz > fs * 0.42f) {
        cut_hz = fs * 0.42f;
    }
    g = flm_tanf(FLM_PI * cut_hz / (2.0f * fs));
    reso = fl_vp_clampf(m_res * 0.75f, 0.0f, 0.92f);
    drive = 0.8f + m_drv * 1.4f;
    model = (uint32_t)(m_mdl * 3.99f);

    inv_n = 1.0f / (float)frames;
    agc = st->agc_g;
    dagc = (st->agc_tgt - agc) * inv_n;
    dc_x = st->dc_x;
    dc_y = st->dc_y;

    for (i = 0u; i < frames; ++i) {
        float sig = fl_vapro_osc_tick(st, &p, NULL);
        float u0, u1, f0, f1, y;
        float s0, s1;
        flm_hiir_2x_up(&st->hiir_up, sig, &u0, &u1);
        f0 = fl_vapro_filter_step(st, model, u0, g, reso, drive);
        f1 = fl_vapro_filter_step(st, model, u1, g, reso, drive);
        blk_sq += f0 * f0;
        s0 = flm_softclip_adaa2(f0 * agc, &st->adaa_out);
        s1 = flm_softclip_adaa2(f1 * agc, &st->adaa_out);
        y = flm_hiir_2x_down(&st->hiir_dn, s0, s1);
        {
            float dc = y - dc_x + 0.9965f * dc_y;
            dc_x = y;
            dc_y = dc;
            y = fl_vp_clampf(dc, -1.0f, 1.0f);
        }
        if (!isfinite(y)) {
            y = 0.0f;
        }
        out_l[i] = y;
        out_r[i] = y;
        agc += dagc;
    }

    {
        float blk_ms = blk_sq * inv_n;
        float rms_est;
        float tgt;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) {
            blk_ms = 0.045f;
        }
        st->rms_sq = fl_vp_flushf(st->rms_sq + 0.10f * (blk_ms - st->rms_sq));
        rms_est = flm_sqrtf(st->rms_sq + 1e-6f);
        tgt = 0.45f / (rms_est > 0.08f ? rms_est : 0.08f);
        st->agc_tgt = fl_vp_clampf(tgt, 0.70f, 2.20f);
        st->agc_g = fl_vp_flushf(agc);
    }

    st->dc_x = fl_vp_flushf(dc_x);
    st->dc_y = fl_vp_flushf(dc_y);
    st->pink_b0 = fl_vp_flushf(st->pink_b0);
    st->pink_b1 = fl_vp_flushf(st->pink_b1);
    st->pink_b2 = fl_vp_flushf(st->pink_b2);
    st->sync_next_blep = fl_vp_flushf(st->sync_next_blep);
}

const fl_engine_vtable_t fl_vtable_vapro = {
    FL_ENGINE_ABI_VERSION,
    "fl.vapro",
    "VA PRO",
    0u,
    sizeof(fl_vapro_state_t),
    NULL,
    vapro_v_init,
    vapro_v_note_on,
    vapro_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_vapro_vtable(void)
{
    return &fl_vtable_vapro;
}
