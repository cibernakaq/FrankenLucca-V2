/* SPDX-License-Identifier: Apache-2.0 */
/* Studio FX 11: OTT3B — 3-band Linkwitz-Riley-style upward/downward multiband compressor. */

#include "fl_v2/fl_fx.h"

#include <math.h>
#include <string.h>

static float ott_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) { return lo; }
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

static float ott_band_comp(float env, float up_amt, float dn_amt)
{
    float e = (env > 1e-4f) ? env : 1e-4f;
    float gain = 1.0f;
    /* Downward compression above 0.25 */
    if (e > 0.25f) {
        gain *= powf(0.25f / e, 0.72f * dn_amt);
    }
    /* Upward compression below 0.14 */
    if (e < 0.14f) {
        gain *= powf(0.14f / e, 0.50f * up_amt);
    }
    return ott_clampf(gain, 0.15f, 3.8f);
}

void fl_ott3b_reset(fl_ott3b_st_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

void fl_ott3b_process_f32(fl_ott3b_st_t *st, float *io_l, float *io_r,
                          uint32_t frames, float fs,
                          float depth01, float time01, float tilt01, float wet_mix)
{
    float safe_fs = (isfinite(fs) && fs >= 8000.0f) ? fs : 48000.0f;
    float w = ott_clampf(wet_mix, 0.0f, 1.0f);
    float dep = ott_clampf(depth01, 0.0f, 1.0f);
    float rel_s = 0.025f + 0.22f * ott_clampf(time01, 0.0f, 1.0f);
    float atk_c = 1.0f - expf(-1.0f / (0.004f * safe_fs));
    float rel_c = 1.0f - expf(-1.0f / (rel_s * safe_fs));
    float c_lo = 1.0f - expf(-6.2831853f * 160.0f / safe_fs);
    float c_hi = 1.0f - expf(-6.2831853f * 2600.0f / safe_fs);
    float tilt = ott_clampf(tilt01, 0.0f, 1.0f) - 0.5f;
    float g_lo = 1.0f - 0.45f * tilt;
    float g_hi = 1.0f + 0.45f * tilt;
    uint32_t i, b;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u || w <= 0.0f) {
        return;
    }

    for (i = 0u; i < frames; ++i) {
        float xl = isfinite(io_l[i]) ? io_l[i] : 0.0f;
        float xr = isfinite(io_r[i]) ? io_r[i] : 0.0f;
        float b_l[3], b_r[3];
        float yl = 0.0f, yr = 0.0f;

        st->lp1_l += c_lo * (xl - st->lp1_l);
        st->lp1_r += c_lo * (xr - st->lp1_r);
        st->lp2_l += c_hi * (xl - st->lp2_l);
        st->lp2_r += c_hi * (xr - st->lp2_r);

        b_l[0] = st->lp1_l;
        b_r[0] = st->lp1_r;
        b_l[1] = st->lp2_l - st->lp1_l;
        b_r[1] = st->lp2_r - st->lp1_r;
        b_l[2] = xl - st->lp2_l;
        b_r[2] = xr - st->lp2_r;

        for (b = 0u; b < 3u; ++b) {
            float det = 0.5f * (fabsf(b_l[b]) + fabsf(b_r[b]));
            float c = (det > st->env[b]) ? atk_c : rel_c;
            float g;
            st->env[b] += c * (det - st->env[b]);
            g = ott_band_comp(st->env[b], dep, dep);
            if (b == 0u) { g *= g_lo; }
            if (b == 2u) { g *= g_hi; }
            yl += b_l[b] * g;
            yr += b_r[b] * g;
        }
        yl = tanhf(yl * 0.90f);
        yr = tanhf(yr * 0.90f);
        io_l[i] = xl * (1.0f - w) + yl * w;
        io_r[i] = xr * (1.0f - w) + yr * w;
    }
}
