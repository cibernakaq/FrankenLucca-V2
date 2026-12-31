/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fx/ebur128_tp4x_kernel.h) */
/* ITU-R BS.1770-4 / EBU R128 loudness & Annex 2 49-tap 4x polyphase FIR True-Peak. */

#include "fl_v2/fl_fx.h"

#include <math.h>
#include <string.h>

static const FL_ALIGN16 float k_tp4x_h[3][12] = {
    { -0.0001673617f, +0.0048936352f, -0.0185171216f, +0.0462428665f,
      -0.1034071121f, +0.2885449140f, +0.8960352402f, -0.1613810979f,
      +0.0691253039f, -0.0300933098f, +0.0103549867f, -0.0016309437f },
    { -0.0009851223f, +0.0103496175f, -0.0336731468f, +0.0800664905f,
      -0.1809659743f, +0.6252081353f, +0.6252081353f, -0.1809659743f,
      +0.0800664905f, -0.0336731468f, +0.0103496175f, -0.0009851223f },
    { -0.0016309437f, +0.0103549867f, -0.0300933098f, +0.0691253039f,
      -0.1613810979f, +0.8960352402f, +0.2885449140f, -0.1034071121f,
      +0.0462428665f, -0.0185171216f, +0.0048936352f, -0.0001673617f }
};

static double fl_bq64_step(fl_biquad_f64_t *b, double x)
{
    double y = b->b0 * x + b->z1;
    b->z1 = b->b1 * x - b->a1 * y + b->z2;
    b->z2 = b->b2 * x - b->a2 * y;
    return y;
}

static void fl_lufs_setup_filters(fl_lufs_state_t *st, uint32_t sr)
{
    static const double f0 = 1681.974450955533;
    static const double G  = 3.999843853973347;
    static const double Q1 = 0.7071752369554196;
    static const double f1 = 38.13547087602444;
    static const double Q2 = 0.5003270373238773;
    double fs = (double)(sr ? sr : 48000u);
    double K1 = tan(3.14159265358979323846 * f0 / fs);
    double Vh = pow(10.0, G / 20.0);
    double Vb = pow(Vh, 0.4996667741545416);
    double a0_1 = 1.0 + K1 / Q1 + K1 * K1;
    double K2 = tan(3.14159265358979323846 * f1 / fs);
    double a0_2 = 1.0 + K2 / Q2 + K2 * K2;
    int ch;

    for (ch = 0; ch < 2; ++ch) {
        st->kw_shelf[ch].b0 = (Vh + Vb * K1 / Q1 + K1 * K1) / a0_1;
        st->kw_shelf[ch].b1 = (2.0 * (K1 * K1 - Vh)) / a0_1;
        st->kw_shelf[ch].b2 = (Vh - Vb * K1 / Q1 + K1 * K1) / a0_1;
        st->kw_shelf[ch].a1 = (2.0 * (K1 * K1 - 1.0)) / a0_1;
        st->kw_shelf[ch].a2 = (1.0 - K1 / Q1 + K1 * K1) / a0_1;
        st->kw_shelf[ch].z1 = 0.0;
        st->kw_shelf[ch].z2 = 0.0;

        st->kw_rlb[ch].b0 = 1.0 / a0_2;
        st->kw_rlb[ch].b1 = -2.0 / a0_2;
        st->kw_rlb[ch].b2 = 1.0 / a0_2;
        st->kw_rlb[ch].a1 = (2.0 * (K2 * K2 - 1.0)) / a0_2;
        st->kw_rlb[ch].a2 = (1.0 - K2 / Q2 + K2 * K2) / a0_2;
        st->kw_rlb[ch].z1 = 0.0;
        st->kw_rlb[ch].z2 = 0.0;
    }
    st->sample_rate = sr ? sr : 48000u;
    st->blk_target = (st->sample_rate + 5u) / 10u;
}

void fl_lufs_init(fl_lufs_state_t *st, uint32_t sr)
{
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
    fl_lufs_setup_filters(st, sr);
    st->momentary_lufs = -70.0f;
    st->short_term_lufs = -70.0f;
    st->integrated_lufs = -70.0f;
    st->true_peak_db = -120.0f;
    st->true_peak_hold_db = -120.0f;
}

static float fl_tp4x_sample(fl_tp4x_t *tp, int ch, float x)
{
    uint32_t wp = (tp->wp[ch] == 0u) ? 11u : (tp->wp[ch] - 1u);
    const float *w;
    fl_f32x4_t w0, w1, w2;
    float mx, p0;
    uint32_t p;

    tp->wp[ch] = wp;
    tp->z[ch][wp] = x;
    tp->z[ch][wp + 12u] = x;

    w = &tp->z[ch][wp];
    w0 = fl_vloadu4(w);
    w1 = fl_vloadu4(w + 4u);
    w2 = fl_vloadu4(w + 8u);

    mx = fabsf(x);
    p0 = fabsf(w[6]);
    if (p0 > mx) { mx = p0; }

    for (p = 0u; p < 3u; ++p) {
        fl_f32x4_t acc = fl_vmul4(w0, fl_vload4(&k_tp4x_h[p][0]));
        float ap;
        acc = fl_vfma4(w1, fl_vload4(&k_tp4x_h[p][4]), acc);
        acc = fl_vfma4(w2, fl_vload4(&k_tp4x_h[p][8]), acc);
        ap = fabsf(fl_vhsum4(acc));
        if (ap > mx) { mx = ap; }
    }
    return mx;
}

static void fl_lufs_push_block100(fl_lufs_state_t *st, double energy100)
{
    double mean_sq = energy100 / (double)(st->blk_target ? st->blk_target : 4800u);
    uint32_t m_cnt, k;
    double m_sum = 0.0, m_mean, m_lufs;
    double s_sum = 0.0, s_mean, s_lufs;

    st->ring[st->ring_w] = mean_sq;
    st->ring_w = (st->ring_w + 1u) % FL_LUFS_RING_N;
    if (st->ring_cnt < FL_LUFS_RING_N) { st->ring_cnt++; }

    m_cnt = st->ring_cnt < 4u ? st->ring_cnt : 4u;
    for (k = 0u; k < m_cnt; ++k) {
        uint32_t idx = (st->ring_w + FL_LUFS_RING_N - 1u - k) % FL_LUFS_RING_N;
        m_sum += st->ring[idx];
    }
    m_mean = m_sum / (double)(m_cnt ? m_cnt : 1u);
    m_lufs = (m_mean > 1e-12) ? (-0.691 + 10.0 * log10(m_mean)) : -70.0;
    if (m_lufs < -70.0) { m_lufs = -70.0; }
    st->momentary_lufs = (float)m_lufs;

    for (k = 0u; k < st->ring_cnt; ++k) {
        s_sum += st->ring[k];
    }
    s_mean = s_sum / (double)(st->ring_cnt ? st->ring_cnt : 1u);
    s_lufs = (s_mean > 1e-12) ? (-0.691 + 10.0 * log10(s_mean)) : -70.0;
    if (s_lufs < -70.0) { s_lufs = -70.0; }
    st->short_term_lufs = (float)s_lufs;

    if (st->ring_cnt >= 4u && m_lufs > -70.0) {
        int32_t bin = (int32_t)((m_lufs + 70.0) * 10.0 + 0.5);
        double ungated_sum = 0.0;
        uint32_t ungated_n = 0u, b;
        if (bin < 0) { bin = 0; }
        if (bin >= (int32_t)FL_LUFS_HIST_BINS) { bin = (int32_t)FL_LUFS_HIST_BINS - 1; }
        st->hist[bin]++;
        st->hist_total++;

        for (b = 1u; b < FL_LUFS_HIST_BINS; ++b) {
            if (st->hist[b] != 0u) {
                double lk = -70.0 + (double)b * 0.1;
                ungated_sum += pow(10.0, (lk + 0.691) * 0.1) * (double)st->hist[b];
                ungated_n += st->hist[b];
            }
        }
        if (ungated_n != 0u) {
            double rel_thresh = -0.691 + 10.0 * log10(ungated_sum / (double)ungated_n) - 10.0;
            double gated_sum = 0.0;
            uint32_t gated_n = 0u;
            for (b = 1u; b < FL_LUFS_HIST_BINS; ++b) {
                if (st->hist[b] != 0u) {
                    double lk = -70.0 + (double)b * 0.1;
                    if (lk >= rel_thresh) {
                        gated_sum += pow(10.0, (lk + 0.691) * 0.1) * (double)st->hist[b];
                        gated_n += st->hist[b];
                    }
                }
            }
            if (gated_n != 0u) {
                double i_lufs = -0.691 + 10.0 * log10(gated_sum / (double)gated_n);
                st->integrated_lufs = (float)(i_lufs < -70.0 ? -70.0 : i_lufs);
            }
        }
    }
}

void fl_lufs_process_stereo_f32(fl_lufs_state_t *st, const float *l, const float *r, uint32_t n)
{
    float pk, pk_hold;
    uint32_t i;

    if (st == NULL || l == NULL || r == NULL || n == 0u) {
        return;
    }
    if (st->sample_rate == 0u) {
        fl_lufs_init(st, 48000u);
    }
    pk = st->true_peak_lin * 0.992f;
    pk_hold = st->true_peak_hold_lin;
    for (i = 0u; i < n; ++i) {
        float xl = l[i];
        float xr = r[i];
        float tpl = fl_tp4x_sample(&st->tp, 0, xl);
        float tpr = fl_tp4x_sample(&st->tp, 1, xr);
        double kl, kr;
        if (tpl > pk) { pk = tpl; }
        if (tpr > pk) { pk = tpr; }
        if (tpl > pk_hold) { pk_hold = tpl; }
        if (tpr > pk_hold) { pk_hold = tpr; }

        kl = fl_bq64_step(&st->kw_rlb[0], fl_bq64_step(&st->kw_shelf[0], (double)xl));
        kr = fl_bq64_step(&st->kw_rlb[1], fl_bq64_step(&st->kw_shelf[1], (double)xr));
        st->blk_sum_sq += kl * kl + kr * kr;
        st->blk_frames++;
        if (st->blk_frames >= st->blk_target) {
            fl_lufs_push_block100(st, st->blk_sum_sq);
            st->blk_sum_sq = 0.0;
            st->blk_frames = 0u;
        }
    }
    st->true_peak_lin = pk;
    st->true_peak_db = (pk > 1e-6f) ? (20.0f * log10f(pk)) : -120.0f;
    st->true_peak_hold_lin = pk_hold;
    st->true_peak_hold_db = (pk_hold > 1e-6f) ? (20.0f * log10f(pk_hold)) : -120.0f;
}
