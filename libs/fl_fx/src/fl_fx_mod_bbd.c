/* SPDX-License-Identifier: Apache-2.0 */
/* Studio FX 9: BBD Chorus / Flanger / 6-stage Allpass Phaser. */

#include "fl_v2/fl_fx.h"

#include <math.h>
#include <string.h>

static float bbd_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) { return lo; }
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

static float bbd_read_lin(const float *buf, uint32_t wp, float dly)
{
    float d = bbd_clampf(dly, 1.0f, (float)(FL_BBD_MAX_DLY - 2u));
    uint32_t i0 = (uint32_t)d;
    float frac = d - (float)i0;
    uint32_t idx0 = (wp + FL_BBD_MAX_DLY - i0) & (FL_BBD_MAX_DLY - 1u);
    uint32_t idx1 = (idx0 + FL_BBD_MAX_DLY - 1u) & (FL_BBD_MAX_DLY - 1u);
    return buf[idx0] * (1.0f - frac) + buf[idx1] * frac;
}

void fl_bbd_mod_reset(fl_bbd_mod_st_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

void fl_bbd_mod_process_f32(fl_bbd_mod_st_t *st, float *io_l, float *io_r,
                            uint32_t frames, float fs,
                            float mode01, float rate01, float depth01, float wet_mix)
{
    float safe_fs = (isfinite(fs) && fs >= 8000.0f) ? fs : 48000.0f;
    float w = bbd_clampf(wet_mix, 0.0f, 1.0f);
    uint32_t mode = (mode01 < 0.33f) ? 0u : ((mode01 < 0.67f) ? 1u : 2u);
    float rate_hz = 0.08f + 4.5f * bbd_clampf(rate01, 0.0f, 1.0f) * bbd_clampf(rate01, 0.0f, 1.0f);
    float dep = bbd_clampf(depth01, 0.0f, 1.0f);
    float inc = rate_hz / safe_fs;
    uint32_t i, s;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u || w <= 0.0f) {
        return;
    }

    for (i = 0u; i < frames; ++i) {
        float xl = isfinite(io_l[i]) ? io_l[i] : 0.0f;
        float xr = isfinite(io_r[i]) ? io_r[i] : 0.0f;
        float s_l = sinf(6.2831853f * st->lfo_ph);
        float s_r = cosf(6.2831853f * st->lfo_ph);
        float yl = xl, yr = xr;

        if (mode == 0u || mode == 1u) {
            /* 0: BBD Chorus (7..22 ms), 1: Flanger (0.6..6 ms + feedback) */
            float base_ms = (mode == 0u) ? 12.0f : 2.8f;
            float swing_ms = (mode == 0u) ? (6.0f * dep) : (2.2f * dep);
            float fb = (mode == 0u) ? (0.12f * dep) : (0.62f * dep);
            float d_l = (base_ms + swing_ms * s_l) * 0.001f * safe_fs;
            float d_r = (base_ms + swing_ms * s_r) * 0.001f * safe_fs;
            yl = bbd_read_lin(st->buf[0], st->wp, d_l);
            yr = bbd_read_lin(st->buf[1], st->wp, d_r);
            st->buf[0][st->wp] = tanhf(xl + yl * fb);
            st->buf[1][st->wp] = tanhf(xr + yr * fb);
            st->wp = (st->wp + 1u) & (FL_BBD_MAX_DLY - 1u);
        } else {
            /* 2: 6-stage Allpass Phaser */
            float al = bbd_clampf(0.25f + 0.62f * (0.5f + 0.5f * s_l) * dep, -0.9f, 0.9f);
            float ar = bbd_clampf(0.25f + 0.62f * (0.5f + 0.5f * s_r) * dep, -0.9f, 0.9f);
            float ul = xl + st->fb_l * (0.45f * dep);
            float ur = xr + st->fb_r * (0.45f * dep);
            for (s = 0u; s < 6u; ++s) {
                float vl = -al * ul + st->ap_z[0][s];
                st->ap_z[0][s] = ul + al * vl;
                ul = vl;
                float vr = -ar * ur + st->ap_z[1][s];
                st->ap_z[1][s] = ur + ar * vr;
                ur = vr;
            }
            st->fb_l = isfinite(ul) ? tanhf(ul) : 0.0f;
            st->fb_r = isfinite(ur) ? tanhf(ur) : 0.0f;
            yl = 0.5f * (xl + st->fb_l);
            yr = 0.5f * (xr + st->fb_r);
        }

        io_l[i] = xl * (1.0f - w) + yl * w;
        io_r[i] = xr * (1.0f - w) + yr * w;
        st->lfo_ph += inc;
        if (st->lfo_ph >= 1.0f) { st->lfo_ph -= 1.0f; }
    }
}
