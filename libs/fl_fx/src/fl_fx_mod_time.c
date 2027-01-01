/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room modulation, lo-fi & time FX: BITCRUSH, RING/HILB, ROTARY,
 * PHASER 8P, TZ-FLANGE, DIM CHORUS, PING-PONG. Zero globals, zero heap. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <stddef.h>

#define FL_MT_TAU 6.28318530717958647692f

static float fl_mt_read_lin(const float *buf, uint32_t mask, uint32_t wp, float delay)
{
    uint32_t i0, i1;
    float f, idx;
    if (delay < 0.0f) { delay = 0.0f; }
    if (delay > (float)(mask - 1u)) { delay = (float)(mask - 1u); }
    idx = (float)wp - delay;
    while (idx < 0.0f) { idx += (float)(mask + 1u); }
    i0 = (uint32_t)idx & mask;
    i1 = (i0 + 1u) & mask;
    f = idx - floorf(idx);
    return buf[i0] + f * (buf[i1] - buf[i0]);
}

void fl_bitcrush_process_f32(fl_bitcrush_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix)
{
    float bits = 16.0f - p0 * 13.0f; /* 16..3 bits */
    float levels = powf(2.0f, bits - 1.0f);
    float inv_l = 1.0f / levels;
    float rate_hz = 24000.0f * powf(0.025f, p1);
    float inc = flm_clampf(rate_hz / fs, 0.005f, 1.0f);
    float drive = 1.0f + p2 * 3.5f;
    float dry = 1.0f - wet_mix;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        st->phase += inc;
        if (st->phase >= 1.0f) {
            st->phase -= floorf(st->phase);
            st->hold_l = floorf(tanhf(xl * drive) * levels + 0.5f) * inv_l;
            st->hold_r = floorf(tanhf(xr * drive) * levels + 0.5f) * inv_l;
        }
        io_l[i] = dry * xl + wet_mix * flm_clampf(st->hold_l, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(st->hold_r, -2.0f, 2.0f);
    }
}

static float fl_hilb_ap_step(float x, float a, float *z1, float *z2)
{
    /* Exact unit-magnitude 2nd-order allpass DF-II transposed:
     * y[n] = a^2 * x[n] + x[n-2] - a^2 * y[n-2]. */
    float a2 = a * a;
    float y = a2 * x + *z1;
    *z1 = *z2;
    *z2 = x - a2 * y;
    if (!isfinite(*z1) || fabsf(*z1) < 1e-20f) { *z1 = 0.0f; }
    if (!isfinite(*z2) || fabsf(*z2) < 1e-20f) { *z2 = 0.0f; }
    return y;
}

void fl_ring_hilb_process_f32(fl_ring_hilb_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float p0, float p1, float p2, float wet_mix)
{
    /* Classic 6-pole IIR quadrature Hilbert coefficients (Niemitalo / Weaver). */
    static const float c_i[3] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f };
    static const float c_q[3] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f };
    float freq_hz = 2.0f + p0 * p0 * 1400.0f;
    float ssb_mix = p1; /* 0 = Ring Mod, 1 = Hilbert SSB Shift */
    float spread = (p2 - 0.5f) * 2.0f;
    float inc = flm_clampf(freq_hz / fs, 0.0f, 0.42f);
    float dry = 1.0f - wet_mix;
    uint32_t i, k;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float c = cosf(st->osc_ph * FL_MT_TAU);
        float s = sinf(st->osc_ph * FL_MT_TAU);
        float rm_l = xl * c;
        float rm_r = xr * cosf((st->osc_ph + 0.125f * spread) * FL_MT_TAU);
        float il = xl, ql = xl, ir = xr, qr = xr;
        float ssb_l, ssb_r, wl, wr;

        for (k = 0u; k < 3u; ++k) {
            il = fl_hilb_ap_step(il, c_i[k], &st->ap_i_z1[k], &st->ap_i_z2[k]);
            ql = fl_hilb_ap_step(ql, c_q[k], &st->ap_q_z1[k], &st->ap_q_z2[k]);
            ir = fl_hilb_ap_step(ir, c_i[k], &st->ap_ir_z1[k], &st->ap_ir_z2[k]);
            qr = fl_hilb_ap_step(qr, c_q[k], &st->ap_qr_z1[k], &st->ap_qr_z2[k]);
        }
        ssb_l = il * c - ql * s;
        ssb_r = ir * c + qr * s * (spread >= 0.0f ? -1.0f : 1.0f);
        wl = rm_l * (1.0f - ssb_mix) + ssb_l * ssb_mix;
        wr = rm_r * (1.0f - ssb_mix) + ssb_r * ssb_mix;

        st->osc_ph += inc;
        if (st->osc_ph >= 1.0f) { st->osc_ph -= floorf(st->osc_ph); }
        io_l[i] = dry * xl + wet_mix * flm_clampf(wl, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(wr, -2.0f, 2.0f);
    }
}

void fl_rotary_process_f32(fl_rotary_st_t *st, float *io_l, float *io_r,
                           uint32_t frames, float fs,
                           float p0, float p1, float p2, float wet_mix)
{
    float horn_hz = 0.6f + p0 * 6.8f;
    float drum_hz = 0.45f + p0 * 5.0f;
    float depth = 12.0f + p1 * 55.0f;
    float drive = 1.0f + p2 * 2.2f;
    float xover_a = 1.0f - expf(-FL_MT_TAU * 800.0f / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = tanhf(io_l[i] * drive), xr = tanhf(io_r[i] * drive);
        float lo_l, lo_r, hi_l, hi_r, h_dl, h_dr, wl, wr;
        float sh = sinf(st->horn_ph * FL_MT_TAU);
        float ch = cosf(st->horn_ph * FL_MT_TAU);
        float sd = sinf(st->drum_ph * FL_MT_TAU);

        st->lp_l += xover_a * (xl - st->lp_l);
        st->lp_r += xover_a * (xr - st->lp_r);
        lo_l = st->lp_l; hi_l = xl - lo_l;
        lo_r = st->lp_r; hi_r = xr - lo_r;

        st->horn_buf[0][st->wp] = hi_l;
        st->horn_buf[1][st->wp] = hi_r;
        h_dl = fl_mt_read_lin(st->horn_buf[0], FL_ROT_MAX_SAMP - 1u, st->wp, 90.0f + sh * depth);
        h_dr = fl_mt_read_lin(st->horn_buf[1], FL_ROT_MAX_SAMP - 1u, st->wp, 90.0f - sh * depth);
        st->wp = (st->wp + 1u) & (FL_ROT_MAX_SAMP - 1u);

        wl = lo_l * (0.8f + 0.2f * sd) + h_dl * (0.75f + 0.25f * ch);
        wr = lo_r * (0.8f - 0.2f * sd) + h_dr * (0.75f - 0.25f * ch);

        st->horn_ph += horn_hz / fs;
        st->drum_ph += drum_hz / fs;
        if (st->horn_ph >= 1.0f) { st->horn_ph -= floorf(st->horn_ph); }
        if (st->drum_ph >= 1.0f) { st->drum_ph -= floorf(st->drum_ph); }

        io_l[i] = dry * io_l[i] + wet_mix * flm_clampf(wl, -2.0f, 2.0f);
        io_r[i] = dry * io_r[i] + wet_mix * flm_clampf(wr, -2.0f, 2.0f);
    }
}

void fl_phaser_st_process_f32(fl_phaser_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float p0, float p1, float p2, float wet_mix)
{
    float rate_hz = 0.08f + p0 * p0 * 5.0f;
    float depth = p1;
    float fb = (p2 - 0.1f) * 0.82f;
    float dry = 1.0f - wet_mix;
    uint32_t i, s;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    if (fb > 0.78f) { fb = 0.78f; }
    if (fb < -0.78f) { fb = -0.78f; }

    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float yl = xl + st->fb_l * fb;
        float yr = xr + st->fb_r * fb;
        float fl = 280.0f + (0.5f + 0.5f * sinf(st->lfo_ph * FL_MT_TAU)) * (2800.0f * depth + 120.0f);
        float fr = 280.0f + (0.5f + 0.5f * cosf(st->lfo_ph * FL_MT_TAU)) * (2800.0f * depth + 120.0f);
        float cl = (tanf(3.14159265f * flm_clampf(fl, 80.0f, 0.42f * fs) / fs) - 1.0f);
        float cr = (tanf(3.14159265f * flm_clampf(fr, 80.0f, 0.42f * fs) / fs) - 1.0f);
        float al = cl / (cl + 2.0f);
        float ar = cr / (cr + 2.0f);

        for (s = 0u; s < 8u; ++s) {
            float tl = yl * al + st->z[0][s];
            float tr = yr * ar + st->z[1][s];
            st->z[0][s] = yl - tl * al;
            st->z[1][s] = yr - tr * ar;
            yl = tl; yr = tr;
        }
        st->fb_l = tanhf(yl);
        st->fb_r = tanhf(yr);
        st->lfo_ph += rate_hz / fs;
        if (st->lfo_ph >= 1.0f) { st->lfo_ph -= floorf(st->lfo_ph); }

        io_l[i] = dry * xl + wet_mix * flm_clampf(0.5f * (xl + yl), -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(0.5f * (xr + yr), -2.0f, 2.0f);
    }
}

void fl_flanger_tz_process_f32(fl_flanger_tz_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix)
{
    float rate_hz = 0.05f + p0 * p0 * 3.5f;
    float depth = 10.0f + p1 * 180.0f;
    float fb = (p2 - 0.5f) * 1.56f;
    float center = 220.0f;
    float dry = 1.0f - wet_mix;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float s_l = sinf(st->lfo_ph * FL_MT_TAU);
        float s_r = cosf(st->lfo_ph * FL_MT_TAU);
        float dl, dr, ref_l, ref_r, wl, wr;

        st->buf[0][st->wp] = flm_clampf(xl + st->fb_l * fb, -2.0f, 2.0f);
        st->buf[1][st->wp] = flm_clampf(xr + st->fb_r * fb, -2.0f, 2.0f);

        ref_l = fl_mt_read_lin(st->buf[0], FL_FLG_MAX_SAMP - 1u, st->wp, center);
        ref_r = fl_mt_read_lin(st->buf[1], FL_FLG_MAX_SAMP - 1u, st->wp, center);
        dl = fl_mt_read_lin(st->buf[0], FL_FLG_MAX_SAMP - 1u, st->wp, center + s_l * depth);
        dr = fl_mt_read_lin(st->buf[1], FL_FLG_MAX_SAMP - 1u, st->wp, center + s_r * depth);
        st->wp = (st->wp + 1u) & (FL_FLG_MAX_SAMP - 1u);

        st->fb_l = tanhf(dl);
        st->fb_r = tanhf(dr);
        wl = 0.5f * (ref_l - dl);
        wr = 0.5f * (ref_r - dr);

        st->lfo_ph += rate_hz / fs;
        if (st->lfo_ph >= 1.0f) { st->lfo_ph -= floorf(st->lfo_ph); }

        io_l[i] = dry * xl + wet_mix * flm_clampf(wl, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(wr, -2.0f, 2.0f);
    }
}

void fl_chorus_dim_process_f32(fl_chorus_dim_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix)
{
    float rate_hz = 0.15f + p0 * 1.8f;
    float depth = (0.001f + p1 * 0.0045f) * fs;
    float spread = p2;
    float base = 0.009f * fs;
    float dry = 1.0f - wet_mix;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float s0 = sinf(st->lfo_ph * FL_MT_TAU);
        float s1 = cosf(st->lfo_ph * FL_MT_TAU);
        float c0, c1, c2, c3, wl, wr;

        st->buf[0][st->wp] = xl;
        st->buf[1][st->wp] = xr;
        c0 = fl_mt_read_lin(st->buf[0], FL_CHD_MAX_SAMP - 1u, st->wp, base + s0 * depth);
        c1 = fl_mt_read_lin(st->buf[0], FL_CHD_MAX_SAMP - 1u, st->wp, base * 1.15f - s1 * depth);
        c2 = fl_mt_read_lin(st->buf[1], FL_CHD_MAX_SAMP - 1u, st->wp, base + s1 * depth);
        c3 = fl_mt_read_lin(st->buf[1], FL_CHD_MAX_SAMP - 1u, st->wp, base * 1.15f - s0 * depth);
        st->wp = (st->wp + 1u) & (FL_CHD_MAX_SAMP - 1u);

        wl = 0.5f * ((c0 + c1) * (1.0f - 0.35f * spread) + (c2 + c3) * (0.35f * spread));
        wr = 0.5f * ((c2 + c3) * (1.0f - 0.35f * spread) + (c0 + c1) * (0.35f * spread));

        st->lfo_ph += rate_hz / fs;
        if (st->lfo_ph >= 1.0f) { st->lfo_ph -= floorf(st->lfo_ph); }

        io_l[i] = dry * xl + wet_mix * flm_clampf(wl, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(wr, -2.0f, 2.0f);
    }
}

void fl_pingpong_process_f32(fl_pingpong_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix)
{
    uint32_t dly = (uint32_t)(0.04f * fs + p0 * (float)(FL_PP_MAX_SAMP - 16u - (uint32_t)(0.04f * fs)));
    float fb = 0.08f + p1 * 0.80f;
    float lp_a = 1.0f - expf(-FL_MT_TAU * (900.0f + p2 * 11000.0f) / fs);
    float hp_a = 1.0f - expf(-FL_MT_TAU * 140.0f / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    if (dly < 16u) { dly = 16u; }
    if (dly >= FL_PP_MAX_SAMP) { dly = FL_PP_MAX_SAMP - 1u; }

    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t rd = (st->wp + FL_PP_MAX_SAMP - dly) & (FL_PP_MAX_SAMP - 1u);
        float dl = (float)st->buf[0][rd] * (1.0f / 32767.0f);
        float dr = (float)st->buf[1][rd] * (1.0f / 32767.0f);
        float wr_l, wr_r;

        st->lp_l += lp_a * (dl - st->lp_l);
        st->lp_r += lp_a * (dr - st->lp_r);
        st->hp_l += hp_a * (st->lp_l - st->hp_l);
        st->hp_r += hp_a * (st->lp_r - st->hp_r);

        /* Cross-coupled L <-> R ping-pong feedback. */
        wr_l = tanhf(0.5f * (xl + xr) + (st->lp_r - st->hp_r) * fb);
        wr_r = tanhf((st->lp_l - st->hp_l) * fb);
        st->buf[0][st->wp] = (int16_t)(wr_l * 32767.0f);
        st->buf[1][st->wp] = (int16_t)(wr_r * 32767.0f);
        st->wp = (st->wp + 1u) & (FL_PP_MAX_SAMP - 1u);

        io_l[i] = dry * xl + wet_mix * dl;
        io_r[i] = dry * xr + wet_mix * dr;
    }
}
