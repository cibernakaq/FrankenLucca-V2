/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave G2 Space & Time FX suite (53..58):
 *   SPRING_REV, PLATE_DATT, REV_DELAY, JUNO_CHORUS, SPACE_ECHO, DUB_DELAY.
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

static inline float g2_ap(float *buf, uint32_t mask, uint32_t *idx, float x, float g)
{
    uint32_t p = *idx & mask;
    float d = buf[p];
    float v = x - g * d;
    buf[p] = g2_safe(v);
    *idx = (p + 1u) & mask;
    return g2_safe(d + g * v);
}

static inline float g2_lp1(float x, float *z, float a)
{
    float y = *z + a * (x - *z);
    *z = (fabsf(y) < 1e-20f || !isfinite(y)) ? 0.0f : y;
    return *z;
}

void fl_fx_spring_rev_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r,
                                  uint32_t frames, float fs,
                                  float p0, float p1, float p2, float wet_mix)
{
    float decay = 0.35f + p0 * 0.56f;
    float boing = 0.45f + p1 * 0.32f;
    float a_damp = 1.0f - expf(-FL_G2_TAU * (1200.0f + (1.0f - p2) * 5200.0f) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i, s;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float mono = 0.5f * (xl + xr) + st->fb[0] * decay;
        float ap = mono;
        uint32_t wp = st->wpos[0] & 4095u;
        float dl, dr;
        for (s = 0u; s < 6u; ++s) {
            ap = g2_ap(st->ap_buf[s], 127u, &st->ap_idx[s], ap, boing);
        }
        st->dl_l[wp] = g2_safe(tanhf(ap));
        st->wpos[0] = (wp + 1u) & 4095u;
        dl = st->dl_l[(wp + 4096u - 1787u) & 4095u];
        dr = st->dl_l[(wp + 4096u - 2593u) & 4095u];
        st->fb[0] = g2_lp1(0.5f * (dl + dr), &st->lp[0], a_damp);
        io_l[i] = dry * xl + wet_mix * g2_safe(dl);
        io_r[i] = dry * xr + wet_mix * g2_safe(dr);
    }
}

void fl_fx_plate_datt_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r,
                                  uint32_t frames, float fs,
                                  float p0, float p1, float p2, float wet_mix)
{
    /* Compact Dattorro figure-eight plate tank. */
    float decay = 0.30f + p0 * 0.62f;
    float a_damp = 1.0f - expf(-FL_G2_TAU * (900.0f + (1.0f - p1) * 7500.0f) / fs);
    float mod_smp = p2 * 8.0f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float x = 0.5f * (xl + xr);
        float m = sinf(st->phase) * mod_smp;
        uint32_t w = st->wpos[0] & 4095u;
        float t1, t2;
        /* Input diffusion */
        x = g2_ap(st->ap_buf[0], 127u, &st->ap_idx[0], x, 0.72f);
        x = g2_ap(st->ap_buf[1], 127u, &st->ap_idx[1], x, 0.62f);
        /* Tank A & B cross-coupled */
        t1 = st->dl_l[(w + 4096u - (uint32_t)(2111.0f + m)) & 4095u];
        t2 = st->dl_r[(w + 4096u - (uint32_t)(2803.0f - m)) & 4095u];
        t1 = g2_lp1(t1, &st->lp[0], a_damp);
        t2 = g2_lp1(t2, &st->lp[1], a_damp);
        st->dl_l[w] = g2_safe(tanhf(x + t2 * decay));
        st->dl_r[w] = g2_safe(tanhf(x + t1 * decay));
        st->wpos[0] = (w + 1u) & 4095u;
        st->phase += FL_G2_TAU * 0.85f / fs;
        if (st->phase >= FL_G2_TAU) { st->phase -= FL_G2_TAU; }
        io_l[i] = dry * xl + wet_mix * g2_safe(t1);
        io_r[i] = dry * xr + wet_mix * g2_safe(t2);
    }
}

void fl_fx_rev_delay_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r,
                                 uint32_t frames, float fs,
                                 float p0, float p1, float p2, float wet_mix)
{
    uint32_t len = (uint32_t)flm_clampf((0.08f + p0 * 0.55f) * fs, 512.0f, 3800.0f);
    float fb = flm_clampf(p1 * 0.78f, 0.0f, 0.78f);
    float tone = 1.0f - p2 * 0.75f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t w = st->wpos[0] & 4095u;
        uint32_t ph0 = st->wpos[1] % len;
        uint32_t ph1 = (ph0 + (len >> 1u)) % len;
        float w0 = 0.5f * (1.0f - cosf(FL_G2_TAU * (float)ph0 / (float)len));
        float w1 = 0.5f * (1.0f - cosf(FL_G2_TAU * (float)ph1 / (float)len));
        uint32_t r0 = (w + 4096u - ph0) & 4095u;
        uint32_t r1 = (w + 4096u - ph1) & 4095u;
        float yl = st->dl_l[r0] * w0 + st->dl_l[r1] * w1;
        float yr = st->dl_r[r0] * w0 + st->dl_r[r1] * w1;
        st->lp[0] += tone * (yl - st->lp[0]);
        st->lp[1] += tone * (yr - st->lp[1]);
        st->dl_l[w] = g2_safe(tanhf(xl + st->lp[0] * fb));
        st->dl_r[w] = g2_safe(tanhf(xr + st->lp[1] * fb));
        st->wpos[0] = (w + 1u) & 4095u;
        st->wpos[1] = (ph0 + 1u) % len;
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}

void fl_fx_juno_chorus_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r,
                                   uint32_t frames, float fs,
                                   float p0, float p1, float p2, float wet_mix)
{
    int mode = (int)(flm_clampf(p0, 0.0f, 0.9999f) * 3.0f); /* I, II, I+II */
    float rate_hz = (mode == 0) ? 0.513f : ((mode == 1) ? 0.863f : 0.71f);
    float depth_ms = ((mode == 0) ? 1.8f : ((mode == 1) ? 2.4f : 3.2f)) * (0.4f + p1 * 0.9f);
    float warm = 1.0f - p2 * 0.65f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t w = st->wpos[0] & 4095u;
        float tri = 2.0f * fabsf(2.0f * (st->phase / FL_G2_TAU) - 1.0f) - 1.0f;
        float dl = (3.6f + tri * depth_ms) * 0.001f * fs;
        float dr = (3.6f - tri * depth_ms) * 0.001f * fs;
        float rpl = (float)w - flm_clampf(dl, 2.0f, 3800.0f);
        float rpr = (float)w - flm_clampf(dr, 2.0f, 3800.0f);
        int il, ir;
        float fl, fr, yl, yr;
        st->dl_l[w] = xl;
        st->dl_r[w] = xr;
        while (rpl < 0.0f) { rpl += 4096.0f; }
        while (rpr < 0.0f) { rpr += 4096.0f; }
        il = ((int)floorf(rpl)) & 4095;
        ir = ((int)floorf(rpr)) & 4095;
        fl = rpl - floorf(rpl);
        fr = rpr - floorf(rpr);
        yl = st->dl_l[il] * (1.0f - fl) + st->dl_l[(il + 1) & 4095] * fl;
        yr = st->dl_r[ir] * (1.0f - fr) + st->dl_r[(ir + 1) & 4095] * fr;
        st->lp[0] += warm * (yl - st->lp[0]);
        st->lp[1] += warm * (yr - st->lp[1]);
        st->wpos[0] = (w + 1u) & 4095u;
        st->phase += FL_G2_TAU * rate_hz / fs;
        if (st->phase >= FL_G2_TAU) { st->phase -= FL_G2_TAU; }
        io_l[i] = dry * xl + wet_mix * g2_safe(0.55f * xl + 0.65f * st->lp[0]);
        io_r[i] = dry * xr + wet_mix * g2_safe(0.55f * xr + 0.65f * st->lp[1]);
    }
}

void fl_fx_space_echo_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r,
                                  uint32_t frames, float fs,
                                  float p0, float p1, float p2, float wet_mix)
{
    uint32_t base = (uint32_t)flm_clampf((0.02f + p0 * 0.06f) * fs, 256.0f, 1200.0f);
    float fb = flm_clampf(p1 * 0.80f, 0.0f, 0.80f);
    float a_lp = 1.0f - expf(-FL_G2_TAU * (1000.0f + (1.0f - p2) * 5000.0f) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t w = st->wpos[0] & 4095u;
        float h1 = st->dl_l[(w + 4096u - base) & 4095u];
        float h2 = st->dl_l[(w + 4096u - (base * 2u)) & 4095u];
        float h3 = st->dl_r[(w + 4096u - (base * 3u)) & 4095u];
        float tap_l = 0.55f * h1 + 0.35f * h3;
        float tap_r = 0.55f * h2 + 0.35f * h3;
        float fb_sig = g2_lp1(tanhf(0.5f * (tap_l + tap_r)), &st->lp[0], a_lp);
        st->dl_l[w] = g2_safe(0.5f * (xl + xr) + fb_sig * fb);
        st->dl_r[w] = g2_safe(h2);
        st->wpos[0] = (w + 1u) & 4095u;
        io_l[i] = dry * xl + wet_mix * g2_safe(tap_l);
        io_r[i] = dry * xr + wet_mix * g2_safe(tap_r);
    }
}

void fl_fx_dub_delay_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r,
                                 uint32_t frames, float fs,
                                 float p0, float p1, float p2, float wet_mix)
{
    uint32_t d_l = (uint32_t)flm_clampf((0.02f + p0 * 0.06f) * fs, 128.0f, 3800.0f);
    uint32_t d_r = (uint32_t)flm_clampf((float)d_l * 0.75f, 96.0f, 3800.0f);
    float fb = flm_clampf(0.15f + p1 * 0.75f, 0.0f, 0.90f);
    float fc = 300.0f + p2 * 4500.0f;
    float a_lp = 1.0f - expf(-FL_G2_TAU * flm_clampf(fc, 150.0f, 0.42f * fs) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t w = st->wpos[0] & 4095u;
        float yl = st->dl_l[(w + 4096u - d_l) & 4095u];
        float yr = st->dl_r[(w + 4096u - d_r) & 4095u];
        float fbl = g2_lp1(tanhf(yr * fb + xl * 0.8f), &st->lp[0], a_lp);
        float fbr = g2_lp1(tanhf(yl * fb + xr * 0.8f), &st->lp[1], a_lp);
        st->dl_l[w] = g2_safe(fbl);
        st->dl_r[w] = g2_safe(fbr);
        st->wpos[0] = (w + 1u) & 4095u;
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}
