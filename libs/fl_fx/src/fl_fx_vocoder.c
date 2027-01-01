/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room 24-band ZDF TPT channel vocoder (Dudley 1939 / Zavalishin 2018).
 * Zero mutable globals, zero heap, FS-invariant. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_VOC_PI 3.14159265358979323846f

static uint32_t fl_voc_rng(uint32_t *s)
{
    uint32_t x = *s;
    if (x == 0u) { x = 0x3C6EF372u; }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static float fl_voc_svf_bp(float x, float g, float k, float *s1, float *s2)
{
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float v3 = x - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = 2.0f * v1 - (*s1);
    *s2 = 2.0f * v2 - (*s2);
    if (!isfinite(*s1) || fabsf(*s1) < 1e-20f) { *s1 = 0.0f; }
    if (!isfinite(*s2) || fabsf(*s2) < 1e-20f) { *s2 = 0.0f; }
    return v1;
}

void fl_vocoder_process_ext_f32(fl_vocoder_st_t *st, float *car_l, float *car_r,
                                const float *mod_mono, uint32_t frames, float fs,
                                float shift01, float rel01, float bright01, float wet_mix)
{
    float g_tab[FL_VOC_BANDS];
    float k_q = 0.18f; /* ~Q=5.5 crisp formant separation */
    float atk_a = 1.0f - expf(-1.0f / (fs * 0.004f));
    float rel_a = 1.0f - expf(-1.0f / (fs * (0.012f + rel01 * 0.220f)));
    int shift_bins = (int)floorf((shift01 - 0.5f) * 10.0f + 0.5f);
    float tilt_exp = (bright01 - 0.5f) * 1.4f;
    float dry = 1.0f - wet_mix;
    uint32_t i, b;

    if (st == NULL || car_l == NULL || car_r == NULL || frames == 0u) { return; }
    if (!st->inited) {
        st->rng = 0x1F83D9ABu;
        st->inited = 1u;
    }

    for (b = 0u; b < FL_VOC_BANDS; ++b) {
        float u = (float)b / (float)(FL_VOC_BANDS - 1u);
        float fc = 100.0f * powf(75.0f, u); /* 100 Hz .. 7500 Hz log-spaced */
        fc = flm_clampf(fc, 60.0f, 0.44f * fs);
        g_tab[b] = tanf(FL_VOC_PI * fc / fs);
    }

    for (i = 0u; i < frames; ++i) {
        float cl = car_l[i], cr = car_r[i];
        float m_sig;
        float sum_l = 0.0f, sum_r = 0.0f;

        if (mod_mono != NULL) {
            m_sig = flm_clampf(mod_mono[i], -2.0f, 2.0f);
        } else {
            /* Clean internal vowel-formant pulse/noise proxy when no external sidechain is patched. */
            float abs_in = 0.5f * (fabsf(cl) + fabsf(cr));
            float noise = ((float)(fl_voc_rng(&st->rng) >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
            float pulse;
            st->in_env += ((abs_in > st->in_env) ? atk_a : rel_a) * (abs_in - st->in_env);
            st->proxy_ph += 110.0f / fs;
            if (st->proxy_ph >= 1.0f) { st->proxy_ph -= 1.0f; }
            pulse = (st->proxy_ph < 0.25f) ? 1.0f : -0.33f;
            m_sig = (pulse * 0.65f + noise * 0.35f) * (st->in_env * 2.5f);
        }

        for (b = 0u; b < FL_VOC_BANDS; ++b) {
            float g = g_tab[b];
            float mb = fl_voc_svf_bp(m_sig, g, k_q, &st->mod_s1[b], &st->mod_s2[b]);
            float am = fabsf(mb);
            float e_prev = st->env[b];
            int src_b = (int)b + shift_bins;
            float band_gain;
            float tilt;

            st->env[b] = e_prev + ((am > e_prev) ? atk_a : rel_a) * (am - e_prev);
            if (src_b < 0) { src_b = 0; }
            if (src_b >= (int)FL_VOC_BANDS) { src_b = (int)FL_VOC_BANDS - 1; }
            tilt = powf(0.25f + (float)b / (float)(FL_VOC_BANDS - 1u), tilt_exp);
            band_gain = flm_clampf(st->env[src_b] * 5.2f * tilt, 0.0f, 3.0f);

            sum_l += fl_voc_svf_bp(cl, g, k_q, &st->car_s1[0][b], &st->car_s2[0][b]) * band_gain;
            sum_r += fl_voc_svf_bp(cr, g, k_q, &st->car_s1[1][b], &st->car_s2[1][b]) * band_gain;
        }

        sum_l = tanhf(sum_l * 0.65f);
        sum_r = tanhf(sum_r * 0.65f);
        car_l[i] = dry * cl + wet_mix * flm_clampf(sum_l, -2.0f, 2.0f);
        car_r[i] = dry * cr + wet_mix * flm_clampf(sum_r, -2.0f, 2.0f);
    }
}
