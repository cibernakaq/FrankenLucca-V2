/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fx/spfrz_kernel.h) */
/* #58 SPFRZ: 16-band log-spaced spectral freeze & blur (native float32, zero globals). */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <string.h>

static const float k_spfrz_band_hz[FL_SPFRZ_BANDS] = {
    80.0f, 118.0f, 174.0f, 256.0f, 376.0f, 553.0f, 814.0f, 1197.0f,
    1760.0f, 2588.0f, 3805.0f, 5120.0f, 6240.0f, 7380.0f, 8450.0f, 9600.0f
};

void fl_spfrz_reset(fl_spfrz_st_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

void fl_spfrz_process_f32(fl_spfrz_st_t *st, float *buf, uint32_t n, float fs,
                          int32_t a_frez, int32_t b_blur, int32_t c_shft, float wet_mix)
{
    float inv_fs, frez01, blur01, shft_semi, shft_mul, hold_amt;
    float env_atk, env_rel, q_r, q_r2, b_gain, w, d;
    float c1[FL_SPFRZ_BANDS], res_inc[FL_SPFRZ_BANDS];
    uint32_t i, k;

    if (st == NULL || buf == NULL || n == 0u) {
        return;
    }
    if (fs < 8000.0f) {
        fs = 48000.0f;
    }
    inv_fs = 1.0f / fs;
    frez01 = (float)flm_clampi(a_frez, 0, 127) * (1.0f / 127.0f);
    blur01 = (float)flm_clampi(b_blur, 0, 127) * (1.0f / 127.0f);
    shft_semi = ((float)flm_clampi(c_shft, 0, 127) - 64.0f) * (12.0f / 64.0f);
    shft_mul = flm_exp2f(shft_semi * (1.0f / 12.0f));
    hold_amt = flm_clampf((frez01 - 0.15f) / 0.55f, 0.0f, 1.0f);
    env_atk = 0.08f - 0.068f * blur01;
    env_rel = 0.0028f * (1.0f - 0.90f * blur01) + 0.00018f;
    q_r = 0.945f + 0.040f * blur01;
    q_r2 = q_r * q_r;
    b_gain = 1.0f - q_r;
    w = flm_clampf(wet_mix, 0.0f, 1.0f);
    d = 1.0f - w;

    if (!st->inited) {
        for (k = 0u; k < FL_SPFRZ_BANDS; ++k) {
            st->ph[k] = (float)k * 0.173f;
        }
        st->inited = 1u;
    }

    for (k = 0u; k < FL_SPFRZ_BANDS; ++k) {
        float w0 = FLM_TAU * k_spfrz_band_hz[k] * inv_fs;
        float f_syn = k_spfrz_band_hz[k] * shft_mul;
        if (f_syn < 40.0f) { f_syn = 40.0f; }
        if (f_syn > fs * 0.42f) { f_syn = fs * 0.42f; }
        c1[k] = 2.0f * q_r * flm_cosf(w0);
        res_inc[k] = f_syn * inv_fs;
    }

    for (i = 0u; i < n; ++i) {
        float xf = buf[i];
        float wet_acc = 0.0f;
        float wet, ydc;

        for (k = 0u; k < FL_SPFRZ_BANDS; ++k) {
            float y = c1[k] * st->bp_y1[k] - q_r2 * st->bp_y2[k] + b_gain * xf;
            float ay, coef, amp, ph;
            st->bp_y2[k] = st->bp_y1[k];
            st->bp_y1[k] = y;
            ay = y < 0.0f ? -y : y;
            coef = (ay > st->env[k]) ? env_atk : env_rel;
            st->env[k] += coef * (ay - st->env[k]);

            if (frez01 < 0.62f) {
                float cap = 1.0f - flm_clampf(frez01 / 0.62f, 0.0f, 1.0f);
                float rate = 0.002f + 0.06f * cap;
                st->held[k] += rate * (st->env[k] - st->held[k]);
            }

            amp = st->env[k] * (1.0f - hold_amt) + st->held[k] * hold_amt;
            ph = st->ph[k] + res_inc[k];
            if (ph >= 1.0f) { ph -= 1.0f; }
            st->ph[k] = ph;
            wet_acc += flm_sin_turns(ph) * amp;
        }

        wet = flm_tanhf(wet_acc * 1.45f) * 0.78f;
        ydc = wet - st->dc_x + 0.996f * st->dc_y;
        st->dc_x = wet;
        st->dc_y = ydc;
        buf[i] = d * xf + w * flm_clampf(ydc, -1.5f, 1.5f);
    }

    for (k = 0u; k < FL_SPFRZ_BANDS; ++k) {
        st->bp_y1[k] = flm_flush(st->bp_y1[k]);
        st->bp_y2[k] = flm_flush(st->bp_y2[k]);
        st->env[k]   = flm_flush(st->env[k]);
        st->held[k]  = flm_flush(st->held[k]);
    }
    st->dc_x = flm_flush(st->dc_x);
    st->dc_y = flm_flush(st->dc_y);
}
