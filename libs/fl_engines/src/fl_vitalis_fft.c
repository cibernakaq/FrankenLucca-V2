/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 vitalis_spectral_kernel.h) */
/* Radix-2 256-pt real IFFT, default 8-frame harmonic Q14 bank, and spectral morphs. */

#include "fl_vitalis_internal.h"

#include <stddef.h>

static const float FL_VTL_TWID_COS[128] = {
    1.00000000f, 0.99969882f, 0.99879546f, 0.99729046f, 0.99518473f, 0.99247953f, 0.98917651f, 0.98527764f,
    0.98078528f, 0.97570213f, 0.97003125f, 0.96377607f, 0.95694034f, 0.94952818f, 0.94154407f, 0.93299280f,
    0.92387953f, 0.91420976f, 0.90398929f, 0.89322430f, 0.88192126f, 0.87008699f, 0.85772861f, 0.84485357f,
    0.83146961f, 0.81758481f, 0.80320753f, 0.78834643f, 0.77301045f, 0.75720885f, 0.74095113f, 0.72424708f,
    0.70710678f, 0.68954054f, 0.67155895f, 0.65317284f, 0.63439328f, 0.61523159f, 0.59569930f, 0.57580819f,
    0.55557023f, 0.53499762f, 0.51410274f, 0.49289819f, 0.47139674f, 0.44961133f, 0.42755509f, 0.40524131f,
    0.38268343f, 0.35989504f, 0.33688985f, 0.31368174f, 0.29028468f, 0.26671276f, 0.24298018f, 0.21910124f,
    0.19509032f, 0.17096189f, 0.14673047f, 0.12241068f, 0.09801714f, 0.07356456f, 0.04906767f, 0.02454123f,
    0.00000000f, -0.02454123f, -0.04906767f, -0.07356456f, -0.09801714f, -0.12241068f, -0.14673047f, -0.17096189f,
    -0.19509032f, -0.21910124f, -0.24298018f, -0.26671276f, -0.29028468f, -0.31368174f, -0.33688985f, -0.35989504f,
    -0.38268343f, -0.40524131f, -0.42755509f, -0.44961133f, -0.47139674f, -0.49289819f, -0.51410274f, -0.53499762f,
    -0.55557023f, -0.57580819f, -0.59569930f, -0.61523159f, -0.63439328f, -0.65317284f, -0.67155895f, -0.68954054f,
    -0.70710678f, -0.72424708f, -0.74095113f, -0.75720885f, -0.77301045f, -0.78834643f, -0.80320753f, -0.81758481f,
    -0.83146961f, -0.84485357f, -0.85772861f, -0.87008699f, -0.88192126f, -0.89322430f, -0.90398929f, -0.91420976f,
    -0.92387953f, -0.93299280f, -0.94154407f, -0.94952818f, -0.95694034f, -0.96377607f, -0.97003125f, -0.97570213f,
    -0.98078528f, -0.98527764f, -0.98917651f, -0.99247953f, -0.99518473f, -0.99729046f, -0.99879546f, -0.99969882f
};

static const float FL_VTL_TWID_SIN[128] = {
    0.00000000f, 0.02454123f, 0.04906767f, 0.07356456f, 0.09801714f, 0.12241068f, 0.14673047f, 0.17096189f,
    0.19509032f, 0.21910124f, 0.24298018f, 0.26671276f, 0.29028468f, 0.31368174f, 0.33688985f, 0.35989504f,
    0.38268343f, 0.40524131f, 0.42755509f, 0.44961133f, 0.47139674f, 0.49289819f, 0.51410274f, 0.53499762f,
    0.55557023f, 0.57580819f, 0.59569930f, 0.61523159f, 0.63439328f, 0.65317284f, 0.67155895f, 0.68954054f,
    0.70710678f, 0.72424708f, 0.74095113f, 0.75720885f, 0.77301045f, 0.78834643f, 0.80320753f, 0.81758481f,
    0.83146961f, 0.84485357f, 0.85772861f, 0.87008699f, 0.88192126f, 0.89322430f, 0.90398929f, 0.91420976f,
    0.92387953f, 0.93299280f, 0.94154407f, 0.94952818f, 0.95694034f, 0.96377607f, 0.97003125f, 0.97570213f,
    0.98078528f, 0.98527764f, 0.98917651f, 0.99247953f, 0.99518473f, 0.99729046f, 0.99879546f, 0.99969882f,
    1.00000000f, 0.99969882f, 0.99879546f, 0.99729046f, 0.99518473f, 0.99247953f, 0.98917651f, 0.98527764f,
    0.98078528f, 0.97570213f, 0.97003125f, 0.96377607f, 0.95694034f, 0.94952818f, 0.94154407f, 0.93299280f,
    0.92387953f, 0.91420976f, 0.90398929f, 0.89322430f, 0.88192126f, 0.87008699f, 0.85772861f, 0.84485357f,
    0.83146961f, 0.81758481f, 0.80320753f, 0.78834643f, 0.77301045f, 0.75720885f, 0.74095113f, 0.72424708f,
    0.70710678f, 0.68954054f, 0.67155895f, 0.65317284f, 0.63439328f, 0.61523159f, 0.59569930f, 0.57580819f,
    0.55557023f, 0.53499762f, 0.51410274f, 0.49289819f, 0.47139674f, 0.44961133f, 0.42755509f, 0.40524131f,
    0.38268343f, 0.35989504f, 0.33688985f, 0.31368174f, 0.29028468f, 0.26671276f, 0.24298018f, 0.21910124f,
    0.19509032f, 0.17096189f, 0.14673047f, 0.12241068f, 0.09801714f, 0.07356456f, 0.04906767f, 0.02454123f
};

static const uint8_t FL_VTL_BITREV7[128] = {
      0u,  64u,  32u,  96u,  16u,  80u,  48u, 112u,   8u,  72u,  40u, 104u,  24u,  88u,  56u, 120u,
      4u,  68u,  36u, 100u,  20u,  84u,  52u, 116u,  12u,  76u,  44u, 108u,  28u,  92u,  60u, 124u,
      2u,  66u,  34u,  98u,  18u,  82u,  50u, 114u,  10u,  74u,  42u, 106u,  26u,  90u,  58u, 122u,
      6u,  70u,  38u, 102u,  22u,  86u,  54u, 118u,  14u,  78u,  46u, 110u,  30u,  94u,  62u, 126u,
      1u,  65u,  33u,  97u,  17u,  81u,  49u, 113u,   9u,  73u,  41u, 105u,  25u,  89u,  57u, 121u,
      5u,  69u,  37u, 101u,  21u,  85u,  53u, 117u,  13u,  77u,  45u, 109u,  29u,  93u,  61u, 125u,
      3u,  67u,  35u,  99u,  19u,  83u,  51u, 115u,  11u,  75u,  43u, 107u,  27u,  91u,  59u, 123u,
      7u,  71u,  39u, 103u,  23u,  87u,  55u, 119u,  15u,  79u,  47u, 111u,  31u,  95u,  63u, 127u
};

static float fl_vtl_catmull(float p0, float p1, float p2, float p3, float t)
{
    float t2 = t * t;
    float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

void fl_vitalis_build_default_bank(int16_t bank_q14[FL_VTL_BANK_FRAMES * FL_VTL_HARM * 2u])
{
    uint32_t f, h;
    const uint32_t stride = FL_VTL_HARM * 2u;

    for (f = 0u; f < FL_VTL_BANK_FRAMES; ++f) {
        int16_t *dst = bank_q14 + f * stride;
        float e = 0.0f;
        float re[FL_VTL_HARM];
        float im[FL_VTL_HARM];
        float norm;

        for (h = 0u; h < FL_VTL_HARM; ++h) {
            float k = (float)(h + 1u);
            float mag = 0.0f;
            float ph = 0.0f;
            switch (f) {
            case 0u: /* Rich saw */
                mag = 1.0f / k;
                ph = -0.5f * FLM_PI;
                break;
            case 1u: /* Warm odd square */
                mag = ((h & 1u) == 0u) ? (1.0f / k) : (0.12f / k);
                ph = -0.5f * FLM_PI;
                break;
            case 2u: /* Vocal formant peaks */
                mag = (flm_expf(-0.08f * (k - 3.0f) * (k - 3.0f)) +
                       0.75f * flm_expf(-0.05f * (k - 9.0f) * (k - 9.0f)) +
                       0.45f * flm_expf(-0.03f * (k - 19.0f) * (k - 19.0f))) / (1.0f + 0.08f * k);
                ph = 0.25f * k;
                break;
            case 3u: /* Bell partials */
                mag = ((h == 0u) ? 0.90f : ((h == 2u) ? 0.58f : ((h == 6u) ? 0.44f :
                      ((h == 11u) ? 0.34f : ((h == 17u) ? 0.22f : (0.15f / k))))));
                ph = 0.618f * k * k;
                break;
            case 4u: /* Metallic FM cluster */
                mag = (0.35f + 0.65f * flm_fabsf(flm_sinf(k * 1.13f))) / flm_powf(k, 0.75f);
                ph = 0.91f * k;
                break;
            case 5u: /* Organ drawbars */
                mag = (h == 0u || h == 1u || h == 2u || h == 3u || h == 5u || h == 7u || h == 15u)
                    ? (0.85f / flm_sqrtf(k)) : (0.04f / k);
                ph = 0.0f;
                break;
            case 6u: /* Hollow pulse */
                mag = ((h % 3u) != 2u) ? (1.0f / flm_powf(k, 0.9f)) : 0.02f;
                ph = 0.4f * k;
                break;
            case 7u: /* Glass harmonics */
            default:
                mag = ((h == 0u) ? 0.8f : ((h == 3u) ? 0.55f : ((h == 7u) ? 0.45f :
                      ((h == 11u) ? 0.35f : (0.08f / k)))));
                ph = -0.37f * k;
                break;
            }
            re[h] = mag * flm_cosf(ph);
            im[h] = mag * flm_sinf(ph);
            e += mag * mag;
        }

        norm = (e > 1e-6f) ? (0.62f / flm_sqrtf(e)) : 0.0f;
        for (h = 0u; h < FL_VTL_HARM; ++h) {
            int32_t qr = (int32_t)(re[h] * norm * 16384.0f);
            int32_t qi = (int32_t)(im[h] * norm * 16384.0f);
            if (qr > 32767) { qr = 32767; }
            if (qr < -32768) { qr = -32768; }
            if (qi > 32767) { qi = 32767; }
            if (qi < -32768) { qi = -32768; }
            dst[h * 2u]      = (int16_t)qr;
            dst[h * 2u + 1u] = (int16_t)qi;
        }
    }
}

void fl_vitalis_ifft256(const float *spec_re, const float *spec_im, float *out)
{
    float zr[FL_VTL_FFT_M];
    float zi[FL_VTL_FFT_M];
    float br_r[FL_VTL_FFT_M];
    float br_i[FL_VTL_FFT_M];
    uint32_t k, i, half, step, j;

    zr[0] = 0.0f;
    zi[0] = 0.0f;
    for (k = 1u; k < FL_VTL_FFT_M; ++k) {
        uint32_t mk = FL_VTL_FFT_M - k;
        float ar = spec_re[k], ai = spec_im[k];
        float br = spec_re[mk], bi = -spec_im[mk];
        float er = 0.5f * (ar + br);
        float ei = 0.5f * (ai + bi);
        float dr = 0.5f * (ar - br);
        float di = 0.5f * (ai - bi);
        float c = FL_VTL_TWID_COS[k];
        float s = FL_VTL_TWID_SIN[k];
        zr[k] = er + (-s * dr - c * di);
        zi[k] = ei + (c * dr - s * di);
    }

    for (i = 0u; i < FL_VTL_FFT_M; ++i) {
        uint32_t rev = FL_VTL_BITREV7[i];
        br_r[rev] = zr[i];
        br_i[rev] = zi[i];
    }

    half = 1u;
    while (half < FL_VTL_FFT_M) {
        uint32_t tw_stride;
        step = half << 1u;
        tw_stride = FL_VTL_WT_N / step;
        for (k = 0u; k < FL_VTL_FFT_M; k += step) {
            for (j = 0u; j < half; ++j) {
                uint32_t tw_idx = j * tw_stride;
                float wr = FL_VTL_TWID_COS[tw_idx];
                float wi = FL_VTL_TWID_SIN[tw_idx];
                uint32_t i0 = k + j;
                uint32_t i1 = i0 + half;
                float tr = wr * br_r[i1] - wi * br_i[i1];
                float ti = wr * br_i[i1] + wi * br_r[i1];
                br_r[i1] = br_r[i0] - tr;
                br_i[i1] = br_i[i0] - ti;
                br_r[i0] = br_r[i0] + tr;
                br_i[i0] = br_i[i0] + ti;
            }
        }
        half = step;
    }

    for (i = 0u; i < FL_VTL_FFT_M; ++i) {
        out[2u * i]      = br_r[i];
        out[2u * i + 1u] = br_i[i];
    }
}

void fl_vtl_eval_bank_q14(const int16_t *bank_q14, uint32_t total_frames, float frame01,
                          int smooth_cubic,
                          float out_re[FL_VTL_HARM + 1u], float out_im[FL_VTL_HARM + 1u])
{
    const float inv_q14 = 1.0f / 16384.0f;
    uint32_t max_idx = (total_frames > 1u) ? (total_frames - 1u) : 0u;
    float pos = fl_vtl_clampf(frame01, 0.0f, 1.0f) * (float)max_idx;
    uint32_t idx0 = (uint32_t)pos;
    uint32_t idx1;
    float frac;
    const uint32_t stride = FL_VTL_HARM * 2u;
    uint32_t h;

    if (total_frames > 1u && idx0 > max_idx - 1u) {
        idx0 = max_idx - 1u;
    }
    idx1 = (idx0 + 1u <= max_idx) ? (idx0 + 1u) : idx0;
    frac = pos - (float)idx0;

    out_re[0] = 0.0f;
    out_im[0] = 0.0f;
    if (smooth_cubic) {
        uint32_t im1 = (idx0 > 0u) ? (idx0 - 1u) : 0u;
        uint32_t ip2 = (idx0 + 2u <= max_idx) ? (idx0 + 2u) : max_idx;
        const int16_t *fm1 = bank_q14 + im1 * stride;
        const int16_t *f0  = bank_q14 + idx0 * stride;
        const int16_t *f1  = bank_q14 + idx1 * stride;
        const int16_t *fp2 = bank_q14 + ip2 * stride;
        for (h = 0u; h < FL_VTL_HARM; ++h) {
            uint32_t o = h << 1u;
            out_re[h + 1u] = fl_vtl_catmull((float)fm1[o], (float)f0[o], (float)f1[o], (float)fp2[o], frac) * inv_q14;
            out_im[h + 1u] = fl_vtl_catmull((float)fm1[o + 1u], (float)f0[o + 1u], (float)f1[o + 1u], (float)fp2[o + 1u], frac) * inv_q14;
        }
        return;
    }
    {
        const int16_t *f0 = bank_q14 + idx0 * stride;
        const int16_t *f1 = bank_q14 + idx1 * stride;
        for (h = 0u; h < FL_VTL_HARM; ++h) {
            uint32_t o = h << 1u;
            float r0 = (float)f0[o];
            float i0 = (float)f0[o + 1u];
            float r1 = (float)f1[o];
            float i1 = (float)f1[o + 1u];
            out_re[h + 1u] = (r0 + frac * (r1 - r0)) * inv_q14;
            out_im[h + 1u] = (i0 + frac * (i1 - i0)) * inv_q14;
        }
    }
}

void fl_vitalis_spectral_morph(uint32_t spct_m, float amt, uint32_t max_h,
                               const float in_re[FL_VTL_HARM + 1u],
                               const float in_im[FL_VTL_HARM + 1u],
                               float out_re[FL_VTL_FFT_M], float out_im[FL_VTL_FFT_M])
{
    float in_mag[FL_VTL_HARM + 1u];
    float in_e = 0.0f;
    float out_e = 0.0f;
    uint32_t k;

    amt = fl_vtl_clampf(amt, 0.0f, 1.0f);
    if (max_h < 1u) { max_h = 1u; }
    if (max_h >= FL_VTL_FFT_M) { max_h = FL_VTL_FFT_M - 1u; }

    for (k = 0u; k < FL_VTL_FFT_M; ++k) {
        out_re[k] = 0.0f;
        out_im[k] = 0.0f;
    }
    in_mag[0] = 0.0f;
    for (k = 1u; k <= FL_VTL_HARM; ++k) {
        float p2 = in_re[k] * in_re[k] + in_im[k] * in_im[k];
        in_mag[k] = flm_sqrtf(p2);
        if (k <= max_h) { in_e += p2; }
    }

    if (spct_m == FL_VTL_SPCT_NONE || amt < 1e-4f) {
        uint32_t lim = max_h < FL_VTL_HARM ? max_h : FL_VTL_HARM;
        for (k = 1u; k <= lim; ++k) {
            out_re[k] = in_re[k];
            out_im[k] = in_im[k];
        }
        return;
    }

    switch (spct_m) {
    case FL_VTL_SPCT_VOCODE: {
        float shift = amt * 10.0f;
        for (k = 1u; k <= FL_VTL_HARM; ++k) {
            float src = (float)k - shift * 0.65f;
            uint32_t s0, s1;
            float sf, sh_mag, eo, band, t_mag;
            if (src < 1.0f) { src = 1.0f + flm_fabsf(1.0f - src) * 0.5f; }
            if (src > (float)FL_VTL_HARM) { src = (float)FL_VTL_HARM; }
            s0 = (uint32_t)src;
            s1 = s0 < FL_VTL_HARM ? s0 + 1u : FL_VTL_HARM;
            sf = src - (float)s0;
            sh_mag = in_mag[s0] + sf * (in_mag[s1] - in_mag[s0]);
            eo = (k & 1u) ? (1.0f - 0.64f * amt) : (1.0f + 0.56f * amt);
            band = (1.0f - 0.45f * amt) + 0.45f * amt * (0.5f + 0.5f * flm_cosf((float)k * (0.85f + 0.90f * amt)));
            t_mag = ((1.0f - amt) * in_mag[k] + amt * sh_mag) * eo * band;
            if (in_mag[k] > 1e-6f) {
                float sc = t_mag / in_mag[k];
                out_re[k] = in_re[k] * sc;
                out_im[k] = in_im[k] * sc;
            } else {
                out_re[k] = t_mag * flm_cosf(0.41f * (float)k);
                out_im[k] = t_mag * flm_sinf(0.41f * (float)k);
            }
        }
        break;
    }
    case FL_VTL_SPCT_FORMNT: {
        float scale = flm_exp2f(amt * 2.1f);
        uint32_t lim = max_h < 96u ? max_h : 96u;
        for (k = 1u; k <= lim; ++k) {
            float src = (float)k / scale;
            float env_m = 0.0f;
            if (src < 1.0f) {
                env_m = in_mag[1] * (0.35f + 0.65f * src);
            } else if (src < (float)FL_VTL_HARM) {
                uint32_t s0 = (uint32_t)src;
                float sf = src - (float)s0;
                env_m = in_mag[s0] + sf * (in_mag[s0 + 1u] - in_mag[s0]);
            }
            if (k <= FL_VTL_HARM && in_mag[k] > 1e-6f) {
                float sc = env_m / in_mag[k];
                out_re[k] = in_re[k] * sc;
                out_im[k] = in_im[k] * sc;
            } else {
                out_re[k] = env_m * flm_cosf(-0.35f * (float)k);
                out_im[k] = env_m * flm_sinf(-0.35f * (float)k);
            }
        }
        break;
    }
    case FL_VTL_SPCT_HARM: {
        float stretch = 1.0f + 2.0f * amt;
        for (k = 1u; k <= FL_VTL_HARM; ++k) {
            float dest = 1.0f + (float)(k - 1u) * stretch;
            uint32_t d0 = (uint32_t)dest;
            float df = dest - (float)d0;
            if (d0 >= 1u && d0 < FL_VTL_FFT_M) {
                out_re[d0] += in_re[k] * (1.0f - df);
                out_im[d0] += in_im[k] * (1.0f - df);
            }
            if (d0 + 1u >= 1u && d0 + 1u < FL_VTL_FFT_M) {
                out_re[d0 + 1u] += in_re[k] * df;
                out_im[d0 + 1u] += in_im[k] * df;
            }
        }
        break;
    }
    case FL_VTL_SPCT_INHARM: {
        float stiff = 0.022f * amt;
        for (k = 1u; k <= FL_VTL_HARM; ++k) {
            float dest = (float)k * (1.0f + stiff * (float)(k - 1u));
            uint32_t d0 = (uint32_t)dest;
            float df = dest - (float)d0;
            float rot = df * 0.70f * FLM_PI;
            float cr = flm_cosf(rot), sr = flm_sinf(rot);
            float rr = in_re[k] * cr - in_im[k] * sr;
            float ri = in_re[k] * sr + in_im[k] * cr;
            if (d0 >= 1u && d0 < FL_VTL_FFT_M) {
                out_re[d0] += rr * (1.0f - df);
                out_im[d0] += ri * (1.0f - df);
            }
            if (d0 + 1u >= 1u && d0 + 1u < FL_VTL_FFT_M) {
                out_re[d0 + 1u] += rr * df;
                out_im[d0 + 1u] += ri * df;
            }
        }
        break;
    }
    case FL_VTL_SPCT_SMEAR: {
        float tmp[FL_VTL_HARM + 1u];
        float sm_mag[FL_VTL_HARM + 1u];
        float alpha = amt * 0.86f;
        float s = 0.0f;
        for (k = 1u; k <= FL_VTL_HARM; ++k) {
            s = (1.0f - alpha) * in_mag[k] + alpha * s;
            tmp[k] = s;
        }
        s = 0.0f;
        for (k = FL_VTL_HARM; k >= 1u; --k) {
            s = (1.0f - alpha) * tmp[k] + alpha * s;
            sm_mag[k] = s;
        }
        for (k = 1u; k <= FL_VTL_HARM; ++k) {
            if (in_mag[k] > 1e-5f) {
                float sc = sm_mag[k] / in_mag[k];
                float rot = amt * 0.28f * (float)k;
                float cr = flm_cosf(rot), sr = flm_sinf(rot);
                float rr = in_re[k] * cr - in_im[k] * sr;
                float ri = in_re[k] * sr + in_im[k] * cr;
                out_re[k] = rr * sc;
                out_im[k] = ri * sc;
            } else {
                out_re[k] = sm_mag[k] * flm_cosf(0.73f * (float)k);
                out_im[k] = sm_mag[k] * flm_sinf(0.73f * (float)k);
            }
        }
        break;
    }
    case FL_VTL_SPCT_PHASE: {
        uint32_t lim = max_h < FL_VTL_HARM ? max_h : FL_VTL_HARM;
        for (k = 1u; k <= lim; ++k) {
            float theta = amt * (3.8f * FLM_TAU * flm_log2f((float)k) + 0.14f * (float)(k * k));
            float c = flm_cosf(theta), s = flm_sinf(theta);
            out_re[k] = in_re[k] * c - in_im[k] * s;
            out_im[k] = in_re[k] * s + in_im[k] * c;
        }
        return;
    }
    case FL_VTL_SPCT_SHEPRD: {
        float w_dn = flm_cosf(amt * (0.5f * FLM_PI));
        float w_up = flm_sinf(amt * (0.5f * FLM_PI));
        for (k = 1u; k <= FL_VTL_HARM; ++k) {
            out_re[k] += w_dn * in_re[k];
            out_im[k] += w_dn * in_im[k];
            if ((k << 1u) < FL_VTL_FFT_M) {
                out_re[k << 1u] += w_up * in_re[k];
                out_im[k << 1u] += w_up * in_im[k];
            }
            if (k >= 2u && (k & 1u) == 0u) {
                float bell = 0.5f + 0.5f * flm_sinf(FLM_PI * (float)k * (1.0f / 64.0f));
                uint32_t kd = k >> 1u;
                out_re[kd] += 0.42f * w_up * bell * in_re[k];
                out_im[kd] += 0.42f * w_up * bell * in_im[k];
            }
        }
        break;
    }
    case FL_VTL_SPCT_PADSNT: {
        float bw = 0.50f + 2.80f * amt;
        float inv_2bw2 = 1.0f / (2.0f * bw * bw);
        int32_t rad = (int32_t)(bw * 2.5f) + 1;
        if (rad > 8) { rad = 8; }
        for (k = 1u; k <= FL_VTL_HARM; ++k) {
            float mag = in_mag[k];
            float w_sum = 0.0f;
            float scale;
            int32_t db;
            if (mag < 1e-6f) { continue; }
            for (db = -rad; db <= rad; ++db) {
                int32_t bi = (int32_t)k + db;
                if (bi >= 1 && (uint32_t)bi <= max_h) {
                    float d = (float)db;
                    w_sum += flm_expf(-(d * d) * inv_2bw2);
                }
            }
            if (w_sum < 1e-6f) { continue; }
            scale = mag / w_sum;
            for (db = -rad; db <= rad; ++db) {
                int32_t bi = (int32_t)k + db;
                if (bi >= 1 && (uint32_t)bi <= max_h) {
                    uint32_t b = (uint32_t)bi;
                    float d = (float)db;
                    float a = scale * flm_expf(-(d * d) * inv_2bw2);
                    uint32_t h = (b * 2654435761u) ^ (k * 2246822519u);
                    float ph = (float)(h & 0xFFFFu) * (FLM_TAU / 65536.0f);
                    out_re[b] += a * flm_cosf(ph);
                    out_im[b] += a * flm_sinf(ph);
                }
            }
        }
        break;
    }
    default:
        break;
    }

    for (k = max_h + 1u; k < FL_VTL_FFT_M; ++k) {
        out_re[k] = 0.0f;
        out_im[k] = 0.0f;
    }
    for (k = 1u; k <= max_h; ++k) {
        out_e += out_re[k] * out_re[k] + out_im[k] * out_im[k];
    }
    if (out_e > 1e-9f && in_e > 1e-9f) {
        float norm = fl_vtl_clampf(flm_sqrtf(in_e / out_e), 0.45f, 1.90f);
        for (k = 1u; k <= max_h; ++k) {
            out_re[k] *= norm;
            out_im[k] *= norm;
        }
    }
}
