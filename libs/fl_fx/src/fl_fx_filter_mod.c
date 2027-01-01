/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave G2 Filter & Modulation FX suite (39..46):
 *   AUTO_WAH, FORMANT, COMB, AUTOPAN_TREM, VIBRATO,
 *   STEP_GATE, FREQ_SHIFT, LOFI_VINYL.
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

static inline void g2_svf_tick(float x, float g, float k, float *ic1, float *ic2,
                               float *out_lp, float *out_bp)
{
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float v3 = x - *ic2;
    float v1 = a1 * (*ic1) + a2 * v3;
    float v2 = *ic2 + a2 * (*ic1) + a3 * v3;
    *ic1 = g2_safe(2.0f * v1 - *ic1);
    *ic2 = g2_safe(2.0f * v2 - *ic2);
    if (fabsf(*ic1) < 1e-20f) { *ic1 = 0.0f; }
    if (fabsf(*ic2) < 1e-20f) { *ic2 = 0.0f; }
    *out_lp = v2;
    *out_bp = v1;
}

void fl_fx_auto_wah_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r,
                                uint32_t frames, float fs,
                                float p0, float p1, float p2, float wet_mix)
{
    float sens = 0.5f + p0 * 5.0f;
    float k = 1.8f - p1 * 1.45f; /* Q rises with p1 */
    float base_hz = 160.0f + p2 * 800.0f;
    float atk = 1.0f - expf(-1.0f / (0.004f * fs));
    float rel = 1.0f - expf(-1.0f / (0.085f * fs));
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float det = 0.5f * (fabsf(xl) + fabsf(xr));
        float coeff = (det > st->env) ? atk : rel;
        float fc, g, lpl, bpl, lpr, bpr;
        st->env += coeff * (det - st->env);
        fc = flm_clampf(base_hz + st->env * sens * 3400.0f, 120.0f, 0.42f * fs);
        g = tanf(FL_G2_PI * fc / fs);
        g2_svf_tick(xl, g, k, &st->ic1[0], &st->ic2[0], &lpl, &bpl);
        g2_svf_tick(xr, g, k, &st->ic1[1], &st->ic2[1], &lpr, &bpr);
        io_l[i] = dry * xl + wet_mix * g2_safe(bpl * 1.35f + lpl * 0.45f);
        io_r[i] = dry * xr + wet_mix * g2_safe(bpr * 1.35f + lpr * 0.45f);
    }
}

void fl_fx_formant_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix)
{
    static const float k_f1[5] = { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
    static const float k_f2[5] = { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
    static const float k_f3[5] = { 2440.0f, 2480.0f, 3010.0f, 2410.0f, 2240.0f };
    float pos = flm_clampf(p0, 0.0f, 0.9999f) * 4.0f;
    uint32_t idx = (uint32_t)pos;
    float f = pos - (float)idx;
    float shift = powf(2.0f, (p1 - 0.5f) * 1.2f);
    float k = 0.35f - p2 * 0.24f;
    float fc[3], g[3];
    float dry = 1.0f - wet_mix;
    uint32_t i, b;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    fc[0] = (k_f1[idx] + f * (k_f1[idx + 1u] - k_f1[idx])) * shift;
    fc[1] = (k_f2[idx] + f * (k_f2[idx + 1u] - k_f2[idx])) * shift;
    fc[2] = (k_f3[idx] + f * (k_f3[idx + 1u] - k_f3[idx])) * shift;
    for (b = 0u; b < 3u; ++b) {
        g[b] = tanf(FL_G2_PI * flm_clampf(fc[b], 120.0f, 0.42f * fs) / fs);
    }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float yl = 0.0f, yr = 0.0f;
        for (b = 0u; b < 3u; ++b) {
            float lpl, bpl, lpr, bpr;
            g2_svf_tick(xl, g[b], k, &st->ic1[b * 2u], &st->ic2[b * 2u], &lpl, &bpl);
            g2_svf_tick(xr, g[b], k, &st->ic1[b * 2u + 1u], &st->ic2[b * 2u + 1u], &lpr, &bpr);
            yl += bpl * ((b == 0u) ? 0.9f : (b == 1u ? 0.7f : 0.45f));
            yr += bpr * ((b == 0u) ? 0.9f : (b == 1u ? 0.7f : 0.45f));
        }
        io_l[i] = dry * xl + wet_mix * g2_safe(tanhf(yl));
        io_r[i] = dry * xr + wet_mix * g2_safe(tanhf(yr));
    }
}

void fl_fx_comb_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r,
                            uint32_t frames, float fs,
                            float p0, float p1, float p2, float wet_mix)
{
    float delay_ms = 0.8f + p0 * 28.0f;
    float d_smp = flm_clampf(delay_ms * 0.001f * fs, 4.0f, 2040.0f);
    float fb = (p1 - 0.5f) * 1.84f; /* [-0.92..+0.92] */
    float damp = 1.0f - p2 * 0.75f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t wp = st->wpos & 2047u;
        float rp = (float)wp - d_smp;
        int i0;
        float frac, dl, dr;
        while (rp < 0.0f) { rp += 2048.0f; }
        i0 = ((int)floorf(rp)) & 2047;
        frac = rp - floorf(rp);
        dl = st->buf_l[i0] * (1.0f - frac) + st->buf_l[(i0 + 1) & 2047] * frac;
        dr = st->buf_r[i0] * (1.0f - frac) + st->buf_r[(i0 + 1) & 2047] * frac;
        st->ic1[0] += damp * (dl - st->ic1[0]);
        st->ic1[1] += damp * (dr - st->ic1[1]);
        st->buf_l[wp] = g2_safe(tanhf(xl + st->ic1[0] * fb));
        st->buf_r[wp] = g2_safe(tanhf(xr + st->ic1[1] * fb));
        st->wpos = (wp + 1u) & 2047u;
        io_l[i] = dry * xl + wet_mix * g2_safe(dl);
        io_r[i] = dry * xr + wet_mix * g2_safe(dr);
    }
}

void fl_fx_autopan_trem_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r,
                                    uint32_t frames, float fs,
                                    float p0, float p1, float p2, float wet_mix)
{
    float rate_hz = 0.2f + p0 * 14.0f;
    float depth = 0.35f + p1 * 0.65f;
    float spread = p2 * FL_G2_PI; /* 0 = mono trem, pi = full auto-pan */
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float gl = 1.0f - depth * (0.5f + 0.5f * sinf(st->phase));
        float gr = 1.0f - depth * (0.5f + 0.5f * sinf(st->phase + spread));
        st->phase += FL_G2_TAU * rate_hz / fs;
        if (st->phase >= FL_G2_TAU) { st->phase -= FL_G2_TAU; }
        io_l[i] = dry * xl + wet_mix * (xl * gl);
        io_r[i] = dry * xr + wet_mix * (xr * gr);
    }
}

void fl_fx_vibrato_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix)
{
    float rate_hz = 0.4f + p0 * 11.6f;
    float depth_smp = (0.3f + p1 * 5.0f) * 0.001f * fs;
    float stereo_off = p2 * FL_G2_PI * 0.5f;
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t wp = st->wpos & 2047u;
        float dl = 12.0f + depth_smp * (1.0f + sinf(st->phase));
        float dr = 12.0f + depth_smp * (1.0f + sinf(st->phase + stereo_off));
        float rpl = (float)wp - flm_clampf(dl, 2.0f, 1900.0f);
        float rpr = (float)wp - flm_clampf(dr, 2.0f, 1900.0f);
        int il, ir;
        float fl, fr, yl, yr;
        st->buf_l[wp] = xl;
        st->buf_r[wp] = xr;
        while (rpl < 0.0f) { rpl += 2048.0f; }
        while (rpr < 0.0f) { rpr += 2048.0f; }
        il = ((int)floorf(rpl)) & 2047;
        ir = ((int)floorf(rpr)) & 2047;
        fl = rpl - floorf(rpl);
        fr = rpr - floorf(rpr);
        yl = st->buf_l[il] * (1.0f - fl) + st->buf_l[(il + 1) & 2047] * fl;
        yr = st->buf_r[ir] * (1.0f - fr) + st->buf_r[(ir + 1) & 2047] * fr;
        st->wpos = (wp + 1u) & 2047u;
        st->phase += FL_G2_TAU * rate_hz / fs;
        if (st->phase >= FL_G2_TAU) { st->phase -= FL_G2_TAU; }
        io_l[i] = dry * xl + wet_mix * g2_safe(yl);
        io_r[i] = dry * xr + wet_mix * g2_safe(yr);
    }
}

void fl_fx_step_gate_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r,
                                 uint32_t frames, float fs,
                                 float p0, float p1, float p2, float wet_mix)
{
    static const uint16_t k_masks[6] = {
        0xAAAAu, 0xEEEEu, 0xB5ADu, 0xF0F0u, 0x5555u, 0xDB6Du
    };
    uint32_t pat = (uint32_t)(flm_clampf(p0, 0.0f, 0.9999f) * 6.0f);
    uint16_t mask = k_masks[pat];
    float step_hz = 2.0f + p1 * 14.0f;
    float sm_coeff = 1.0f - expf(-1.0f / ((0.002f + p2 * 0.025f) * fs));
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        uint32_t step = ((uint32_t)(st->phase * 16.0f)) & 15u;
        float tgt = ((mask >> step) & 1u) ? 1.0f : 0.05f;
        float xl = io_l[i], xr = io_r[i];
        st->env += sm_coeff * (tgt - st->env);
        st->phase += step_hz / (fs * 16.0f);
        if (st->phase >= 1.0f) { st->phase -= 1.0f; }
        io_l[i] = dry * xl + wet_mix * (xl * st->env);
        io_r[i] = dry * xr + wet_mix * (xr * st->env);
    }
}

void fl_fx_freq_shift_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r,
                                  uint32_t frames, float fs,
                                  float p0, float p1, float p2, float wet_mix)
{
    /* Compact 4-stage allpass Hilbert pair (Weaver SSB). */
    static const float k_a[4] = { 0.47940f, 0.87622f, 0.97660f, 0.99750f };
    static const float k_b[4] = { 0.16176f, 0.73303f, 0.94535f, 0.99060f };
    float hz = (p0 - 0.5f) * 1600.0f;
    float side = (p1 >= 0.5f) ? -1.0f : 1.0f;
    float fb = flm_clampf(p2 * 0.65f, 0.0f, 0.65f);
    float dry = 1.0f - wet_mix;
    uint32_t i, s;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i] + st->ic2[0] * fb;
        float xr = io_r[i] + st->ic2[1] * fb;
        float il = xl, ql = xl, ir = xr, qr = xr;
        float cs = cosf(st->phase), sn = sinf(st->phase);
        float yl, yr;
        for (s = 0u; s < 4u; ++s) {
            float t0 = k_a[s] * il + st->ap_a[s];
            st->ap_a[s] = g2_safe(il - k_a[s] * t0);
            il = t0;
            t0 = k_b[s] * ql + st->ap_b[s];
            st->ap_b[s] = g2_safe(ql - k_b[s] * t0);
            ql = t0;
            t0 = k_a[s] * ir + st->ap_a[s + 4u];
            st->ap_a[s + 4u] = g2_safe(ir - k_a[s] * t0);
            ir = t0;
            t0 = k_b[s] * qr + st->ap_b[s + 4u];
            st->ap_b[s + 4u] = g2_safe(qr - k_b[s] * t0);
            qr = t0;
        }
        yl = tanhf(il * cs + side * ql * sn);
        yr = tanhf(ir * cs + side * qr * sn);
        st->ic2[0] = g2_safe(yl);
        st->ic2[1] = g2_safe(yr);
        st->phase += FL_G2_TAU * hz / fs;
        if (st->phase >= FL_G2_TAU) { st->phase -= FL_G2_TAU; }
        if (st->phase < 0.0f) { st->phase += FL_G2_TAU; }
        io_l[i] = dry * io_l[i] + wet_mix * yl;
        io_r[i] = dry * io_r[i] + wet_mix * yr;
    }
}

void fl_fx_lofi_vinyl_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r,
                                  uint32_t frames, float fs,
                                  float p0, float p1, float p2, float wet_mix)
{
    float wow = p0 * 0.0045f * fs;
    float crackle = p1;
    float a_lp = 1.0f - expf(-FL_G2_TAU * (1200.0f + (1.0f - p2) * 8500.0f) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    if (st->rng == 0u) { st->rng = 0x76496E79u; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        uint32_t wp = st->wpos & 2047u;
        float mod = 20.0f + wow * (1.0f + sinf(st->phase));
        float rp = (float)wp - flm_clampf(mod, 2.0f, 1900.0f);
        int i0;
        float frac, yl, yr, pop = 0.0f;
        uint32_t x = st->rng;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        st->rng = x;
        if ((x & 0xFFFFu) < (uint32_t)(crackle * 48.0f)) {
            pop = (((float)((x >> 16) & 255u) / 127.5f) - 1.0f) * crackle * 0.45f;
        }
        st->buf_l[wp] = xl + pop;
        st->buf_r[wp] = xr - pop * 0.8f;
        while (rp < 0.0f) { rp += 2048.0f; }
        i0 = ((int)floorf(rp)) & 2047;
        frac = rp - floorf(rp);
        yl = st->buf_l[i0] * (1.0f - frac) + st->buf_l[(i0 + 1) & 2047] * frac;
        yr = st->buf_r[i0] * (1.0f - frac) + st->buf_r[(i0 + 1) & 2047] * frac;
        st->ic1[0] += a_lp * (yl - st->ic1[0]);
        st->ic1[1] += a_lp * (yr - st->ic1[1]);
        st->wpos = (wp + 1u) & 2047u;
        st->phase += FL_G2_TAU * 0.55f / fs;
        if (st->phase >= FL_G2_TAU) { st->phase -= FL_G2_TAU; }
        io_l[i] = dry * xl + wet_mix * g2_safe(st->ic1[0]);
        io_r[i] = dry * xr + wet_mix * g2_safe(st->ic1[1]);
    }
}
