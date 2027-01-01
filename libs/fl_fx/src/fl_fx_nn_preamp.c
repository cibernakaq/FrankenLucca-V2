/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 RtNeuralInsert.cpp by sole author cibernakaq) */
/* Pure C11 + fl_simd.h 1->8->1 gated GRU + tanh MLP analog preamp
 * (Tube triode & Tape magnetic hysteresis). Zero globals, zero heap. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_simd.h"

#include <math.h>
#include <stddef.h>

typedef struct fl_nn_weights {
    FL_ALIGN16 float w_in[8];
    FL_ALIGN16 float b_in[8];
    FL_ALIGN16 float wz[8];
    FL_ALIGN16 float uz[8];
    FL_ALIGN16 float bz[8];
    FL_ALIGN16 float wr[8];
    FL_ALIGN16 float ur[8];
    FL_ALIGN16 float br[8];
    FL_ALIGN16 float wh[8];
    FL_ALIGN16 float uh[8];
    FL_ALIGN16 float bh[8];
    FL_ALIGN16 float w_out[8];
    float b_out;
    float dry_mix;
    float out_gain;
    float asym;
} fl_nn_weights_t;

static const fl_nn_weights_t k_nn_tube = {
    { 1.45f, -1.20f, 0.95f,  1.80f, -0.75f, 2.10f, -1.65f, 0.60f },
    { 0.14f, -0.08f, 0.05f,  0.22f, -0.16f, 0.10f, -0.06f, 0.04f },
    { 0.35f,  0.40f, 0.25f,  0.50f,  0.30f, 0.45f,  0.28f, 0.32f },
    { 0.55f,  0.48f, 0.62f,  0.42f,  0.58f, 0.50f,  0.65f, 0.52f },
    {-0.60f, -0.50f, -0.45f, -0.70f, -0.55f, -0.40f, -0.65f, -0.50f},
    { 0.40f, -0.35f, 0.50f,  0.30f, -0.45f, 0.55f, -0.30f, 0.38f },
    { 0.45f,  0.50f, 0.40f,  0.55f,  0.48f, 0.42f,  0.52f, 0.46f },
    { 0.10f,  0.05f, 0.12f,  0.08f,  0.06f, 0.14f,  0.04f, 0.09f },
    { 0.92f, -0.84f, 0.78f,  1.05f, -0.70f, 1.12f, -0.88f, 0.66f },
    { 0.32f,  0.28f, 0.36f,  0.24f,  0.30f, 0.26f,  0.34f, 0.29f },
    { 0.06f, -0.04f, 0.03f,  0.08f, -0.05f, 0.04f, -0.03f, 0.02f },
    { 0.32f, -0.26f, 0.22f,  0.38f, -0.18f, 0.34f, -0.28f, 0.16f },
    -0.02f, 0.22f, 0.88f, 0.16f
};

static const fl_nn_weights_t k_nn_tape = {
    { 1.15f, -1.10f, 1.35f, -1.25f, 0.85f, -0.80f, 1.60f, -1.55f },
    { 0.02f, -0.02f, 0.03f, -0.03f, 0.01f, -0.01f, 0.04f, -0.04f },
    { 0.42f,  0.44f, 0.38f,  0.40f, 0.50f,  0.48f, 0.34f,  0.36f },
    { 0.72f,  0.70f, 0.68f,  0.66f, 0.78f,  0.76f, 0.62f,  0.64f },
    {-0.35f, -0.35f, -0.45f, -0.45f, -0.25f, -0.25f, -0.55f, -0.55f},
    { 0.30f, -0.30f, 0.40f, -0.40f, 0.25f, -0.25f, 0.45f, -0.45f },
    { 0.60f,  0.60f, 0.55f,  0.55f, 0.65f,  0.65f, 0.50f,  0.50f },
    { 0.18f,  0.18f, 0.14f,  0.14f, 0.20f,  0.20f, 0.12f,  0.12f },
    { 0.86f, -0.85f, 0.94f, -0.92f, 0.72f, -0.70f, 1.02f, -1.00f },
    { 0.44f,  0.44f, 0.38f,  0.38f, 0.52f,  0.52f, 0.32f,  0.32f },
    { 0.01f, -0.01f, 0.01f, -0.01f, 0.00f,  0.00f, 0.02f, -0.02f },
    { 0.28f, -0.27f, 0.31f, -0.30f, 0.22f, -0.21f, 0.26f, -0.25f },
    0.00f, 0.18f, 0.94f, 0.05f
};

static float fl_nn_fast_tanh(float x)
{
    float x2;
    if (x > 3.0f) { return 1.0f; }
    if (x < -3.0f) { return -1.0f; }
    x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static float fl_nn_fast_sig(float x)
{
    return 0.5f + 0.5f * fl_nn_fast_tanh(0.5f * x);
}

static void fl_nn_proc_ch(const fl_nn_weights_t *w, float *h, float *buf,
                          uint32_t frames, float pre_gain, float bias_off, float wet_mix)
{
    float dry = 1.0f - wet_mix;
    uint32_t n, k;
    for (n = 0u; n < frames; ++n) {
        float raw = isfinite(buf[n]) ? buf[n] : 0.0f;
        float xs = flm_clampf(raw * pre_gain + bias_off, -6.0f, 6.0f);
        float sum = w->b_out;
        float wet;
        for (k = 0u; k < 8u; ++k) {
            float u = fl_nn_fast_tanh(w->w_in[k] * xs + w->b_in[k]);
            float z = fl_nn_fast_sig(w->wz[k] * u + w->uz[k] * h[k] + w->bz[k]);
            float r = fl_nn_fast_sig(w->wr[k] * u + w->ur[k] * h[k] + w->br[k]);
            float cand = fl_nn_fast_tanh(w->wh[k] * u + w->uh[k] * (r * h[k]) + w->bh[k]);
            float hk = (1.0f - z) * h[k] + z * cand;
            h[k] = (isfinite(hk) && fabsf(hk) >= 1e-18f) ? hk : 0.0f;
            sum += w->w_out[k] * h[k];
        }
        wet = flm_clampf(fl_nn_fast_tanh(sum) * w->out_gain + raw * w->dry_mix, -1.5f, 1.5f);
        buf[n] = dry * raw + wet_mix * wet;
    }
}

void fl_nn_preamp_process_f32(fl_nn_preamp_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float model01, float drive01, float bias01, float wet_mix)
{
    const fl_nn_weights_t *w = (model01 >= 0.5f) ? &k_nn_tape : &k_nn_tube;
    float pre_gain = 0.75f + drive01 * 3.25f;
    float bias_off = (bias01 - 0.5f) * 0.55f + w->asym * drive01;
    (void)fs;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    fl_nn_proc_ch(w, st->h[0], io_l, frames, pre_gain, bias_off, wet_mix);
    fl_nn_proc_ch(w, st->h[1], io_r, frames, pre_gain, bias_off, wet_mix);
}
