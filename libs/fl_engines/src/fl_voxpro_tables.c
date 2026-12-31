/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 voxpro_kernel.h) */
/* Formant tables, LF glottal pulse (4-lane SIMD), and ADAA1 saturation for VOX PRO. */

#include "fl_voxpro_internal.h"

#include <math.h>
#include <string.h>

const uint16_t FL_VXP_F[8][5] = {
    { 730, 1090, 2440, 3400, 4400 },
    { 660, 1720, 2410, 3500, 4500 },
    { 530, 1840, 2480, 3500, 4450 },
    { 270, 2290, 3010, 3700, 4600 },
    { 570,  840, 2410, 3300, 4200 },
    { 300,  870, 2240, 3200, 4150 },
    { 640, 1190, 2390, 3400, 4350 },
    { 440, 1020, 2240, 3350, 4250 }
};

const uint16_t FL_VXP_TRACT_SCL[FL_VXT_N] = {
    300u, 274u, 248u, 218u, 336u, 256u, 358u,
    232u, 260u, 172u, 316u
};
const uint16_t FL_VXP_TRACT_BW[FL_VXT_N] = {
    244u, 256u, 260u, 268u, 236u, 144u, 132u,
    264u, 262u, 304u, 118u
};
const uint16_t FL_VXP_TRACT_OQ[FL_VXT_N] = {
    38000u, 35400u, 31500u, 27600u, 40600u, 24000u, 21000u,
    29400u, 33800u, 23600u, 43600u
};
const uint16_t FL_VXP_BASE_BW[5] = { 68u, 96u, 138u, 200u, 280u };

const uint8_t FL_VXP2_DIPH_V[FL_VXP2_DIPH_N][2] = {
    {0, 0}, {0, 3}, {2, 3}, {4, 3}, {0, 5}, {4, 5}, {3, 0}, {5, 0}
};

float fl_vxp2_perlin(float *ph, float *g0, float *g1, float inc, uint32_t *rng)
{
    float t, s;
    *ph += inc;
    while (*ph >= 1.0f) {
        *ph -= 1.0f;
        *g0 = *g1;
        *g1 = fl_vxp2_bipo(rng);
    }
    t = *ph;
    s = t * t * (3.0f - 2.0f * t);
    return *g0 + s * (*g1 - *g0);
}

void fl_vxp2_svf_coef(float fc_hz, float bw_hz, float fs,
                      float *a1, float *a2, float *a3, float *kq)
{
    float f = flm_clampf(fc_hz, 40.0f, fs * 0.43f);
    float k = flm_clampf(bw_hz / f, 0.03f, 1.45f);
    float g = flm_tanf(FLM_PI * f / fs);
    float den = 1.0f + g * (g + k);
    *kq = k;
    *a1 = 1.0f / (den > 1e-4f ? den : 1e-4f);
    *a2 = g * (*a1);
    *a3 = g * (*a2);
}

void fl_vxp2_svf_step(float in, float a1, float a2, float a3,
                      float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = flm_clampf(2.0f * v1 - (*s1), -6.0f, 6.0f);
    *s2 = flm_clampf(2.0f * v2 - (*s2), -6.0f, 6.0f);
    *lp = v2;
    *bp = v1;
}

float fl_vxp2_fast_exp2f(float x)
{
    float fl, f, p;
    uint32_t bits = 0u;
    if (x < -126.0f) { return 0.0f; }
    if (x > 127.0f) { x = 127.0f; }
    fl = flm_floorf(x + 0.5f);
    f = x - fl;
    p = 1.534580891e-04f;
    p = p * f + 1.339993158e-03f;
    p = p * f + 9.618488972e-03f;
    p = p * f + 5.550328776e-02f;
    p = p * f + 2.402264689e-01f;
    p = p * f + 6.931472057e-01f;
    p = p * f + 1.0f;
    memcpy(&bits, &p, sizeof(bits));
    bits += (uint32_t)((int32_t)fl) << 23u;
    memcpy(&p, &bits, sizeof(p));
    return p;
}

float fl_vxp2_fast_expf(float x)
{
    const float log2e = 1.44269504088896f;
    float n, red;
    if (x < -87.3f) { return 0.0f; }
    if (x > 88.7f) { x = 88.7f; }
    n = flm_floorf(x * log2e + 0.5f);
    red = (x - n * 0.693145752f) - n * 1.42860677e-6f;
    return fl_vxp2_fast_exp2f(n + red * log2e);
}

double fl_vxp2_tanh_F1_d(double x)
{
    double ax = x < 0.0 ? -x : x;
    if (ax < 0.05) {
        double x2 = x * x;
        return x2 * (0.5 + x2 * (-1.0 / 12.0 + x2 * (1.0 / 45.0)));
    }
    if (ax > 18.0) { return ax - 0.6931471805599453; }
    return ax + log1p(exp(-2.0 * ax)) - 0.6931471805599453;
}

static fl_f32x4_t fl_vxp2_ln_cosh4(fl_f32x4_t x)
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

void fl_vxp2_tanh_adaa1_pair(float xl, float xr,
                             float *lx1, float *lF1,
                             float *rx1, float *rF1,
                             float *yl, float *yr)
{
    FL_ALIGN16 float xin[4], x1[4], f1p[4], f1o[4], yo[4];
    fl_f32x4_t v_x, v_x1, v_f1p, v_fx, v_dx, v_adx, v_mid, v_fb, v_saf, v_quo, v_y;
    xin[0] = xl;   xin[1] = xr;   xin[2] = 0.0f; xin[3] = 0.0f;
    x1[0]  = *lx1; x1[1]  = *rx1; x1[2]  = 0.0f; x1[3]  = 0.0f;
    f1p[0] = *lF1; f1p[1] = *rF1; f1p[2] = 0.0f; f1p[3] = 0.0f;
    v_x   = fl_vload4(xin);
    v_x1  = fl_vload4(x1);
    v_f1p = fl_vload4(f1p);
    v_fx  = fl_vxp2_ln_cosh4(v_x);
    v_dx  = fl_vsub4(v_x, v_x1);
    v_adx = fl_vabs4(v_dx);
    v_mid = fl_vmul4(fl_vadd4(v_x, v_x1), fl_vsplat4(0.5f));
    v_fb  = fl_vfast_tanh4(v_mid);
    v_saf = fl_vselect_gt4(v_adx, fl_vsplat4(1e-2f), v_dx, fl_vsplat4(1.0f));
    v_quo = fl_vdiv4(fl_vsub4(v_fx, v_f1p), v_saf);
    v_y   = fl_vselect_gt4(v_adx, fl_vsplat4(1e-2f), v_quo, v_fb);
    fl_vstore4(f1o, v_fx);
    fl_vstore4(yo, v_y);
    *lx1 = xl; *lF1 = f1o[0]; *yl = yo[0];
    *rx1 = xr; *rF1 = f1o[1]; *yr = yo[1];
}

float fl_vxp2_asym_tanh_adaa1_hoisted(float x, float bias,
                                      double tb, double inv_d0, double lb,
                                      float *x1, double *F1_prev)
{
    double xd = (double)x;
    double x1d = (double)(*x1);
    double b = (double)bias;
    double Fx = (fl_vxp2_tanh_F1_d(xd + b) - lb - tb * xd) * inv_d0;
    double dx = xd - x1d;
    double y = ((dx < 0.0 ? -dx : dx) < 5e-3)
             ? (tanh(0.5 * (xd + x1d) + b) - tb) * inv_d0
             : (Fx - *F1_prev) / dx;
    *x1 = x;
    *F1_prev = Fx;
    return (float)y;
}

float fl_vxp2_lf_pulse_fast(float ph, float dt, float tp, float te, float ta,
                            float inv_tp, float inv_te_tp, float inv_ta, float a_pos)
{
    float e = 0.0f;
    if (ph < tp) {
        e = a_pos * fl_vxp2_sin_turns(0.5f * ph * inv_tp);
    } else if (ph < te) {
        e = -fl_vxp2_sin_turns(0.25f * (ph - tp) * inv_te_tp);
    } else if (ta > 1e-5f && (ph - te) < ta) {
        float u = 1.0f - (ph - te) * inv_ta;
        e = -(u * u);
    }
    if (dt > 1e-5f && ta < 3.5f * dt) {
        float abrupt = (ta <= dt) ? 1.0f : flm_clampf((3.5f * dt - ta) / (2.5f * dt), 0.0f, 1.0f);
        float d_after = ph - te;
        float d_before = te - ph;
        if (d_after < 0.0f) { d_after += 1.0f; }
        if (d_before < 0.0f) { d_before += 1.0f; }
        if (d_after < dt) { e += 0.5f * abrupt * flm_blep_after(d_after / dt); }
        else if (d_before < dt) { e += 0.5f * abrupt * flm_blep_before(-d_before / dt); }
    }
    return e;
}

fl_f32x4_t fl_vxp2_lf_pulse4(fl_f32x4_t v_ph, float dt, float tp, float te, float ta,
                             float inv_tp, float inv_te_tp, float inv_ta, float a_pos)
{
    const fl_f32x4_t v0   = fl_vsplat4(0.0f);
    const fl_f32x4_t v1   = fl_vsplat4(1.0f);
    const fl_f32x4_t v_tp = fl_vsplat4(tp);
    const fl_f32x4_t v_te = fl_vsplat4(te);
    const fl_f32x4_t v_ta = fl_vsplat4(ta);
    fl_f32x4_t v_ptp  = fl_vsub4(v_ph, v_tp);
    fl_f32x4_t v_pte  = fl_vsub4(v_ph, v_te);
    fl_f32x4_t arg_lo = fl_vmul4(v_ph, fl_vsplat4(0.5f * inv_tp));
    fl_f32x4_t arg_md = fl_vmul4(v_ptp, fl_vsplat4(0.25f * inv_te_tp));
    fl_f32x4_t sv     = fl_vsin_turns4(fl_vselect_gt4(v_tp, v_ph, arg_lo, arg_md));
    fl_f32x4_t e_lo   = fl_vmul4(fl_vsplat4(a_pos), sv);
    fl_f32x4_t e_md   = fl_vsub4(v0, sv);
    fl_f32x4_t u      = fl_vsub4(v1, fl_vmul4(v_pte, fl_vsplat4(inv_ta)));
    fl_f32x4_t e_hi   = (ta > 1e-5f) ? fl_vselect_gt4(v_ta, v_pte, fl_vsub4(v0, fl_vmul4(u, u)), v0) : v0;
    fl_f32x4_t e      = fl_vselect_gt4(v_tp, v_ph, e_lo, fl_vselect_gt4(v_te, v_ph, e_md, e_hi));

    if (dt > 1e-5f && ta < 3.5f * dt) {
        float abrupt = (ta <= dt) ? 1.0f : flm_clampf((3.5f * dt - ta) / (2.5f * dt), 0.0f, 1.0f);
        float inv_dt = 1.0f / dt;
        fl_f32x4_t v_dt  = fl_vsplat4(dt);
        fl_f32x4_t v_idt = fl_vsplat4(inv_dt);
        fl_f32x4_t v_amp = fl_vsplat4(0.5f * abrupt);
        fl_f32x4_t d_after = fl_vselect_gt4(v0, v_pte, fl_vadd4(v_pte, v1), v_pte);
        fl_f32x4_t d_bef0  = fl_vsub4(v_te, v_ph);
        fl_f32x4_t d_bef   = fl_vselect_gt4(v0, d_bef0, fl_vadd4(d_bef0, v1), d_bef0);
        fl_f32x4_t xa = fl_vmul4(d_after, v_idt);
        fl_f32x4_t ba = fl_vsub4(fl_vsub4(fl_vadd4(xa, xa), fl_vmul4(xa, xa)), v1);
        fl_f32x4_t xb = fl_vsub4(v0, fl_vmul4(d_bef, v_idt));
        fl_f32x4_t bb = fl_vadd4(fl_vfma4(xb, xb, fl_vadd4(xb, xb)), v1);
        fl_f32x4_t corr = fl_vselect_gt4(v_dt, d_after, ba, fl_vselect_gt4(v_dt, d_bef, bb, v0));
        e = fl_vfma4(v_amp, corr, e);
    }
    return e;
}

uint32_t fl_vxp2_resolve_tract(uint32_t base_tract, uint32_t poly_mode, uint8_t note)
{
    if (poly_mode >= FL_VXP2_POLY_SATB) {
        if (note < 52u) { return FL_VXT_BASS; }
        if (note <= 62u) { return FL_VXT_TENR; }
        if (note <= 71u) { return FL_VXT_ALTO; }
        return FL_VXT_SOPR;
    }
    return base_tract;
}

uint32_t fl_vxp2_resolve_reg(const fl_vxp2_cfg_t *cfg, uint32_t eff_tract,
                             uint8_t note, uint8_t vel, int32_t growl)
{
    if (cfg != NULL && cfg->reg_mode >= FL_VXP2_REG_CHEST && cfg->reg_mode <= FL_VXP2_REG_FRY) {
        return cfg->reg_mode;
    }
    if (growl >= 72 || eff_tract == FL_VXT_MONSTR) { return FL_VXP2_REG_FRY; }
    if (eff_tract == FL_VXT_SPECTR || (vel < 48u && note >= 67u)) { return FL_VXP2_REG_FALSETTO; }
    if (note < 56u || (note < 65u && vel >= 92u)) { return FL_VXP2_REG_CHEST; }
    if (note <= 70u) { return FL_VXP2_REG_MIXED; }
    return (vel < 52u) ? FL_VXP2_REG_FALSETTO : FL_VXP2_REG_HEAD;
}

void fl_vxp2_interp_vowel(float pos07, float f_out[5])
{
    float p = flm_clampf(pos07, 0.0f, 7.0f);
    uint32_t i0 = (uint32_t)p;
    float frac;
    uint32_t k;
    if (i0 > 6u) { i0 = 6u; }
    frac = p - (float)i0;
    for (k = 0u; k < 5u; ++k) {
        float f0 = (float)FL_VXP_F[i0][k];
        float f1 = (float)FL_VXP_F[i0 + 1u][k];
        f_out[k] = f0 + frac * (f1 - f0);
    }
}
