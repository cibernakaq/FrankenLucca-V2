/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fx/dyneq_kernel.h) */
/* #61 DYNEQ: Zero-latency 8-band SIMD dynamic EQ (float32, zero globals). */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <string.h>

static const float k_dyneq_band_mul[FL_DYNEQ_BANDS] = {
    0.350f, 0.473f, 0.638f, 0.862f, 1.164f, 1.572f, 2.122f, 2.850f
};

void fl_dyneq_reset(fl_dyneq_st_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

static void fl_dyneq_update_sc_coefs(fl_dyneq_st_t *st, int32_t b_freq, int32_t c_shrp, float fs)
{
    float freq01 = (float)flm_clampi(b_freq, 0, 127) * (1.0f / 127.0f);
    float shrp01 = (float)flm_clampi(c_shrp, 0, 127) * (1.0f / 127.0f);
    float fc = 250.0f * flm_exp2f(freq01 * 4.5849625f);
    float q = 2.5f + 6.5f * shrp01;
    float inv_fs = 1.0f / fs;
    uint32_t k;

    for (k = 0u; k < FL_DYNEQ_BANDS; ++k) {
        float fk = fc * k_dyneq_band_mul[k];
        float w0, alpha, inv_a0;
        if (fk < 80.0f) { fk = 80.0f; }
        if (fk > fs * 0.42f) { fk = fs * 0.42f; }
        w0 = FLM_TAU * fk * inv_fs;
        alpha = flm_sinf(w0) / (2.0f * q);
        inv_a0 = 1.0f / (1.0f + alpha);
        st->bp_b0[k] = alpha * inv_a0;
        st->bp_a1[k] = -2.0f * flm_cosf(w0) * inv_a0;
        st->bp_a2[k] = (1.0f - alpha) * inv_a0;
    }
    st->last_freq = b_freq;
    st->last_shrp = c_shrp;
}

static uint32_t fl_dyneq_analyze_and_update(fl_dyneq_st_t *st, const float *blk_pk,
                                            uint32_t n, float fs,
                                            int32_t a_dpth, int32_t b_freq, int32_t c_shrp)
{
    float inv_fs = 1.0f / fs;
    float depth01 = (float)flm_clampi(a_dpth, 0, 127) * (1.0f / 127.0f);
    float dt_blk = (float)(n ? n : 1u) * inv_fs;
    float atk_k = 1.0f - flm_exp2f(-dt_blk * 1.4426950f / 0.006f);
    float rel_k = 1.0f - flm_exp2f(-dt_blk * 1.4426950f / 0.065f);
    float env_sum = 0.0f;
    float e_ref, thresh_db = 2.5f, knee_db = 6.0f, half_w = 3.0f;
    float slope = depth01 * 0.85f;
    float max_cut = -12.0f * depth01;
    float freq01 = (float)flm_clampi(b_freq, 0, 127) * (1.0f / 127.0f);
    float shrp01 = (float)flm_clampi(c_shrp, 0, 127) * (1.0f / 127.0f);
    float fc = 250.0f * flm_exp2f(freq01 * 4.5849625f);
    float q = 2.5f + 6.5f * shrp01;
    uint32_t k, active_mask = 0u;

    for (k = 0u; k < FL_DYNEQ_BANDS; ++k) {
        float c = (blk_pk[k] > st->env[k]) ? atk_k : rel_k;
        st->env[k] += c * (blk_pk[k] - st->env[k]);
        env_sum += st->env[k];
    }
    e_ref = env_sum * (1.0f / (float)FL_DYNEQ_BANDS) + 1e-6f;

    for (k = 0u; k < FL_DYNEQ_BANDS; ++k) {
        float gr_t = 0.0f;
        if (depth01 > 0.001f) {
            float ratio = (st->env[k] + 1e-6f) / e_ref;
            float ex_db = 6.0205999f * flm_log2f(ratio);
            if (ex_db >= thresh_db + half_w) {
                gr_t = -slope * (ex_db - thresh_db);
            } else if (ex_db > thresh_db - half_w) {
                float u = ex_db - thresh_db + half_w;
                gr_t = -slope * (u * u) / (2.0f * knee_db);
            }
            if (gr_t < max_cut) { gr_t = max_cut; }
            if (gr_t > 0.0f) { gr_t = 0.0f; }
        }
        st->gain_db[k] += (gr_t - st->gain_db[k]) * 0.25f;

        if (st->gain_db[k] > -0.04f) {
            st->eq_b0[k] = 1.0f;
            st->eq_b1[k] = 0.0f;
            st->eq_b2[k] = 0.0f;
            st->eq_a1[k] = 0.0f;
            st->eq_a2[k] = 0.0f;
        } else {
            float fk = fc * k_dyneq_band_mul[k];
            float w0, cs, alpha, A, inv_a0;
            if (fk < 80.0f) { fk = 80.0f; }
            if (fk > fs * 0.42f) { fk = fs * 0.42f; }
            w0 = FLM_TAU * fk * inv_fs;
            cs = flm_cosf(w0);
            alpha = flm_sinf(w0) / (2.0f * q);
            A = flm_exp2f(st->gain_db[k] * (1.0f / 12.0411998f));
            inv_a0 = 1.0f / (1.0f + alpha / A);
            st->eq_b0[k] = (1.0f + alpha * A) * inv_a0;
            st->eq_b1[k] = (-2.0f * cs) * inv_a0;
            st->eq_b2[k] = (1.0f - alpha * A) * inv_a0;
            st->eq_a1[k] = (-2.0f * cs) * inv_a0;
            st->eq_a2[k] = (1.0f - alpha / A) * inv_a0;
            active_mask |= (1u << k);
        }
    }
    return active_mask;
}

static void fl_dyneq_sc_step(fl_dyneq_st_t *st, float xf, float blk_pk[FL_DYNEQ_BANDS])
{
    fl_f32x4_t vx = fl_vsplat4(xf);
    fl_f32x4_t vzero = fl_vsplat4(0.0f);
    uint32_t g;
    for (g = 0u; g < 2u; ++g) {
        uint32_t off = g * 4u;
        fl_f32x4_t b0 = fl_vloadu4(&st->bp_b0[off]);
        fl_f32x4_t a1 = fl_vloadu4(&st->bp_a1[off]);
        fl_f32x4_t a2 = fl_vloadu4(&st->bp_a2[off]);
        fl_f32x4_t z1 = fl_vloadu4(&st->bp_z1[off]);
        fl_f32x4_t z2 = fl_vloadu4(&st->bp_z2[off]);
        fl_f32x4_t b0x = fl_vmul4(b0, vx);
        fl_f32x4_t y = fl_vadd4(b0x, z1);
        fl_f32x4_t neg_y = fl_vsub4(vzero, y);
        fl_f32x4_t pk;
        z1 = fl_vfma4(a1, neg_y, z2);
        z2 = fl_vfma4(a2, neg_y, fl_vsub4(vzero, b0x));
        fl_vstoreu4(&st->bp_z1[off], z1);
        fl_vstoreu4(&st->bp_z2[off], z2);
        pk = fl_vmax4(fl_vloadu4(&blk_pk[off]), fl_vabs4(y));
        fl_vstoreu4(&blk_pk[off], pk);
    }
}

void fl_dyneq_process_f32(fl_dyneq_st_t *st, float *buf, uint32_t n, float fs,
                          int32_t a_dpth, int32_t b_freq, int32_t c_shrp, float wet_mix)
{
    FL_ALIGN16 float blk_pk[FL_DYNEQ_BANDS];
    uint32_t active_mask, i, k;
    float w, d;

    if (st == NULL || buf == NULL || n == 0u) {
        return;
    }
    if (fs < 8000.0f) {
        fs = 48000.0f;
    }
    if (!st->inited || st->last_freq != b_freq || st->last_shrp != c_shrp) {
        fl_dyneq_update_sc_coefs(st, b_freq, c_shrp, fs);
        if (!st->inited) {
            for (k = 0u; k < FL_DYNEQ_BANDS; ++k) {
                st->eq_b0[k] = 1.0f;
                st->eq_b1[k] = 0.0f;
                st->eq_b2[k] = 0.0f;
                st->eq_a1[k] = 0.0f;
                st->eq_a2[k] = 0.0f;
            }
            st->inited = 1u;
        }
    }

    fl_vstoreu4(&blk_pk[0], fl_vsplat4(0.0f));
    fl_vstoreu4(&blk_pk[4], fl_vsplat4(0.0f));
    for (i = 0u; i < n; ++i) {
        fl_dyneq_sc_step(st, buf[i], blk_pk);
    }
    active_mask = fl_dyneq_analyze_and_update(st, blk_pk, n, fs, a_dpth, b_freq, c_shrp);
    w = flm_clampf(wet_mix, 0.0f, 1.0f);
    d = 1.0f - w;

    for (i = 0u; i < n; ++i) {
        float x = buf[i];
        float v = x;
        if (active_mask != 0u) {
            for (k = 0u; k < FL_DYNEQ_BANDS; ++k) {
                float y;
                if ((active_mask & (1u << k)) == 0u) {
                    continue;
                }
                y = st->eq_b0[k] * v + st->eq_z1[k];
                st->eq_z1[k] = st->eq_b1[k] * v - st->eq_a1[k] * y + st->eq_z2[k];
                st->eq_z2[k] = st->eq_b2[k] * v - st->eq_a2[k] * y;
                v = y;
            }
        }
        buf[i] = d * x + w * flm_clampf(v, -4.0f, 4.0f);
    }

    for (k = 0u; k < FL_DYNEQ_BANDS; ++k) {
        st->bp_z1[k] = flm_flush(st->bp_z1[k]);
        st->bp_z2[k] = flm_flush(st->bp_z2[k]);
        st->eq_z1[k] = flm_flush(st->eq_z1[k]);
        st->eq_z2[k] = flm_flush(st->eq_z2[k]);
        st->env[k]   = flm_flush(st->env[k]);
    }
}

void fl_dyneq_get_telemetry(const fl_dyneq_st_t *st, float out_gr_db[FL_DYNEQ_BANDS],
                            uint8_t *act_mask)
{
    uint8_t mask = 0u;
    uint32_t k;
    if (st == NULL) {
        if (act_mask != NULL) { *act_mask = 0u; }
        return;
    }
    for (k = 0u; k < FL_DYNEQ_BANDS; ++k) {
        float g = st->gain_db[k];
        if (g > 0.0f) { g = 0.0f; }
        if (g < -12.0f) { g = -12.0f; }
        if (out_gr_db != NULL) { out_gr_db[k] = g; }
        if (g <= -0.10f) { mask |= (uint8_t)(1u << k); }
    }
    if (act_mask != NULL) { *act_mask = mask; }
}
