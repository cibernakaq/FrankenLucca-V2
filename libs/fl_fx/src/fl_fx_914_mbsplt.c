/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.4.0 FX #59 914FB (14-band ZDF/TPT fixed filter bank) &
 * #60 MB-SPLT (3-band Linkwitz-Riley 4th-order phase-coherent crossover).
 * See docs/ACADEMIC_REFERENCES.md §84 (Zavalishin 2018; Linkwitz 1976 JAES). */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>

#ifndef FL_FX914_PI
#define FL_FX914_PI 3.14159265358979323846f
#endif

static const float k_914_freqs[12] = {
    125.0f, 175.0f, 250.0f, 350.0f, 500.0f, 700.0f,
    1000.0f, 1400.0f, 2000.0f, 2800.0f, 4000.0f, 5600.0f
};

void fl_fx_914fb_process_f32(fl_fx_v24_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix)
{
    float safe_fs = (isfinite(fs) && fs >= 8000.0f) ? fs : 48000.0f;
    float tilt = (p0 - 0.5f) * 2.0f;       /* -1..+1 */
    float k = 0.15f + (1.0f - p1) * 0.72f; /* TPT SVF damping: low p1 = softer, high p1 = resonant */
    float odd_bal = p2;                    /* 0=even accent, 0.5=flat, 1=odd accent */
    float g_bp[12], a1[12], a2[12], a3[12], w_band[12];
    float glp, a1lp, a2lp, a3lp, ghp, a1hp, a2hp, a3hp;
    uint32_t b, i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (b = 0u; b < 12u; ++b) {
        float fc = k_914_freqs[b];
        float norm_b = ((float)b / 11.0f) * 2.0f - 1.0f;
        float eo = (b & 1u) ? (0.4f + odd_bal * 1.2f) : (1.6f - odd_bal * 1.2f);
        if (fc > safe_fs * 0.42f) { fc = safe_fs * 0.42f; }
        g_bp[b] = tanf(FL_FX914_PI * fc / safe_fs);
        a1[b] = 1.0f / (1.0f + g_bp[b] * (g_bp[b] + k));
        a2[b] = g_bp[b] * a1[b];
        a3[b] = g_bp[b] * a2[b];
        w_band[b] = 0.24f * (1.0f + 0.55f * tilt * norm_b) * eo;
        if (w_band[b] < 0.0f) { w_band[b] = 0.0f; }
    }
    {
        float f_lo = 125.0f;
        float f_hi = 5600.0f;
        if (f_hi > safe_fs * 0.42f) { f_hi = safe_fs * 0.42f; }
        glp = tanf(FL_FX914_PI * f_lo / safe_fs);
        a1lp = 1.0f / (1.0f + glp * (glp + 0.75f));
        a2lp = glp * a1lp; a3lp = glp * a2lp;
        ghp = tanf(FL_FX914_PI * f_hi / safe_fs);
        a1hp = 1.0f / (1.0f + ghp * (ghp + 0.75f));
        a2hp = ghp * a1hp; a3hp = ghp * a2hp;
    }

    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float sum_l = 0.0f, sum_r = 0.0f;
        /* LP end-band (125 Hz) */
        {
            float v3l = xl - st->lp_ic2[0], v1l = a1lp * st->lp_ic1[0] + a2lp * v3l, v2l = st->lp_ic2[0] + a2lp * st->lp_ic1[0] + a3lp * v3l;
            float v3r = xr - st->lp_ic2[1], v1r = a1lp * st->lp_ic1[1] + a2lp * v3r, v2r = st->lp_ic2[1] + a2lp * st->lp_ic1[1] + a3lp * v3r;
            st->lp_ic1[0] = 2.0f * v1l - st->lp_ic1[0]; st->lp_ic2[0] = 2.0f * v2l - st->lp_ic2[0];
            st->lp_ic1[1] = 2.0f * v1r - st->lp_ic1[1]; st->lp_ic2[1] = 2.0f * v2r - st->lp_ic2[1];
            sum_l += v2l * (0.38f * (1.0f - 0.5f * tilt));
            sum_r += v2r * (0.38f * (1.0f - 0.5f * tilt));
        }
        /* 12 bandpass TPT SVFs */
        for (b = 0u; b < 12u; ++b) {
            float v3l = xl - st->ic2[0][b];
            float v1l = a1[b] * st->ic1[0][b] + a2[b] * v3l;
            float v2l = st->ic2[0][b] + a2[b] * st->ic1[0][b] + a3[b] * v3l;
            float v3r = xr - st->ic2[1][b];
            float v1r = a1[b] * st->ic1[1][b] + a2[b] * v3r;
            float v2r = st->ic2[1][b] + a2[b] * st->ic1[1][b] + a3[b] * v3r;
            st->ic1[0][b] = 2.0f * v1l - st->ic1[0][b]; st->ic2[0][b] = 2.0f * v2l - st->ic2[0][b];
            st->ic1[1][b] = 2.0f * v1r - st->ic1[1][b]; st->ic2[1][b] = 2.0f * v2r - st->ic2[1][b];
            sum_l += v1l * w_band[b];
            sum_r += v1r * w_band[b];
        }
        /* HP end-band (5.6 kHz) */
        {
            float v3l = xl - st->hp_ic2[0], v1l = a1hp * st->hp_ic1[0] + a2hp * v3l, v2l = st->hp_ic2[0] + a2hp * st->hp_ic1[0] + a3hp * v3l;
            float v3r = xr - st->hp_ic2[1], v1r = a1hp * st->hp_ic1[1] + a2hp * v3r, v2r = st->hp_ic2[1] + a2hp * st->hp_ic1[1] + a3hp * v3r;
            float hpl = xl - 0.75f * v1l - v2l;
            float hpr = xr - 0.75f * v1r - v2r;
            st->hp_ic1[0] = 2.0f * v1l - st->hp_ic1[0]; st->hp_ic2[0] = 2.0f * v2l - st->hp_ic2[0];
            st->hp_ic1[1] = 2.0f * v1r - st->hp_ic1[1]; st->hp_ic2[1] = 2.0f * v2r - st->hp_ic2[1];
            sum_l += hpl * (0.38f * (1.0f + 0.5f * tilt));
            sum_r += hpr * (0.38f * (1.0f + 0.5f * tilt));
        }
        io_l[i] = xl + wet_mix * (tanhf(sum_l) - xl);
        io_r[i] = xr + wet_mix * (tanhf(sum_r) - xr);
    }
}

typedef struct lr2_coeff { float b0, b1, b2, a1, a2; } lr2_coeff_t;

static void make_bw2(lr2_coeff_t *c, float fc, float fs, int is_hp)
{
    float safe = (fc > fs * 0.42f) ? fs * 0.42f : (fc < 20.0f ? 20.0f : fc);
    float w0 = 2.0f * FL_FX914_PI * safe / fs;
    float cs = cosf(w0), sn = sinf(w0);
    float alpha = sn / 1.41421356237f;
    float inv_a0 = 1.0f / (1.0f + alpha);
    if (is_hp) {
        c->b0 = ((1.0f + cs) * 0.5f) * inv_a0;
        c->b1 = (-(1.0f + cs)) * inv_a0;
        c->b2 = c->b0;
    } else {
        c->b0 = ((1.0f - cs) * 0.5f) * inv_a0;
        c->b1 = (1.0f - cs) * inv_a0;
        c->b2 = c->b0;
    }
    c->a1 = (-2.0f * cs) * inv_a0;
    c->a2 = (1.0f - alpha) * inv_a0;
}

static float run_bq(const lr2_coeff_t *c, float x, float *z1, float *z2)
{
    float y = c->b0 * x + *z1;
    *z1 = c->b1 * x - c->a1 * y + *z2;
    *z2 = c->b2 * x - c->a2 * y;
    return y;
}

void fl_fx_mb_splt_process_f32(fl_fx_v24_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix)
{
    float safe_fs = (isfinite(fs) && fs >= 8000.0f) ? fs : 48000.0f;
    float f_lo = 80.0f + p0 * 520.0f;
    float f_hi = 1200.0f + p0 * 6800.0f;
    float drv = 1.0f + p1 * 3.0f;
    float lo_g = 1.35f - p2 * 0.7f;
    float hi_g = 0.65f + p2 * 0.7f;
    lr2_coeff_t lp1, hp1, lp2, hp2;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    make_bw2(&lp1, f_lo, safe_fs, 0);
    make_bw2(&hp1, f_lo, safe_fs, 1);
    make_bw2(&lp2, f_hi, safe_fs, 0);
    make_bw2(&hp2, f_hi, safe_fs, 1);

    for (i = 0u; i < frames; ++i) {
        uint32_t ch;
        float in_s[2] = { io_l[i], io_r[i] };
        float out_s[2];
        for (ch = 0u; ch < 2u; ++ch) {
            float x = in_s[ch];
            /* LR4 low split = cascaded 2nd-order Butterworth */
            float lo = run_bq(&lp1, run_bq(&lp1, x, &st->lr_z1[ch][0], &st->lr_z2[ch][0]),
                              &st->lr_z1[ch][1], &st->lr_z2[ch][1]);
            float mh = run_bq(&hp1, run_bq(&hp1, x, &st->lr_z1[ch][2], &st->lr_z2[ch][2]),
                              &st->lr_z1[ch][3], &st->lr_z2[ch][3]);
            float mid = run_bq(&lp2, run_bq(&lp2, mh, &st->lr_z1[ch][4], &st->lr_z2[ch][4]),
                               &st->lr_z1[ch][5], &st->lr_z2[ch][5]);
            float hi = run_bq(&hp2, run_bq(&hp2, mh, &st->lr_z1[ch][6], &st->lr_z2[ch][6]),
                              &st->lr_z1[ch][7], &st->lr_z2[ch][7]);
            /* Independent per-band soft drive & level trim */
            float y = lo * lo_g + (tanhf(mid * drv) / drv) * 1.1f + (tanhf(hi * (drv * 0.7f)) / (drv * 0.7f)) * hi_g;
            out_s[ch] = x + wet_mix * (y - x);
        }
        io_l[i] = out_s[0];
        io_r[i] = out_s[1];
    }
}
