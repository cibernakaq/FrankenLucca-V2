/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 hyper8_kernel.h) */
/* Algorithm topologies, extended 82-wavetable generator, and envelope rate curves for HYPER8. */

#include "fl_hyper8_internal.h"

#include <math.h>
#include <stddef.h>

const uint16_t FL_H8_ALGS[FL_H8_NALG][9] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0xFF},
    {0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80, 0x7F},
    {0x02,0x00,0x08,0x00,0x20,0x00,0x80,0x80, 0x55},
    {0x02,0x04,0x08,0x00,0x20,0x40,0x80,0x80, 0x11},
    {0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x80, 0x01},
    {0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x80, 0x01},
    {0x02,0x00,0x08,0x00,0x20,0x40,0x00,0x80, 0xD5},
    {0x06,0x00,0x00,0x30,0x00,0x00,0x80,0x80, 0x49},
    {0x06,0x18,0x18,0x80,0x00,0x40,0x80,0x80, 0x21},
    {0x02,0x0C,0x00,0x00,0x20,0xC0,0x00,0x80, 0x11},
    {0x0C,0x00,0x10,0x20,0x00,0x40,0x80,0x80, 0x03},
    {0x02,0x04,0x18,0x00,0x10,0xC0,0x00,0x80, 0x21},
    {0x18,0x30,0x60,0x80,0x80,0x80,0x80,0x80, 0x07},
    {0x02,0x04,0x01,0x20,0x40,0x80,0x10,0x80, 0x09},
    {0x02,0x02,0x08,0x08,0x20,0x20,0x80,0x80, 0x55},
    {0x3C,0xC0,0x40,0x80,0x00,0x00,0x80,0x80, 0x03},
    {0x0E,0x00,0x08,0x00,0xE0,0x00,0x80,0x80, 0x11},
    {0x02,0x0C,0x08,0x00,0x20,0xC0,0x80,0x80, 0x11},
    {0x06,0x08,0x10,0x20,0x40,0x80,0x00,0x80, 0x01},
    {0x02,0x00,0x08,0x00,0x20,0x00,0x80,0x00, 0xFF},
    {0x04,0x08,0x10,0x20,0x40,0x80,0x00,0x80, 0x03},
    {0x02,0x14,0x08,0x20,0x40,0x80,0x80,0x80, 0x01},
    {0x0A,0x04,0x18,0x00,0xA0,0x40,0x80,0x80, 0x11},
    {0x3E,0x00,0x00,0x00,0x00,0xC0,0x00,0x80, 0x21},
    {0x02,0x04,0x08,0x80,0x20,0x40,0x80,0x80, 0x05},
    {0x0C,0x30,0x00,0x00,0xC0,0x00,0x00,0x80, 0x13},
    {0x02,0x04,0x00,0x10,0x20,0x00,0x80,0x80, 0x49},
    {0x06,0x18,0x60,0x80,0x00,0x00,0x00,0x80, 0x01},
    {0xFE,0x80,0x80,0x00,0x00,0x00,0x00,0x80, 0x03},
    {0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x00, 0x05},
    {0x02,0x0C,0x10,0x20,0x40,0x80,0x00,0x80, 0x01},
    {0x12,0x24,0x48,0x80,0x00,0x00,0x80,0x80, 0x0F}
};

static float fl_h8_sum_harmonics(float rad, const float *amp, const float *ratio, int cnt)
{
    float acc = 0.0f;
    int i;
    for (i = 0; i < cnt; ++i) {
        acc += amp[i] * flm_sinf(ratio[i] * rad);
    }
    return acc;
}

void fl_h8_build_op_lvl_lut(int16_t lut[128])
{
    int i;
    lut[0] = 0;
    for (i = 1; i < 128; ++i) {
        float n = (float)i / 127.0f;
        float g = n * n;
        int32_t q = (int32_t)(g * 32767.0f + 0.5f);
        if (q > 32767) { q = 32767; }
        lut[i] = (int16_t)q;
    }
}

uint32_t fl_h8_env_lin_rate(int32_t idx)
{
    float t_s;
    float blocks;
    float delta;
    if (idx < 0) { idx = 0; }
    if (idx > 127) { idx = 127; }
    t_s = 0.001f * flm_exp2f((float)idx * (11.965784f / 127.0f)); /* 1 ms .. 4.0 s */
    blocks = t_s * 750.0f;
    if (blocks < 1.0f) { blocks = 1.0f; }
    delta = (float)(1 << 24) / blocks;
    if (delta > (float)(1 << 24)) { delta = (float)(1 << 24); }
    if (delta < 1024.0f) { delta = 1024.0f; }
    return (uint32_t)delta;
}

uint32_t fl_h8_env_exp_rate(int32_t idx)
{
    float t_s;
    float blocks;
    float alpha;
    int32_t q;
    if (idx < 0) { idx = 0; }
    if (idx > 127) { idx = 127; }
    t_s = 0.003f * flm_exp2f((float)idx * (10.965784f / 127.0f)); /* 3 ms .. 6.0 s */
    blocks = t_s * 750.0f;
    if (blocks < 1.0f) { blocks = 1.0f; }
    alpha = 1.0f - flm_expf(-3.0f / blocks);
    q = (int32_t)(alpha * 65535.0f + 0.5f);
    if (q < 16) { q = 16; }
    if (q > 65535) { q = 65535; }
    return (uint32_t)q;
}

void fl_h8_build_ext_tables(int16_t ext_wt[FL_H8_EXT_WT_N][256])
{
    uint32_t wi, n;
    for (wi = 0u; wi < FL_H8_EXT_WT_N; ++wi) {
        uint32_t w = FL_H8_EXT_WT_OFF + wi;
        int32_t pk = 1;
        int32_t tmp[256];
        for (n = 0u; n < 256u; ++n) {
            float ph = (float)n * (1.0f / 256.0f);
            float rad = ph * 6.28318530718f;
            float s1 = flm_sinf(rad);
            float v = 0.0f;
            int32_t q, aq;
            switch (w) {
            case FL_H8W_TX2:    v = (ph < 0.5f) ? s1 : 0.0f; break;
            case FL_H8W_TX3:    v = flm_fabsf(s1); break;
            case FL_H8W_TX4:    v = (ph < 0.5f) ? flm_sinf(2.0f * rad) : 0.0f; break;
            case FL_H8W_TX5:    v = (ph < 0.25f) ? flm_sinf(4.0f * rad) : (ph < 0.5f ? -flm_sinf(4.0f * rad) : 0.0f); break;
            case FL_H8W_TX6:    v = flm_sinf(2.0f * rad) * (ph < 0.5f ? 1.0f : -0.5f); break;
            case FL_H8W_TX7:    v = 0.65f * s1 + 0.35f * flm_sinf(2.0f * rad) + 0.25f * flm_sinf(4.0f * rad); break;
            case FL_H8W_TX8:  { int qi = (int)(ph * 8.0f); v = flm_sinf(((float)qi + 0.5f) * (6.2831853f / 8.0f)); break; }
            case FL_H8W_PARAB:{ float x = ph * 2.0f - 1.0f; v = 1.0f - 2.0f * x * x; break; }
            case FL_H8W_ORG84:  v = 0.65f * s1 + 0.45f * flm_sinf(2.0f * rad); break;
            case FL_H8W_ORG822: v = 0.55f * s1 + 0.35f * flm_sinf(3.0f * rad) + 0.30f * flm_sinf(4.0f * rad); break;
            case FL_H8W_ORGFULL:v = 0.45f * s1 + 0.30f * flm_sinf(2.0f * rad) + 0.22f * flm_sinf(3.0f * rad) + 0.20f * flm_sinf(4.0f * rad) + 0.14f * flm_sinf(6.0f * rad); break;
            case FL_H8W_REED:   v = 0.55f * s1 + 0.32f * flm_sinf(3.0f * rad) + 0.22f * flm_sinf(5.0f * rad) + 0.12f * flm_sinf(7.0f * rad); break;
            case FL_H8W_FLUTE:  v = 0.78f * s1 + 0.22f * flm_sinf(2.0f * rad) + 0.06f * flm_sinf(3.0f * rad); break;
            case FL_H8W_CHIME:  v = 0.62f * s1 + 0.34f * flm_sinf(2.756f * rad) + 0.18f * flm_sinf(5.404f * rad); break;
            case FL_H8W_BELL17: v = 0.60f * s1 + 0.28f * flm_sinf(7.0f * rad) + 0.16f * flm_sinf(14.0f * rad); break;
            case FL_H8W_METCL:  v = 0.48f * s1 + 0.36f * flm_sinf(2.41f * rad) + 0.28f * flm_sinf(3.87f * rad) + 0.20f * flm_sinf(6.13f * rad); break;
            case FL_H8W_SUBOCT: v = 0.62f * s1 + 0.44f * flm_sinf(2.0f * rad) + 0.18f * flm_sinf(3.0f * rad); break;
            case FL_H8W_FIFTH:  v = 0.65f * s1 + 0.48f * flm_sinf(1.5f * rad) + 0.20f * flm_sinf(3.0f * rad); break;
            case FL_H8W_VOW_A:  v = 0.45f * s1 + 0.42f * flm_sinf(3.0f * rad) + 0.35f * flm_sinf(5.0f * rad) + 0.18f * flm_sinf(9.0f * rad); break;
            case FL_H8W_VOW_E:  v = 0.50f * s1 + 0.38f * flm_sinf(2.0f * rad) + 0.32f * flm_sinf(7.0f * rad) + 0.16f * flm_sinf(11.0f * rad); break;
            case FL_H8W_VOW_I:  v = 0.58f * s1 + 0.22f * flm_sinf(2.0f * rad) + 0.34f * flm_sinf(10.0f * rad); break;
            case FL_H8W_VOW_O:  v = 0.62f * s1 + 0.42f * flm_sinf(2.0f * rad) + 0.22f * flm_sinf(4.0f * rad); break;
            case FL_H8W_VOW_U:  v = 0.72f * s1 + 0.32f * flm_sinf(2.0f * rad) + 0.10f * flm_sinf(5.0f * rad); break;
            case FL_H8W_FORM_N: v = 0.40f * s1 + 0.44f * flm_sinf(4.0f * rad) + 0.36f * flm_sinf(6.0f * rad) + 0.20f * flm_sinf(8.0f * rad); break;
            case FL_H8W_FORM_C: v = 0.54f * s1 + 0.32f * flm_sinf(2.0f * rad) + 0.24f * flm_sinf(3.0f * rad) + 0.16f * flm_sinf(5.0f * rad); break;
            case FL_H8W_FORM_B: v = 0.42f * s1 + 0.36f * flm_sinf(2.0f * rad) + 0.30f * flm_sinf(3.0f * rad) + 0.24f * flm_sinf(4.0f * rad) + 0.18f * flm_sinf(5.0f * rad); break;
            case FL_H8W_CHEB2:  v = 0.65f * s1 + 0.35f * (2.0f * s1 * s1 - 1.0f); break;
            case FL_H8W_CHEB3:  v = 0.55f * s1 + 0.45f * (4.0f * s1 * s1 * s1 - 3.0f * s1); break;
            case FL_H8W_CHEB4:  v = 0.50f * s1 + 0.45f * flm_cosf(4.0f * rad); break;
            case FL_H8W_CHEB5:  v = 0.48f * s1 + 0.32f * flm_sinf(3.0f * rad) + 0.32f * flm_sinf(5.0f * rad); break;
            case FL_H8W_SYNCPK: v = flm_sinf(rad * 3.5f) * (1.0f - ph); break;
            case FL_H8W_SAWWRM: { float a = 0.0f; int h; for (h = 1; h <= 8; ++h) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case FL_H8W_SAWFAT: { float a = 0.0f; int h; for (h = 1; h <= 16; ++h) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case FL_H8W_PLS25:  { float a = 0.0f; int h; for (h = 1; h <= 12; ++h) if (h % 4 != 0) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.65f; break; }
            case FL_H8W_PLS12:  { float a = 0.0f; int h; for (h = 1; h <= 14; ++h) if (h % 8 != 0) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case FL_H8W_TRIFLD: v = flm_sinf(2.4f * (ph < 0.5f ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph))); break;
            case FL_H8W_SINFOLD:v = flm_sinf(3.1f * s1); break;
            case FL_H8W_HARD:   v = flm_tanhf(2.8f * s1); break;
            case FL_H8W_RESPK:  v = 0.30f * s1 + 0.48f * flm_sinf(5.0f * rad) + 0.42f * flm_sinf(6.0f * rad) + 0.25f * flm_sinf(7.0f * rad); break;
            case FL_H8W_RESNT:  { float a = 0.0f; int h; for (h = 1; h <= 12; ++h) if (h < 3 || h > 5) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.65f; break; }
            case FL_H8W_BIT4:   v = (float)((int)(s1 * 7.0f)) / 7.0f; break;
            case FL_H8W_STAIR8: v = (float)((int)((1.0f - 2.0f * ph) * 4.0f)) / 4.0f; break;
            case FL_H8W_BELLRG: v = s1 * flm_cosf(3.41f * rad); break;
            case FL_H8W_GONG:   v = 0.45f * s1 + 0.32f * flm_sinf(1.59f * rad) + 0.28f * flm_sinf(2.92f * rad) + 0.22f * flm_sinf(4.15f * rad); break;
            case FL_H8W_PINK:   v = 0.55f * s1 + 0.28f * flm_sinf(3.0f * rad + 0.7f) + 0.22f * flm_sinf(7.0f * rad + 1.9f) + 0.16f * flm_sinf(11.0f * rad + 2.4f); break;
            case FL_H8W_CRISP:  v = 0.35f * s1 + 0.30f * flm_sinf(6.0f * rad + 1.1f) + 0.28f * flm_sinf(9.0f * rad + 0.4f) + 0.24f * flm_sinf(13.0f * rad); break;
            case FL_H8W_WARPS:  v = flm_sinf(rad + 0.65f * flm_sinf(rad)); break;
            case FL_H8W_OCTSAW: { float a = 0.0f; int h; for (h = 1; h <= 8; ++h) a += (flm_sinf((float)h * rad) + 0.6f * flm_sinf((float)(h * 2) * rad)) / (float)h; v = a * 0.42f; break; }
            case FL_H8W_GLASSH: v = 0.50f * s1 + 0.28f * flm_sinf(4.0f * rad) + 0.26f * flm_sinf(8.0f * rad) + 0.22f * flm_sinf(12.0f * rad); break;
            case FL_H8W_HYPR:   v = 0.42f * s1 + 0.30f * flm_sinf(2.0f * rad) + 0.26f * flm_sinf(3.0f * rad) + 0.22f * flm_sinf(5.0f * rad) + 0.16f * flm_sinf(8.0f * rad); break;
            case FL_H8W_ORG_B3: {
                static const float a[6] = {0.50f, 0.45f, 0.40f, 0.12f, 0.08f, 0.26f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_ORG_CHURCH: {
                static const float a[6] = {0.55f, 0.40f, 0.28f, 0.24f, 0.16f, 0.12f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_STR_ENSEM: {
                float a = 0.0f;
                int h;
                for (h = 1; h <= 12; ++h) {
                    a += (1.0f / (float)h) * flm_sinf((float)h * rad + 0.15f * (float)(h & 3));
                }
                v = a * 0.55f;
                break;
            }
            case FL_H8W_STR_CELLO: {
                float a = 0.0f;
                int h;
                for (h = 1; h <= 10; ++h) {
                    float wc = (h == 1 ? 0.65f : (h == 2 ? 0.52f : (h == 3 ? 0.38f : 0.70f / (float)(h * h))));
                    a += wc * flm_sinf((float)h * rad);
                }
                v = a * 0.60f;
                break;
            }
            case FL_H8W_HARP_PLK: {
                float a = 0.0f;
                int h;
                for (h = 1; h <= 10; ++h) {
                    a += flm_sinf((float)h * rad) / ((float)h * flm_sqrtf((float)h));
                }
                v = a * 0.72f;
                break;
            }
            case FL_H8W_CLAV_RICH: {
                float a = 0.0f;
                int h;
                for (h = 1; h <= 12; ++h) {
                    float wk = (h % 3 == 0) ? 0.25f : 1.0f;
                    a += wk * flm_sinf((float)h * rad) / (0.6f + 0.4f * (float)h);
                }
                v = a * 0.42f;
                break;
            }
            case FL_H8W_CLARINET: {
                static const float a[6] = {0.65f, 0.42f, 0.28f, 0.18f, 0.11f, 0.06f};
                static const float r[6] = {1.0f, 3.0f, 5.0f, 7.0f, 9.0f, 11.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_OBOE: {
                static const float a[6] = {0.36f, 0.52f, 0.48f, 0.34f, 0.22f, 0.12f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_BASSOON: {
                static const float a[6] = {0.58f, 0.46f, 0.36f, 0.20f, 0.10f, 0.05f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_SAX_WARM: {
                static const float a[6] = {0.55f, 0.44f, 0.30f, 0.24f, 0.14f, 0.09f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 7.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_HORN_FR: {
                static const float a[5] = {0.68f, 0.38f, 0.22f, 0.12f, 0.06f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_BELL_TINE: {
                static const float a[4] = {0.60f, 0.34f, 0.20f, 0.12f};
                static const float r[4] = {1.0f, 2.756f, 5.404f, 8.933f};
                v = fl_h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case FL_H8W_MARIMBA_W: {
                static const float a[4] = {0.72f, 0.32f, 0.14f, 0.06f};
                static const float r[4] = {1.0f, 4.0f, 9.2f, 2.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case FL_H8W_VIBES: {
                static const float a[4] = {0.66f, 0.28f, 0.18f, 0.10f};
                static const float r[4] = {1.0f, 4.0f, 10.0f, 2.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case FL_H8W_GONG_DEEP: {
                static const float a[5] = {0.48f, 0.34f, 0.26f, 0.20f, 0.14f};
                static const float r[5] = {1.0f, 1.414f, 2.236f, 3.162f, 4.472f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_GAMELAN: {
                static const float a[5] = {0.50f, 0.34f, 0.24f, 0.20f, 0.14f};
                static const float r[5] = {1.0f, 2.015f, 3.04f, 4.52f, 6.08f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_VOX_SOP: {
                static const float a[5] = {0.48f, 0.34f, 0.32f, 0.24f, 0.16f};
                static const float r[5] = {1.0f, 2.0f, 4.0f, 7.0f, 9.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_VOX_ALTO: {
                static const float a[5] = {0.54f, 0.40f, 0.28f, 0.18f, 0.10f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 5.0f, 7.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_VOX_TENOR: {
                static const float a[5] = {0.50f, 0.42f, 0.34f, 0.22f, 0.14f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 6.0f, 8.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_VOX_BASS: {
                static const float a[5] = {0.62f, 0.44f, 0.28f, 0.16f, 0.08f};
                static const float r[5] = {1.0f, 2.0f, 4.0f, 5.0f, 6.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_FOLD_SIN2: v = 0.72f * flm_sinf(2.2f * s1) + 0.28f * s1; break;
            case FL_H8W_FOLD_SIN3: v = 0.65f * flm_sinf(3.6f * s1) + 0.35f * flm_sinf(1.5f * s1); break;
            case FL_H8W_CHEB_ODD: {
                float s3 = 4.0f * s1 * s1 * s1 - 3.0f * s1;
                v = 0.56f * s1 + 0.32f * s3 + 0.18f * flm_sinf(5.0f * rad);
                break;
            }
            case FL_H8W_CHEB_EVEN:
                v = 0.45f * s1 + 0.38f * flm_sinf(2.0f * rad) + 0.24f * flm_sinf(4.0f * rad) + 0.14f * flm_sinf(6.0f * rad);
                break;
            case FL_H8W_NOISE_LP:
                v = 0.62f * s1 + 0.26f * flm_sinf(2.3f * rad + 0.5f) + 0.18f * flm_sinf(3.7f * rad + 1.4f);
                break;
            case FL_H8W_NOISE_BP:
                v = 0.42f * flm_sinf(3.0f * rad + 0.3f) + 0.36f * flm_sinf(5.1f * rad + 1.2f) + 0.28f * flm_sinf(7.3f * rad + 2.1f);
                break;
            case FL_H8W_NOISE_AIR:
                v = 0.32f * s1 + 0.30f * flm_sinf(7.0f * rad + 0.9f) + 0.28f * flm_sinf(11.0f * rad + 1.8f) + 0.24f * flm_sinf(15.0f * rad);
                break;
            case FL_H8W_NOISE_VELV:
                v = 0.38f * s1 + 0.32f * flm_sinf(4.0f * rad + 0.6f) + 0.26f * flm_sinf(9.0f * rad + 2.0f) + 0.20f * flm_sinf(13.0f * rad);
                break;
            case FL_H8W_ASYM_SIN1:
                v = 0.70f * s1 + 0.32f * flm_sinf(2.0f * rad) + 0.14f * flm_cosf(3.0f * rad);
                break;
            case FL_H8W_ASYM_SIN2:
                v = 0.66f * s1 + 0.36f * flm_cosf(2.0f * rad) + 0.16f * flm_sinf(3.0f * rad);
                break;
            case FL_H8W_TYNE_CORE:
                v = 0.78f * s1 + 0.24f * flm_sinf(2.0f * rad) + 0.10f * flm_sinf(7.0f * rad);
                break;
            case FL_H8W_GLASS_PURE:
            default:
                v = 0.58f * s1 + 0.28f * flm_sinf(4.0f * rad) + 0.18f * flm_sinf(8.0f * rad) + 0.10f * flm_sinf(12.0f * rad);
                break;
            }
            q = (int32_t)(v * 32000.0f);
            tmp[n] = q;
            aq = q < 0 ? -q : q;
            if (aq > pk) { pk = aq; }
        }
        for (n = 0u; n < 256u; ++n) {
            ext_wt[wi][n] = (int16_t)((tmp[n] * 31500) / pk);
        }
    }
}
