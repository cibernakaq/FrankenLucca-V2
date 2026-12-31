/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fx/dispr_kernel.h) */
/* #60 DISPR: Cascaded 2nd-order allpass phase disperser (float32, zero globals). */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <string.h>

void fl_dispr_reset(fl_dispr_st_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

void fl_dispr_params_from_abc(int32_t a_freq, int32_t b_pnch, int32_t c_stag,
                              float fs, float *fc_out, float *r_out, uint32_t *m_out)
{
    float freq01 = (float)flm_clampi(a_freq, 0, 127) * (1.0f / 127.0f);
    float pnch01 = (float)flm_clampi(b_pnch, 0, 127) * (1.0f / 127.0f);
    float fc = 60.0f * flm_exp2f(freq01 * 7.0588937f);
    float r = 0.25f + 0.69f * pnch01;
    uint32_t m_stages = 4u + (uint32_t)((flm_clampi(c_stag, 0, 127) * 28 + 63) / 127);

    if (fc > fs * 0.44f) {
        fc = fs * 0.44f;
    }
    if (m_stages > FL_DISPR_MAX_STAGES) {
        m_stages = FL_DISPR_MAX_STAGES;
    }
    if (fc_out != NULL) { *fc_out = fc; }
    if (r_out != NULL)  { *r_out = r; }
    if (m_out != NULL)  { *m_out = m_stages; }
}

float fl_dispr_group_delay_ms(float fc_hz, float r, uint32_t stages, float freq_hz, float fs)
{
    float w0, w, num, r2, d1, d2, tau_samp;
    if (fs <= 0.0f || stages == 0u) {
        return 0.0f;
    }
    w0 = FLM_TAU * fc_hz / fs;
    w = FLM_TAU * freq_hz / fs;
    num = 1.0f - r * r;
    r2 = r * r;
    d1 = 1.0f - 2.0f * r * flm_cosf(w - w0) + r2;
    d2 = 1.0f - 2.0f * r * flm_cosf(w + w0) + r2;
    if (d1 < 1e-6f) { d1 = 1e-6f; }
    if (d2 < 1e-6f) { d2 = 1e-6f; }
    tau_samp = (float)stages * (num / d1 + num / d2);
    return tau_samp * (1000.0f / fs);
}

void fl_dispr_process_f32(fl_dispr_st_t *st, float *buf, uint32_t n, float fs,
                          int32_t a_freq, int32_t b_pnch, int32_t c_stag, float wet_mix)
{
    float inv_fs, fc, r, w0, b1_t, b2_t, w, d, slew_k;
    uint32_t m_stages, i, s;

    if (st == NULL || buf == NULL || n == 0u) {
        return;
    }
    if (fs < 8000.0f) {
        fs = 48000.0f;
    }
    inv_fs = 1.0f / fs;
    fl_dispr_params_from_abc(a_freq, b_pnch, c_stag, fs, &fc, &r, &m_stages);
    w0 = FLM_TAU * fc * inv_fs;
    b1_t = -2.0f * r * flm_cosf(w0);
    b2_t = r * r;
    w = flm_clampf(wet_mix, 0.0f, 1.0f);
    d = 1.0f - w;

    if (!st->inited) {
        st->b1_sm = b1_t;
        st->b2_sm = b2_t;
        st->inited = 1u;
    }

    slew_k = 1.0f / (0.003f * fs);
    for (i = 0u; i < n; ++i) {
        float x = buf[i];
        float v = x;
        float b1, b2;
        st->b1_sm += (b1_t - st->b1_sm) * slew_k;
        st->b2_sm += (b2_t - st->b2_sm) * slew_k;
        b1 = st->b1_sm;
        b2 = st->b2_sm;
        for (s = 0u; s < m_stages; ++s) {
            float y = b2 * v + st->z1[s];
            st->z1[s] = b1 * v - b1 * y + st->z2[s];
            st->z2[s] = v - b2 * y;
            v = y;
        }
        buf[i] = d * x + w * flm_clampf(v, -4.0f, 4.0f);
    }

    for (s = 0u; s < m_stages; ++s) {
        st->z1[s] = flm_flush(st->z1[s]);
        st->z2[s] = flm_flush(st->z2[s]);
    }
    st->b1_sm = flm_flush(st->b1_sm);
    st->b2_sm = flm_flush(st->b2_sm);
}
