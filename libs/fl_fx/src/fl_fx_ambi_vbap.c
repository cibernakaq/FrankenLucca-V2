/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fx/ambi_vbap_kernel.h) */
/* Ambisonics FOA/HOA2 (ACN/SN3D + MagLS binaural) & 2D/3D VBAP (zero globals). */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <string.h>

void fl_ambi_reset(fl_magls_state_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

fl_foa_t fl_foa_encode(float mono, float az_rad, float el_rad)
{
    float ce = flm_cosf(el_rad);
    float se = flm_sinf(el_rad);
    float ca = flm_cosf(az_rad);
    float sa = flm_sinf(az_rad);
    fl_foa_t f;
    f.w = mono;
    f.y = mono * (sa * ce);
    f.z = mono * se;
    f.x = mono * (ca * ce);
    return f;
}

fl_hoa2_t fl_hoa2_encode(float mono, float az_rad, float el_rad)
{
    float ce = flm_cosf(el_rad);
    float se = flm_sinf(el_rad);
    float ca = flm_cosf(az_rad);
    float sa = flm_sinf(az_rad);
    float ce2 = ce * ce;
    const float kS3 = 1.73205081f;
    const float kS3_2 = 0.86602540f;
    fl_hoa2_t h;
    h.ch[0] = mono;
    h.ch[1] = mono * (sa * ce);
    h.ch[2] = mono * se;
    h.ch[3] = mono * (ca * ce);
    h.ch[4] = mono * (kS3 * sa * ca * ce2);
    h.ch[5] = mono * (kS3 * sa * se * ce);
    h.ch[6] = mono * (0.5f * (3.0f * se * se - 1.0f));
    h.ch[7] = mono * (kS3 * ca * se * ce);
    h.ch[8] = mono * (kS3_2 * (ca * ca - sa * sa) * ce2);
    return h;
}

void fl_foa_decode_magls_stereo_sr(const fl_foa_t *f, fl_magls_state_t *st,
                                   float fs, float *out_l, float *out_r)
{
    float sr = fs > 8000.0f ? fs : 48000.0f;
    float lf_l, lf_r, alpha, hf_l, hf_r, mag_l, mag_r;
    uint32_t d_s, wp, rp;

    if (f == NULL || st == NULL || out_l == NULL || out_r == NULL) {
        return;
    }
    lf_l = 0.5f * (f->w + 0.7071068f * f->y + 0.30f * f->x + 0.15f * f->z);
    lf_r = 0.5f * (f->w - 0.7071068f * f->y + 0.30f * f->x + 0.15f * f->z);
    alpha = 1.0f - flm_expf(-FLM_TAU * 1500.0f / sr);
    st->lp_l += alpha * (lf_l - st->lp_l);
    st->lp_r += alpha * (lf_r - st->lp_r);
    hf_l = lf_l - st->lp_l;
    hf_r = lf_r - st->lp_r;
    mag_l = st->lp_l + 1.28f * hf_l;
    mag_r = st->lp_r + 1.28f * hf_r;
    d_s = (uint32_t)(0.000181f * sr);
    if (d_s < 1u) { d_s = 1u; }
    if (d_s > 60u) { d_s = 60u; }
    wp = st->wpos & 63u;
    st->itd_buf[0][wp] = mag_l;
    st->itd_buf[1][wp] = mag_r;
    rp = (wp - d_s) & 63u;
    *out_l = 0.90f * mag_l + 0.10f * st->itd_buf[1][rp];
    *out_r = 0.90f * mag_r + 0.10f * st->itd_buf[0][rp];
    st->wpos = wp + 1u;
}

int fl_vbap_2d(float px, float py, float l1x, float l1y, float l2x, float l2y,
               float *g1_out, float *g2_out)
{
    float det = l1x * l2y - l1y * l2x;
    float inv_d, g1, g2, nrm;
    if (g1_out == NULL || g2_out == NULL) {
        return 0;
    }
    if (flm_fabsf(det) < 1e-6f) {
        *g1_out = 0.7071068f;
        *g2_out = 0.7071068f;
        return 0;
    }
    inv_d = 1.0f / det;
    g1 = (l2y * px - l2x * py) * inv_d;
    g2 = (-l1y * px + l1x * py) * inv_d;
    if (g1 < 0.0f) { g1 = 0.0f; }
    if (g2 < 0.0f) { g2 = 0.0f; }
    nrm = flm_sqrtf(g1 * g1 + g2 * g2);
    if (nrm < 1e-6f) {
        *g1_out = 0.0f;
        *g2_out = 0.0f;
        return 0;
    }
    *g1_out = g1 / nrm;
    *g2_out = g2 / nrm;
    return 1;
}

int fl_vbap_3d(const float p[3], const float l1[3], const float l2[3], const float l3[3],
               float g_out[3])
{
    float c1x, c1y, c1z, c2x, c2y, c2z, c3x, c3y, c3z;
    float det, inv, g1, g2, g3, nrm;
    int inside;

    if (p == NULL || l1 == NULL || l2 == NULL || l3 == NULL || g_out == NULL) {
        return 0;
    }
    c1x = l2[1] * l3[2] - l2[2] * l3[1];
    c1y = l2[2] * l3[0] - l2[0] * l3[2];
    c1z = l2[0] * l3[1] - l2[1] * l3[0];
    det = l1[0] * c1x + l1[1] * c1y + l1[2] * c1z;
    if (flm_fabsf(det) < 1e-6f) {
        g_out[0] = 0.0f;
        g_out[1] = 0.0f;
        g_out[2] = 0.0f;
        return 0;
    }
    inv = 1.0f / det;
    c2x = l3[1] * l1[2] - l3[2] * l1[1];
    c2y = l3[2] * l1[0] - l3[0] * l1[2];
    c2z = l3[0] * l1[1] - l3[1] * l1[0];
    c3x = l1[1] * l2[2] - l1[2] * l2[1];
    c3y = l1[2] * l2[0] - l1[0] * l2[2];
    c3z = l1[0] * l2[1] - l1[1] * l2[0];
    g1 = (p[0] * c1x + p[1] * c1y + p[2] * c1z) * inv;
    g2 = (p[0] * c2x + p[1] * c2y + p[2] * c2z) * inv;
    g3 = (p[0] * c3x + p[1] * c3y + p[2] * c3z) * inv;
    inside = (g1 >= -1e-4f && g2 >= -1e-4f && g3 >= -1e-4f);
    if (g1 < 0.0f) { g1 = 0.0f; }
    if (g2 < 0.0f) { g2 = 0.0f; }
    if (g3 < 0.0f) { g3 = 0.0f; }
    nrm = flm_sqrtf(g1 * g1 + g2 * g2 + g3 * g3);
    if (nrm < 1e-6f) {
        g_out[0] = 0.0f;
        g_out[1] = 0.0f;
        g_out[2] = 0.0f;
        return 0;
    }
    g_out[0] = g1 / nrm;
    g_out[1] = g2 / nrm;
    g_out[2] = g3 / nrm;
    return inside;
}

void fl_ambi_vbap_process_f32(fl_magls_state_t *st, float *io_l, float *io_r, uint32_t n,
                              float fs, float az01, float el01, float width01, float wet_mix)
{
    float az = (flm_clampf(az01, 0.0f, 1.0f) * 2.0f - 1.0f) * FLM_PI;
    float el = (flm_clampf(el01, 0.0f, 1.0f) - 0.5f) * FLM_PI;
    float spread = flm_clampf(width01, 0.0f, 1.0f) * (FLM_PI * 0.5f);
    float w = flm_clampf(wet_mix, 0.0f, 1.0f);
    float d = 1.0f - w;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || n == 0u) {
        return;
    }
    for (i = 0u; i < n; ++i) {
        float xl = io_l[i];
        float xr = io_r[i];
        fl_foa_t fl = fl_foa_encode(0.7071068f * xl, az + spread, el);
        fl_foa_t fr = fl_foa_encode(0.7071068f * xr, az - spread, el);
        fl_foa_t fsum;
        float wl, wr;
        fsum.w = fl.w + fr.w;
        fsum.y = fl.y + fr.y;
        fsum.z = fl.z + fr.z;
        fsum.x = fl.x + fr.x;
        fl_foa_decode_magls_stereo_sr(&fsum, st, fs, &wl, &wr);
        io_l[i] = d * xl + w * wl;
        io_r[i] = d * xr + w * wr;
    }
    st->lp_l = flm_flush(st->lp_l);
    st->lp_r = flm_flush(st->lp_r);
}
