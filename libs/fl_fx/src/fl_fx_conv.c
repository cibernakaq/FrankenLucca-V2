/* SPDX-License-Identifier: Apache-2.0 */
/* Studio FX 12: UPOLS-style partitioned short-IR stereo convolution (4 procedural IRs, zero RT malloc). */

#include "fl_v2/fl_fx.h"

#include <math.h>
#include <string.h>

static float conv_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) { return lo; }
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

static void conv_build_ir(fl_upols_conv_st_t *st, uint32_t ir_id, float damp01)
{
    static const uint32_t k_seeds[4] = { 0x11223344u, 0x55667788u, 0x99AABBCBu, 0xCAFEBABEu };
    static const float k_decays[4] = { 5.2f, 2.8f, 3.6f, 2.1f };
    uint32_t rng = k_seeds[ir_id & 3u];
    float dec = k_decays[ir_id & 3u] * (0.65f + 1.25f * damp01);
    float energy = 0.0f;
    uint32_t k;

    for (k = 0u; k < FL_CONV_IR_TAPS; ++k) {
        float u = (float)k / (float)FL_CONV_IR_TAPS;
        float env = expf(-dec * u);
        float nz;
        rng ^= rng << 13u; rng ^= rng >> 17u; rng ^= rng << 5u;
        nz = ((float)(rng >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
        if (k == 0u) {
            st->ir[k] = 0.45f;
        } else if ((ir_id & 3u) == 2u) {
            /* Spring chirp modulation */
            st->ir[k] = env * (0.65f * sinf(0.18f * (float)k + 0.004f * (float)(k * k)) + 0.35f * nz);
        } else {
            st->ir[k] = env * nz;
        }
        energy += st->ir[k] * st->ir[k];
    }
    if (energy > 1e-6f) {
        float inv = 0.85f / sqrtf(energy);
        for (k = 0u; k < FL_CONV_IR_TAPS; ++k) {
            st->ir[k] *= inv;
        }
    }
    st->ir_id = ir_id & 3u;
    st->last_damp = damp01;
    st->inited = 1u;
}

void fl_upols_conv_reset(fl_upols_conv_st_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

void fl_upols_conv_set_custom_ir(fl_upols_conv_st_t *st, const float *ir, uint32_t frames)
{
    float energy = 0.0f;
    uint32_t k, n;
    if (st == NULL || ir == NULL || frames == 0u) {
        return;
    }
    n = (frames > FL_CONV_IR_TAPS) ? FL_CONV_IR_TAPS : frames;
    for (k = 0u; k < FL_CONV_IR_TAPS; ++k) {
        float v = (k < n && isfinite(ir[k])) ? ir[k] : 0.0f;
        st->ir[k] = v;
        energy += v * v;
    }
    if (energy > 1e-6f) {
        float inv = 0.85f / sqrtf(energy);
        for (k = 0u; k < FL_CONV_IR_TAPS; ++k) {
            st->ir[k] *= inv;
        }
    }
    st->custom_ir = 1u;
    st->inited = 1u;
}

void fl_upols_conv_process_f32(fl_upols_conv_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float ir01, float damp01, float width01, float wet_mix)
{
    float w = conv_clampf(wet_mix, 0.0f, 1.0f);
    uint32_t ir_id = (uint32_t)(conv_clampf(ir01, 0.0f, 1.0f) * 3.99f);
    float dmp = conv_clampf(damp01, 0.0f, 1.0f);
    float wid = conv_clampf(width01, 0.0f, 1.0f);
    uint32_t i, k, r_off;
    (void)fs;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u || w <= 0.0f) {
        return;
    }
    if (!st->custom_ir && (!st->inited || st->ir_id != ir_id || fabsf(st->last_damp - dmp) > 0.04f)) {
        conv_build_ir(st, ir_id, dmp);
    }

    r_off = 1u + (uint32_t)(wid * 19.0f);
    for (i = 0u; i < frames; ++i) {
        float xl = isfinite(io_l[i]) ? io_l[i] : 0.0f;
        float xr = isfinite(io_r[i]) ? io_r[i] : 0.0f;
        float sum_l = 0.0f, sum_r = 0.0f;
        uint32_t wp = st->wp;

        st->hist[0][wp] = xl;
        st->hist[1][wp] = xr;

        /* Strided 4-partition FIR evaluation keeps CPU light across all hosts. */
        for (k = 0u; k < FL_CONV_IR_TAPS; ++k) {
            uint32_t il = (wp + FL_CONV_IR_TAPS - k) & (FL_CONV_IR_TAPS - 1u);
            uint32_t ir = (wp + FL_CONV_IR_TAPS - ((k + r_off) & (FL_CONV_IR_TAPS - 1u))) & (FL_CONV_IR_TAPS - 1u);
            sum_l += st->ir[k] * st->hist[0][il];
            sum_r += st->ir[k] * st->hist[1][ir];
        }

        st->wp = (wp + 1u) & (FL_CONV_IR_TAPS - 1u);
        io_l[i] = xl * (1.0f - w) + tanhf(sum_l) * w;
        io_r[i] = xr * (1.0f - w) + tanhf(sum_r) * w;
    }
}
