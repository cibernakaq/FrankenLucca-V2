/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 rave_ai_kernel.h) */
/* #84 RAVE-AI: neural latent-space timbre synthesizer (8-D MLP + 16H phasors + 4-band SVF). */

#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_RAVE_MODELS      12u
#define FL_RAVE_LATENT_DIM  8u
#define FL_RAVE_MLP_IN      10u
#define FL_RAVE_MLP_HID     12u
#define FL_RAVE_HARMONICS   16u
#define FL_RAVE_NOISE_BANDS 4u

enum {
    FL_RAVE_CHITIN = 10u
};

static const float FL_RAVE_MODEL_Z[FL_RAVE_MODELS][FL_RAVE_LATENT_DIM] = {
    {  0.65f,  0.85f,  0.45f, -0.30f,  0.55f,  0.40f, -0.45f,  0.35f },
    {  0.25f, -0.80f,  0.70f, -0.40f,  0.65f, -0.55f,  0.15f, -0.15f },
    {  0.90f,  0.20f, -0.25f,  1.25f, -0.55f,  0.75f,  0.60f,  0.80f },
    { -0.55f, -0.35f, -0.85f,  0.85f,  1.05f, -0.70f,  1.25f, -0.60f },
    {  0.80f,  1.05f, -0.15f, -0.60f, -0.80f,  0.15f,  0.30f,  0.50f },
    {  0.10f,  0.40f, -0.35f, -0.20f,  0.25f, -0.95f,  0.85f,  0.15f },
    {  0.75f,  0.95f,  0.35f, -0.45f,  0.20f,  0.55f,  0.45f, -0.25f },
    { -0.10f,  0.15f,  1.20f,  0.10f,  0.50f,  0.25f, -0.70f,  1.10f },
    { -0.90f, -0.45f, -0.95f,  0.55f,  0.65f,  0.75f, -0.70f,  1.35f },
    {  1.15f, -0.55f,  0.45f,  1.45f,  1.10f, -1.05f,  1.05f, -0.75f },
    {  0.95f, -0.90f,  0.65f,  0.95f,  1.35f,  1.15f,  1.45f, -0.95f },
    { -0.45f, -0.75f,  1.35f,  0.65f,  0.75f, -0.85f, -0.35f,  1.15f }
};

static const float FL_RAVE_V2_H_BIAS[4][FL_RAVE_HARMONICS] = {
    {  0.85f,  0.45f, -0.15f, -0.55f, -0.85f, -1.05f, -1.20f, -1.30f, -1.35f, -1.40f, -1.45f, -1.50f, -1.55f, -1.60f, -1.65f, -1.70f },
    { -0.10f, -0.45f,  0.55f, -0.35f,  0.70f, -0.25f,  0.85f, -0.20f,  0.90f,  0.10f,  0.85f,  0.15f,  0.75f,  0.20f,  0.65f,  0.15f },
    { -0.25f, -0.55f,  0.20f,  0.45f, -0.40f,  0.65f,  0.75f, -0.35f,  0.80f,  0.85f, -0.30f,  0.75f,  0.70f, -0.25f,  0.60f,  0.55f },
    {  0.60f,  0.25f,  0.75f, -0.20f,  0.55f, -0.45f,  0.30f, -0.60f, -0.40f, -0.75f, -0.65f, -0.85f, -0.90f, -1.00f, -1.05f, -1.10f }
};

static const float FL_RAVE_V2_N_BIAS[4][FL_RAVE_NOISE_BANDS] = {
    {  0.95f,  0.25f, -0.65f, -0.95f },
    { -0.35f,  0.35f,  0.90f,  0.80f },
    { -0.50f,  0.15f,  0.95f,  1.15f },
    {  0.75f,  0.85f,  0.15f,  0.25f }
};

static const float FL_RAVE_W1[FL_RAVE_MLP_HID][FL_RAVE_MLP_IN] = {
    {  0.75f,  0.20f, -0.15f,  0.10f,  0.00f,  0.05f,  0.25f, -0.20f, -0.25f,  0.35f },
    { -0.20f,  0.88f,  0.10f, -0.10f,  0.00f,  0.15f,  0.10f,  0.00f, -0.10f,  0.20f },
    {  0.15f, -0.82f,  0.20f,  0.15f,  0.05f, -0.10f,  0.10f,  0.10f,  0.00f,  0.15f },
    {  0.10f,  0.05f,  0.92f, -0.10f,  0.15f,  0.20f, -0.15f,  0.25f, -0.15f,  0.10f },
    {  0.45f, -0.10f,  0.35f,  0.72f, -0.10f,  0.30f,  0.20f,  0.15f, -0.20f,  0.30f },
    { -0.40f,  0.10f, -0.35f,  0.15f,  0.10f, -0.25f, -0.10f,  0.78f,  0.15f, -0.10f },
    {  0.05f,  0.15f,  0.10f, -0.15f,  0.10f,  0.90f,  0.20f,  0.00f,  0.05f,  0.15f },
    { -0.25f,  0.00f, -0.20f,  0.25f,  0.88f, -0.15f,  0.45f, -0.20f, -0.05f,  0.35f },
    {  0.35f, -0.10f,  0.40f,  0.15f,  0.85f,  0.15f,  0.20f,  0.30f,  0.10f,  0.30f },
    {  0.20f,  0.15f,  0.05f,  0.85f, -0.10f,  0.20f,  0.30f,  0.45f,  0.05f,  0.15f },
    {  0.55f,  0.45f, -0.25f, -0.20f, -0.10f,  0.10f,  0.65f, -0.10f, -0.20f,  0.45f },
    { -0.15f,  0.20f,  0.65f,  0.30f,  0.15f, -0.35f, -0.40f,  0.65f, -0.10f,  0.10f }
};

static const float FL_RAVE_B1[FL_RAVE_MLP_HID] = {
    -0.10f,  0.05f,  0.10f,  0.00f, -0.20f,  0.25f,  0.00f, -0.15f, -0.20f, -0.15f, -0.10f,  0.05f
};

static const float FL_RAVE_W2_H[FL_RAVE_HARMONICS][FL_RAVE_MLP_HID] = {
    { -0.15f,  0.05f,  0.20f, -0.10f, -0.15f,  0.75f,  0.10f, -0.10f, -0.05f,  0.00f, -0.10f,  0.30f },
    {  0.25f,  0.72f, -0.45f,  0.15f, -0.10f,  0.45f,  0.25f,  0.05f,  0.00f,  0.00f,  0.25f,  0.35f },
    {  0.35f,  0.15f,  0.70f,  0.35f,  0.15f,  0.15f, -0.35f,  0.00f,  0.05f,  0.05f,  0.35f,  0.40f },
    {  0.45f,  0.68f, -0.50f,  0.45f,  0.25f, -0.10f, -0.20f,  0.00f,  0.05f,  0.15f,  0.40f,  0.25f },
    {  0.55f,  0.20f,  0.62f,  0.55f,  0.35f, -0.20f,  0.30f,  0.00f,  0.10f,  0.15f,  0.45f,  0.20f },
    {  0.62f,  0.65f, -0.45f,  0.40f,  0.42f, -0.25f,  0.25f,  0.00f,  0.10f,  0.20f,  0.42f,  0.10f },
    {  0.68f,  0.15f,  0.58f,  0.25f,  0.52f, -0.30f, -0.30f,  0.05f,  0.15f,  0.25f,  0.40f,  0.05f },
    {  0.72f,  0.60f, -0.40f,  0.15f,  0.60f, -0.35f, -0.20f,  0.05f,  0.15f,  0.30f,  0.38f, -0.05f },
    {  0.75f,  0.15f,  0.52f,  0.10f,  0.65f, -0.35f,  0.25f,  0.05f,  0.18f,  0.32f,  0.35f, -0.10f },
    {  0.78f,  0.55f, -0.35f,  0.05f,  0.70f, -0.40f,  0.20f,  0.05f,  0.18f,  0.35f,  0.32f, -0.15f },
    {  0.80f,  0.10f,  0.48f,  0.00f,  0.74f, -0.40f, -0.25f,  0.05f,  0.20f,  0.38f,  0.30f, -0.15f },
    {  0.82f,  0.50f, -0.32f, -0.05f,  0.76f, -0.42f, -0.15f,  0.05f,  0.20f,  0.40f,  0.28f, -0.20f },
    {  0.84f,  0.10f,  0.42f, -0.08f,  0.78f, -0.45f,  0.20f,  0.05f,  0.22f,  0.42f,  0.25f, -0.20f },
    {  0.85f,  0.46f, -0.28f, -0.10f,  0.80f, -0.45f,  0.15f,  0.05f,  0.22f,  0.44f,  0.22f, -0.22f },
    {  0.86f,  0.08f,  0.36f, -0.12f,  0.82f, -0.48f, -0.20f,  0.05f,  0.24f,  0.45f,  0.20f, -0.25f },
    {  0.88f,  0.42f, -0.24f, -0.15f,  0.84f, -0.48f, -0.15f,  0.05f,  0.25f,  0.46f,  0.18f, -0.25f }
};

static const float FL_RAVE_B2_H[FL_RAVE_HARMONICS] = {
     0.95f,  0.35f,  0.15f, -0.10f, -0.25f, -0.40f, -0.52f, -0.64f,
    -0.74f, -0.84f, -0.92f, -1.00f, -1.08f, -1.14f, -1.20f, -1.26f
};

static const float FL_RAVE_W2_N[FL_RAVE_NOISE_BANDS][FL_RAVE_MLP_HID] = {
    { -0.25f,  0.00f,  0.05f, -0.20f, -0.15f,  0.35f, -0.20f,  0.90f,  0.10f,  0.10f,  0.35f, -0.10f },
    {  0.10f,  0.05f,  0.15f,  0.45f,  0.05f,  0.10f, -0.25f,  0.75f,  0.35f,  0.15f,  0.20f,  0.25f },
    {  0.35f,  0.00f,  0.10f,  0.65f,  0.25f, -0.20f,  0.15f,  0.25f,  0.85f,  0.20f,  0.10f,  0.30f },
    {  0.55f, -0.05f,  0.05f,  0.25f,  0.55f, -0.35f,  0.10f, -0.10f,  0.95f,  0.40f,  0.25f,  0.15f }
};

static const float FL_RAVE_B2_N[FL_RAVE_NOISE_BANDS] = { -0.45f, -0.35f, -0.30f, -0.40f };

typedef struct fl_rave_voice {
    float            ph, ph_inh, imp_env, lfo_ph;
    float            z_jit[FL_RAVE_LATENT_DIM];
    float            hw_cur[FL_RAVE_HARMONICS];
    float            nw_cur[FL_RAVE_NOISE_BANDS];
    float            noise_s1[FL_RAVE_NOISE_BANDS];
    float            noise_s2[FL_RAVE_NOISE_BANDS];
    float            ap1, ap2;
    float            dc_xl, dc_yl, dc_xr, dc_yr;
    flm_tpt_smooth_t sm_lx, sm_ly, sm_harm, sm_noise, sm_fmt;
    flm_adaa2_t      adaa2_l, adaa2_r;
    uint32_t         rng;
    float            vel01, atk_burst;
    uint8_t          inited, rsv[3];
} fl_rave_voice_t;

static float fl_rv_flushf(float x)
{
    return (!(x >= -16.0f && x <= 16.0f)) ? 0.0f : flm_flush(x);
}

static float fl_rv_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) { x += 1.0f; }
    if (x >= 1.0f) { x -= 1.0f; }
    return x;
}

static float fl_rv_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) { s = 0x9E3779B9u; }
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *rng = s;
    return ((float)(int32_t)(s >> 8) * (1.0f / 8388608.0f)) - 1.0f;
}

static void fl_rave_note_on_impl(fl_rave_voice_t *vs, const int16_t p[8], uint32_t vi, uint8_t vel, uint32_t seed)
{
    float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.10f, 1.0f);
    uint32_t k;
    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        flm_adaa2_init(&vs->adaa2_l);
        flm_adaa2_init(&vs->adaa2_r);
        flm_tpt_smooth_snap(&vs->sm_lx,    (float)flm_clampi(p[1], -64, 63) * (1.0f / 63.0f));
        flm_tpt_smooth_snap(&vs->sm_ly,    (float)flm_clampi(p[2], -64, 63) * (1.0f / 63.0f));
        flm_tpt_smooth_snap(&vs->sm_harm,  (float)flm_clampi(p[4], 0, 127)  * (1.0f / 127.0f));
        flm_tpt_smooth_snap(&vs->sm_noise, (float)flm_clampi(p[5], 0, 127)  * (1.0f / 127.0f));
        flm_tpt_smooth_snap(&vs->sm_fmt,   (float)flm_clampi(p[6], -64, 63) * (1.0f / 63.0f));
        vs->hw_cur[0] = 0.70f;
    }
    vs->ph = fl_rv_wrap01((float)(vi & 7u) * 0.125f);
    vs->ph_inh = fl_rv_wrap01((float)(vi & 7u) * 0.19f);
    vs->lfo_ph = fl_rv_wrap01((float)(vi & 3u) * 0.25f);
    vs->rng = seed ? seed : 0x13572468u;
    for (k = 0u; k < FL_RAVE_LATENT_DIM; ++k) {
        vs->z_jit[k] *= 0.25f;
    }
    vs->vel01 = vel01;
    vs->atk_burst = 0.65f + 0.35f * vel01;
    vs->imp_env = ((uint32_t)flm_clampi(p[0], 0, (int32_t)FL_RAVE_MODELS - 1) == FL_RAVE_CHITIN) ? (0.75f + 0.25f * vel01) : 0.0f;
}

static void fl_rave_fill_params(const fl_engine_render_ctx_t *ctx, int16_t p[8])
{
    uint32_t model = (uint32_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * (float)FL_RAVE_MODELS);
    p[0] = (int16_t)flm_clampi((int32_t)model, 0, (int32_t)FL_RAVE_MODELS - 1);
    p[1] = (int16_t)flm_clampi((int32_t)(flm_clampf(ctx->macro[1], 0.0f, 1.0f) * 127.0f) - 64, -64, 63);
    p[2] = (int16_t)flm_clampi((int32_t)(flm_clampf(ctx->macro[2], 0.0f, 1.0f) * 127.0f) - 64, -64, 63);
    p[3] = (int16_t)(flm_clampf(ctx->macro[3], 0.0f, 1.0f) * 127.0f);
    p[4] = (int16_t)(flm_clampf(ctx->macro[4], 0.0f, 1.0f) * 127.0f);
    p[5] = (int16_t)(flm_clampf(ctx->macro[5], 0.0f, 1.0f) * 127.0f);
    p[6] = (int16_t)flm_clampi((int32_t)(flm_clampf(ctx->macro[6], 0.0f, 1.0f) * 127.0f) - 64, -64, 63);
    p[7] = (int16_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 127.0f);
}

static void rave_v_init(void *state, const void *shared, double sample_rate)
{
    (void)shared;
    (void)sample_rate;
    if (state != NULL) {
        memset(state, 0, sizeof(fl_rave_voice_t));
    }
}

static void rave_v_note_on(void *state, const void *shared,
                           const fl_engine_render_ctx_t *ctx, uint32_t age)
{
    fl_rave_voice_t *vs = (fl_rave_voice_t *)state;
    int16_t p[8];
    uint8_t vel;
    (void)shared;
    if (vs == NULL || ctx == NULL) {
        return;
    }
    fl_rave_fill_params(ctx, p);
    vel = (uint8_t)flm_clampi((int32_t)(ctx->velocity * 127.0f), 1, 127);
    fl_rave_note_on_impl(vs, p, ctx->voice_index, vel, (age * 2654435761u) ^ 0x13572468u);
}

static void rave_v_render(void *state, const void *shared,
                          const fl_engine_render_ctx_t *ctx,
                          float *out_l, float *out_r, uint32_t frames)
{
    static const float NOISE_BASE_HZ[FL_RAVE_NOISE_BANDS] = { 290.0f, 880.0f, 2400.0f, 5800.0f };
    fl_rave_voice_t *vs = (fl_rave_voice_t *)state;
    int16_t p[8];
    float fs, inv_fs, dt_1x, f0_hz, g_sm;
    uint32_t model, m_nb, j, k, i;
    float lx_tgt, ly_tgt, diff_01, harm_tgt, noise_tgt, fmt_tgt, stereo01;
    float lx_cur, ly_cur, harm_cur, noise_cur, fmt_cur;
    float lfo_s, lfo_c, jit_step, lx_a;
    float z_vec[FL_RAVE_LATENT_DIM];
    float v2_w[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float abyss_w, metal_w, chitin_w, eld_w;
    float x_in[FL_RAVE_MLP_IN], h_hid[FL_RAVE_MLP_HID];
    float h_tgt[FL_RAVE_HARMONICS], n_tgt[FL_RAVE_NOISE_BANDS];
    float fmt_center_hz, fmt2_hz, harm_bloom, h_sq = 0.0f, h_norm, noise_scale;
    float disp_c, fmt_mul, qk_res;
    float svf_a1[FL_RAVE_NOISE_BANDS], svf_a2[FL_RAVE_NOISE_BANDS], svf_a3[FL_RAVE_NOISE_BANDS];
    float v2_m_sum, inh_ratio, dt_inh, inh_aa1, dt_inh2, inh_aa2, metal_blend, eld_growl_depth;
    float imp_dec, click_thr, vfs_sc, side_w, side_norm, pan_sgn, atk_dec, smooth_s;
    float ph, ph_inh, imp_env, ap1, ap2, dc_xl, dc_yl, dc_xr, dc_yr, atk_burst;
    (void)shared;

    if (out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    if (vs == NULL || ctx == NULL) {
        return;
    }

    fl_rave_fill_params(ctx, p);
    if (!vs->inited) {
        fl_rave_note_on_impl(vs, p, ctx->voice_index,
                             (uint8_t)flm_clampi((int32_t)(ctx->velocity * 127.0f), 1, 127),
                             0x13572468u ^ ctx->voice_index);
    }

    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    inv_fs = 1.0f / fs;
    model = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_RAVE_MODELS - 1);
    lx_tgt = flm_clampf((float)p[1] * (1.0f / 63.0f), -1.0f, 1.0f);
    ly_tgt = flm_clampf((float)p[2] * (1.0f / 63.0f), -1.0f, 1.0f);
    diff_01 = flm_clampf((float)p[3] * (1.0f / 127.0f), 0.0f, 1.0f);
    harm_tgt = flm_clampf((float)p[4] * (1.0f / 127.0f), 0.0f, 1.0f);
    noise_tgt = flm_clampf((float)p[5] * (1.0f / 127.0f), 0.0f, 1.0f);
    fmt_tgt = flm_clampf((float)p[6] * (1.0f / 63.0f) + ctx->mod_cutoff, -1.0f, 1.0f);
    stereo01 = flm_clampf((float)p[7] * (1.0f / 127.0f), 0.0f, 1.0f);

    dt_1x = flm_clampf(ctx->freq_hz * inv_fs, 1e-5f, 0.42f);
    f0_hz = dt_1x * fs;
    g_sm = flm_tpt_smooth_G(85.0f, fs);
    lx_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_lx, lx_tgt, g_sm), -1.0f, 1.0f);
    ly_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_ly, ly_tgt, g_sm), -1.0f, 1.0f);
    harm_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_harm, harm_tgt, g_sm), 0.0f, 1.0f);
    noise_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_noise, noise_tgt, g_sm), 0.0f, 1.0f);
    fmt_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_fmt, fmt_tgt, g_sm), -1.0f, 1.0f);

    vs->lfo_ph = fl_rv_wrap01(vs->lfo_ph + (float)frames * inv_fs * 0.42f);
    lfo_s = flm_sin_turns(vs->lfo_ph);
    lfo_c = flm_sin_turns(fl_rv_wrap01(vs->lfo_ph + 0.25f));

    jit_step = diff_01 * diff_01 * 0.14f;
    for (j = 0u; j < FL_RAVE_LATENT_DIM; ++j) {
        vs->z_jit[j] = flm_clampf(vs->z_jit[j] * 0.96f + fl_rv_rand_bi(&vs->rng) * jit_step, -0.65f, 0.65f);
    }

    m_nb = (lx_cur >= 0.0f) ? ((model + 1u) % FL_RAVE_MODELS) : ((model + FL_RAVE_MODELS - 1u) % FL_RAVE_MODELS);
    lx_a = flm_fabsf(lx_cur);
    if (model >= 8u) { v2_w[model - 8u] += (1.0f - lx_a); }
    if (m_nb >= 8u) { v2_w[m_nb - 8u] += lx_a; }
    for (j = 0u; j < FL_RAVE_LATENT_DIM; ++j) {
        float z_base = FL_RAVE_MODEL_Z[model][j] + lx_a * (FL_RAVE_MODEL_Z[m_nb][j] - FL_RAVE_MODEL_Z[model][j]);
        float y_axis = 0.0f;
        if (j == 0u) { y_axis = 0.55f * ly_cur; }
        if (j == 2u) { y_axis = 0.85f * ly_cur; }
        if (j == 3u) { y_axis = 0.75f * ly_cur; }
        if (j == 4u) { y_axis = 0.40f * ly_cur; }
        if (j == 7u) { y_axis = -0.50f * ly_cur; }
        z_vec[j] = flm_clampf(z_base + y_axis + vs->z_jit[j], -3.0f, 3.0f);
    }

    abyss_w = v2_w[0];
    metal_w = v2_w[1];
    chitin_w = v2_w[2];
    eld_w = v2_w[3];

    for (j = 0u; j < FL_RAVE_LATENT_DIM; ++j) { x_in[j] = z_vec[j]; }
    x_in[8] = flm_clampf(((float)ctx->note - 60.0f) * (1.0f / 36.0f), -1.0f, 1.0f);
    x_in[9] = vs->vel01 * 2.0f - 1.0f;

    for (j = 0u; j < FL_RAVE_MLP_HID; ++j) {
        fl_f32x4_t v_acc = fl_vfma4(fl_vloadu4(&FL_RAVE_W1[j][0]), fl_vloadu4(&x_in[0]),
                                    fl_vmul4(fl_vloadu4(&FL_RAVE_W1[j][4]), fl_vloadu4(&x_in[4])));
        float acc = FL_RAVE_B1[j] + fl_vhsum4(v_acc) + FL_RAVE_W1[j][8] * x_in[8] + FL_RAVE_W1[j][9] * x_in[9];
        h_hid[j] = flm_tanhf(acc);
    }

    fmt_center_hz = f0_hz * flm_exp2f(1.6f + fmt_cur * 2.2f + z_vec[2] * 0.65f);
    if (abyss_w > 0.001f) { fmt_center_hz *= (1.0f - 0.42f * abyss_w) * flm_exp2f(0.28f * abyss_w * lfo_s); }
    if (eld_w > 0.001f) { fmt_center_hz *= (1.0f - 0.35f * eld_w) * flm_exp2f(0.55f * eld_w * lfo_s); }
    fmt_center_hz = flm_clampf(fmt_center_hz, f0_hz * 1.05f, 9500.0f);
    fmt2_hz = flm_clampf(f0_hz * flm_exp2f(2.15f + fmt_cur * 1.35f + 0.65f * lfo_c), 160.0f, 2400.0f);
    harm_bloom = 0.25f + 1.05f * harm_cur;

    for (k = 0u; k < FL_RAVE_HARMONICS; ++k) {
        float fh_dt = (float)(k + 1u) * dt_1x;
        float aa = (fh_dt >= 0.46f) ? 0.0f : (fh_dt > 0.34f ? (0.46f - fh_dt) * (1.0f / 0.12f) : 1.0f);
        float acc = FL_RAVE_B2_H[k];
        float raw, fk_hz, oct_d, fmt_bump, w;
        for (j = 0u; j < FL_RAVE_MLP_HID; ++j) { acc += FL_RAVE_W2_H[k][j] * h_hid[j]; }
        for (j = 0u; j < 4u; ++j) {
            if (v2_w[j] > 0.0001f) { acc += v2_w[j] * FL_RAVE_V2_H_BIAS[j][k]; }
        }
        raw = 0.5f * (1.0f + flm_tanhf(acc));
        fk_hz = (float)(k + 1u) * f0_hz;
        oct_d = flm_log2f((fk_hz + 1.0f) / (fmt_center_hz + 1.0f));
        fmt_bump = 0.72f + 0.78f * flm_expf(-0.95f * oct_d * oct_d);
        if (eld_w > 0.001f) {
            float oct_d2 = flm_log2f((fk_hz + 1.0f) / (fmt2_hz + 1.0f));
            fmt_bump += 0.52f * eld_w * flm_expf(-1.25f * oct_d2 * oct_d2);
        }
        w = raw * fmt_bump * aa;
        /* v2.6.1: DDSP Harmonics+Noise zero-phase spectral tilt mode when model == 11 and lx > 0.6 */
        if (model == 11u && lx_cur > 0.60f) {
            float ddsp_blend = flm_clampf((lx_cur - 0.60f) * 2.5f, 0.0f, 1.0f);
            float alpha = 0.6f + 1.8f * (1.0f - harm_cur);
            float ddsp_w = flm_powf((float)(k + 1u), -alpha) * fmt_bump * aa;
            w = w * (1.0f - ddsp_blend) + ddsp_w * ddsp_blend;
        }
        if (k == 0u) {
            w = flm_maxf(w, 0.52f);
        } else {
            w *= flm_powf(flm_clampf(harm_bloom, 0.08f, 1.35f), (float)k * 0.28f) * (0.18f + 0.95f * harm_cur);
        }
        h_tgt[k] = w;
        h_sq += w * w;
    }
    h_norm = flm_rsqrtf(h_sq + 0.08f) * 1.18f;
    for (k = 0u; k < FL_RAVE_HARMONICS; ++k) { h_tgt[k] *= h_norm; }

    noise_scale = (0.04f + 0.62f * noise_cur * noise_cur) * (0.45f + 0.55f * vs->atk_burst);
    for (k = 0u; k < FL_RAVE_NOISE_BANDS; ++k) {
        float acc = FL_RAVE_B2_N[k];
        for (j = 0u; j < FL_RAVE_MLP_HID; ++j) { acc += FL_RAVE_W2_N[k][j] * h_hid[j]; }
        for (j = 0u; j < 4u; ++j) {
            if (v2_w[j] > 0.0001f) { acc += v2_w[j] * FL_RAVE_V2_N_BIAS[j][k]; }
        }
        n_tgt[k] = 0.5f * (1.0f + flm_tanhf(acc)) * noise_scale;
    }

    disp_c = flm_clampf(0.12f + 0.36f * (0.5f * (1.0f + h_hid[9])) + 0.14f * stereo01 + 0.12f * metal_w, 0.05f, 0.66f);
    fmt_mul = flm_exp2f(fmt_cur * 1.1f);
    if (abyss_w > 0.001f) { fmt_mul *= (1.0f - 0.45f * abyss_w); }
    if (eld_w > 0.001f) { fmt_mul *= (1.0f - 0.28f * eld_w * (0.5f + 0.5f * lfo_c)); }
    qk_res = flm_clampf(0.32f - 0.16f * chitin_w - 0.10f * metal_w, 0.14f, 0.35f);
    for (k = 0u; k < FL_RAVE_NOISE_BANDS; ++k) {
        float fc = flm_clampf(NOISE_BASE_HZ[k] * fmt_mul, 80.0f, fs * 0.40f);
        float g = flm_tanf(FLM_PI * fc * inv_fs);
        float a1 = 1.0f / (1.0f + g * (g + qk_res));
        svf_a1[k] = a1;
        svf_a2[k] = g * a1;
        svf_a3[k] = g * svf_a2[k];
    }

    v2_m_sum = metal_w + chitin_w;
    inh_ratio = (v2_m_sum > 0.001f) ? ((1.41421356f * metal_w + 2.319f * chitin_w) / v2_m_sum) : 1.41421356f;
    dt_inh = dt_1x * inh_ratio;
    inh_aa1 = (dt_inh >= 0.45f) ? 0.0f : (dt_inh > 0.34f ? (0.45f - dt_inh) * (1.0f / 0.11f) : 1.0f);
    dt_inh2 = dt_1x * 2.0f;
    inh_aa2 = (dt_inh2 >= 0.45f) ? 0.0f : (dt_inh2 > 0.34f ? (0.45f - dt_inh2) * (1.0f / 0.11f) : 1.0f);
    metal_blend = (metal_w * 0.46f + chitin_w * 0.18f) * (0.28f + 0.58f * harm_cur);
    eld_growl_depth = 0.16f * eld_w;
    imp_dec = flm_expf(-inv_fs / 0.0038f);
    click_thr = flm_clampf(0.9965f - 0.015f * diff_01 - 0.008f * noise_cur, 0.960f, 0.998f);
    vfs_sc = 0.85f * (0.28f + 0.72f * vs->vel01);
    if (f0_hz < 80.0f) { stereo01 *= 0.15f; }
    side_w = stereo01 * 0.56f;
    side_norm = (stereo01 > 0.002f) ? flm_rsqrtf(1.0f + side_w * side_w * 0.75f) : 1.0f;
    pan_sgn = (ctx->voice_index & 1u) ? 1.0f : -1.0f;
    atk_dec = flm_expf(-inv_fs / 0.045f);
    smooth_s = 1.0f - flm_expf(-inv_fs / 0.006f);

    ph = vs->ph;
    ph_inh = vs->ph_inh;
    imp_env = vs->imp_env;
    ap1 = vs->ap1;
    ap2 = vs->ap2;
    dc_xl = vs->dc_xl;
    dc_yl = vs->dc_yl;
    dc_xr = vs->dc_xr;
    dc_yr = vs->dc_yr;
    atk_burst = vs->atk_burst;

    for (i = 0u; i < frames; ++i) {
        float c1, s1, cr, sr, sum_mid = 0.0f, sum_side = 0.0f;
        float s_inh1 = 0.0f, wn, wn_exc, n_sum = 0.0f, n_side = 0.0f;
        float ap_in, y_ap1, y_ap2, sig_mid, sig_side, l_in, r_in;
        float y_l_sat, y_r_sat, dc_l, dc_r, out_lf, out_rf;

        atk_burst *= atk_dec;
        ph = fl_rv_wrap01(ph + dt_1x);
        c1 = flm_sin_turns(fl_rv_wrap01(ph + 0.25f));
        s1 = flm_sin_turns(ph);
        cr = c1;
        sr = s1;

        for (k = 0u; k < FL_RAVE_HARMONICS; ++k) {
            float hw = vs->hw_cur[k] + smooth_s * (h_tgt[k] - vs->hw_cur[k]);
            float hk;
            vs->hw_cur[k] = hw;
            hk = sr * hw;
            sum_mid += hk;
            if (k > 0u) { sum_side += ((k & 1u) ? -hk : hk) * side_w * pan_sgn; }
            if (k + 1u < FL_RAVE_HARMONICS) {
                float cr_next = cr * c1 - sr * s1;
                float sr_next = sr * c1 + cr * s1;
                cr = cr_next;
                sr = sr_next;
            }
        }

        if (v2_m_sum > 0.001f) {
            float s_inh2, m_sig;
            ph_inh = fl_rv_wrap01(ph_inh + dt_inh);
            s_inh1 = flm_sin_turns(ph_inh) * inh_aa1;
            s_inh2 = flm_sin_turns(fl_rv_wrap01(ph * 2.0f + s_inh1 * 0.22f)) * inh_aa2;
            m_sig = (s_inh1 * 0.62f + s_inh2 * 0.38f) * metal_blend;
            sum_mid = sum_mid * (1.0f - 0.22f * metal_w) + m_sig;
            sum_side += m_sig * 0.65f * side_w * pan_sgn;
        }
        if (eld_growl_depth > 0.001f) {
            sum_mid *= (1.0f + eld_growl_depth * lfo_s * s1);
        }

        wn = fl_rv_rand_bi(&vs->rng);
        wn_exc = wn;
        if (metal_w > 0.001f) {
            wn_exc *= (1.0f - 0.45f * metal_w) + 0.85f * metal_w * flm_fabsf(s_inh1);
        }
        if (chitin_w > 0.001f) {
            imp_env *= imp_dec;
            if (wn > click_thr) { imp_env = 0.72f + 0.28f * vs->vel01; }
            wn_exc += (wn >= 0.0f ? 1.0f : -1.0f) * imp_env * chitin_w * (0.65f + 0.70f * noise_cur);
        }
        for (k = 0u; k < FL_RAVE_NOISE_BANDS; ++k) {
            float nw = vs->nw_cur[k] + smooth_s * (n_tgt[k] - vs->nw_cur[k]);
            float v3, v1, v2, nb;
            vs->nw_cur[k] = nw;
            v3 = wn_exc - vs->noise_s2[k];
            v1 = svf_a1[k] * vs->noise_s1[k] + svf_a2[k] * v3;
            v2 = vs->noise_s2[k] + svf_a2[k] * vs->noise_s1[k] + svf_a3[k] * v3;
            vs->noise_s1[k] = flm_clampf(2.0f * v1 - vs->noise_s1[k], -4.0f, 4.0f);
            vs->noise_s2[k] = flm_clampf(2.0f * v2 - vs->noise_s2[k], -4.0f, 4.0f);
            nb = v1 * nw * 0.45f;
            n_sum += nb;
            n_side += ((k & 1u) ? nb : -nb) * side_w * pan_sgn;
        }

        ap_in = sum_mid * 0.55f + n_sum * 0.35f;
        y_ap1 = -disp_c * ap_in + ap1; ap1 = ap_in + disp_c * y_ap1;
        y_ap2 = -disp_c * y_ap1 + ap2; ap2 = y_ap1 + disp_c * y_ap2;
        sig_mid = (sum_mid * 0.84f + (y_ap2 - ap_in) * 0.22f + n_sum) * side_norm;
        sig_side = (sum_side * 0.75f + (y_ap2 - ap_in) * 0.25f * side_w * pan_sgn + n_side) * side_norm;
        l_in = sig_mid + sig_side;
        r_in = (stereo01 > 0.002f) ? (sig_mid - sig_side) : l_in;

        y_l_sat = flm_softclip_adaa2(l_in * 1.12f, &vs->adaa2_l);
        y_r_sat = (stereo01 > 0.002f) ? flm_softclip_adaa2(r_in * 1.12f, &vs->adaa2_r) : y_l_sat;
        dc_l = y_l_sat - dc_xl + 0.9965f * dc_yl; dc_xl = y_l_sat; dc_yl = dc_l;
        dc_r = y_r_sat - dc_xr + 0.9965f * dc_yr; dc_xr = y_r_sat; dc_yr = dc_r;

        out_lf = flm_clampf(flm_tanhf(dc_l * 1.08f) * 0.90f * vfs_sc, -1.0f, 1.0f);
        out_rf = (stereo01 > 0.002f)
            ? flm_clampf(flm_tanhf(dc_r * 1.08f) * 0.90f * vfs_sc, -1.0f, 1.0f)
            : out_lf;
        out_l[i] = isfinite(out_lf) ? out_lf : 0.0f;
        out_r[i] = isfinite(out_rf) ? out_rf : 0.0f;
    }

    vs->ph = ph;
    vs->ph_inh = ph_inh;
    vs->imp_env = fl_rv_flushf(imp_env);
    vs->ap1 = fl_rv_flushf(ap1);
    vs->ap2 = fl_rv_flushf(ap2);
    vs->dc_xl = fl_rv_flushf(dc_xl);
    vs->dc_yl = fl_rv_flushf(dc_yl);
    vs->dc_xr = fl_rv_flushf(dc_xr);
    vs->dc_yr = fl_rv_flushf(dc_yr);
    vs->atk_burst = fl_rv_flushf(atk_burst);
    for (k = 0u; k < FL_RAVE_NOISE_BANDS; ++k) {
        vs->noise_s1[k] = fl_rv_flushf(vs->noise_s1[k]);
        vs->noise_s2[k] = fl_rv_flushf(vs->noise_s2[k]);
    }
}

const fl_engine_vtable_t fl_vtable_rave_ai = {
    FL_ENGINE_ABI_VERSION,
    "fl.rave_ai",
    "RAVE-AI",
    0u,
    sizeof(fl_rave_voice_t),
    NULL,
    rave_v_init,
    rave_v_note_on,
    rave_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_rave_ai_vtable(void)
{
    return &fl_vtable_rave_ai;
}
