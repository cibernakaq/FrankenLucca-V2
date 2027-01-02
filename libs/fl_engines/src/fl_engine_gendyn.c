/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 gendyn_kernel.h) */
/* #76 GENDYN: Xenakis Dynamic Stochastic Synthesis with 2x HIIR OS & ZDF SVF. */

#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_orig_wdf.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_GD_K_MIN  6u
#define FL_GD_K_MAX  16u
#define FL_GD_DIST_N 6u

enum {
    FL_GD_DIST_UNIFORM = 0,
    FL_GD_DIST_CAUCHY,
    FL_GD_DIST_LOGISTIC,
    FL_GD_DIST_SINUS,
    FL_GD_DIST_ARCSINE,
    FL_GD_DIST_EXPONEN
};

typedef struct fl_gendyn_vst {
    float           dt[FL_GD_K_MAX];
    float           zt[FL_GD_K_MAX];
    float           da_l[FL_GD_K_MAX];
    float           za_l[FL_GD_K_MAX];
    float           da_r[FL_GD_K_MAX];
    float           za_r[FL_GD_K_MAX];
    flm_hiir_2x_t   hiir_l;
    flm_hiir_2x_t   hiir_r;
    fl_tpt_smooth_t sm_tstep;
    fl_tpt_smooth_t sm_astep;
    fl_tpt_smooth_t sm_cut;
    float           seg_pos;
    float           seg_len;
    float           svf_l1, svf_l2, svf_r1, svf_r2;
    float           dc_xl, dc_yl, dc_xr, dc_yr;
    float           vel01;
    uint32_t        rng_l, rng_r;
    uint8_t         seg_idx, inited, last_k, rsv;
} fl_gendyn_vst_t;

static float fl_gd_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static float fl_gd_mirror(float x, float lo, float hi)
{
    float span = hi - lo;
    float d, q, rem;
    int32_t iq;
    if (!(x >= -1e6f && x <= 1e6f) || span <= 1e-6f) {
        return 0.5f * (lo + hi);
    }
    if (x >= lo && x <= hi) {
        return x;
    }
    d = (x - lo) / span;
    q = flm_floorf(d);
    iq = (int32_t)q;
    rem = (d - q) * span;
    return flm_clampf((iq & 1) ? (hi - rem) : (lo + rem), lo, hi);
}

static float fl_gd_hermite_nu(float mu, float y0, float y1, float y2, float y3,
                              float d0, float d1, float d2)
{
    float h0 = d0 > 1e-4f ? d0 : 1e-4f;
    float h1 = d1 > 1e-4f ? d1 : 1e-4f;
    float h2 = d2 > 1e-4f ? d2 : 1e-4f;
    float m1 = h1 * ((y2 - y1) / h1 + (y1 - y0) / h0) * 0.5f;
    float m2 = h1 * ((y3 - y2) / h2 + (y2 - y1) / h1) * 0.5f;
    float u2 = mu * mu;
    float u3 = u2 * mu;
    return (2.0f * u3 - 3.0f * u2 + 1.0f) * y1 + (u3 - 2.0f * u2 + mu) * m1 +
           (-2.0f * u3 + 3.0f * u2) * y2 + (u3 - u2) * m2;
}

static uint32_t fl_gd_hash32(uint32_t x)
{
    x += 0x9E3779B9u;
    x = (x ^ (x >> 16)) * 0x85EBCA6Bu;
    x = (x ^ (x >> 13)) * 0xC2B2AE35u;
    return x ^ (x >> 16);
}

static float fl_gd_rand01(uint32_t *rng)
{
    uint32_t x = *rng ? *rng : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *rng = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f);
}

static float fl_gd_sample_dist(uint32_t *rng, uint32_t dist)
{
    float u = fl_gd_rand01(rng);
    switch (dist) {
    case FL_GD_DIST_CAUCHY:
        return flm_tanhf(0.35f * flm_tanf(FLM_PI * (flm_clampf(u, 0.015f, 0.985f) - 0.5f)));
    case FL_GD_DIST_LOGISTIC: {
        float ul = flm_clampf(u, 0.004f, 0.996f);
        return flm_clampf(flm_logf(ul / (1.0f - ul)) * 0.22f, -1.0f, 1.0f);
    }
    case FL_GD_DIST_SINUS: {
        float u2 = fl_gd_rand01(rng);
        return flm_sin_pi((u + u2 - 1.0f) * (0.5f * FLM_PI));
    }
    case FL_GD_DIST_ARCSINE:
        return flm_sin_turns(u);
    case FL_GD_DIST_EXPONEN: {
        float ue = u > 0.002f ? u : 0.002f;
        float sgn = (*rng & 1u) ? 1.0f : -1.0f;
        return sgn * flm_clampf(-0.28f * flm_logf(ue), 0.0f, 1.0f);
    }
    default:
        return 2.0f * u - 1.0f;
    }
}

static void fl_gd_seed_wave(fl_gendyn_vst_t *vs, uint32_t k_seg, float amp_bar, float astep01, uint32_t dist)
{
    float inv_k = 1.0f / (float)k_seg;
    float seed_amp = 0.72f * amp_bar;
    uint32_t k;
    for (k = 0u; k < FL_GD_K_MAX; ++k) {
        float ph = (float)(k % k_seg) * inv_k;
        float s = (dist == FL_GD_DIST_CAUCHY)   ? (0.68f * flm_sin_turns(ph) + 0.30f * flm_sin_turns(ph * 3.0f))
                : (dist == FL_GD_DIST_ARCSINE)  ? (0.70f * flm_sin_turns(ph) + 0.26f * flm_sin_turns(ph * 2.0f))
                : (dist == FL_GD_DIST_EXPONEN)  ? (0.58f * flm_sin_turns(ph) + 0.28f * flm_sin_turns(ph * 2.0f) + 0.14f * flm_sin_turns(ph * 4.0f))
                : (dist == FL_GD_DIST_LOGISTIC) ? (0.88f * flm_sin_turns(ph) + 0.12f * flm_sin_turns(ph * 2.0f))
                :                                 flm_sin_turns(ph);
        float jit   = fl_gd_sample_dist(&vs->rng_l, dist) * (0.02f + 0.18f * astep01) * amp_bar;
        float jit_r = fl_gd_sample_dist(&vs->rng_r, dist) * (0.02f + 0.18f * astep01) * amp_bar;
        vs->dt[k] = 1.0f;
        vs->zt[k] = 0.0f;
        vs->da_l[k] = fl_gd_mirror(s * seed_amp + jit, -amp_bar, amp_bar);
        vs->da_r[k] = fl_gd_mirror(s * seed_amp + jit_r, -amp_bar, amp_bar);
        vs->za_l[k] = 0.0f;
        vs->za_r[k] = 0.0f;
    }
}

static void fl_gd_fill_params(const fl_engine_render_ctx_t *ctx, int16_t p[8])
{
    uint32_t k_seg = FL_GD_K_MIN + (uint32_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * (float)(FL_GD_K_MAX - FL_GD_K_MIN + 1u));
    uint32_t dist  = (uint32_t)(flm_clampf(ctx->macro[1], 0.0f, 0.999f) * (float)FL_GD_DIST_N);
    p[0] = (int16_t)flm_clampi((int32_t)k_seg, (int32_t)FL_GD_K_MIN, (int32_t)FL_GD_K_MAX);
    p[1] = (int16_t)flm_clampi((int32_t)dist, 0, (int32_t)FL_GD_DIST_N - 1);
    p[2] = (int16_t)(flm_clampf(ctx->macro[2], 0.0f, 1.0f) * 127.0f);
    p[3] = (int16_t)(flm_clampf(ctx->macro[3], 0.0f, 1.0f) * 127.0f);
    p[4] = (int16_t)(flm_clampf(ctx->macro[4], 0.0f, 1.0f) * 127.0f);
    p[5] = (int16_t)(flm_clampf(ctx->macro[5], 0.0f, 1.0f) * 127.0f);
    p[6] = (int16_t)flm_clampi((int32_t)((flm_clampf(ctx->macro[6], 0.0f, 1.0f) + ctx->mod_cutoff * 0.5f) * 127.0f), 0, 127);
    p[7] = (int16_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 127.0f);
}

static void fl_gendyn_note_on_impl(fl_gendyn_vst_t *vs, const int16_t p[8], uint32_t voice_idx,
                                   uint8_t vel, float dt_1x_in, uint32_t seed_mix)
{
    float vel01 = flm_clampf((float)(vel ? vel : 100u) * (1.0f / 127.0f), 0.14f, 1.0f);
    uint32_t k_seg = (uint32_t)flm_clampi(p[0], (int32_t)FL_GD_K_MIN, (int32_t)FL_GD_K_MAX);
    uint32_t dist  = (uint32_t)flm_clampi(p[1], 0, (int32_t)FL_GD_DIST_N - 1);
    float astep01 = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float bar01   = flm_clampf((float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float amp_bar = 0.36f + 0.62f * bar01;
    float dt_1x, T0;

    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        flm_hiir_2x_init(&vs->hiir_l);
        flm_hiir_2x_init(&vs->hiir_r);
        fl_tpt_smooth_snap(&vs->sm_tstep, flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f));
        fl_tpt_smooth_snap(&vs->sm_astep, astep01);
        fl_tpt_smooth_snap(&vs->sm_cut,   flm_clampf((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f));
    }
    vs->rng_l = fl_gd_hash32(seed_mix);
    vs->rng_r = fl_gd_hash32(vs->rng_l ^ 0xA5A55A5Au ^ (voice_idx * 0x165667B1u));
    if (vs->rng_l == 0u) { vs->rng_l = 0x12345678u; }
    if (vs->rng_r == 0u) { vs->rng_r = 0x87654321u; }

    dt_1x = flm_clampf(dt_1x_in, 1e-5f, 0.40f);
    T0 = flm_clampf(1.0f / dt_1x, 4.0f, 3000.0f);
    fl_gd_seed_wave(vs, k_seg, amp_bar, astep01, dist);
    vs->seg_idx = (uint8_t)((voice_idx * 3u) % k_seg);
    vs->seg_pos = 0.0f;
    vs->seg_len = flm_clampf(T0 / (float)k_seg, 0.15f, T0 * 0.5f);
    vs->last_k = (uint8_t)k_seg;
    vs->vel01 = vel01;
}

static void gendyn_v_init(void *state, const void *shared, double sample_rate)
{
    (void)shared;
    (void)sample_rate;
    if (state != NULL) {
        memset(state, 0, sizeof(fl_gendyn_vst_t));
    }
}

static void gendyn_v_note_on(void *state, const void *shared,
                             const fl_engine_render_ctx_t *ctx, uint32_t age)
{
    fl_gendyn_vst_t *vs = (fl_gendyn_vst_t *)state;
    int16_t p[8];
    float fs, dt_1x;
    uint8_t vel;
    (void)shared;
    if (vs == NULL || ctx == NULL) {
        return;
    }
    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    dt_1x = ctx->freq_hz / fs;
    vel = (uint8_t)flm_clampi((int32_t)(ctx->velocity * 127.0f), 1, 127);
    fl_gd_fill_params(ctx, p);
    fl_gendyn_note_on_impl(vs, p, ctx->voice_index, vel, dt_1x, (age * 2654435761u) ^ 0x47454E44u);
}

static void gendyn_v_render(void *state, const void *shared,
                            const fl_engine_render_ctx_t *ctx,
                            float *out_l, float *out_r, uint32_t frames)
{
    fl_gendyn_vst_t *vs = (fl_gendyn_vst_t *)state;
    int16_t p[8];
    float fs, inv_fs, dt_1x, f0_hz, T0;
    uint32_t k_seg, dist, k, i, s, seg_idx;
    float tstep_tgt, astep_tgt, bar01, plock01, cut_tgt, stereo01;
    float amp_bar, dt_span, dt_lo, dt_hi, sum_dt = 0.0f;
    float g_sm, vfs_scale, kt_hz;
    float seg_pos, seg_len, svf_l1, svf_l2, svf_r1, svf_r2;
    float dc_xl, dc_yl, dc_xr, dc_yr;
    (void)shared;

    if (out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    if (vs == NULL || ctx == NULL) {
        return;
    }

    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    inv_fs = 1.0f / fs;
    dt_1x = flm_clampf(ctx->freq_hz * inv_fs, 1e-5f, 0.40f);
    fl_gd_fill_params(ctx, p);
    if (!vs->inited) {
        fl_gendyn_note_on_impl(vs, p, ctx->voice_index,
                               (uint8_t)flm_clampi((int32_t)(ctx->velocity * 127.0f), 1, 127),
                               dt_1x, 0x47454E44u ^ ctx->voice_index);
    }

    k_seg = (uint32_t)flm_clampi(p[0], (int32_t)FL_GD_K_MIN, (int32_t)FL_GD_K_MAX);
    dist  = (uint32_t)flm_clampi(p[1], 0, (int32_t)FL_GD_DIST_N - 1);
    tstep_tgt = flm_clampf((float)p[2] * (1.0f / 127.0f), 0.0f, 1.0f);
    astep_tgt = flm_clampf((float)p[3] * (1.0f / 127.0f), 0.0f, 1.0f);
    bar01     = flm_clampf((float)p[4] * (1.0f / 127.0f), 0.0f, 1.0f);
    plock01   = flm_clampf((float)p[5] * (1.0f / 127.0f), 0.0f, 1.0f);
    cut_tgt   = flm_clampf((float)p[6] * (1.0f / 127.0f), 0.0f, 1.25f);
    stereo01  = flm_clampf((float)p[7] * (1.0f / 127.0f), 0.0f, 1.0f);

    if (vs->last_k != (uint8_t)k_seg) {
        if (vs->seg_idx >= k_seg) { vs->seg_idx %= (uint8_t)k_seg; }
        vs->last_k = (uint8_t)k_seg;
    }

    f0_hz = dt_1x * fs;
    T0 = flm_clampf(1.0f / dt_1x, 4.0f, 3000.0f);
    amp_bar = 0.36f + 0.62f * bar01;
    dt_span = 0.14f + 0.58f * (1.0f - bar01);
    dt_lo = 1.0f - dt_span;
    dt_hi = 1.0f + dt_span;

    for (k = 0u; k < k_seg; ++k) { sum_dt += vs->dt[k]; }
    if (sum_dt < 0.25f * (float)k_seg) { sum_dt = 0.25f * (float)k_seg; }

    g_sm = fl_tpt_smooth_G(80.0f, fs);
    vfs_scale = 0.62f * (0.38f + 0.62f * vs->vel01);
    kt_hz = flm_clampf(f0_hz * 1.35f, 80.0f, 3200.0f);

    seg_pos = vs->seg_pos;
    seg_len = vs->seg_len;
    seg_idx = vs->seg_idx;
    svf_l1 = vs->svf_l1;
    svf_l2 = vs->svf_l2;
    svf_r1 = vs->svf_r1;
    svf_r2 = vs->svf_r2;
    dc_xl = vs->dc_xl;
    dc_yl = vs->dc_yl;
    dc_xr = vs->dc_xr;
    dc_yr = vs->dc_yr;

    if (seg_len < 0.15f) {
        float scale = plock01 * (T0 / sum_dt) + (1.0f - plock01) * (T0 / (float)k_seg);
        seg_len = flm_clampf(vs->dt[seg_idx] * scale, 0.15f, T0 * 1.5f);
    }

    for (i = 0u; i < frames; ++i) {
        float tstep_cur = fl_tpt_smooth_step(&vs->sm_tstep, tstep_tgt, g_sm);
        float astep_cur = fl_tpt_smooth_step(&vs->sm_astep, astep_tgt, g_sm);
        float cut_cur = flm_clampf(fl_tpt_smooth_step(&vs->sm_cut, cut_tgt, g_sm), 0.0f, 1.25f);
        float t_step = (0.30f * tstep_cur * tstep_cur + 0.015f * tstep_cur) * dt_span;
        float a_step = (0.36f * astep_cur * astep_cur + 0.020f * astep_cur) * amp_bar * (0.65f + 0.35f * vs->vel01);
        float zt_bar = (0.04f + 0.42f * tstep_cur) * dt_span;
        float za_bar = (0.05f + 0.44f * astep_cur) * amp_bar;
        float z_damp_t = 0.68f + 0.24f * tstep_cur;
        float z_damp_a = 0.68f + 0.24f * astep_cur;
        float os_l[2], os_r[2];
        float y_l_1x, y_r_1x, dc_l, dc_r, fc, g_svf, k_svf, a1, a2, a3;
        float v3_l, v1_l, v2_l, out_lf, out_rf, l_val, r_val;

        for (s = 0u; s < 2u; ++s) {
            uint32_t guard = 0u;
            uint32_t km1, k0, k1, k2;
            float mu, hl, lin_l, edge_mix;
            seg_pos += 0.5f;
            while (seg_pos >= seg_len && guard < 16u) {
                uint32_t k_upd;
                float scale;
                seg_pos -= seg_len;
                guard++;
                seg_idx = (seg_idx + 1u) % k_seg;
                k_upd = (seg_idx + k_seg - 2u) % k_seg;
                if (tstep_cur > 0.008f) {
                    float zt = fl_gd_mirror(vs->zt[k_upd] * z_damp_t + t_step * fl_gd_sample_dist(&vs->rng_l, dist), -zt_bar, zt_bar);
                    float old_dt = vs->dt[k_upd];
                    float new_dt = fl_gd_mirror(old_dt + zt, dt_lo, dt_hi);
                    vs->zt[k_upd] = zt;
                    vs->dt[k_upd] = new_dt;
                    sum_dt += (new_dt - old_dt);
                    if (sum_dt < 0.25f * (float)k_seg) { sum_dt = 0.25f * (float)k_seg; }
                } else {
                    float old_dt = vs->dt[k_upd];
                    float new_dt = old_dt + 0.20f * (1.0f - old_dt);
                    vs->zt[k_upd] *= 0.80f;
                    vs->dt[k_upd] = new_dt;
                    sum_dt += (new_dt - old_dt);
                }
                if (astep_cur > 0.008f) {
                    float ra_l = fl_gd_sample_dist(&vs->rng_l, dist);
                    float za_l = fl_gd_mirror(vs->za_l[k_upd] * z_damp_a + a_step * ra_l, -za_bar, za_bar);
                    float new_al = fl_gd_mirror(vs->da_l[k_upd] + za_l, -amp_bar, amp_bar);
                    float ra_r = fl_gd_sample_dist(&vs->rng_r, dist);
                    float za_r = fl_gd_mirror(vs->za_r[k_upd] * z_damp_a + a_step * (0.65f * ra_r + 0.35f * ra_l), -za_bar, za_bar);
                    vs->za_l[k_upd] = za_l;
                    vs->da_l[k_upd] = new_al;
                    vs->za_r[k_upd] = za_r;
                    vs->da_r[k_upd] = fl_gd_mirror(vs->da_r[k_upd] + za_r + 0.06f * (new_al - vs->da_r[k_upd]), -amp_bar, amp_bar);
                } else {
                    vs->za_l[k_upd] *= 0.80f;
                    vs->za_r[k_upd] *= 0.80f;
                    vs->da_r[k_upd] += 0.22f * (vs->da_l[k_upd] - vs->da_r[k_upd]);
                }
                scale = plock01 * (T0 / sum_dt) + (1.0f - plock01) * (T0 / (float)k_seg);
                seg_len = flm_clampf(vs->dt[seg_idx] * scale, 0.15f, T0 * 1.5f);
            }
            if (seg_pos >= seg_len) { seg_pos = seg_len * 0.999f; }

            km1 = (seg_idx + k_seg - 1u) % k_seg;
            k0 = seg_idx;
            k1 = (seg_idx + 1u) % k_seg;
            k2 = (seg_idx + 2u) % k_seg;
            mu = flm_clampf(seg_pos / seg_len, 0.0f, 1.0f);
            hl = fl_gd_hermite_nu(mu, vs->da_l[km1], vs->da_l[k0], vs->da_l[k1], vs->da_l[k2],
                                  vs->dt[km1], vs->dt[k0], vs->dt[k1]);
            lin_l = vs->da_l[k0] + mu * (vs->da_l[k1] - vs->da_l[k0]);
            edge_mix = flm_clampf((0.10f - dt_1x) * 8.0f, 0.0f, 0.45f) * flm_clampf(cut_cur, 0.0f, 1.0f) * astep_cur;
            os_l[s] = hl + edge_mix * (lin_l - hl);
            if (stereo01 > 0.002f) {
                float hr = fl_gd_hermite_nu(mu, vs->da_r[km1], vs->da_r[k0], vs->da_r[k1], vs->da_r[k2],
                                            vs->dt[km1], vs->dt[k0], vs->dt[k1]);
                float lin_r = vs->da_r[k0] + mu * (vs->da_r[k1] - vs->da_r[k0]);
                os_r[s] = os_l[s] + stereo01 * ((hr + edge_mix * (lin_r - hr)) - os_l[s]);
            } else {
                os_r[s] = os_l[s];
            }
        }

        y_l_1x = flm_hiir_2x_down(&vs->hiir_l, os_l[0], os_l[1]);
        y_r_1x = (stereo01 > 0.002f) ? flm_hiir_2x_down(&vs->hiir_r, os_r[0], os_r[1]) : y_l_1x;
        dc_l = y_l_1x - dc_xl + 0.9965f * dc_yl; dc_xl = y_l_1x; dc_yl = dc_l;
        dc_r = y_r_1x - dc_xr + 0.9965f * dc_yr; dc_xr = y_r_1x; dc_yr = dc_r;

        fc = flm_clampf((100.0f + 0.55f * kt_hz) * flm_exp2f(cut_cur * 6.4f), 45.0f, fs * 0.42f);
        g_svf = flm_tanf(FLM_PI * fc * inv_fs);
        k_svf = 1.42f - 0.62f * flm_clampf(cut_cur, 0.0f, 1.0f);
        a1 = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
        a2 = g_svf * a1;
        a3 = g_svf * a2;

        v3_l = dc_l - svf_l2;
        v1_l = a1 * svf_l1 + a2 * v3_l;
        v2_l = svf_l2 + a2 * svf_l1 + a3 * v3_l;
        svf_l1 = flm_clampf(2.0f * v1_l - svf_l1, -6.0f, 6.0f);
        svf_l2 = flm_clampf(2.0f * v2_l - svf_l2, -6.0f, 6.0f);
        out_lf = flm_tanhf(v2_l * 1.25f) * 0.96f;
        if (stereo01 > 0.002f) {
            float v3_r = dc_r - svf_r2;
            float v1_r = a1 * svf_r1 + a2 * v3_r;
            float v2_r = svf_r2 + a2 * svf_r1 + a3 * v3_r;
            svf_r1 = flm_clampf(2.0f * v1_r - svf_r1, -6.0f, 6.0f);
            svf_r2 = flm_clampf(2.0f * v2_r - svf_r2, -6.0f, 6.0f);
            out_rf = flm_tanhf(v2_r * 1.25f) * 0.96f;
        } else {
            svf_r1 = svf_l1;
            svf_r2 = svf_l2;
            out_rf = out_lf;
        }

        l_val = flm_clampf(out_lf * vfs_scale * 1.28f, -1.0f, 1.0f);
        r_val = flm_clampf(out_rf * vfs_scale * 1.28f, -1.0f, 1.0f);
        out_l[i] = isfinite(l_val) ? l_val : 0.0f;
        out_r[i] = isfinite(r_val) ? r_val : 0.0f;
    }

    vs->seg_pos = (seg_pos >= 0.0f && seg_pos <= 4500.0f) ? flm_flush(seg_pos) : 0.0f;
    vs->seg_len = flm_clampf(seg_len, 0.15f, 4500.0f);
    vs->seg_idx = (uint8_t)seg_idx;
    vs->svf_l1 = fl_gd_flushf(svf_l1);
    vs->svf_l2 = fl_gd_flushf(svf_l2);
    vs->svf_r1 = fl_gd_flushf(svf_r1);
    vs->svf_r2 = fl_gd_flushf(svf_r2);
    vs->dc_xl = fl_gd_flushf(dc_xl);
    vs->dc_yl = fl_gd_flushf(dc_yl);
    vs->dc_xr = fl_gd_flushf(dc_xr);
    vs->dc_yr = fl_gd_flushf(dc_yr);
}

const fl_engine_vtable_t fl_vtable_gendyn = {
    FL_ENGINE_ABI_VERSION,
    "fl.gendyn",
    "GENDYN",
    0u,
    sizeof(fl_gendyn_vst_t),
    NULL,
    gendyn_v_init,
    gendyn_v_note_on,
    gendyn_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_gendyn_vtable(void)
{
    return &fl_vtable_gendyn;
}
