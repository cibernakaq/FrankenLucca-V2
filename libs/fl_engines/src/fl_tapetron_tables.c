/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 tapetron_kernel.h) */
/* 10 tape strip specs and 4-lane SIMD formant SVF strip evaluator for TAPE-TRON. */

#include "fl_tapetron_internal.h"

const fl_tt_strip_spec_t FL_TT_STRIPS[FL_TT_STRIP_N] = {
    { { 0.0f,  0.0042f, -0.0039f }, 0.72f, 0.14f, 0.36f, 0.28f, 0.08f,
      { 430.0f, 1140.0f, 2720.0f }, { 0.42f, 0.34f, 0.38f }, { 0.56f, 0.52f, 0.44f }, 0.36f,
      1950.0f, 0.14f, 0.055f, 0.045f, 0.050f, 0.0f, 0.0f, 1.95f, 3u, 0u, 0u, 0u },
    { { 0.0f,  0.0012f,  0.0000f }, 0.10f, 0.08f, 0.46f, 0.92f, 0.04f,
      { 520.0f, 1260.0f, 2450.0f }, { 0.52f, 0.46f, 0.50f }, { 0.45f, 0.30f, 0.22f }, 0.62f,
      1680.0f, 0.32f, 0.075f, 0.068f, 0.035f, 0.0f, 0.0f, 1.18f, 1u, 0u, 0u, 0u },
    { { 0.0f,  0.0031f, -0.0028f }, 0.80f, 0.18f, 0.40f, 0.32f, 0.00f,
      { 215.0f, 560.0f,  1440.0f }, { 0.40f, 0.36f, 0.42f }, { 0.66f, 0.56f, 0.34f }, 0.36f,
      980.0f,  0.12f, 0.060f, 0.036f, 0.045f, 0.0f, 0.0f, 1.98f, 2u, 0u, 0u, 0u },
    { { 0.0f,  0.0064f, -0.0058f }, 0.54f, 0.22f, 0.44f, 0.42f, 0.05f,
      { 620.0f, 1140.0f, 2580.0f }, { 0.26f, 0.24f, 0.30f }, { 0.72f, 0.60f, 0.40f }, 0.24f,
      1450.0f, 0.08f, 0.080f, 0.060f, 0.060f, 0.0f, 0.0f, 2.30f, 3u, 0u, 0u, 0u },
    { { 0.0f,  0.0050f, -0.0046f }, 0.42f, 0.18f, 0.47f, 0.56f, 0.10f,
      { 460.0f, 1580.0f, 3120.0f }, { 0.26f, 0.26f, 0.32f }, { 0.62f, 0.64f, 0.46f }, 0.30f,
      2150.0f, 0.10f, 0.065f, 0.055f, 0.050f, 0.0f, 0.0f, 1.80f, 3u, 0u, 0u, 0u },
    { { 0.0f,  0.0028f, -0.0025f }, 0.86f, 0.24f, 0.34f, 0.16f, 0.04f,
      { 480.0f, 1080.0f, 2100.0f }, { 0.44f, 0.36f, 0.44f }, { 0.52f, 0.58f, 0.40f }, 0.42f,
      1320.0f, 0.10f, 0.035f, 0.025f, 0.055f, 0.0f, 0.0f, 2.05f, 2u, 0u, 0u, 0u },
    { { 0.0f,  0.0052f, -0.0048f }, 0.70f, 0.16f, 0.40f, 0.30f, 0.24f,
      { 360.0f, 1020.0f, 2240.0f }, { 0.42f, 0.38f, 0.42f }, { 0.60f, 0.52f, 0.42f }, 0.38f,
      1650.0f, 0.10f, 0.065f, 0.040f, 0.055f, 0.0f, 0.0f, 2.02f, 3u, 0u, 1u, 0u },
    { { 0.0f,  0.0018f,  0.0000f }, 0.00f, 0.00f, 0.50f, 1.00f, 0.00f,
      { 780.0f, 1950.0f, 3400.0f }, { 0.55f, 0.50f, 0.55f }, { 0.38f, 0.30f, 0.24f }, 0.72f,
      2400.0f, 0.18f, 0.018f, 0.008f, 0.0f,   2.80f, 0.18f, 1.48f, 2u, 1u, 0u, 0u },
    { { 0.0f,  0.0020f,  0.0000f }, 0.38f, 0.68f, 0.31f, 0.26f, 0.00f,
      { 520.0f, 1120.0f, 2380.0f }, { 0.32f, 0.26f, 0.34f }, { 0.46f, 0.68f, 0.44f }, 0.32f,
      1800.0f, 0.16f, 0.032f, 0.030f, 0.030f, 0.0f, 0.0f, 1.18f, 2u, 0u, 0u, 0u },
    { { 0.0f,  0.0026f,  0.0000f }, 0.62f, 0.30f, 0.24f, 0.42f, 0.14f,
      { 265.0f, 960.0f,  2480.0f }, { 0.38f, 0.34f, 0.44f }, { 0.58f, 0.54f, 0.36f }, 0.44f,
      2750.0f, 0.26f, 0.015f, 0.005f, 0.0f,   2.20f, 0.0f, 2.15f, 2u, 0u, 0u, 0u }
};

static const FL_ALIGN16 float FL_TT_MALLET_RAT[4]     = { 1.0f, 2.0f, 3.0f, 4.0f };
static const FL_ALIGN16 float FL_TT_MALLET_AMP[4]     = { 0.76f, 0.34f, 0.16f, 0.10f };
static const FL_ALIGN16 float FL_TT_MALLET_INV_DEC[4] = { 1.0f / 1.00f, 1.0f / 0.65f, 1.0f / 0.38f, 1.0f / 0.22f };

static float fl_tt_polyblep_idt(float p, float dt, float idt)
{
    if (dt <= 1e-6f || dt >= 0.49f) { return 0.0f; }
    if (p < dt) {
        float t = p * idt;
        return t + t - t * t - 1.0f;
    }
    if (p > 1.0f - dt) {
        float t = (p - 1.0f) * idt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static float fl_tt_tri_blamp_idt(float p, float dt, float idt)
{
    float y = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
    if (dt > 0.0f && dt < 0.5f) {
        float k = (4.0f / 3.0f) * dt;
        float d0 = p < 0.5f ? p : (1.0f - p);
        float d1 = p > 0.5f ? (p - 0.5f) : (0.5f - p);
        if (d0 < dt) { float c = 1.0f - d0 * idt; y += k * c * c * c; }
        if (d1 < dt) { float c = 1.0f - d1 * idt; y -= k * c * c * c; }
    }
    return y;
}

void fl_tt_build_strip_coef(const fl_tt_strip_spec_t *sp, float fs, float inv_fs,
                            fl_tt_strip_coef_t *c)
{
    uint32_t k;
    for (k = 0u; k < 3u; ++k) {
        float fc = flm_clampf(sp->f_hz[k], 60.0f, fs * 0.42f);
        float g  = flm_tanf(FLM_PI * fc * inv_fs);
        float qk = sp->f_q[k];
        float a1 = 1.0f / (1.0f + g * (g + qk));
        c->a1[k] = a1;
        c->a2[k] = g * a1;
        c->a3[k] = g * c->a2[k];
    }
    {
        float fc = flm_clampf(sp->chiff_hz, 120.0f, fs * 0.42f);
        float g  = flm_tanf(FLM_PI * fc * inv_fs);
        float a1 = 1.0f / (1.0f + g * (g + 0.48f));
        c->n_a1 = a1;
        c->n_a2 = g * a1;
        c->n_a3 = g * c->n_a2;
    }
}

void fl_tt_strip_env_init(fl_tt_strip_env_t *e, const fl_tt_strip_spec_t *sp,
                          float note_t, float inv_fs)
{
    if (sp->swell_tau > 1e-4f) {
        e->swell_e = flm_expf(-note_t / sp->swell_tau);
        e->swell_r = flm_expf(-inv_fs / sp->swell_tau);
    } else {
        e->swell_e = 0.0f;
        e->swell_r = 0.0f;
    }
    if (sp->decay_tau > 1e-4f) {
        e->dec_e = flm_expf(-note_t / sp->decay_tau);
        e->dec_r = flm_expf(-inv_fs / sp->decay_tau);
        e->br_e  = flm_expf(-note_t / 0.14f);
        e->br_r  = flm_expf(-inv_fs / 0.14f);
    } else {
        e->dec_e = 1.0f;
        e->dec_r = 1.0f;
        e->br_e  = 0.0f;
        e->br_r  = 0.0f;
    }
    if (sp->chiff_tau > 1e-4f) {
        e->chf_e = flm_expf(-note_t / sp->chiff_tau);
        e->chf_r = flm_expf(-inv_fs / sp->chiff_tau);
    } else {
        e->chf_e = 0.0f;
        e->chf_r = 0.0f;
    }
}

void fl_tt_strip_reg_load(fl_tt_strip_reg_t *sr, const fl_tt_strip_spec_t *sp,
                          const fl_tt_strip_coef_t *sc, const fl_tt_strip_env_t *ev,
                          const float ph[3], const float svf[3][2], const float nsvf[2],
                          float note_t, float inv_fs)
{
    FL_ALIGN16 float a1[4], a2[4], a3[4], fg[4], s1[4], s2[4];
    uint32_t k;
    (void)ev;
    a1[0] = sc->a1[0]; a1[1] = sc->a1[1]; a1[2] = sc->a1[2]; a1[3] = 0.0f;
    a2[0] = sc->a2[0]; a2[1] = sc->a2[1]; a2[2] = sc->a2[2]; a2[3] = 0.0f;
    a3[0] = sc->a3[0]; a3[1] = sc->a3[1]; a3[2] = sc->a3[2]; a3[3] = 0.0f;
    fg[0] = sp->f_gain[0]; fg[1] = sp->f_gain[1]; fg[2] = sp->f_gain[2]; fg[3] = 0.0f;
    s1[0] = svf[0][0]; s1[1] = svf[1][0]; s1[2] = svf[2][0]; s1[3] = 0.0f;
    s2[0] = svf[0][1]; s2[1] = svf[1][1]; s2[2] = svf[2][1]; s2[3] = 0.0f;

    sr->v_a1   = fl_vload4(a1);
    sr->v_a2   = fl_vload4(a2);
    sr->v_a3   = fl_vload4(a3);
    sr->v_fg   = fl_vload4(fg);
    sr->svf_s1 = fl_vload4(s1);
    sr->svf_s2 = fl_vload4(s2);
    sr->nsvf0  = nsvf[0];
    sr->nsvf1  = nsvf[1];
    sr->v_rat  = fl_vload4(FL_TT_MALLET_RAT);
    sr->v_amp  = fl_vload4(FL_TT_MALLET_AMP);

    if (sp->is_mallet) {
        fl_f32x4_t v_inv_d = fl_vload4(FL_TT_MALLET_INV_DEC);
        if (sp->decay_tau > 1e-5f) {
            float inv_tau = -1.0f / sp->decay_tau;
            sr->v_dp   = fl_vexp_4(fl_vmul4(fl_vsplat4(note_t * inv_tau), v_inv_d));
            sr->v_dp_r = fl_vexp_4(fl_vmul4(fl_vsplat4(inv_fs * inv_tau), v_inv_d));
        } else {
            sr->v_dp   = fl_vexp_4(fl_vmul4(fl_vsplat4(-20.0f), v_inv_d));
            sr->v_dp_r = fl_vsplat4(1.0f);
        }
    } else {
        sr->v_dp   = fl_vsplat4(0.0f);
        sr->v_dp_r = fl_vsplat4(1.0f);
    }

    for (k = 0u; k < 3u; ++k) {
        float m = 1.0f + sp->det_st[k];
        if (k == 2u && sp->is_oct_up) { m *= 2.0f; }
        sr->ph[k]      = ph[k];
        sr->mul[k]     = m;
        sr->inv_mul[k] = 1.0f / m;
    }
    sr->norm      = (sp->layers == 3u) ? 0.54f : ((sp->layers == 2u) ? 0.66f : 0.92f);
    sr->has_saw   = (sp->saw_amt > 0.001f);
    sr->has_pls   = (sp->pls_amt > 0.001f);
    sr->has_oct   = (sp->oct_amt > 0.001f);
    sr->has_swell = (sp->swell_tau > 1e-4f);
    sr->has_decay = (sp->decay_tau > 1e-4f);
    sr->has_chiff = (sp->chiff_tau > 1e-4f);
}

void fl_tt_strip_reg_store(const fl_tt_strip_reg_t *sr, float ph[3],
                           float svf[3][2], float nsvf[2])
{
    FL_ALIGN16 float s1[4], s2[4];
    uint32_t k;
    fl_vstore4(s1, sr->svf_s1);
    fl_vstore4(s2, sr->svf_s2);
    for (k = 0u; k < 3u; ++k) {
        ph[k]     = sr->ph[k];
        svf[k][0] = s1[k];
        svf[k][1] = s2[k];
    }
    nsvf[0] = sr->nsvf0;
    nsvf[1] = sr->nsvf1;
}

float fl_tt_eval_strip_fast(const fl_tt_strip_spec_t *sp, const fl_tt_strip_coef_t *sc,
                            fl_tt_strip_env_t *ev, fl_tt_strip_reg_t *sr,
                            float dt_base, float inv_dt_base, float wn,
                            float chf_mech_scale, float trem_lfo, float *out_side)
{
    uint32_t k;
    float osc = 0.0f, side_osc = 0.0f;
    float swell      = sr->has_swell ? (0.62f + 0.38f * (1.0f - ev->swell_e)) : 1.0f;
    float env_dec    = sr->has_decay ? ev->dec_e : 1.0f;
    float bright_env = sr->has_decay ? (0.28f + 0.72f * ev->br_e) : swell;
    float chf_env    = sr->has_chiff ? ev->chf_e : 0.0f;
    float chf_lvl, n_v3, n_v1, n_v2, chiff_sig, exc, fmt_sum, body;
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_two  = fl_vsplat4(2.0f);
    const fl_f32x4_t v_n6   = fl_vsplat4(-6.0f);
    const fl_f32x4_t v_p6   = fl_vsplat4(6.0f);
    fl_f32x4_t v_v3, v_v1, v_v2;

    ev->swell_e *= ev->swell_r;
    ev->dec_e   *= ev->dec_r;
    ev->br_e    *= ev->br_r;
    ev->chf_e   *= ev->chf_r;

    if (sp->is_mallet) {
        const fl_f32x4_t v_one = fl_vsplat4(1.0f);
        float p0 = fl_tt_wrap01_inc(sr->ph[0] + dt_base);
        float p1 = fl_tt_wrap01_inc(sr->ph[1] + dt_base * sr->mul[1]);
        fl_f32x4_t v_rdt, v_aa, v_sa, v_sb, v_wt;
        sr->ph[0] = p0;
        sr->ph[1] = p1;
        v_rdt = fl_vmul4(sr->v_rat, fl_vsplat4(dt_base));
        v_aa  = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.46f), v_rdt), fl_vsplat4(1.0f / 0.12f)), v_zero, v_one);
        v_sa  = fl_vsin_turns4(fl_vmul4(fl_vsplat4(p0), sr->v_rat));
        v_sb  = fl_vsin_turns4(fl_vmul4(fl_vsplat4(p1), sr->v_rat));
        v_wt  = fl_vmul4(fl_vmul4(sr->v_amp, sr->v_dp), v_aa);
        sr->v_dp = fl_vmul4(sr->v_dp, sr->v_dp_r);
        osc = fl_vhsum4(fl_vmul4(fl_vmul4(fl_vadd4(v_sa, v_sb), fl_vsplat4(0.5f)), v_wt));
        side_osc = fl_vhsum4(fl_vmul4(fl_vmul4(fl_vsub4(v_sa, v_sb), fl_vsplat4(0.35f)), v_wt));
        osc *= (1.0f - sp->trem_depth * (0.5f + 0.5f * trem_lfo));
    } else {
        float norm = sr->norm;
        float saw_w = sp->saw_amt * bright_env;
        for (k = 0u; k < sp->layers; ++k) {
            float raw_dt = dt_base * sr->mul[k];
            float dtk = (raw_dt <= 0.45f) ? raw_dt : 0.45f;
            float idt = (raw_dt <= 0.45f) ? (inv_dt_base * sr->inv_mul[k]) : (1.0f / 0.45f);
            float p = fl_tt_wrap01_inc(sr->ph[k] + dtk);
            float w;
            sr->ph[k] = p;
            w = sp->tri_amt * fl_tt_tri_blamp_idt(p, dtk, idt);
            if (sr->has_saw) {
                w += saw_w * ((2.0f * p - 1.0f) - fl_tt_polyblep_idt(p, dtk, idt));
            }
            if (sr->has_pls) {
                float p2 = p - sp->pls_pw;
                float s;
                if (p2 < 0.0f) { p2 += 1.0f; }
                s = (p < sp->pls_pw) ? 1.0f : -1.0f;
                s += fl_tt_polyblep_idt(p, dtk, idt);
                s -= fl_tt_polyblep_idt(p2, dtk, idt);
                w += sp->pls_amt * s;
            }
            if (sr->has_oct && dtk < 0.22f) {
                w += sp->oct_amt * fl_tt_sin_turns_f(p + p);
            }
            w *= norm;
            osc += w;
            if (k == 1u) { side_osc += w * 0.45f; }
            else if (k == 2u) { side_osc -= w * 0.45f; }
        }
        osc *= env_dec;
        side_osc *= env_dec;
    }

    chf_lvl = (sp->chiff_amt * chf_mech_scale * chf_env + sp->air_amt) * env_dec;
    n_v3 = wn - sr->nsvf1;
    n_v1 = sc->n_a1 * sr->nsvf0 + sc->n_a2 * n_v3;
    n_v2 = sr->nsvf1 + sc->n_a2 * sr->nsvf0 + sc->n_a3 * n_v3;
    sr->nsvf0 = flm_clampf(2.0f * n_v1 - sr->nsvf0, -4.0f, 4.0f);
    sr->nsvf1 = flm_clampf(2.0f * n_v2 - sr->nsvf1, -4.0f, 4.0f);
    chiff_sig = n_v1 * chf_lvl * 0.55f;

    exc = osc + chiff_sig * 0.65f;
    v_v3 = fl_vsub4(fl_vsplat4(exc), sr->svf_s2);
    v_v1 = fl_vfma4(sr->v_a1, sr->svf_s1, fl_vmul4(sr->v_a2, v_v3));
    v_v2 = fl_vfma4(sr->v_a2, sr->svf_s1, fl_vfma4(sr->v_a3, v_v3, sr->svf_s2));
    sr->svf_s1 = fl_vclamp4(fl_vfma4(v_two, v_v1, fl_vsub4(v_zero, sr->svf_s1)), v_n6, v_p6);
    sr->svf_s2 = fl_vclamp4(fl_vfma4(v_two, v_v2, fl_vsub4(v_zero, sr->svf_s2)), v_n6, v_p6);
    fmt_sum = fl_vhsum4(fl_vmul4(v_v1, sr->v_fg));

    body = (osc * sp->dry_body + fmt_sum * 0.72f + chiff_sig * 0.45f) * sp->gain_trim;
    *out_side = (side_osc * 0.55f + (n_v1 * chf_lvl * 0.14f)) * sp->gain_trim;
    return body;
}
