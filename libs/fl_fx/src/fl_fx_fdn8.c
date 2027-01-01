/* SPDX-License-Identifier: Apache-2.0 */
/* Studio FX 8: FDN8 Reverb — 8-line Householder FDN with 1-pole HF damping & modulation. */

#include "fl_v2/fl_fx.h"

#include <math.h>
#include <string.h>

static const uint16_t k_fdn_lens[8] = {
    599u, 709u, 823u, 947u, 1087u, 1217u, 1361u, 1499u
};

static float fdn_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) { return lo; }
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

void fl_fdn8_reset(fl_fdn8_st_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

void fl_fdn8_process_f32(fl_fdn8_st_t *st, float *io_l, float *io_r,
                         uint32_t frames, float fs,
                         float size01, float damp01, float mod01, float wet_mix)
{
    float safe_fs = (isfinite(fs) && fs >= 8000.0f) ? fs : 48000.0f;
    float w = fdn_clampf(wet_mix, 0.0f, 1.0f);
    float g = 0.45f + 0.50f * fdn_clampf(size01, 0.0f, 1.0f);
    float d = 0.12f + 0.72f * fdn_clampf(damp01, 0.0f, 1.0f);
    float m_amt = fdn_clampf(mod01, 0.0f, 1.0f);
    float lfo_inc = (0.35f + 1.85f * m_amt) / safe_fs;
    float scale = safe_fs / 48000.0f;
    uint32_t len[8];
    uint32_t i, k;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u || w <= 0.0f) {
        return;
    }
    if (scale < 0.25f) { scale = 0.25f; }
    if (scale > 1.0f) { scale = 1.0f; }
    for (k = 0u; k < 8u; ++k) {
        uint32_t l = (uint32_t)((float)k_fdn_lens[k] * scale);
        if (l < 32u) { l = 32u; }
        if (l >= FL_FDN8_MAX_DLY) { l = FL_FDN8_MAX_DLY - 1u; }
        len[k] = l;
    }

    for (i = 0u; i < frames; ++i) {
        float xl = isfinite(io_l[i]) ? io_l[i] : 0.0f;
        float xr = isfinite(io_r[i]) ? io_r[i] : 0.0f;
        float y[8];
        float sum = 0.0f;
        float out_l = 0.0f, out_r = 0.0f;
        float mod_s = sinf(6.2831853f * st->lfo_ph) * (1.8f * m_amt);

        for (k = 0u; k < 8u; ++k) {
            uint32_t tap = (uint32_t)((int32_t)len[k] + (((k & 1u) == 0u) ? (int32_t)mod_s : -(int32_t)mod_s));
            uint32_t ridx;
            if (tap < 16u) { tap = 16u; }
            if (tap >= FL_FDN8_MAX_DLY) { tap = FL_FDN8_MAX_DLY - 1u; }
            ridx = (st->wp[k] + FL_FDN8_MAX_DLY - tap) % FL_FDN8_MAX_DLY;
            y[k] = st->buf[k][ridx];
            st->lp[k] = (1.0f - d) * y[k] + d * st->lp[k];
            if (fabsf(st->lp[k]) < 1e-18f || !isfinite(st->lp[k])) { st->lp[k] = 0.0f; }
            sum += st->lp[k];
        }

        /* Householder orthogonal feedback matrix: H = I - (2/N) 11^T */
        sum *= 0.25f;
        for (k = 0u; k < 8u; ++k) {
            float inj = ((k & 1u) == 0u) ? xl : xr;
            float fb = (st->lp[k] - sum) * g + inj * 0.25f;
            if (!isfinite(fb)) { fb = 0.0f; }
            st->buf[k][st->wp[k]] = tanhf(fb);
            st->wp[k] = (st->wp[k] + 1u) % FL_FDN8_MAX_DLY;
            if ((k & 1u) == 0u) { out_l += y[k]; }
            else { out_r += y[k]; }
        }
        out_l *= 0.45f;
        out_r *= 0.45f;
        io_l[i] = xl * (1.0f - w) + out_l * w;
        io_r[i] = xr * (1.0f - w) + out_r * w;
        st->lfo_ph += lfo_inc;
        if (st->lfo_ph >= 1.0f) { st->lfo_ph -= 1.0f; }
    }
}
