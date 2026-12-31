/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 hyper8_kernel.h) */
/* Envelopes, oscillators, LFOs, and dual SVF/Ladder filters for HYPER8. */

#include "fl_hyper8_internal.h"

#include <math.h>
#include <stddef.h>

static int32_t fl_h8_mulq16(int32_t a, uint32_t k)
{
    return (int32_t)(((a >> 16) * (int32_t)k) + (int32_t)(((uint32_t)(a & 0xFFFF) * k) >> 16));
}

float fl_h8_softclip_adaa2_4f(float x, float st[4])
{
    flm_adaa2_t a;
    float y;
    a.x1 = st[0];
    a.x2 = st[1];
    a.F1_1 = 0.0f;
    a.F1_2 = 0.0f;
    a.F2_1 = st[2];
    a.F2_2 = st[3];
    y = flm_softclip_adaa2(x, &a);
    st[0] = a.x1;
    st[1] = a.x2;
    st[2] = a.F2_1;
    st[3] = a.F2_2;
    return y;
}

void fl_h8_voice_state_init(fl_h8_voice_state_t *vs, uint32_t note, uint32_t age)
{
    uint32_t k;
    vs->fade_pos = 0u;
    vs->fade_len = 64u;
    flm_hiir_2x_init(&vs->hiir);
    flm_hiir_2x_init(&vs->hiir_r);
    flm_hiir_2x_init(&vs->hiir_hi_l);
    flm_hiir_2x_init(&vs->hiir_hi_r);
    for (k = 0u; k < FL_H8_NOP; ++k) {
        vs->fb_adaa[k][0] = 0.0f;
        vs->fb_adaa[k][1] = 0.0f;
        vs->fb_adaa[k][2] = 0.0f;
        vs->fb_adaa[k][3] = 0.0f;
    }
    for (k = 0u; k < 4u; ++k) {
        vs->flt2_adaa_l[k] = 0.0f;
        vs->flt2_adaa_r[k] = 0.0f;
    }
    for (k = 0u; k < FL_H8_LFO_N; ++k) {
        vs->lfo_rnd[k] = 0x9E3779B9u ^ (note * 1664525u + (age + k + 1u) * 2246822519u);
        vs->lfo_prev[k] = ((float)(int32_t)(vs->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
        vs->lfo_rnd[k] = vs->lfo_rnd[k] * 1664525u + 1013904223u;
        vs->lfo_sh[k] = ((float)(int32_t)(vs->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
    }
}

static uint16_t fl_h8_dahdsr_blocks(uint8_t val, uint32_t fs, uint32_t ctl)
{
    uint32_t v = val > 127u ? 127u : val;
    uint32_t max_blk, blk;
    if (!v || !ctl) { return 0u; }
    max_blk = (2u * fs) / ctl;
    blk = (v * v * max_blk + 8064u) / (127u * 127u);
    return (uint16_t)(blk ? blk : 1u);
}

static int32_t fl_h8_adsr_step(int32_t *e, uint8_t *st, const uint8_t adsr[4], int gate,
                               fl_h8_env_lut_fn env_lin_fn, fl_h8_env_lut_fn env_exp_fn)
{
    int32_t sus = (int32_t)(adsr[2] & 127u) << 17;
    if (!gate && *st && *st != 3u) {
        *st = 3u;
    }
    switch (*st) {
    case 1u:
        *e += (int32_t)env_lin_fn((int32_t)adsr[0]);
        if (*e >= (1 << 24)) {
            *e = 1 << 24;
            *st = 2u;
        }
        break;
    case 2u:
        *e += fl_h8_mulq16(sus - *e, env_exp_fn((int32_t)adsr[1]));
        break;
    case 3u:
        *e -= fl_h8_mulq16(*e, env_exp_fn((int32_t)adsr[3]));
        if (*e < (1 << 12)) {
            *e = 0;
            *st = 0u;
        }
        break;
    default:
        *e = 0;
        break;
    }
    return *e >> 9;
}

int32_t fl_h8_dahdsr_step(int32_t *e, uint8_t *st, uint16_t *tmr,
                          const uint8_t adsr[4], uint8_t dly, uint8_t hld,
                          uint8_t lp, uint8_t qnt, uint8_t dsh, int gate,
                          uint32_t fs, uint32_t ctl,
                          fl_h8_env_lut_fn env_lin_fn,
                          fl_h8_env_lut_fn env_exp_fn)
{
    int32_t sus, q;
    uint16_t delay_blk, hold_blk;

    if (!dly && !hld && !lp && !qnt && !dsh && *st <= 3u) {
        return fl_h8_adsr_step(e, st, adsr, gate, env_lin_fn, env_exp_fn);
    }

    sus = (int32_t)(adsr[2] & 127u) << 17;
    delay_blk = fl_h8_dahdsr_blocks(dly, fs, ctl);
    hold_blk  = fl_h8_dahdsr_blocks(hld, fs, ctl);

    if (!gate && *st && *st != 3u) {
        *st = 3u;
    }

    switch (*st) {
    case 4u:
        *e = 0;
        if (*tmr < delay_blk) {
            (*tmr)++;
            if (*tmr >= delay_blk) {
                *st = 1u;
                *tmr = 0u;
            }
            break;
        }
        *st = 1u;
        *tmr = 0u;
        /* fall through */
    case 1u:
        *e += (int32_t)env_lin_fn((int32_t)adsr[0]);
        if (*e >= (1 << 24)) {
            *e = 1 << 24;
            if (hold_blk > 0u) {
                *st = 5u;
                *tmr = 0u;
            } else {
                *st = 2u;
                *tmr = 0u;
            }
        }
        break;
    case 5u:
        *e = 1 << 24;
        if (*tmr < hold_blk) {
            (*tmr)++;
            if (*tmr >= hold_blk) {
                *st = 2u;
                *tmr = 0u;
            }
        } else {
            *st = 2u;
            *tmr = 0u;
        }
        break;
    case 2u:
        if (lp == 1u) {
            *e += fl_h8_mulq16(sus - *e, env_exp_fn((int32_t)adsr[1]));
            if (gate && *e <= sus + (1 << 16)) {
                *st = 1u;
                *tmr = 0u;
            }
        } else if (lp == 2u) {
            *e += fl_h8_mulq16(0 - *e, env_exp_fn((int32_t)adsr[1]));
            if (gate && *e <= (1 << 16)) {
                *e = 0;
                *tmr = 0u;
                *st = (delay_blk > 0u) ? 4u : 1u;
            }
        } else {
            uint8_t dec_idx = adsr[1];
            if (dsh == 1u) { dec_idx = (uint8_t)flm_clampi((int32_t)dec_idx - 8, 0, 127); }
            else if (dsh == 2u) { dec_idx = (uint8_t)flm_clampi((int32_t)dec_idx - 16, 0, 127); }
            else if (dsh == 3u) { dec_idx = (uint8_t)flm_clampi((int32_t)dec_idx + 10, 0, 127); }
            *e += fl_h8_mulq16(sus - *e, env_exp_fn((int32_t)dec_idx));
        }
        break;
    case 3u:
        *e -= fl_h8_mulq16(*e, env_exp_fn((int32_t)adsr[3]));
        if (*e < (1 << 12)) {
            *e = 0;
            *st = 0u;
            *tmr = 0u;
        }
        break;
    default:
        *e = 0;
        *tmr = 0u;
        break;
    }

    q = *e >> 9;
    if (qnt > 0u) {
        int32_t nq = (int32_t)(qnt > 15u ? 15u : qnt);
        int32_t bin = (q * nq + 16384) >> 15;
        if (bin > nq) { bin = nq; }
        q = (bin << 15) / nq;
    }
    return q;
}

float fl_h8_wrap01_f32(float p)
{
    return p - flm_floorf(p);
}

static float fl_h8_polyblep_f32(float t, float dt)
{
    if (dt <= 0.0f || dt >= 0.5f) { return 0.0f; }
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

fl_f32x4_t fl_h8_polyblep4_f32(fl_f32x4_t t, fl_f32x4_t dt, fl_f32x4_t inv_dt)
{
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
    const fl_f32x4_t v_two  = fl_vsplat4(2.0f);
    fl_f32x4_t x1 = fl_vmul4(t, inv_dt);
    fl_f32x4_t b1 = fl_vfma4(fl_vsub4(v_two, x1), x1, fl_vsplat4(-1.0f));
    fl_f32x4_t x2 = fl_vmul4(fl_vsub4(t, v_one), inv_dt);
    fl_f32x4_t b2 = fl_vfma4(fl_vadd4(x2, v_two), x2, v_one);
    return fl_vselect_gt4(dt, t, b1,
           fl_vselect_gt4(t, fl_vsub4(v_one, dt), b2, v_zero));
}

fl_f32x4_t fl_h8_tri_blamp4_f32(fl_f32x4_t p, fl_f32x4_t dt, fl_f32x4_t inv_dt)
{
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_half = fl_vsplat4(0.5f);
    const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
    fl_f32x4_t y = fl_vselect_gt4(v_half, p,
                   fl_vfma4(fl_vsplat4(4.0f), p, fl_vsplat4(-1.0f)),
                   fl_vfma4(fl_vsplat4(-4.0f), p, fl_vsplat4(3.0f)));
    fl_f32x4_t k = fl_vmul4(fl_vsplat4(4.0f / 3.0f), dt);
    fl_f32x4_t d0 = fl_vmin4(p, fl_vsub4(v_one, p));
    fl_f32x4_t d1 = fl_vabs4(fl_vsub4(p, v_half));
    fl_f32x4_t c0 = fl_vsub4(v_one, fl_vmul4(d0, inv_dt));
    fl_f32x4_t c1 = fl_vsub4(v_one, fl_vmul4(d1, inv_dt));
    fl_f32x4_t c0_3 = fl_vmul4(fl_vmul4(c0, c0), c0);
    fl_f32x4_t c1_3 = fl_vmul4(fl_vmul4(c1, c1), c1);
    y = fl_vadd4(y, fl_vselect_gt4(dt, d0, fl_vmul4(k, c0_3), v_zero));
    y = fl_vsub4(y, fl_vselect_gt4(dt, d1, fl_vmul4(k, c1_3), v_zero));
    return y;
}

static float fl_h8_blamp_f32(float p, float corner, float dt, float inv_dt, float slope_jump)
{
    float d, ad;
    if (dt <= 1e-6f || dt >= 0.45f) { return 0.0f; }
    d = p - corner;
    d -= flm_floorf(d + 0.5f);
    ad = flm_fabsf(d);
    if (ad < dt) {
        float c = 1.0f - ad * inv_dt;
        return (1.0f / 6.0f) * slope_jump * dt * (c * c * c);
    }
    return 0.0f;
}

float fl_h8_soft_knee_f32(float y, float k)
{
    float a = flm_fabsf(y);
    float x, t, s;
    if (a <= k) { return y; }
    x = (a - k) * 2.0f;
    t = (x >= 3.0f) ? 1.0f : (x * (27.0f + x * x) / (27.0f + 9.0f * x * x));
    s = k + 0.25f * t;
    return y < 0.0f ? -s : s;
}

float fl_h8_warp_phase_f32(uint32_t mode, float ph01, float mod_acc,
                           float pw_bias, float dt, float inv_dt)
{
    uint32_t m = mode & 7u;
    float amt = flm_clampf((pw_bias - 64.0f) * (0.45f / 64.0f) + mod_acc * 0.38f, -0.44f, 0.44f);
    if (m == FL_H8M_PW) {
        float duty = 0.5f + amt;
        float m1 = 0.5f / duty;
        float m2 = 0.5f / (1.0f - duty);
        float wph = (ph01 < duty) ? (ph01 * m1) : (0.5f + (ph01 - duty) * m2);
        wph += fl_h8_blamp_f32(ph01, duty, dt, inv_dt, m2 - m1)
             + fl_h8_blamp_f32(ph01, 0.0f, dt, inv_dt, m1 - m2);
        return fl_h8_wrap01_f32(wph);
    }
    if (m == FL_H8M_PD1) {
        float knee = flm_clampf(0.25f - amt * 0.45f, 0.03f, 0.46f);
        float s1 = 0.25f / knee, s2 = 0.5f / knee;
        float wph;
        if (ph01 < knee) { wph = ph01 * s1; }
        else if (ph01 < 0.5f) { wph = 0.25f; }
        else if (ph01 < 0.5f + knee) { wph = 0.25f + (ph01 - 0.5f) * s2; }
        else { wph = 0.75f; }
        wph += fl_h8_blamp_f32(ph01, knee, dt, inv_dt, -s1)
             + fl_h8_blamp_f32(ph01, 0.5f, dt, inv_dt, s2)
             + fl_h8_blamp_f32(ph01, 0.5f + knee, dt, inv_dt, -s2)
             + fl_h8_blamp_f32(ph01, 0.0f, dt, inv_dt, s1);
        return fl_h8_wrap01_f32(wph);
    }
    if (m == FL_H8M_PD2) {
        float knee = flm_clampf(0.5f + amt, 0.06f, 0.94f);
        float m1 = 0.5f / knee;
        float m2 = 0.5f / (1.0f - knee);
        float wph = (ph01 < knee) ? (ph01 * m1) : (0.5f + (ph01 - knee) * m2);
        wph += fl_h8_blamp_f32(ph01, knee, dt, inv_dt, m2 - m1)
             + fl_h8_blamp_f32(ph01, 0.0f, dt, inv_dt, m1 - m2);
        return fl_h8_wrap01_f32(wph);
    }
    if (m == FL_H8M_PD3) {
        float mul = 1.0f + flm_fabsf(amt) * 2.8f;
        return fl_h8_wrap01_f32(ph01 * mul);
    }
    return ph01;
}

float fl_h8_wave_slow_f32(uint32_t w, uint32_t ph_u, float dt, uint8_t band,
                          uint32_t *rnd, float *n_lp,
                          fl_h8_legacy_wave_fn legacy_fn, void *legacy_ctx)
{
    switch (w) {
    case FL_H8W_TRI:
        return flm_tri_blamp((float)ph_u * (1.0f / 4294967296.0f), dt);
    case FL_H8W_SAW: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        return (2.0f * ph01 - 1.0f) - fl_h8_polyblep_f32(ph01, dt);
    }
    case FL_H8W_SQR: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        float ph02 = (float)(ph_u + 0x80000000u) * (1.0f / 4294967296.0f);
        float y = (ph01 < 0.5f) ? 1.0f : -1.0f;
        y += fl_h8_polyblep_f32(ph01, dt);
        y -= fl_h8_polyblep_f32(ph02, dt);
        return y;
    }
    case FL_H8W_PULSE: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        float ph02 = (float)(ph_u + 0xC0000000u) * (1.0f / 4294967296.0f);
        float y = (ph01 < 0.25f) ? 0.75f : -0.25f;
        y += 0.5f * fl_h8_polyblep_f32(ph01, dt);
        y -= 0.5f * fl_h8_polyblep_f32(ph02, dt);
        return y * 1.25f;
    }
    case FL_H8W_NOISE: {
        *rnd = *rnd * 1664525u + 1013904223u;
        return ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
    }
    case FL_H8W_NOISE_LP: {
        float wn;
        *rnd = *rnd * 1664525u + 1013904223u;
        wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        *n_lp += 0.14f * (wn - *n_lp);
        return flm_clampf(*n_lp * 1.85f, -1.0f, 1.0f);
    }
    case FL_H8W_NOISE_BP: {
        float wn, prev;
        *rnd = *rnd * 1664525u + 1013904223u;
        wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        prev = *n_lp;
        *n_lp += 0.35f * (wn - *n_lp);
        return flm_clampf((wn - prev) * 0.9f + 0.35f * flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case FL_H8W_NOISE_AIR: {
        float wn;
        *rnd = *rnd * 1664525u + 1013904223u;
        wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        *n_lp += 0.42f * (wn - *n_lp);
        return flm_clampf((wn - *n_lp) * 1.15f + 0.25f * flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case FL_H8W_NOISE_VELV: {
        uint32_t r;
        float imp;
        *rnd = *rnd * 1664525u + 1013904223u;
        r = *rnd;
        imp = ((r & 7u) == 0u) ? ((r & 8u) ? 0.95f : -0.95f) : 0.0f;
        *n_lp += 0.22f * (imp - *n_lp);
        return flm_clampf(*n_lp * 1.4f + 0.20f * flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case FL_H8W_BENT:
    case FL_H8W_HOLLOW:
    case FL_H8W_SUPERSW:
    case FL_H8W_HALF:
    case FL_H8W_ABS:
    case FL_H8W_QUART:
    case FL_H8W_KFOLD:
    case FL_H8W_KHYPR:
        if (legacy_fn != NULL) {
            return legacy_fn(legacy_ctx, w, ph_u, band, rnd);
        }
        return flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f)));
    default:
        return flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f)));
    }
}

float fl_h8_wave_eval_f32(uint32_t w, uint32_t ph_u, float dt, uint8_t band,
                          uint32_t *rnd, float *n_lp,
                          const int16_t (*ext_wt)[256],
                          fl_h8_legacy_wave_fn legacy_fn, void *legacy_ctx)
{
    if (w == FL_H8W_SINE) {
        return flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f)));
    }
    if (ext_wt != NULL && w >= FL_H8_EXT_WT_OFF && w < FL_H8W_N &&
        (w < FL_H8W_NOISE_LP || w > FL_H8W_NOISE_VELV)) {
        const int16_t *T = ext_wt[w - FL_H8_EXT_WT_OFF];
        uint32_t i0 = ph_u >> 24;
        uint32_t i1 = (i0 + 1u) & 255u;
        float mu = (float)((ph_u >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
        float a = (float)T[i0];
        float b = (float)T[i1];
        float v = (a + (b - a) * mu) * (1.0f / 32768.0f);
        if (dt > 0.05f) {
            float nyq_bl = flm_clampf((dt - 0.05f) * 3.8f, 0.0f, 0.88f);
            float s = flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f)));
            v += nyq_bl * (s - v);
        }
        return v;
    }
    return fl_h8_wave_slow_f32(w, ph_u, dt, band, rnd, n_lp, legacy_fn, legacy_ctx);
}

float fl_h8_lfo_eval_shape(const fl_h8_lfo_t *lf, const int8_t *step8,
                           float ph01, float sh, float prev_sh)
{
    switch (lf->shape % FL_H8L_SHAPE_N) {
    case FL_H8L_SIN:        return flm_sin_turns(ph01);
    case FL_H8L_TRI:        return (ph01 < 0.25f) ? (4.0f * ph01) : (ph01 < 0.75f ? (2.0f - 4.0f * ph01) : (4.0f * ph01 - 4.0f));
    case FL_H8L_SAW:        return 2.0f * ph01 - 1.0f;
    case FL_H8L_SQR:        return (ph01 < 0.5f) ? 1.0f : -1.0f;
    case FL_H8L_SH:         return sh;
    case FL_H8L_RND_SMOOTH: return prev_sh + (sh - prev_sh) * (ph01 * ph01 * (3.0f - 2.0f * ph01));
    case FL_H8L_EXP_DEC:    return 2.0f * flm_expf(-4.5f * ph01) - 1.0f;
    case FL_H8L_STEP8: {
        uint32_t si = (uint32_t)(ph01 * (float)FL_H8_LFO_STEPS) & (FL_H8_LFO_STEPS - 1u);
        return (step8 != NULL) ? ((float)step8[si] * (1.0f / 64.0f)) : 0.0f;
    }
    default: return 0.0f;
    }
}

static void fl_h8_svf_step_f32(float v0, float g, float k, float a1, float a2, float a3,
                               float *ic1, float *ic2, float *lp, float *bp, float *hp)
{
    float v3 = v0 - *ic2;
    float v1 = a1 * (*ic1) + a2 * v3;
    float v2 = *ic2 + a2 * (*ic1) + a3 * v3;
    (void)g;
    *ic1 = flm_flush(flm_clampf(2.0f * v1 - *ic1, -3.0f, 3.0f));
    *ic2 = flm_flush(flm_clampf(2.0f * v2 - *ic2, -3.0f, 3.0f));
    *lp = v2;
    *bp = v1;
    *hp = v0 - k * v1 - v2;
}

void fl_h8_flt1_calc(uint8_t mode, float cut_norm, float res01,
                     float env_oct, float mod_oct, float fs,
                     fl_h8_flt1_coeff_t *c)
{
    float inv_fs, key_hz, fc, g, k;
    c->mode = (uint8_t)(mode % FL_H8F_N);
    if (c->mode == FL_H8F_BYPASS) { return; }
    inv_fs = 1.0f / fs;
    key_hz = 100.0f * flm_exp2f(flm_clampf(cut_norm * 7.2f + env_oct + mod_oct, 0.0f, 8.2f));
    fc = flm_clampf(key_hz, 55.0f, fs * 0.42f);

    if (c->mode == FL_H8F_FORMANT_VOW) {
        static const float F1[5] = { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
        static const float F2[5] = { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
        float u = flm_clampf(cut_norm + env_oct * 0.16f + mod_oct * 0.16f, 0.0f, 1.0f) * 4.0f;
        uint32_t i0 = (uint32_t)u;
        float fr, fc1, fc2, k_f;
        if (i0 >= 4u) { i0 = 3u; }
        fr = u - (float)i0;
        fc1 = flm_clampf(F1[i0] + (F1[i0 + 1u] - F1[i0]) * fr, 120.0f, fs * 0.40f);
        fc2 = flm_clampf(F2[i0] + (F2[i0 + 1u] - F2[i0]) * fr, 200.0f, fs * 0.40f);
        k_f = 0.55f - 0.35f * res01;
        c->g1 = flm_tanf(FLM_PI * fc1 * inv_fs);
        c->k1 = k_f;
        c->a1_1 = 1.0f / (1.0f + c->g1 * (c->g1 + k_f));
        c->a2_1 = c->g1 * c->a1_1;
        c->a3_1 = c->g1 * c->a2_1;
        c->g2 = flm_tanf(FLM_PI * fc2 * inv_fs);
        c->k2 = k_f * 1.15f;
        c->a1_2 = 1.0f / (1.0f + c->g2 * (c->g2 + c->k2));
        c->a2_2 = c->g2 * c->a1_2;
        c->a3_2 = c->g2 * c->a2_2;
        return;
    }

    if (c->mode == FL_H8F_COMB_POS || c->mode == FL_H8F_COMB_NEG) {
        float fc_comb = flm_clampf(360.0f * flm_exp2f(flm_clampf(cut_norm * 4.2f + env_oct * 0.5f + mod_oct * 0.5f, 0.0f, 4.8f)),
                                   360.0f, fs * 0.25f);
        c->comb_dly = flm_clampf(fs / fc_comb, 4.0f, (float)(FL_H8_COMB_LEN - 3u));
        c->comb_fb  = 0.25f + 0.65f * res01;
        return;
    }

    g = flm_tanf(FLM_PI * fc * inv_fs);
    k = 2.0f * (1.0f - res01 * 0.88f);
    if (c->mode == FL_H8F_LP24 || c->mode == FL_H8F_HP24) {
        k = 2.0f * (1.0f - res01 * 0.72f);
    }
    c->g1 = g; c->k1 = k;
    c->a1_1 = 1.0f / (1.0f + g * (g + k));
    c->a2_1 = g * c->a1_1;
    c->a3_1 = g * c->a2_1;
    c->g2 = g; c->k2 = (c->mode == FL_H8F_LP24 || c->mode == FL_H8F_HP24) ? 1.65f : k;
    c->a1_2 = 1.0f / (1.0f + g * (g + c->k2));
    c->a2_2 = g * c->a1_2;
    c->a3_2 = g * c->a2_2;
    c->morph_m = flm_clampf((cut_norm + env_oct * 0.14f + mod_oct * 0.14f - 0.12f) * 1.32f, 0.0f, 1.0f);
}

static float fl_h8_flt1_run_ch(const fl_h8_flt1_coeff_t *c, float v0,
                               float *ic1_a, float *ic2_a, float *ic1_b, float *ic2_b,
                               float *comb_buf, uint8_t comb_w)
{
    float lp, bp, hp;
    if (c->mode == FL_H8F_BYPASS) { return v0; }

    if (c->mode == FL_H8F_COMB_POS || c->mode == FL_H8F_COMB_NEG) {
        float rpos = (float)comb_w - c->comb_dly;
        uint32_t i0, i1;
        float fr, dly, sgn, w;
        while (rpos < 0.0f) { rpos += (float)FL_H8_COMB_LEN; }
        i0 = (uint32_t)rpos & (FL_H8_COMB_LEN - 1u);
        i1 = (i0 + 1u) & (FL_H8_COMB_LEN - 1u);
        fr = rpos - (float)(uint32_t)rpos;
        dly = comb_buf[i0] + (comb_buf[i1] - comb_buf[i0]) * fr;
        sgn = (c->mode == FL_H8F_COMB_NEG) ? -1.0f : 1.0f;
        w = flm_clampf(v0 + sgn * c->comb_fb * dly, -2.5f, 2.5f);
        comb_buf[comb_w] = flm_flush(w * 0.92f);
        return 0.72f * w;
    }

    if (c->mode == FL_H8F_FORMANT_VOW) {
        float lp1, bp1, hp1, lp2, bp2, hp2;
        fl_h8_svf_step_f32(v0, c->g1, c->k1, c->a1_1, c->a2_1, c->a3_1, ic1_a, ic2_a, &lp1, &bp1, &hp1);
        fl_h8_svf_step_f32(v0, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return 0.88f * bp1 + 0.72f * bp2;
    }

    fl_h8_svf_step_f32(v0, c->g1, c->k1, c->a1_1, c->a2_1, c->a3_1, ic1_a, ic2_a, &lp, &bp, &hp);
    switch (c->mode) {
    case FL_H8F_LP12:  return lp;
    case FL_H8F_BP12:  return bp * (1.85f + 0.25f * (2.0f - c->k1));
    case FL_H8F_HP12:  return hp;
    case FL_H8F_NOTCH: return v0 - c->k1 * bp;
    case FL_H8F_PEAK:  return v0 + (1.0f - 0.35f * c->k1) * bp;
    case FL_H8F_LP24: {
        float lp2, bp2, hp2;
        fl_h8_svf_step_f32(lp, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return lp2;
    }
    case FL_H8F_HP24: {
        float lp2, bp2, hp2;
        fl_h8_svf_step_f32(hp, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return hp2;
    }
    case FL_H8F_MORPH_LP_HP: {
        float m = c->morph_m;
        float om = 1.0f - m;
        return (om * om) * lp + (2.0f * om * m) * bp + (m * m) * hp;
    }
    default: return v0;
    }
}

static float fl_h8_flt2_ladder_run_ch(uint8_t mode, float G, float G2, float G3, float inv_den,
                                      float k_lad, float drv, float drv_comp,
                                      float x_in, float *s, float adaa[4])
{
    float u_in, S, u, v, y0, y1, y2, y3;
    if (mode == FL_H8_FLT2_BYPASS) { return x_in; }
    u_in = (drv > 1.01f) ? (fl_h8_softclip_adaa2_4f(x_in * drv, adaa) * drv_comp) : x_in;
    u_in *= (1.0f + 0.25f * k_lad);
    S = (G3 * s[0] + G2 * s[1] + G * s[2] + s[3]) * (1.0f - G);
    u = flm_clampf((u_in - k_lad * S) * inv_den, -2.5f, 2.5f);
    v = G * (u - s[0]);  y0 = v + s[0]; s[0] = flm_flush(y0 + v);
    v = G * (y0 - s[1]); y1 = v + s[1]; s[1] = flm_flush(y1 + v);
    v = G * (y1 - s[2]); y2 = v + s[2]; s[2] = flm_flush(y2 + v);
    v = G * (y2 - s[3]); y3 = v + s[3]; s[3] = flm_flush(y3 + v);
    switch (mode) {
    case FL_H8_FLT2_LP12: return y1;
    case FL_H8_FLT2_HP24: return u - 4.0f * y0 + 6.0f * y1 - 4.0f * y2 + y3;
    case FL_H8_FLT2_BP24: return 4.0f * (y1 - 2.0f * y2 + y3);
    case FL_H8_FLT2_LP24:
    default:              return y3;
    }
}

void fl_h8_finish_sample(fl_h8_voice_state_t *x, const fl_h8_flt1_coeff_t *flt1_c,
                         uint8_t flt2_mode, float f2_G, float f2_G2, float f2_G3,
                         float f2_inv_den, float f2_k, float f2_drv, float f2_comp,
                         uint8_t flt_route, uint8_t cfg_flt_mix, float flt_mix01,
                         uint32_t os_n, int has_stereo, float gain_f,
                         float amp_cur, float fade_f,
                         const float lo_os_l[2], const float lo_os_r[2],
                         const float hi_os_l[2], const float hi_os_r[2],
                         float *out_l, float *out_r)
{
    float sig_l = (os_n == 2u ? flm_hiir_2x_down(&x->hiir, lo_os_l[0], lo_os_l[1]) : lo_os_l[0]) * gain_f;
    if (!has_stereo && flt_route != FL_H8_FLT_SPLIT_OP_03_47) {
        float f1_l = fl_h8_flt1_run_ch(flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                       &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
        float out_s_l, dc_l, yl;
        if (flt_route == FL_H8_FLT_PARALLEL && flt2_mode != FL_H8_FLT2_BYPASS) {
            float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, sig_l, x->flt2_s_l, x->flt2_adaa_l);
            out_s_l = (1.0f - flt_mix01) * f1_l + flt_mix01 * f2_l;
        } else if (flt_route == FL_H8_FLT_SERIES && flt2_mode != FL_H8_FLT2_BYPASS) {
            float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, f1_l, x->flt2_s_l, x->flt2_adaa_l);
            out_s_l = f1_l + (f2_l - f1_l) * flt_mix01;
        } else {
            out_s_l = f1_l;
        }
        x->comb_w = (uint8_t)((x->comb_w + 1u) & (FL_H8_COMB_LEN - 1u));
        dc_l = out_s_l - x->dc_x_l + 0.997f * x->dc_y_l;
        x->dc_x_l = out_s_l; x->dc_y_l = flm_flush(dc_l);
        yl = fl_h8_soft_knee_f32(dc_l * amp_cur, 0.72f) * fade_f;
        *out_l += yl;
        *out_r += yl;
    } else {
        float sig_r = (os_n == 2u ? flm_hiir_2x_down(&x->hiir_r, lo_os_r[0], lo_os_r[1]) : lo_os_r[0]) * gain_f;
        float out_s_l, out_s_r, dc_l, dc_r;
        if (flt_route == FL_H8_FLT_SPLIT_OP_03_47) {
            float hi_l = (os_n == 2u ? flm_hiir_2x_down(&x->hiir_hi_l, hi_os_l[0], hi_os_l[1]) : hi_os_l[0]) * gain_f;
            float hi_r = (os_n == 2u ? flm_hiir_2x_down(&x->hiir_hi_r, hi_os_r[0], hi_os_r[1]) : hi_os_r[0]) * gain_f;
            float f1_l = fl_h8_flt1_run_ch(flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                           &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
            float f1_r = fl_h8_flt1_run_ch(flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                           &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
            float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, hi_l, x->flt2_s_l, x->flt2_adaa_l);
            float f2_r = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, hi_r, x->flt2_s_r, x->flt2_adaa_r);
            float m_sp = (cfg_flt_mix == 0u) ? 0.5f : flt_mix01;
            out_s_l = 2.0f * ((1.0f - m_sp) * f1_l + m_sp * f2_l);
            out_s_r = 2.0f * ((1.0f - m_sp) * f1_r + m_sp * f2_r);
        } else if (flt_route == FL_H8_FLT_PARALLEL && flt2_mode != FL_H8_FLT2_BYPASS) {
            float f1_l = fl_h8_flt1_run_ch(flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                           &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
            float f1_r = fl_h8_flt1_run_ch(flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                           &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
            float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, sig_l, x->flt2_s_l, x->flt2_adaa_l);
            float f2_r = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, sig_r, x->flt2_s_r, x->flt2_adaa_r);
            out_s_l = (1.0f - flt_mix01) * f1_l + flt_mix01 * f2_l;
            out_s_r = (1.0f - flt_mix01) * f1_r + flt_mix01 * f2_r;
        } else {
            float f1_l = fl_h8_flt1_run_ch(flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                           &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
            float f1_r = fl_h8_flt1_run_ch(flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                           &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
            if (flt_route == FL_H8_FLT_SERIES && flt2_mode != FL_H8_FLT2_BYPASS) {
                float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                      f2_drv, f2_comp, f1_l, x->flt2_s_l, x->flt2_adaa_l);
                float f2_r = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                      f2_drv, f2_comp, f1_r, x->flt2_s_r, x->flt2_adaa_r);
                out_s_l = f1_l + (f2_l - f1_l) * flt_mix01;
                out_s_r = f1_r + (f2_r - f1_r) * flt_mix01;
            } else {
                out_s_l = f1_l;
                out_s_r = f1_r;
            }
        }
        x->comb_w = (uint8_t)((x->comb_w + 1u) & (FL_H8_COMB_LEN - 1u));
        dc_l = out_s_l - x->dc_x_l + 0.997f * x->dc_y_l;
        x->dc_x_l = out_s_l; x->dc_y_l = flm_flush(dc_l);
        dc_r = out_s_r - x->dc_x_r + 0.997f * x->dc_y_r;
        x->dc_x_r = out_s_r; x->dc_y_r = flm_flush(dc_r);
        *out_l += fl_h8_soft_knee_f32(dc_l * amp_cur, 0.72f) * fade_f;
        *out_r += fl_h8_soft_knee_f32(dc_r * amp_cur, 0.72f) * fade_f;
    }
}
