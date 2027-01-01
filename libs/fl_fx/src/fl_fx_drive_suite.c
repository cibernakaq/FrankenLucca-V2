/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave G2 Drive & Nonlinear FX suite (31..38):
 *   OVERDRIVE, FUZZ, WAVEFOLDER (ADAA1), AMP_CAB, EXCITER,
 *   SUB_BASS, ADAA_CLIP, TAPE_PLUS (Jiles-Atherton hysteresis + wow/flutter).
 * Zero globals, zero RT allocation, strictly finite & FS-invariant. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <stddef.h>

#define FL_G2_PI  3.14159265358979323846f
#define FL_G2_TAU 6.28318530717958647692f

static inline float g2_safe(float x)
{
    return (isfinite(x) && fabsf(x) < 1e6f) ? x : 0.0f;
}

static inline float g2_dc_block(float x, float *z_x, float *z_y, float r)
{
    float y = x - *z_x + r * (*z_y);
    *z_x = x;
    *z_y = (fabsf(y) < 1e-20f || !isfinite(y)) ? 0.0f : y;
    return *z_y;
}

static inline float g2_lp1(float x, float *z, float a)
{
    float y = *z + a * (x - *z);
    *z = (fabsf(y) < 1e-20f || !isfinite(y)) ? 0.0f : y;
    return *z;
}

static inline float g2_adaa_sin_fold(float x, float *x1, float g)
{
    float dx = x - *x1;
    float y;
    if (fabsf(dx) < 1e-4f) {
        y = sinf(0.5f * g * (x + *x1));
    } else {
        float f_now = -cosf(g * x) / g;
        float f_prv = -cosf(g * (*x1)) / g;
        y = (f_now - f_prv) / dx;
    }
    *x1 = x;
    return g2_safe(y);
}

static inline float g2_adaa_clip(float x, float *x1, float k)
{
    /* Antiderivative of tanh(k*u) is ln(cosh(k*u))/k; guard large args. */
    float dx = x - *x1;
    float y;
    if (fabsf(dx) < 1e-4f) {
        y = tanhf(0.5f * k * (x + *x1));
    } else {
        float u0 = fabsf(k * (*x1));
        float u1 = fabsf(k * x);
        float f0 = (u0 > 12.0f) ? (u0 - 0.69314718f) / k : logf(coshf(u0)) / k;
        float f1 = (u1 > 12.0f) ? (u1 - 0.69314718f) / k : logf(coshf(u1)) / k;
        y = (f1 - f0) / dx;
    }
    *x1 = x;
    return g2_safe(y);
}

void fl_fx_overdrive_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r,
                                 uint32_t frames, float fs,
                                 float p0, float p1, float p2, float wet_mix)
{
    float drive = 1.0f + p0 * 14.0f;
    float tone_fc = 600.0f + p1 * 9000.0f;
    float a_lp = 1.0f - expf(-FL_G2_TAU * flm_clampf(tone_fc, 200.0f, 0.44f * fs) / fs);
    float asym = (p2 - 0.5f) * 0.45f;
    float dry = 1.0f - wet_mix;
    float norm = 1.0f / (0.65f + 0.35f * tanhf(drive * 0.45f));
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float yl = tanhf(xl * drive + asym) - tanhf(asym);
        float yr = tanhf(xr * drive + asym) - tanhf(asym);
        yl = g2_lp1(yl * norm * 0.85f, &st->lp[0], a_lp);
        yr = g2_lp1(yr * norm * 0.85f, &st->lp[1], a_lp);
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}

void fl_fx_fuzz_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r,
                            uint32_t frames, float fs,
                            float p0, float p1, float p2, float wet_mix)
{
    float gain = 3.0f + p0 * 28.0f;
    float bias = (p1 - 0.5f) * 0.9f;
    float a_lp = 1.0f - expf(-FL_G2_TAU * (900.0f + p2 * 7000.0f) / fs);
    float dc_r = expf(-FL_G2_TAU * 25.0f / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float yl = xl * gain + bias;
        float yr = xr * gain + bias;
        yl = (yl > 0.0f) ? (1.0f - expf(-yl)) : (-1.0f + expf(yl * 1.4f));
        yr = (yr > 0.0f) ? (1.0f - expf(-yr)) : (-1.0f + expf(yr * 1.4f));
        yl = g2_dc_block(yl, &st->dc_x[0], &st->dc_y[0], dc_r);
        yr = g2_dc_block(yr, &st->dc_x[1], &st->dc_y[1], dc_r);
        yl = g2_lp1(yl * 0.72f, &st->lp[0], a_lp);
        yr = g2_lp1(yr * 0.72f, &st->lp[1], a_lp);
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}

void fl_fx_wavefolder_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r,
                                  uint32_t frames, float fs,
                                  float p0, float p1, float p2, float wet_mix)
{
    float folds = 1.5f + p0 * 9.0f;
    float sym = (p1 - 0.5f) * 1.2f;
    float a_lp = 1.0f - expf(-FL_G2_TAU * (1500.0f + p2 * 14000.0f) / fs);
    float dc_r = expf(-FL_G2_TAU * 25.0f / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float yl = g2_adaa_sin_fold(xl + sym * 0.25f, &st->x1[0], folds);
        float yr = g2_adaa_sin_fold(xr + sym * 0.25f, &st->x1[1], folds);
        yl = g2_dc_block(yl, &st->dc_x[0], &st->dc_y[0], dc_r);
        yr = g2_dc_block(yr, &st->dc_x[1], &st->dc_y[1], dc_r);
        yl = g2_lp1(yl * 0.85f, &st->lp[0], a_lp);
        yr = g2_lp1(yr * 0.85f, &st->lp[1], a_lp);
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}

void fl_fx_amp_cab_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix)
{
    float gain = 1.2f + p0 * 12.0f;
    float a_cab = 1.0f - expf(-FL_G2_TAU * (1800.0f + p1 * 5200.0f) / fs);
    float a_hp = expf(-FL_G2_TAU * (65.0f + p2 * 140.0f) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float yl = tanhf(1.6f * tanhf(xl * gain + 0.12f) - 0.12f);
        float yr = tanhf(1.6f * tanhf(xr * gain + 0.12f) - 0.12f);
        yl = g2_lp1(yl, &st->lp[0], a_cab);
        yl = g2_lp1(yl, &st->lp2[0], a_cab);
        yr = g2_lp1(yr, &st->lp[1], a_cab);
        yr = g2_lp1(yr, &st->lp2[1], a_cab);
        yl = g2_dc_block(yl, &st->dc_x[0], &st->dc_y[0], a_hp);
        yr = g2_dc_block(yr, &st->dc_x[1], &st->dc_y[1], a_hp);
        io_l[i] = dry * xl + wet_mix * g2_safe(yl * 0.9f);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr * 0.9f);
    }
}

void fl_fx_exciter_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix)
{
    float fc = 1200.0f + p0 * 6500.0f;
    float r_hp = expf(-FL_G2_TAU * flm_clampf(fc, 400.0f, 0.42f * fs) / fs);
    float harm = 1.0f + p1 * 5.0f;
    float even = p2 * 0.45f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float hl = g2_dc_block(xl, &st->dc_x[0], &st->dc_y[0], r_hp);
        float hr = g2_dc_block(xr, &st->dc_x[1], &st->dc_y[1], r_hp);
        float el = tanhf(hl * harm) + even * (hl * hl);
        float er = tanhf(hr * harm) + even * (hr * hr);
        float yl = xl + 0.55f * el;
        float yr = xr + 0.55f * er;
        io_l[i] = dry * xl + wet_mix * g2_safe(tanhf(yl));
        io_r[i] = dry * xr + wet_mix * g2_safe(tanhf(yr));
    }
}

void fl_fx_sub_bass_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r,
                                uint32_t frames, float fs,
                                float p0, float p1, float p2, float wet_mix)
{
    float a_lp = 1.0f - expf(-FL_G2_TAU * (70.0f + p0 * 140.0f) / fs);
    float sub_amt = 0.25f + p1 * 1.15f;
    float sat = 1.0f + p2 * 3.0f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float mono = 0.5f * (xl + xr);
        float filt = g2_lp1(mono, &st->lp[0], a_lp);
        float env = fabsf(filt);
        if (st->x1[0] <= 0.0f && filt > 0.0f) {
            st->phase ^= 1u;
        }
        st->x1[0] = filt;
        st->lp2[0] += 0.08f * (env - st->lp2[0]);
        {
            float sq = (st->phase ? 1.0f : -1.0f) * st->lp2[0] * 1.4f;
            float sub = g2_lp1(sq, &st->lp[1], a_lp);
            sub = tanhf(sub * sat);
            io_l[i] = dry * xl + wet_mix * g2_safe(xl + sub * sub_amt);
            io_r[i] = dry * xr + wet_mix * g2_safe(xr + sub * sub_amt);
        }
    }
}

void fl_fx_adaa_clip_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r,
                                 uint32_t frames, float fs,
                                 float p0, float p1, float p2, float wet_mix)
{
    float k = 1.0f + p0 * 10.0f;
    float drive = 0.8f + p1 * 5.0f;
    float trim = 0.4f + p2 * 0.8f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    (void)fs;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float yl = g2_adaa_clip(xl * drive, &st->x1[0], k) * trim;
        float yr = g2_adaa_clip(xr * drive, &st->x1[1], k) * trim;
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}

void fl_fx_tape_plus_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r,
                                 uint32_t frames, float fs,
                                 float p0, float p1, float p2, float wet_mix)
{
    float drive = 0.8f + p0 * 5.5f;
    float hyst = 0.08f + p1 * 0.48f;
    float wow_amt = p2 * 0.0025f * fs;
    float a_hf = 1.0f - expf(-FL_G2_TAU * (3200.0f + (1.0f - p1) * 9000.0f) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float hl = xl * drive, hr = xr * drive;
        float m_an_l = tanhf(hl + 0.18f * st->lp[0]);
        float m_an_r = tanhf(hr + 0.18f * st->lp[1]);
        float w = st->wow_ph;
        float mod = sinf(w) * wow_amt;
        uint32_t wp = st->phase & 255u;
        float rpos = (float)((wp + 240u) & 255u) - mod;
        int idx0 = ((int)floorf(rpos)) & 255;
        float frac = rpos - floorf(rpos);
        float yl, yr;
        /* Compact Jiles-Atherton hysteresis relaxation step */
        st->lp[0] += (1.0f - hyst) * (m_an_l - st->lp[0]);
        st->lp[1] += (1.0f - hyst) * (m_an_r - st->lp[1]);
        st->delay_l[wp] = g2_safe(g2_lp1(st->lp[0], &st->lp2[0], a_hf));
        st->delay_r[wp] = g2_safe(g2_lp1(st->lp[1], &st->lp2[1], a_hf));
        yl = st->delay_l[idx0] * (1.0f - frac) + st->delay_l[(idx0 + 1) & 255] * frac;
        yr = st->delay_r[idx0] * (1.0f - frac) + st->delay_r[(idx0 + 1) & 255] * frac;
        st->phase = (wp + 1u) & 255u;
        st->wow_ph += FL_G2_TAU * 1.15f / fs;
        if (st->wow_ph >= FL_G2_TAU) { st->wow_ph -= FL_G2_TAU; }
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}
