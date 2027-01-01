/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room stereo dynamics & EQ pack: EQ4B, BUS_COMP, TRANSIENT, MS_WIDTH.
 * Zero mutable globals, zero heap, FS-invariant, MSVC /W4 /WX clean. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <stddef.h>

#define FL_FX_PI 3.14159265358979323846f

static void fl_eq4b_set_shelf(fl_eq4b_bq_t *b, float fs, float fc, float db, int is_high)
{
    float A = powf(10.0f, db * 0.025f);
    float w0 = 2.0f * FL_FX_PI * flm_clampf(fc, 20.0f, 0.44f * fs) / fs;
    float cw = cosf(w0), sw = sinf(w0);
    float alpha = sw * 0.5f * sqrtf(2.0f);
    float two_sqrtA_a = 2.0f * sqrtf(A) * alpha;
    float a0, b0, b1, b2, a1, a2;

    if (!is_high) {
        b0 = A * ((A + 1.0f) - (A - 1.0f) * cw + two_sqrtA_a);
        b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cw);
        b2 = A * ((A + 1.0f) - (A - 1.0f) * cw - two_sqrtA_a);
        a0 = (A + 1.0f) + (A - 1.0f) * cw + two_sqrtA_a;
        a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cw);
        a2 = (A + 1.0f) + (A - 1.0f) * cw - two_sqrtA_a;
    } else {
        b0 = A * ((A + 1.0f) + (A - 1.0f) * cw + two_sqrtA_a);
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cw);
        b2 = A * ((A + 1.0f) + (A - 1.0f) * cw - two_sqrtA_a);
        a0 = (A + 1.0f) - (A - 1.0f) * cw + two_sqrtA_a;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cw);
        a2 = (A + 1.0f) - (A - 1.0f) * cw - two_sqrtA_a;
    }
    if (fabsf(a0) < 1e-6f) { a0 = 1.0f; }
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0;
    b->a1 = a1 / a0; b->a2 = a2 / a0;
}

static void fl_eq4b_set_peak(fl_eq4b_bq_t *b, float fs, float fc, float Q, float db)
{
    float A = powf(10.0f, db * 0.025f);
    float w0 = 2.0f * FL_FX_PI * flm_clampf(fc, 20.0f, 0.44f * fs) / fs;
    float cw = cosf(w0), sw = sinf(w0);
    float alpha = sw / (2.0f * flm_clampf(Q, 0.3f, 8.0f));
    float a0 = 1.0f + alpha / A;
    if (fabsf(a0) < 1e-6f) { a0 = 1.0f; }
    b->b0 = (1.0f + alpha * A) / a0;
    b->b1 = (-2.0f * cw) / a0;
    b->b2 = (1.0f - alpha * A) / a0;
    b->a1 = (-2.0f * cw) / a0;
    b->a2 = (1.0f - alpha / A) / a0;
}

static float fl_eq4b_tick(fl_eq4b_bq_t *b, int ch, float x)
{
    float y = b->b0 * x + b->z1[ch];
    b->z1[ch] = b->b1 * x - b->a1 * y + b->z2[ch];
    b->z2[ch] = b->b2 * x - b->a2 * y;
    if (!isfinite(b->z1[ch]) || fabsf(b->z1[ch]) < 1e-20f) { b->z1[ch] = 0.0f; }
    if (!isfinite(b->z2[ch]) || fabsf(b->z2[ch]) < 1e-20f) { b->z2[ch] = 0.0f; }
    return isfinite(y) ? y : 0.0f;
}

void fl_eq4b_process_f32(fl_eq4b_st_t *st, float *io_l, float *io_r,
                         uint32_t frames, float fs,
                         float p0, float p1, float p2, float wet_mix)
{
    uint32_t i, k;
    float dry = 1.0f - wet_mix;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }

    if (!st->inited || fabsf(p0 - st->last_p0) > 1e-3f || fabsf(p1 - st->last_p1) > 1e-3f ||
        fabsf(p2 - st->last_p2) > 1e-3f || fabsf(fs - st->last_fs) > 1.0f) {
        float tilt_db = (p0 - 0.5f) * 20.0f;
        float mid_db  = (p1 - 0.5f) * 20.0f;
        float pres_db = (p2 - 0.5f) * 18.0f;
        fl_eq4b_set_shelf(&st->b[0], fs, 110.0f,  -tilt_db, 0);
        fl_eq4b_set_peak (&st->b[1], fs, 580.0f,  1.1f, mid_db);
        fl_eq4b_set_peak (&st->b[2], fs, 2700.0f, 1.3f, pres_db);
        fl_eq4b_set_shelf(&st->b[3], fs, 7800.0f,  tilt_db, 1);
        st->last_p0 = p0; st->last_p1 = p1; st->last_p2 = p2; st->last_fs = fs;
        st->inited = 1u;
    }

    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float yl = xl, yr = xr;
        for (k = 0u; k < 4u; ++k) {
            yl = fl_eq4b_tick(&st->b[k], 0, yl);
            yr = fl_eq4b_tick(&st->b[k], 1, yr);
        }
        io_l[i] = dry * xl + wet_mix * flm_clampf(yl, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(yr, -2.0f, 2.0f);
    }
}

void fl_bus_comp_process_f32(fl_bus_comp_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix)
{
    float thresh_db = -4.0f - p0 * 30.0f;
    float ratio = 1.5f + p1 * 10.5f;
    float atk_s = 0.002f + (1.0f - p1) * 0.028f;
    float rel_s = 0.030f + p2 * 0.420f;
    float makeup = powf(10.0f, (p0 * 8.0f + p2 * 2.0f) * 0.05f);
    float hp_a = 1.0f - expf(-2.0f * FL_FX_PI * 80.0f / fs);
    float atk_a = 1.0f - expf(-1.0f / (fs * atk_s));
    float rel_a = 1.0f - expf(-1.0f / (fs * rel_s));
    float knee = 6.0f, dry = 1.0f - wet_mix;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }

    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float sc_l, sc_r, pk, pk_db, over, gr_db = 0.0f, gain;

        st->sc_lp_l += hp_a * (xl - st->sc_lp_l);
        st->sc_lp_r += hp_a * (xr - st->sc_lp_r);
        sc_l = xl - st->sc_lp_l;
        sc_r = xr - st->sc_lp_r;
        pk = (fabsf(sc_l) > fabsf(sc_r)) ? fabsf(sc_l) : fabsf(sc_r);
        pk_db = (pk > 1e-6f) ? (20.0f * log10f(pk)) : -120.0f;

        if (pk_db > st->env_db) {
            st->env_db += atk_a * (pk_db - st->env_db);
        } else {
            st->env_db += rel_a * (pk_db - st->env_db);
        }

        over = st->env_db - thresh_db;
        if (over <= -0.5f * knee) {
            gr_db = 0.0f;
        } else if (over >= 0.5f * knee) {
            gr_db = over * (1.0f / ratio - 1.0f);
        } else {
            float t = over + 0.5f * knee;
            gr_db = (1.0f / ratio - 1.0f) * (t * t) / (2.0f * knee);
        }
        gain = powf(10.0f, gr_db * 0.05f) * makeup;
        io_l[i] = dry * xl + wet_mix * flm_clampf(xl * gain, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(xr * gain, -2.0f, 2.0f);
    }
}

void fl_transient_process_f32(fl_transient_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float p0, float p1, float p2, float wet_mix)
{
    float atk_amt = (p0 - 0.5f) * 3.0f;
    float sus_amt = (p1 - 0.5f) * 2.4f;
    float sens = 0.5f + p2 * 3.5f;
    float a_fast = 1.0f - expf(-1.0f / (fs * 0.002f));
    float a_slow = 1.0f - expf(-1.0f / (fs * 0.045f));
    float r_env  = 1.0f - expf(-1.0f / (fs * 0.090f));
    float dry = 1.0f - wet_mix;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }

    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float al = fabsf(xl), ar = fabsf(xr);
        float dl, dr, gl, gr;

        st->fast_l += ((al > st->fast_l) ? a_fast : r_env) * (al - st->fast_l);
        st->slow_l += ((al > st->slow_l) ? a_slow : r_env) * (al - st->slow_l);
        st->fast_r += ((ar > st->fast_r) ? a_fast : r_env) * (ar - st->fast_r);
        st->slow_r += ((ar > st->slow_r) ? a_slow : r_env) * (ar - st->slow_r);

        dl = (st->fast_l - st->slow_l) * sens;
        dr = (st->fast_r - st->slow_r) * sens;
        gl = (dl > 0.0f) ? (1.0f + atk_amt * dl) : (1.0f + sus_amt * (-dl));
        gr = (dr > 0.0f) ? (1.0f + atk_amt * dr) : (1.0f + sus_amt * (-dr));
        gl = flm_clampf(gl, 0.25f, 3.0f);
        gr = flm_clampf(gr, 0.25f, 3.0f);

        io_l[i] = dry * xl + wet_mix * flm_clampf(xl * gl, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(xr * gr, -2.0f, 2.0f);
    }
}

void fl_ms_width_process_f32(fl_ms_width_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix)
{
    float width = p0 * 2.2f;
    float bass_mono = p1;
    float haas_s = p2 * 0.0045f * fs;
    float lp_a = 1.0f - expf(-2.0f * FL_FX_PI * 120.0f / fs);
    float dry = 1.0f - wet_mix;
    uint32_t dly, i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    if (haas_s < 0.0f) { haas_s = 0.0f; }
    if (haas_s > (float)(FL_HAAS_MAX_SAMP - 2u)) { haas_s = (float)(FL_HAAS_MAX_SAMP - 2u); }
    dly = (uint32_t)(haas_s + 0.5f);

    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float rd, m, s, s_lo, s_hi, wl, wr;
        st->haas[st->wp] = xr;
        rd = (dly > 0u) ? st->haas[(st->wp + FL_HAAS_MAX_SAMP - dly) & (FL_HAAS_MAX_SAMP - 1u)] : xr;
        st->wp = (st->wp + 1u) & (FL_HAAS_MAX_SAMP - 1u);

        m = 0.5f * (xl + rd);
        s = 0.5f * (xl - rd);
        st->lp_l += lp_a * (s - st->lp_l);
        s_lo = st->lp_l * (1.0f - bass_mono);
        s_hi = s - st->lp_l;
        s = (s_lo + s_hi) * width;

        wl = m + s;
        wr = m - s;
        io_l[i] = dry * xl + wet_mix * flm_clampf(wl, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(wr, -2.0f, 2.0f);
    }
}
