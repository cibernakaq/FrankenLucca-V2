/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave G2 Dynamics & Stereo Imaging FX suite (47..52):
 *   DE_ESSER, NOISE_GATE, MB_SAT, PAR_COMP, TRANSIENT_PRO, STEREO_IMG.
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

static inline float g2_lp1(float x, float *z, float a)
{
    float y = *z + a * (x - *z);
    *z = (fabsf(y) < 1e-20f || !isfinite(y)) ? 0.0f : y;
    return *z;
}

void fl_fx_de_esser_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r,
                                uint32_t frames, float fs,
                                float p0, float p1, float p2, float wet_mix)
{
    float fc = 3200.0f + p0 * 5200.0f;
    float thresh = 0.008f + (1.0f - p1) * 0.20f;
    float amt = 0.25f + p2 * 0.70f;
    float a_lp = 1.0f - expf(-FL_G2_TAU * flm_clampf(fc, 1500.0f, 0.42f * fs) / fs);
    float atk = 1.0f - expf(-1.0f / (0.001f * fs));
    float rel = 1.0f - expf(-1.0f / (0.045f * fs));
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float low_l = g2_lp1(xl, &st->lp1[0], a_lp);
        float low_r = g2_lp1(xr, &st->lp1[1], a_lp);
        float hi_l = xl - low_l, hi_r = xr - low_r;
        float det = 0.5f * (fabsf(hi_l) + fabsf(hi_r));
        float gain = 1.0f;
        st->env_f += ((det > st->env_f) ? atk : rel) * (det - st->env_f);
        if (st->env_f > thresh) {
            float over = (st->env_f - thresh) / (st->env_f + 1e-6f);
            gain = 1.0f - flm_clampf(over * amt * 1.8f, 0.0f, 0.85f);
        } else {
            gain = 1.0f - amt * 0.08f;
        }
        io_l[i] = dry * xl + wet_mix * g2_safe(low_l + hi_l * gain);
        io_r[i] = dry * xr + wet_mix * g2_safe(low_r + hi_r * gain);
    }
}

void fl_fx_noise_gate_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r,
                                  uint32_t frames, float fs,
                                  float p0, float p1, float p2, float wet_mix)
{
    float open_th = 0.002f + p0 * 0.25f;
    float close_th = open_th * 0.65f;
    float atk = 1.0f - expf(-1.0f / (0.001f * fs));
    float rel = 1.0f - expf(-1.0f / ((0.02f + p1 * 0.35f) * fs));
    float floor_g = (1.0f - p2) * 0.2f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float det = fmaxf(fabsf(xl), fabsf(xr));
        float tgt;
        st->env_f += ((det > st->env_f) ? atk : rel) * (det - st->env_f);
        if (st->gate_open) {
            if (st->env_f < close_th) { st->gate_open = 0u; }
        } else {
            if (st->env_f > open_th) { st->gate_open = 1u; }
        }
        tgt = st->gate_open ? 1.0f : floor_g;
        st->env_s += ((tgt > st->env_s) ? atk : rel) * (tgt - st->env_s);
        io_l[i] = dry * xl + wet_mix * (xl * st->env_s);
        io_r[i] = dry * xr + wet_mix * (xr * st->env_s);
    }
}

void fl_fx_mb_sat_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float p0, float p1, float p2, float wet_mix)
{
    float a_lo = 1.0f - expf(-FL_G2_TAU * 220.0f / fs);
    float a_hi = 1.0f - expf(-FL_G2_TAU * 2800.0f / fs);
    float gl = 1.0f + p0 * 5.0f;
    float gm = 1.0f + p1 * 6.0f;
    float gh = 1.0f + p2 * 7.0f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float lo_l = g2_lp1(xl, &st->lp1[0], a_lo);
        float lo_r = g2_lp1(xr, &st->lp1[1], a_lo);
        float ml_hi_l = xl - lo_l, ml_hi_r = xr - lo_r;
        float mid_l = g2_lp1(ml_hi_l, &st->lp2[0], a_hi);
        float mid_r = g2_lp1(ml_hi_r, &st->lp2[1], a_hi);
        float hi_l = ml_hi_l - mid_l, hi_r = ml_hi_r - mid_r;
        float yl = tanhf(lo_l * gl) * 0.9f + tanhf(mid_l * gm) * 0.85f + tanhf(hi_l * gh) * 0.8f;
        float yr = tanhf(lo_r * gl) * 0.9f + tanhf(mid_r * gm) * 0.85f + tanhf(hi_r * gh) * 0.8f;
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}

void fl_fx_par_comp_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r,
                                uint32_t frames, float fs,
                                float p0, float p1, float p2, float wet_mix)
{
    float thresh_db = -36.0f + p0 * 28.0f;
    float ratio = 2.0f + p1 * 10.0f;
    float makeup = 1.0f + p2 * 2.5f;
    float atk = 1.0f - expf(-1.0f / (0.002f * fs));
    float rel = 1.0f - expf(-1.0f / (0.095f * fs));
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float det = fmaxf(fabsf(xl), fabsf(xr));
        float env_db, gr_db = 0.0f, g;
        st->env_f += ((det > st->env_f) ? atk : rel) * (det - st->env_f);
        env_db = 20.0f * log10f(st->env_f + 1e-6f);
        if (env_db > thresh_db) {
            gr_db = (thresh_db - env_db) * (1.0f - 1.0f / ratio);
        }
        g = powf(10.0f, gr_db * 0.05f) * makeup;
        /* New York blend: 50% dry + 50% smashed parallel inside wet signal */
        io_l[i] = dry * xl + wet_mix * g2_safe(0.5f * xl + 0.5f * tanhf(xl * g));
        io_r[i] = dry * xr + wet_mix * g2_safe(0.5f * xr + 0.5f * tanhf(xr * g));
    }
}

void fl_fx_transient_pro_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r,
                                     uint32_t frames, float fs,
                                     float p0, float p1, float p2, float wet_mix)
{
    float atk_amt = (p0 - 0.5f) * 3.0f;
    float sus_amt = (p1 - 0.5f) * 2.5f;
    float clip_amt = 1.0f + p2 * 2.0f;
    float a_f = 1.0f - expf(-1.0f / (0.002f * fs));
    float a_s = 1.0f - expf(-1.0f / (0.060f * fs));
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float det = fmaxf(fabsf(xl), fabsf(xr));
        float diff, g;
        st->env_f += a_f * (det - st->env_f);
        st->env_s += a_s * (det - st->env_s);
        diff = st->env_f - st->env_s;
        g = (diff > 0.0f) ? (1.0f + diff * atk_amt * 4.0f) : (1.0f + (-diff) * sus_amt * 3.0f);
        g = flm_clampf(g, 0.25f, 3.0f);
        io_l[i] = dry * xl + wet_mix * g2_safe(tanhf(xl * g * clip_amt));
        io_r[i] = dry * xr + wet_mix * g2_safe(tanhf(xr * g * clip_amt));
    }
}

void fl_fx_stereo_img_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r,
                                  uint32_t frames, float fs,
                                  float p0, float p1, float p2, float wet_mix)
{
    float width = p0 * 2.0f;
    uint32_t haas = (uint32_t)(p1 * 0.012f * fs);
    float a_sub = 1.0f - expf(-FL_G2_TAU * (60.0f + p2 * 240.0f) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    if (haas > 1020u) { haas = 1020u; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t wp = st->wpos & 1023u;
        float xr_d, mid, sid, sub_m, yl, yr;
        st->haas_r[wp] = xr;
        xr_d = (haas > 0u) ? st->haas_r[(wp + 1024u - haas) & 1023u] : xr;
        st->wpos = (wp + 1u) & 1023u;
        mid = 0.5f * (xl + xr_d);
        sid = 0.5f * (xl - xr_d);
        sub_m = g2_lp1(mid, &st->lp1[0], a_sub);
        sid = (sid - g2_lp1(sid, &st->lp1[1], a_sub)) * width;
        yl = (mid - sub_m) + sub_m + sid;
        yr = (mid - sub_m) + sub_m - sid;
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}
