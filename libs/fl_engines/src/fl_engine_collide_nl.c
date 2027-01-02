/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 collide_nl_kernel.h) */
/* #86 COLLIDE-NL: Bilbao SAV Nonlinear Collision & Cubic Duffing Spring. */

#include "fl_collide_nl_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static float fl_cnl_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static float fl_cnl_sin_turns(float ph)
{
    float x = (ph - flm_floorf(ph + 0.5f)) * FLM_TAU;
    float x2 = x * x;
    float p = 1.345176048e-10f;
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}

static float fl_cnl_fast_expf(float x)
{
    const float log2e = 1.44269504088896f;
    float n, red, y, fl, f, p;
    uint32_t bits = 0u;
    if (x < -87.3f) { return 0.0f; }
    if (x > 88.7f) { x = 88.7f; }
    n = flm_floorf(x * log2e + 0.5f);
    red = (x - n * 0.693145752f) - n * 1.42860677e-6f;
    y = n + red * log2e;
    if (y < -126.0f) { return 0.0f; }
    if (y > 127.0f) { y = 127.0f; }
    fl = flm_floorf(y + 0.5f);
    f = y - fl;
    p = 1.534580891e-04f;
    p = p * f + 1.339993158e-03f;
    p = p * f + 9.618488972e-03f;
    p = p * f + 5.550328776e-02f;
    p = p * f + 2.402264689e-01f;
    p = p * f + 6.931472057e-01f;
    p = p * f + 1.0f;
    memcpy(&bits, &p, sizeof(bits));
    bits += ((uint32_t)(int32_t)fl) << 23u;
    memcpy(&p, &bits, sizeof(p));
    return p;
}

static float fl_cnl_fast_tanhf(float x)
{
    float x2, num, den;
    if (x >= 4.5f) { return 1.0f; }
    if (x <= -4.5f) { return -1.0f; }
    x2 = x * x;
    num = x * (945.0f + x2 * (105.0f + x2));
    den = 945.0f + x2 * (420.0f + 15.0f * x2);
    return flm_clampf(num / den, -1.0f, 1.0f);
}

static fl_f32x4_t fl_cnl_ln_cosh4(fl_f32x4_t x)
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

static void fl_cnl_tanh_adaa1_pair(float xl, float xr,
                                   float *lx1, float *lF1,
                                   float *rx1, float *rF1,
                                   float *yl, float *yr)
{
    FL_ALIGN16 float xin[4]  = { xl, xr, 0.0f, 0.0f };
    FL_ALIGN16 float x1[4]   = { *lx1, *rx1, 0.0f, 0.0f };
    FL_ALIGN16 float f1p[4]  = { *lF1, *rF1, 0.0f, 0.0f };
    FL_ALIGN16 float f1o[4], yo[4];
    fl_f32x4_t v_x   = fl_vload4(xin);
    fl_f32x4_t v_x1  = fl_vload4(x1);
    fl_f32x4_t v_f1p = fl_vload4(f1p);
    fl_f32x4_t v_fx  = fl_cnl_ln_cosh4(v_x);
    fl_f32x4_t v_dx  = fl_vsub4(v_x, v_x1);
    fl_f32x4_t v_adx = fl_vabs4(v_dx);
    fl_f32x4_t v_mid = fl_vmul4(fl_vadd4(v_x, v_x1), fl_vsplat4(0.5f));
    fl_f32x4_t v_fb  = fl_vfast_tanh4(v_mid);
    fl_f32x4_t v_saf = fl_vselect_gt4(v_adx, fl_vsplat4(1e-2f), v_dx, fl_vsplat4(1.0f));
    fl_f32x4_t v_quo = fl_vdiv4(fl_vsub4(v_fx, v_f1p), v_saf);
    fl_f32x4_t v_y   = fl_vselect_gt4(v_adx, fl_vsplat4(1e-2f), v_quo, v_fb);
    fl_vstore4(f1o, v_fx);
    fl_vstore4(yo, v_y);
    *lx1 = xl; *lF1 = f1o[0]; *yl = yo[0];
    *rx1 = xr; *rF1 = f1o[1]; *yr = yo[1];
}

static float fl_cnl_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) { s = 0x434F4C4Cu; }
    s ^= s << 13u;
    s ^= s >> 17u;
    s ^= s << 5u;
    *rng = s;
    return ((float)(int32_t)(s >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
}

static void cnl_v_init(void *state, const void *shared, double sample_rate)
{
    fl_collide_nl_vst_t *vs = (fl_collide_nl_vst_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(vs, 0, sizeof(*vs));
    vs->rng = 0x434F4C4Cu;
    vs->poly_gain_prev = 1.0f;
}

static void cnl_v_note_on(void *state, const void *shared,
                          const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_collide_nl_vst_t *vs = (fl_collide_nl_vst_t *)state;
    float fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    float dt_v = flm_clampf(ctx->freq_hz / fs, 1e-5f, 0.38f);
    float prev_l = vs->inited ? vs->last_l : 0.0f;
    float prev_r = vs->inited ? vs->last_r : 0.0f;
    float prev_poly = vs->inited ? vs->poly_gain_prev : 1.0f;
    float stiff01 = ctx->macro[2];
    float pulse_len;
    float w0;
    float disp_scale;
    float disp_tgt;
    (void)shared;

    memset(vs, 0, sizeof(*vs));
    vs->inited = 1u;
    vs->rng = seed ? seed : 0x434F4C4Cu;
    vs->poly_gain_prev = (prev_poly > 0.0f) ? prev_poly : 1.0f;
    if (flm_fabsf(prev_l) > 1e-5f || flm_fabsf(prev_r) > 1e-5f) {
        vs->fade_l = prev_l;
        vs->fade_r = prev_r;
        vs->fade_rem = 128u;
    }

    fl_tpt_smooth_snap(&vs->sm_mass,  ctx->macro[1]);
    fl_tpt_smooth_snap(&vs->sm_stiff, ctx->macro[2]);
    fl_tpt_smooth_snap(&vs->sm_nl,    ctx->macro[3]);
    fl_tpt_smooth_snap(&vs->sm_col,   ctx->macro[4]);
    fl_tpt_smooth_snap(&vs->sm_damp,  ctx->macro[5]);
    fl_tpt_smooth_snap(&vs->sm_sc,    ctx->macro[6]);
    fl_tpt_smooth_snap(&vs->sm_wid,   ctx->macro[7]);

    vs->dt = dt_v;
    vs->vel01 = flm_clampf(ctx->velocity, 0.14f, 1.0f);
    vs->bow_ph = (float)(seed & 3u) * 0.25f;

    pulse_len = flm_clampf(30.0f - 12.0f * (0.5f * vs->vel01 + 0.5f * stiff01), 18.0f, 88.0f);
    vs->exc_phase = 0.0f;
    vs->exc_inc = 1.0f / pulse_len;

    w0 = 2.0f * flm_sinf(FLM_PI * flm_clampf(vs->dt, 0.0005f, 0.34f));
    disp_scale = flm_sqrtf(flm_clampf(vs->dt / 0.004f, 0.50f, 1.0f));
    disp_tgt = 0.40f * (0.58f + 0.42f * vs->vel01) * disp_scale;
    vs->exc_amp = (disp_tgt * w0) / (0.5f * pulse_len);
}

static void cnl_v_render(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx,
                         float *out_l, float *out_r, uint32_t n)
{
    static const FL_ALIGN16 float SIDE_WA0[4] = { -0.30f, 1.0f, -0.30f, 1.0f };
    static const FL_ALIGN16 float SIDE_WA1[4] = { -0.30f, 1.0f,  0.00f, 0.0f };
    static const FL_ALIGN16 float MONO_WB[4]  = {  1.00f, 0.0f,  1.00f, 0.0f };
    static const FL_ALIGN16 float SIDE_WB[4]  = {  0.00f, 2.0f,  0.00f, 2.0f };

    fl_collide_nl_vst_t *vs = (fl_collide_nl_vst_t *)state;
    float fs;
    float inv_fs;
    uint32_t topo_idx;
    const fl_collide_topo_spec_t *topo;
    float g_sm, g_wid;
    float mass_c, stiff_c, nl_c, col_c, damp_c, sc_c, wid_tgt;
    float f0;
    float kA[FL_COLLIDE_BODY_A], wA_rad[FL_COLLIDE_BODY_A], dampA[FL_COLLIDE_BODY_A];
    float kB[FL_COLLIDE_BODY_B], wB_rad[FL_COLLIDE_BODY_B], dampB[FL_COLLIDE_BODY_B];
    float sum_wA2 = 0.0f, sum_wB2 = 0.0f;
    float base_tau, fB_scale, w_ref, k_ref, inv_massB, M_eff;
    float k1, k3, k3_self, Kc, gap_base;
    float poly_tgt, poly_cur, poly_next, inv_n, d_poly;
    float topo_gain, vfs_tanh_m;
    float bow_tgt, stks_tgt, g_bow, bow_env, stks_env, bow_gain_k;
    float dc_r, pan_sgn;
    int is_stk_slp, use_k3_self;
    float half_sum_wA2, half_M_eff, M_eff_k1, inv_lin_den, inv_k_ref_eps;
    float buzz_pitch, col_buzz_c, one_third;
    float stk_swing_inc, stk_load_k, stk_v_mul, stk_Fc, stk_dF, stk_inv_vstr, stk_z_rate, stk_f_scale, stk_strike_n, stk_dt;
    FL_ALIGN16 float wA0_a[4], dA0_a[4], kA0_a[4], ampA0_a[4], vgA0_a[4];
    FL_ALIGN16 float wA1_a[4] = {0}, dA1_a[4] = {0}, kA1_a[4] = {0}, ampA1_a[4] = {0}, vgA1_a[4] = {0};
    FL_ALIGN16 float uA1_a[4] = {0}, vA1_a[4] = {0}, vgB_a[4];
    fl_f32x4_t v_wA0, v_dA0, v_kA0, v_ampA0, v_vgA0;
    fl_f32x4_t v_wA1, v_dA1, v_kA1, v_ampA1, v_vgA1;
    fl_f32x4_t v_sideWA0, v_sideWA1, v_wB, v_imB_wB, v_dB, v_kB, v_ampB, v_vgB, v_monoWB, v_sideWB;
    fl_f32x4_t v_neg4, v_pos4;
    fl_f32x4_t v_uA0, v_vA0, v_uA1, v_vA1, v_uB, v_vB;
    float vA0_cur, vB0_cur;
    float psi, psi_self, exc_phase, exc_inc, exc_amp, bow_ph, lugre_ph, lugre_z;
    float dc_xl, dc_yl, dc_xr, dc_yr, adaa_lx1, adaa_rx1, adaa_lF1, adaa_rF1;
    float fade_l, fade_r, last_l, last_r, n_lp;
    uint16_t fade_rem;
    uint32_t rng, k, i;
    (void)shared;

    if (vs == NULL || ctx == NULL || out_l == NULL || out_r == NULL || n == 0u) {
        return;
    }

    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    inv_fs = 1.0f / fs;
    topo_idx = (uint32_t)flm_clampi((int32_t)(ctx->macro[0] * (float)FL_COLLIDE_TOPOS), 0, (int32_t)FL_COLLIDE_TOPOS - 1);
    topo = &FL_COLLIDE_TOPO[topo_idx];

    g_sm = fl_tpt_smooth_G(40.0f, fs / (float)n);
    g_wid = fl_tpt_smooth_G(45.0f, fs);
    mass_c  = flm_clampf(fl_tpt_smooth_step(&vs->sm_mass,  ctx->macro[1], g_sm), 0.0f, 1.0f);
    stiff_c = flm_clampf(fl_tpt_smooth_step(&vs->sm_stiff, flm_clampf(ctx->macro[2] + ctx->mod_timbre * 0.25f, 0.0f, 1.0f), g_sm), 0.0f, 1.0f);
    nl_c    = flm_clampf(fl_tpt_smooth_step(&vs->sm_nl,    flm_clampf(ctx->macro[3] + ctx->mod_cutoff * 0.25f, 0.0f, 1.0f), g_sm), 0.0f, 1.0f);
    col_c   = flm_clampf(fl_tpt_smooth_step(&vs->sm_col,   ctx->macro[4], g_sm), 0.0f, 1.0f);
    damp_c  = flm_clampf(fl_tpt_smooth_step(&vs->sm_damp,  ctx->macro[5], g_sm), 0.0f, 1.0f);
    sc_c    = flm_clampf(fl_tpt_smooth_step(&vs->sm_sc,    ctx->macro[6], g_sm), 0.0f, 1.0f);
    wid_tgt = flm_clampf(ctx->macro[7], 0.0f, 1.0f);

    vs->dt = flm_clampf((ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f))) / fs, 1e-5f, 0.38f);
    f0 = vs->dt * fs;
    base_tau = (0.48f + 2.85f * (1.0f - 0.68f * damp_c)) * topo->damp_scale;
    if (base_tau < 0.55f) { base_tau = 0.55f; }
    fB_scale = (0.65f + 0.70f * stiff_c) * (1.25f - 0.50f * mass_c);

    for (k = 0u; k < FL_COLLIDE_BODY_A; ++k) {
        float stretch = 1.0f + (float)(k * k) * stiff_c * topo->stiff_stretch;
        float fm = flm_clampf(f0 * topo->ratioA[k] * stretch, 16.0f, fs * 0.36f);
        float w = 2.0f * flm_sinf(FLM_PI * fm * inv_fs);
        float tau_k = base_tau / (1.0f + 0.28f * (float)k * (0.30f + 0.70f * damp_c));
        wA_rad[k] = w;
        kA[k] = w * w;
        dampA[k] = flm_expf(-inv_fs / tau_k);
        sum_wA2 += topo->wA[k] * topo->wA[k];
    }
    for (k = 0u; k < FL_COLLIDE_BODY_B; ++k) {
        float fm = flm_clampf(f0 * topo->ratioB[k] * fB_scale, 14.0f, fs * 0.36f);
        float w = 2.0f * flm_sinf(FLM_PI * fm * inv_fs);
        float tau_k = base_tau * (0.65f + 0.55f * mass_c) / (1.0f + 0.32f * (float)k * (0.35f + 0.65f * damp_c));
        wB_rad[k] = w;
        kB[k] = w * w;
        dampB[k] = flm_expf(-inv_fs / tau_k);
        sum_wB2 += topo->wB[k] * topo->wB[k];
    }

    w_ref = 2.0f * flm_sinf(FLM_PI * flm_clampf(f0, 24.0f, fs * 0.30f) * inv_fs);
    k_ref = w_ref * w_ref;
    inv_massB = 0.25f + 2.25f * (1.0f - mass_c);
    M_eff = sum_wA2 + inv_massB * sum_wB2;

    k1 = k_ref * (0.015f + 0.220f * stiff_c);
    k3 = (nl_c > 0.002f) ? (k_ref * (1.50f + 56.0f * nl_c * nl_c)) : 0.0f;
    k3_self = (nl_c > 0.002f) ? (k_ref * (1.20f + 42.0f * nl_c * nl_c)) : 0.0f;
    Kc = (col_c > 0.002f) ? (k_ref * (3.50f + 28.0f * col_c * col_c)) : 0.0f;
    gap_base = (0.068f - 0.042f * col_c) * topo->gap_scale;

    poly_tgt = (ctx->active_voices > 1u) ? flm_rsqrtf(1.0f + 0.85f * (float)(ctx->active_voices - 1u)) : 1.0f;
    poly_cur = (vs->poly_gain_prev > 0.0f) ? vs->poly_gain_prev : poly_tgt;
    poly_next = poly_cur + (poly_tgt - poly_cur) * 0.20f;
    inv_n = 1.0f / (float)n;
    d_poly = (poly_next - poly_cur) * inv_n;
    vs->poly_gain_prev = poly_next;

    topo_gain = (topo_idx == FL_COLLIDE_TOPO_STK_SLP) ? 1.55f : 3.90f;
    vfs_tanh_m = topo_gain * 1.15f;
    bow_tgt = ctx->gate ? 0.55f : 0.0f;
    stks_tgt = ctx->gate ? (0.30f + 0.70f * vs->vel01) : 0.0f;
    g_bow = 1.0f - flm_expf(-inv_fs / 0.006f);
    bow_env = vs->bow_env;
    stks_env = vs->stks_env;
    bow_gain_k = 0.48f * w_ref * ((1.0f - dampA[0]) + 0.00026f);
    dc_r = 1.0f - (FLM_TAU * 18.0f * inv_fs);
    pan_sgn = (ctx->voice_index & 1u) ? 1.0f : -1.0f;

    is_stk_slp = (topo_idx == FL_COLLIDE_TOPO_STK_SLP);
    use_k3_self = (k3_self > 0.0f);
    half_sum_wA2 = 0.5f * sum_wA2;
    half_M_eff = 0.5f * M_eff;
    M_eff_k1 = M_eff * k1;
    inv_lin_den = 1.0f / (1.0f + half_M_eff * k1);
    inv_k_ref_eps = 1.0f / (k_ref + 1e-6f);
    buzz_pitch = flm_clampf(vs->dt / 0.005f, 0.20f, 1.0f);
    col_buzz_c = col_c * buzz_pitch * 0.028f;
    one_third = 1.0f / 3.0f;
    stk_swing_inc = (0.45f + 2.4f * (0.35f * stiff_c + 0.65f * sc_c)) * inv_fs;
    stk_load_k = 0.55f + 0.90f * col_c;
    stk_v_mul = 0.4f + 0.6f * (1.0f - mass_c);
    stk_Fc = 0.14f + 0.18f * col_c;
    stk_dF = 0.28f + 0.44f * col_c;
    stk_inv_vstr = 1.0f / (0.055f + 0.09f * (1.0f - stiff_c));
    stk_z_rate = 0.14f + 0.20f * stiff_c;
    stk_f_scale = k_ref * (0.28f + 0.65f * nl_c);
    stk_strike_n = 0.10f * stiff_c;
    stk_dt = vs->dt;

    for (k = 0u; k < 4u; ++k) {
        wA0_a[k] = topo->wA[k];
        dA0_a[k] = dampA[k];
        kA0_a[k] = kA[k];
        ampA0_a[k] = topo->ampA[k];
        vgA0_a[k] = 0.11f / (wA_rad[k] + 0.02f);
        vgB_a[k] = 0.10f / (wB_rad[k] + 0.02f);
    }
    for (k = 0u; k < 2u; ++k) {
        wA1_a[k] = topo->wA[4u + k];
        dA1_a[k] = dampA[4u + k];
        kA1_a[k] = kA[4u + k];
        ampA1_a[k] = topo->ampA[4u + k];
        vgA1_a[k] = 0.11f / (wA_rad[4u + k] + 0.02f);
        uA1_a[k] = vs->uA[4u + k];
        vA1_a[k] = vs->vA[4u + k];
    }

    v_wA0 = fl_vload4(wA0_a); v_dA0 = fl_vload4(dA0_a); v_kA0 = fl_vload4(kA0_a);
    v_ampA0 = fl_vload4(ampA0_a); v_vgA0 = fl_vload4(vgA0_a);
    v_wA1 = fl_vload4(wA1_a); v_dA1 = fl_vload4(dA1_a); v_kA1 = fl_vload4(kA1_a);
    v_ampA1 = fl_vload4(ampA1_a); v_vgA1 = fl_vload4(vgA1_a);
    v_sideWA0 = fl_vload4(SIDE_WA0); v_sideWA1 = fl_vload4(SIDE_WA1);
    v_wB = fl_vloadu4(topo->wB); v_imB_wB = fl_vmul4(fl_vsplat4(inv_massB), v_wB);
    v_dB = fl_vloadu4(dampB); v_kB = fl_vloadu4(kB);
    v_ampB = fl_vloadu4(topo->ampB); v_vgB = fl_vload4(vgB_a);
    v_monoWB = fl_vload4(MONO_WB); v_sideWB = fl_vload4(SIDE_WB);
    v_neg4 = fl_vsplat4(-4.0f); v_pos4 = fl_vsplat4(4.0f);

    v_uA0 = fl_vloadu4(vs->uA); v_vA0 = fl_vloadu4(vs->vA);
    v_uA1 = fl_vload4(uA1_a); v_vA1 = fl_vload4(vA1_a);
    v_uB = fl_vloadu4(vs->uB); v_vB = fl_vloadu4(vs->vB);
    vA0_cur = vs->vA[0]; vB0_cur = vs->vB[0];

    psi = vs->psi; psi_self = vs->psi_self;
    exc_phase = vs->exc_phase; exc_inc = vs->exc_inc; exc_amp = vs->exc_amp;
    bow_ph = vs->bow_ph; lugre_ph = vs->lugre_ph; lugre_z = vs->lugre_z;
    dc_xl = vs->dc_xl; dc_yl = vs->dc_yl; dc_xr = vs->dc_xr; dc_yr = vs->dc_yr;
    adaa_lx1 = vs->adaa_l_x1; adaa_rx1 = vs->adaa_r_x1;
    adaa_lF1 = (float)flm_tanh_F1_d((double)adaa_lx1);
    adaa_rF1 = (float)flm_tanh_F1_d((double)adaa_rx1);
    fade_l = vs->fade_l; fade_r = vs->fade_r; fade_rem = vs->fade_rem;
    last_l = vs->last_l; last_r = vs->last_r; n_lp = vs->n_lp; rng = vs->rng;

    for (i = 0u; i < n; ++i) {
        float n_tap = fl_cnl_rand_bi(&rng);
        float strike_f = 0.0f;
        float bow_f = 0.0f;
        float exc_tot, exc_B;
        fl_f32x4_t v_excA, v_excB, v_vA0s, v_vA1s, v_vBs;
        float xA_cur, dxA_star, xB_cur, dd_star, F_dufA = 0.0f;
        float d_cur, dd_lin, d_mid, pen, pen_p, d2, V_nl, dV_nl, g_n, denom, dd, d_new, F_cpl, pen_norm;
        fl_f32x4_t v_FA, v_FB, v_mA0, v_mA1, v_mB;
        float mono_A, side_A, mono_B, side_B, wid_c, voice_pan, buzz_gate, contact_buzz;
        float mono_sig, side_sig, raw_l, raw_r, dcl, dcr, sat_l, sat_r, g_voice_m, yl, yr;
        FL_ALIGN16 float th_in[4], th_out[4];

        n_lp += 0.08f * (n_tap - n_lp);
        if (exc_phase < 1.0f) {
            float hann = 0.5f * (1.0f - fl_cnl_sin_turns(exc_phase + 0.25f));
            strike_f = exc_amp * hann * (1.0f + stk_strike_n * n_tap);
            exc_phase += exc_inc;
        }
        bow_env += g_bow * (bow_tgt - bow_env);
        stks_env += g_bow * (stks_tgt - stks_env);

        if (is_stk_slp) {
            float v_swing, load_drive;
            lugre_ph += stk_swing_inc;
            if (lugre_ph >= 1.0f) { lugre_ph -= 1.0f; }
            v_swing = 0.38f + 0.62f * fl_cnl_sin_turns(lugre_ph);
            load_drive = stks_env * stk_load_k;
            if (load_drive > 1e-4f) {
                float v_drv = (0.045f + 0.22f * v_swing * stk_v_mul) * load_drive;
                float v_rel = v_drv - ((vA0_cur - vB0_cur) * 6.0f);
                float vn = v_rel * stk_inv_vstr;
                float g_v = stk_Fc + stk_dF * fl_cnl_fast_expf(-vn * vn);
                float z = lugre_z;
                float dz = v_rel - ((v_rel < 0.0f ? -v_rel : v_rel) / (g_v > 0.02f ? g_v : 0.02f)) * z;
                z = flm_clampf(z + dz * stk_z_rate, -1.5f, 1.5f);
                lugre_z = fl_cnl_flushf(z);
                bow_f = flm_clampf((1.15f * z + 0.22f * dz + 0.04f * v_rel) * (1.0f + 0.18f * n_lp), -1.2f, 1.2f)
                        * stk_f_scale * (1.0f + 0.45f * bow_env) * (0.35f + 0.65f * stks_env);
            }
        } else if (bow_env > 1e-4f) {
            FL_ALIGN16 float bp_in[4];
            FL_ALIGN16 float bp_out[4];
            bow_ph += stk_dt;
            if (bow_ph >= 1.0f) { bow_ph -= 1.0f; }
            bp_in[0] = bow_ph; bp_in[1] = bow_ph * 2.0f; bp_in[2] = bow_ph * 3.0f; bp_in[3] = 0.0f;
            fl_vstore4(bp_out, fl_vsin_turns4(fl_vload4(bp_in)));
            bow_f = (bow_env * bow_gain_k) * (bp_out[0] + 0.28f * bp_out[1] + 0.10f * bp_out[2] + 0.005f * n_lp);
        }

        exc_tot = strike_f + bow_f;
        exc_B = strike_f * 0.20f;
        v_excA = fl_vsplat4(exc_tot);
        v_excB = fl_vsplat4(exc_B);

        v_vA0s = fl_vsub4(fl_vfma4(v_dA0, v_vA0, fl_vmul4(v_excA, v_wA0)), fl_vmul4(v_kA0, v_uA0));
        v_vA1s = fl_vsub4(fl_vfma4(v_dA1, v_vA1, fl_vmul4(v_excA, v_wA1)), fl_vmul4(v_kA1, v_uA1));
        v_vBs  = fl_vsub4(fl_vfma4(v_dB,  v_vB,  fl_vmul4(v_excB, v_wB)),  fl_vmul4(v_kB,  v_uB));

        xA_cur   = fl_vhsum4(fl_vfma4(v_wA0, v_uA0,  fl_vmul4(v_wA1, v_uA1)));
        dxA_star = fl_vhsum4(fl_vfma4(v_wA0, v_vA0s, fl_vmul4(v_wA1, v_vA1s)));
        xB_cur   = fl_vhsum4(fl_vmul4(v_wB, v_uB));
        dd_star  = dxA_star - fl_vhsum4(fl_vmul4(v_wB, v_vBs));

        if (use_k3_self) {
            float xA_mid = xA_cur + 0.5f * dxA_star;
            float xA2 = xA_mid * xA_mid;
            float V_s = 0.25f * k3_self * xA2 * xA2;
            float gA = (V_s > 1e-14f) ? (k3_self * xA2 * xA_mid / flm_sqrtf(2.0f * V_s + 1e-10f)) : 0.0f;
            float dxA = (dxA_star - sum_wA2 * gA * psi_self) / (1.0f + half_sum_wA2 * gA * gA);
            float xAn = xA_cur + dxA;
            float xAn2 = xAn * xAn;
            float V_sn = 0.25f * k3_self * xAn2 * xAn2;
            float psi_sex = (V_sn > 1e-14f) ? flm_sqrtf(2.0f * V_sn) : 0.0f;
            F_dufA = (psi_self + 0.5f * gA * dxA) * gA;
            psi_self += gA * dxA;
            psi_self = flm_clampf(psi_self + 0.008f * (((psi_self >= 0.0f) ? psi_sex : -psi_sex) - psi_self), -32.0f, 32.0f);
            dd_star -= sum_wA2 * F_dufA;
        } else {
            psi_self = 0.0f;
        }

        d_cur = xA_cur - xB_cur;
        dd_lin = (dd_star - M_eff_k1 * d_cur) * inv_lin_den;
        d_mid = d_cur + 0.5f * dd_lin;
        pen = d_mid - gap_base;
        pen_p = (pen > 0.0f) ? pen : 0.0f;
        d2 = d_mid * d_mid;
        V_nl = 0.25f * k3 * d2 * d2 + one_third * Kc * pen_p * pen_p * pen_p;
        dV_nl = k3 * d2 * d_mid + Kc * pen_p * pen_p;
        g_n = (V_nl > 1e-14f) ? (dV_nl / flm_sqrtf(2.0f * V_nl + 1e-10f)) : 0.0f;

        denom = 1.0f + half_M_eff * (k1 + g_n * g_n);
        dd = (dd_star - M_eff * (k1 * d_cur + g_n * psi)) / denom;
        d_new = d_cur + dd;
        F_cpl = k1 * (d_cur + 0.5f * dd) + (psi + 0.5f * g_n * dd) * g_n;
        pen_norm = (pen_p > 0.0f && Kc > 0.0f) ? (pen_p / (pen_p + 0.022f)) : 0.0f;

        psi += g_n * dd;
        {
            float pen_n = d_new - gap_base;
            float pen_np = (pen_n > 0.0f) ? pen_n : 0.0f;
            float dn2 = d_new * d_new;
            float V_new = 0.25f * k3 * dn2 * dn2 + one_third * Kc * pen_np * pen_np * pen_np;
            float psi_ex = (V_new > 1e-14f) ? flm_sqrtf(2.0f * V_new) : 0.0f;
            psi = flm_clampf(psi + 0.008f * (((psi >= 0.0f) ? psi_ex : -psi_ex) - psi), -32.0f, 32.0f);
        }

        v_FA = fl_vsplat4(F_cpl + F_dufA);
        v_FB = fl_vsplat4(F_cpl);
        v_vA0 = fl_vclamp4(fl_vsub4(v_vA0s, fl_vmul4(v_FA, v_wA0)), v_neg4, v_pos4);
        v_uA0 = fl_vclamp4(fl_vadd4(v_uA0, v_vA0), v_neg4, v_pos4);
        v_vA1 = fl_vclamp4(fl_vsub4(v_vA1s, fl_vmul4(v_FA, v_wA1)), v_neg4, v_pos4);
        v_uA1 = fl_vclamp4(fl_vadd4(v_uA1, v_vA1), v_neg4, v_pos4);
        v_vB  = fl_vclamp4(fl_vfma4(v_FB, v_imB_wB, v_vBs), v_neg4, v_pos4);
        v_uB  = fl_vclamp4(fl_vadd4(v_uB, v_vB), v_neg4, v_pos4);

        if (is_stk_slp) {
            FL_ALIGN16 float tva[4], tvb[4];
            fl_vstore4(tva, v_vA0); fl_vstore4(tvb, v_vB);
            vA0_cur = tva[0]; vB0_cur = tvb[0];
        }

        v_mA0 = fl_vmul4(v_ampA0, fl_vfma4(v_vgA0, v_vA0, v_uA0));
        v_mA1 = fl_vmul4(v_ampA1, fl_vfma4(v_vgA1, v_vA1, v_uA1));
        v_mB  = fl_vmul4(v_ampB,  fl_vfma4(v_vgB,  v_vB,  v_uB));

        mono_A = fl_vhsum4(fl_vadd4(v_mA0, v_mA1));
        side_A = fl_vhsum4(fl_vfma4(v_mA0, v_sideWA0, fl_vmul4(v_mA1, v_sideWA1)));
        mono_B = fl_vhsum4(fl_vmul4(v_mB, v_monoWB));
        side_B = fl_vhsum4(fl_vmul4(v_mB, v_sideWB));

        wid_c = flm_clampf(fl_tpt_smooth_step(&vs->sm_wid, wid_tgt, g_wid), 0.0f, 1.0f);
        voice_pan = pan_sgn * wid_c * 0.26f;
        buzz_gate = flm_clampf(pen_norm * 0.35f, 0.0f, 0.35f);
        contact_buzz = (col_buzz_c > 0.0f && buzz_gate > 0.0f)
                     ? (col_buzz_c * buzz_gate * fl_cnl_fast_tanhf(F_cpl * inv_k_ref_eps))
                     : 0.0f;
        mono_sig = mono_A + mono_B + contact_buzz;
        side_sig = wid_c * (0.42f * side_A + 0.58f * side_B + 0.25f * contact_buzz * voice_pan) + voice_pan * mono_sig;
        raw_l = mono_sig + side_sig;
        raw_r = mono_sig - side_sig;

        dcl = raw_l - dc_xl + dc_r * dc_yl; dc_xl = raw_l; dc_yl = dcl;
        dcr = raw_r - dc_xr + dc_r * dc_yr; dc_xr = raw_r; dc_yr = dcr;
        fl_cnl_tanh_adaa1_pair(dcl * 0.92f, dcr * 0.92f, &adaa_lx1, &adaa_lF1, &adaa_rx1, &adaa_rF1, &sat_l, &sat_r);

        g_voice_m = vfs_tanh_m * (poly_cur + d_poly * (float)i);
        th_in[0] = sat_l * g_voice_m; th_in[1] = sat_r * g_voice_m; th_in[2] = 0.0f; th_in[3] = 0.0f;
        fl_vstore4(th_out, fl_vfast_tanh4(fl_vload4(th_in)));
        yl = th_out[0] * 0.80f;
        yr = th_out[1] * 0.80f;

        if (fade_rem > 0u) {
            float fw = (float)fade_rem * (1.0f / 128.0f);
            float w = 0.5f * (1.0f - fl_cnl_sin_turns(0.5f * fw + 0.25f));
            yl = yl * (1.0f - w) + fade_l * w;
            yr = yr * (1.0f - w) + fade_r * w;
            fade_rem--;
        }

        last_l = yl; last_r = yr;
        out_l[i] = isfinite(yl) ? yl : 0.0f;
        out_r[i] = isfinite(yr) ? yr : 0.0f;
    }

    fl_vstoreu4(vs->uA, v_uA0); fl_vstoreu4(vs->vA, v_vA0);
    {
        FL_ALIGN16 float tu[4], tv[4];
        fl_vstore4(tu, v_uA1); fl_vstore4(tv, v_vA1);
        vs->uA[4] = tu[0]; vs->uA[5] = tu[1];
        vs->vA[4] = tv[0]; vs->vA[5] = tv[1];
    }
    fl_vstoreu4(vs->uB, v_uB); fl_vstoreu4(vs->vB, v_vB);
    vs->rng = rng; vs->lugre_ph = lugre_ph; vs->lugre_z = lugre_z;
    vs->bow_env = fl_cnl_flushf(bow_env); vs->stks_env = fl_cnl_flushf(stks_env);
    for (k = 0u; k < FL_COLLIDE_BODY_A; ++k) {
        vs->uA[k] = fl_cnl_flushf(vs->uA[k]);
        vs->vA[k] = fl_cnl_flushf(vs->vA[k]);
    }
    for (k = 0u; k < FL_COLLIDE_BODY_B; ++k) {
        vs->uB[k] = fl_cnl_flushf(vs->uB[k]);
        vs->vB[k] = fl_cnl_flushf(vs->vB[k]);
    }
    vs->psi = fl_cnl_flushf(psi); vs->psi_self = fl_cnl_flushf(psi_self);
    vs->exc_phase = exc_phase; vs->bow_ph = bow_ph;
    vs->dc_xl = fl_cnl_flushf(dc_xl); vs->dc_yl = fl_cnl_flushf(dc_yl);
    vs->dc_xr = fl_cnl_flushf(dc_xr); vs->dc_yr = fl_cnl_flushf(dc_yr);
    vs->n_lp = fl_cnl_flushf(n_lp);
    vs->adaa_l_x1 = adaa_lx1; vs->adaa_l_F1 = adaa_lF1;
    vs->adaa_r_x1 = adaa_rx1; vs->adaa_r_F1 = adaa_rF1;
    vs->fade_rem = fade_rem; vs->last_l = last_l; vs->last_r = last_r;
}

const fl_engine_vtable_t fl_vtable_collide_nl = {
    FL_ENGINE_ABI_VERSION,
    "fl.collide_nl",
    "COLLIDE-NL",
    0u,
    sizeof(fl_collide_nl_vst_t),
    NULL,
    cnl_v_init,
    cnl_v_note_on,
    cnl_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_collide_nl_vtable(void)
{
    return &fl_vtable_collide_nl;
}
