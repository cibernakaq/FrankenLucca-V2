/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 plate_2d_kernel.h) */
/* #82 PLATE-2D vtable adapter: per-voice isolated 20x20 FDTD plate + 4-mode resonator. */

#include "fl_plate2d_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static void plate2d_fill_params(const fl_engine_render_ctx_t *ctx, int16_t p[8])
{
    uint32_t mat = (uint32_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * (float)FL_P2D_MAT_N);
    p[0] = (int16_t)flm_clampi((int32_t)mat, 0, (int32_t)FL_P2D_MAT_N - 1);
    p[1] = (int16_t)(flm_clampf(ctx->macro[1], 0.0f, 1.0f) * 127.0f);
    p[2] = (int16_t)(flm_clampf(ctx->macro[2], 0.0f, 1.0f) * 127.0f);
    p[3] = (int16_t)(flm_clampf(ctx->macro[3], 0.0f, 1.0f) * 127.0f);
    p[4] = (int16_t)(flm_clampf(ctx->macro[4], 0.0f, 1.0f) * 127.0f);
    p[5] = (int16_t)(flm_clampf(ctx->macro[5], 0.0f, 1.0f) * 127.0f);
    p[6] = (int16_t)(flm_clampf(ctx->macro[6], 0.0f, 1.0f) * 127.0f);
    p[7] = (int16_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 127.0f);
}

static void plate2d_v_init(void *state, const void *shared, double sample_rate)
{
    (void)shared;
    (void)sample_rate;
    if (state != NULL) {
        memset(state, 0, sizeof(fl_plate2d_voice_t));
    }
}

static void plate2d_v_note_on(void *state, const void *shared,
                              const fl_engine_render_ctx_t *ctx, uint32_t age)
{
    fl_plate2d_voice_t *v = (fl_plate2d_voice_t *)state;
    int16_t p[8];
    uint32_t mat;
    float fs, pos01, hard01, inharm01, vel01, pos_v, voice_jit;
    (void)shared;
    if (v == NULL || ctx == NULL) {
        return;
    }

    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    plate2d_fill_params(ctx, p);
    memset(v, 0, sizeof(*v));
    v->inited = 1u;
    v->rng = 0x50324432u ^ (age * 2654435761u) ^ (ctx->voice_index * 0x9E3779B9u);

    fl_tpt_smooth_snap(&v->sm_stiff,  (float)p[1] * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&v->sm_damp,   (float)p[2] * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&v->sm_pos,    (float)p[3] * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&v->sm_hard,   (float)p[4] * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&v->sm_inharm, (float)p[5] * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&v->sm_pickup, (float)p[6] * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&v->sm_wid,    (float)p[7] * (1.0f / 127.0f));

    mat = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_P2D_MAT_N - 1);
    pos01 = (float)p[3] * (1.0f / 127.0f);
    hard01 = (float)p[4] * (1.0f / 127.0f);
    inharm01 = (float)p[5] * (1.0f / 127.0f);
    vel01 = flm_clampf(ctx->velocity, 0.14f, 1.0f);

    pos_v = flm_clampf(pos01 + (vel01 - 0.6f) * 0.14f, 0.0f, 1.0f);
    voice_jit = ((float)(ctx->voice_index & 3u) - 1.5f) * 0.45f;
    v->px = flm_clampf(9.5f - 5.2f * pos_v + voice_jit, 2.5f, 16.5f);
    v->py = flm_clampf(9.5f + 4.4f * pos_v - voice_jit * 0.7f, 2.5f, 16.5f);
    v->dt = flm_clampf(ctx->freq_hz / fs, 1e-5f, 0.42f);
    v->vel01 = vel01;
    v->exc_env = 1.0f;
    v->pitch_drop = (mat == FL_P2D_MAT_TAKO || mat == FL_P2D_MAT_CALFSKIN ||
                     mat == FL_P2D_MAT_GONG || mat == FL_P2D_MAT_WOODBX ||
                     mat == FL_P2D_MAT_RATTLE) ? 1.0f : 0.0f;
    v->bow_ph = (float)(ctx->voice_index & 7u) * 0.125f;

    if (mat == FL_P2D_MAT_WOODBX) {
        v->bordon_env = vel01 * (0.20f + 0.80f * pos01);
    } else if (mat == FL_P2D_MAT_RATTLE) {
        if (inharm01 >= 0.72f && pos01 >= 0.65f) {
            v->scrape_left = (uint16_t)(8u + (uint32_t)(inharm01 * 8.0f));
            v->scrape_cd = 1u;
            v->rattle_env = 0.85f * vel01;
        } else if (inharm01 >= 0.30f) {
            v->rattle_env = (0.45f + 0.55f * inharm01) * vel01;
        }
    }

    fl_p2d_inject_strike(v, mat, v->px, v->py, hard01, 0.56f * vel01);
}

static void plate2d_render_chunk(fl_plate2d_voice_t *v, const int16_t p[8],
                                 const fl_engine_render_ctx_t *ctx,
                                 float *out_l, float *out_r, uint32_t n)
{
    float fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    float inv_fs = 1.0f / fs;
    uint32_t mat = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_P2D_MAT_N - 1);
    float stiff_tgt = flm_clampf((float)p[1] * (1.0f / 127.0f), 0.0f, 1.0f);
    float damp_tgt = flm_clampf((float)p[2] * (1.0f / 127.0f) - ctx->mod_cutoff * 0.15f, 0.0f, 1.0f);
    float pos_tgt = flm_clampf((float)p[3] * (1.0f / 127.0f), 0.0f, 1.0f);
    float hard_tgt = flm_clampf((float)p[4] * (1.0f / 127.0f) + ctx->mod_cutoff * 0.45f, 0.0f, 1.0f);
    float inharm_tgt = flm_clampf((float)p[5] * (1.0f / 127.0f), 0.0f, 1.0f);
    float pick_tgt = flm_clampf((float)p[6] * (1.0f / 127.0f), 0.0f, 1.0f);
    float wid_tgt = flm_clampf((float)p[7] * (1.0f / 127.0f), 0.0f, 1.0f);

    float dt_v = flm_clampf(ctx->freq_hz * inv_fs, 1e-5f, 0.42f);
    float dt_mesh = flm_clampf(dt_v, 0.0005f, 0.16f);
    int is_perc_mat = (mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_CALFSKIN ||
                       mat == FL_P2D_MAT_TAKO || mat == FL_P2D_MAT_CYMBAL ||
                       mat == FL_P2D_MAT_WOODBX || mat == FL_P2D_MAT_RATTLE);

    float g_sm = fl_tpt_smooth_G(90.0f, fs / (float)n);
    float stiff_c = fl_tpt_smooth_step(&v->sm_stiff, stiff_tgt, g_sm);
    float damp_c = fl_tpt_smooth_step(&v->sm_damp, damp_tgt, g_sm);
    float hard_c = fl_tpt_smooth_step(&v->sm_hard, hard_tgt, g_sm);
    float inharm_c = fl_tpt_smooth_step(&v->sm_inharm, inharm_tgt, g_sm);
    float pick_c = fl_tpt_smooth_step(&v->sm_pickup, pick_tgt, g_sm);
    float wid_c = fl_tpt_smooth_step(&v->sm_wid, wid_tgt, g_sm);
    (void)fl_tpt_smooth_step(&v->sm_pos, pos_tgt, g_sm);

    float omega1 = FLM_TAU * dt_mesh;
    float mu_max = 0.055f * (0.15f + 0.85f * stiff_c);
    float mu2, eig1, eig1_bih, lam2, mat_damp, sig0, sig1;
    float lx, ly, rx, ry, blk_l[FL_P2D_CTL], blk_r[FL_P2D_CTL];
    uint32_t ix_v, iy_v, i, k;
    float exc_dec, drop_dec, plate_mix, modal_mix, pan_s;
    float mg[FL_P2D_MODES], ma1[FL_P2D_MODES], mw_taper[FL_P2D_MODES];
    float drop_amt, drop_mul, r_q_avg = 0.0f;
    float bordon_dec, rattle_dec, bordon_amt = 0.0f, helm_mix = 0.0f;
    float gh_base = 0.0f, a1h_base = 1.0f, gb_wire = 0.0f, a1b_wire = 1.0f;
    const FL_ALIGN16 float zero_v[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    FL_ALIGN16 float mode_w_a[4];
    fl_f32x4_t v_mg, v_ma1, v_mg_ma1, v_mode_w, v_m_two, v_m_lo4, v_m_hi4, v_s1, v_s2;

    if (mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_CALFSKIN || mat == FL_P2D_MAT_TAKO) {
        mu_max *= 0.20f;
    }
    mu2 = mu_max * mu_max;
    eig1 = fl_p2d_is_circular(mat) ? 0.0755f : 0.0609f;
    eig1_bih = eig1 * eig1;
    if (eig1_bih * mu2 > 0.65f * omega1 * omega1) {
        mu2 = (0.65f * omega1 * omega1) / eig1_bih;
    }
    lam2 = flm_clampf((omega1 * omega1 - eig1_bih * mu2) * (1.0f / eig1), 0.0003f, 0.41f);
    mat_damp = (mat == FL_P2D_MAT_CALFSKIN || mat == FL_P2D_MAT_TAKO) ? 0.78f
             : (mat == FL_P2D_MAT_MYLAR) ? 0.75f
             : (mat == FL_P2D_MAT_WOODBX) ? 0.80f
             : (mat == FL_P2D_MAT_RATTLE) ? 0.84f
             : (mat == FL_P2D_MAT_GLASS || mat == FL_P2D_MAT_STEEL) ? 0.45f : 0.65f;
    sig0 = (0.00012f + 0.0010f * damp_c * damp_c) * mat_damp;
    sig1 = (0.00035f + 0.0024f * damp_c) * mat_damp;

    lx = 7.2f - 3.8f * pick_c;
    ly = 8.4f - 3.6f * pick_c;
    rx = 11.8f + 3.8f * pick_c;
    ry = 10.6f + 3.6f * pick_c;

    for (i = 0u; i < n; ++i) {
        float pl, pr, mid, sid, sl, sr, sq, rms_cur, agc_g;
        float in_l, in_r, dcl, dcr, axl, axr, sat_l, sat_r, lp_coef;
        fl_p2d_step_mesh(v, mat, lam2, mu2, sig0, sig1, inharm_c, lx, ly, rx, ry, &pl, &pr);
        mid = 0.5f * (pl + pr);
        sid = 0.5f * (pl - pr) * wid_c;
        sl = mid + sid;
        sr = mid - sid;
        v->env_gate += (ctx->gate ? 0.035f : 0.0045f) * ((ctx->gate ? 1.0f : 0.0f) - v->env_gate);
        sq = 0.5f * (sl * sl + sr * sr);
        v->rms_env += 0.0012f * (sq - v->rms_env);
        if (v->rms_env < 0.045f) { v->rms_env = 0.045f; }
        rms_cur = flm_sqrtf(v->rms_env);
        agc_g = flm_clampf(0.62f / (0.06f + rms_cur), 0.75f, 1.85f);
        in_l = sl * agc_g;
        in_r = sr * agc_g;
        dcl = in_l - v->dc_xl + 0.9960f * v->dc_yl; v->dc_xl = in_l; v->dc_yl = dcl;
        dcr = in_r - v->dc_xr + 0.9960f * v->dc_yr; v->dc_xr = in_r; v->dc_yr = dcr;
        axl = flm_fabsf(dcl);
        axr = flm_fabsf(dcr);
        sat_l = (axl <= 0.80f) ? dcl : (dcl < 0.0f ? -(0.80f + 0.20f * flm_tanhf((axl - 0.80f) * 5.0f)) : (0.80f + 0.20f * flm_tanhf((axl - 0.80f) * 5.0f)));
        sat_r = (axr <= 0.80f) ? dcr : (dcr < 0.0f ? -(0.80f + 0.20f * flm_tanhf((axr - 0.80f) * 5.0f)) : (0.80f + 0.20f * flm_tanhf((axr - 0.80f) * 5.0f)));
        lp_coef = (mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_GLASS || mat == FL_P2D_MAT_STEEL || mat == FL_P2D_MAT_BRONZE || mat == FL_P2D_MAT_GONG)
                ? (0.78f + 0.14f * hard_c)
                : (mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_RATTLE)
                ? (0.72f + 0.16f * hard_c)
                : (0.45f + 0.22f * pick_c);
        v->pick_lp_l += lp_coef * (sat_l - v->pick_lp_l);
        v->pick_lp_r += lp_coef * (sat_r - v->pick_lp_r);
        blk_l[i] = v->pick_lp_l * v->env_gate;
        blk_r[i] = v->pick_lp_r * v->env_gate;
    }

    ix_v = (uint32_t)flm_clampf(v->px, 2.0f, 17.0f);
    iy_v = (uint32_t)flm_clampf(v->py, 2.0f, 17.0f);
    exc_dec = flm_expf(-inv_fs / (0.018f + 0.028f * (1.0f - hard_tgt)));
    drop_dec = flm_expf(-inv_fs / 0.065f);
    plate_mix = is_perc_mat ? 0.58f : 0.44f;
    modal_mix = is_perc_mat ? 0.62f : 0.60f;
    pan_s = ((ctx->voice_index & 1u) ? 1.0f : -1.0f) * wid_tgt * 0.36f;
    drop_amt = (mat == FL_P2D_MAT_TAKO) ? 0.48f : (mat == FL_P2D_MAT_CALFSKIN) ? 0.24f : (mat == FL_P2D_MAT_GONG) ? 0.14f : 0.0f;
    drop_mul = 1.0f + drop_amt * v->pitch_drop;

    for (k = 0u; k < FL_P2D_MODES; ++k) {
        float ratio = FL_P2D_MODE_RATIOS[mat][k];
        float stretch = 1.0f + (float)(k * k) * (0.045f * stiff_tgt + 0.11f * inharm_tgt);
        float dt_m = dt_v * ratio * stretch * drop_mul;
        float g, sustain_f, tau_base, tau_m, r_q;
        if (dt_m >= 0.42f) { mw_taper[k] = 0.0f; dt_m = 0.42f; }
        else if (dt_m > 0.32f) { mw_taper[k] = 1.0f - (dt_m - 0.32f) * 10.0f; }
        else { mw_taper[k] = 1.0f; }
        g = flm_tanf(FLM_PI * dt_m);
        sustain_f = flm_clampf((1.0f - 0.72f * damp_tgt) * 0.85f, 0.0f, 1.0f);
        tau_base = 0.165f * flm_exp2f(sustain_f * 4.10f);
        if (mat == FL_P2D_MAT_GONG || mat == FL_P2D_MAT_BRONZE || mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_GLASS) {
            tau_base *= 1.25f;
        }
        tau_m = tau_base / (1.0f + (float)k * (0.34f + 1.15f * damp_tgt));
        r_q = flm_clampf(1.0f / (FLM_PI * dt_m * fs * tau_m), 0.00065f, 0.28f);
        mg[k] = g;
        ma1[k] = 1.0f / (1.0f + g * (g + r_q));
        r_q_avg += r_q;
    }
    r_q_avg *= 0.25f;

    bordon_dec = flm_expf(-inv_fs / (0.075f + 0.130f * (1.0f - damp_tgt)));
    rattle_dec = flm_expf(-inv_fs / (0.095f + 0.145f * (1.0f - 0.35f * damp_tgt)));
    if (mat == FL_P2D_MAT_WOODBX) {
        float dt_h = flm_clampf((74.0f + 32.0f * (1.0f - pos_tgt) + 12.0f * stiff_tgt) * inv_fs, 0.001f, 0.025f);
        float rh = 0.18f + 0.14f * damp_tgt;
        float dt_b = flm_clampf((2500.0f + 1600.0f * hard_tgt) * inv_fs, 0.01f, 0.25f);
        gh_base = flm_tanf(FLM_PI * dt_h);
        a1h_base = 1.0f / (1.0f + gh_base * (gh_base + rh));
        helm_mix = (0.35f + 0.65f * (1.0f - pos_tgt)) * (1.0f - 0.40f * stiff_tgt) * 0.75f;
        bordon_amt = flm_clampf((pos_tgt - 0.22f) * 1.25f, 0.0f, 1.0f) * (0.35f + 0.65f * (1.0f - 0.55f * damp_tgt)) * (0.40f + 0.60f * inharm_tgt);
        gb_wire = flm_tanf(FLM_PI * dt_b);
        a1b_wire = 1.0f / (1.0f + gb_wire * (gb_wire + 0.42f));
    } else if (mat == FL_P2D_MAT_RATTLE) {
        float dt_h = flm_clampf((80.0f + 28.0f * stiff_tgt) * inv_fs, 0.001f, 0.025f);
        float rh = 0.20f + 0.12f * damp_tgt;
        float dt_b = flm_clampf((1800.0f + 1400.0f * hard_tgt) * inv_fs, 0.01f, 0.25f);
        gh_base = flm_tanf(FLM_PI * dt_h);
        a1h_base = 1.0f / (1.0f + gh_base * (gh_base + rh));
        helm_mix = (inharm_tgt < 0.30f && pos_tgt < 0.45f) ? 0.72f * (1.0f - inharm_tgt * 2.5f) : 0.0f;
        gb_wire = flm_tanf(FLM_PI * dt_b);
        a1b_wire = 1.0f / (1.0f + gb_wire * (gb_wire + 0.34f));
    }

    for (k = 0u; k < FL_P2D_MODES; ++k) {
        float mw;
        if (mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_RATTLE) {
            static const float wc[4] = { 0.42f, 0.80f, 0.98f, 0.88f };
            mw = wc[k] * (0.65f + 0.65f * (k >= 1u ? pos_tgt : (1.0f - pos_tgt * 0.4f)));
        } else if (mat == FL_P2D_MAT_GONG) {
            static const float wg[4] = { 0.78f, 0.86f, 0.74f, 0.58f };
            mw = wg[k] * (0.70f + 0.55f * pos_tgt);
        } else if (mat == FL_P2D_MAT_GLASS || mat == FL_P2D_MAT_BRONZE || mat == FL_P2D_MAT_STEEL) {
            static const float wm[4] = { 0.72f, 0.68f, 0.62f, 0.52f };
            mw = wm[k] * ((k == 0u) ? (1.0f - 0.32f * pos_tgt) : (0.55f + 0.85f * pos_tgt));
        } else {
            mw = (k == 0u) ? 1.0f : (0.28f + 0.65f * pos_tgt) * (1.0f / (1.0f + 0.35f * (float)k));
        }
        if (k >= 2u && hard_tgt < 0.35f) {
            mw *= (0.35f + 1.85f * hard_tgt);
        }
        mode_w_a[k] = mw * mw_taper[k];
    }

    v_mg = fl_vloadu4(mg);
    v_ma1 = fl_vloadu4(ma1);
    v_mg_ma1 = fl_vmul4(v_mg, v_ma1);
    v_mode_w = fl_vload4(mode_w_a);
    v_m_two = fl_vsplat4(2.0f);
    v_m_lo4 = fl_vsplat4(-4.0f);
    v_m_hi4 = fl_vsplat4(4.0f);
    v_s1 = fl_vloadu4(v->s1);
    v_s2 = fl_vloadu4(v->s2);
    (void)zero_v;

    for (i = 0u; i < n; ++i) {
        float n_tap = fl_p2d_rng_uni(&v->rng);
        float m_raw = v->exc_env * (1.12f + 0.45f * damp_tgt) * (0.72f + 0.28f * hard_tgt * n_tap);
        float mallet_exc = m_raw - v->exc_hp_z;
        float rattle_pulse = 0.0f, bow_exc = 0.0f, mat_burst = 0.0f;
        float exc_in, mod_sum, post_noise, ms_sq, lvl_coef, g_lvl;
        float raw_l, raw_r, ar_l, ar_r, ml, mr, sum_l, sum_r, as_l, as_r, ol, or_v;
        fl_f32x4_t v3, v1, v2;

        v->exc_hp_z += 0.28f * mallet_exc;
        v->exc_env *= exc_dec;
        v->pitch_drop *= drop_dec;

        if (mat == FL_P2D_MAT_RATTLE) {
            if (v->scrape_left > 0u) {
                if (v->scrape_cd > 0u) { v->scrape_cd--; }
                else {
                    uint32_t base_gap = (uint32_t)(420.0f + 340.0f * (1.0f - pos_tgt));
                    int32_t j_gap = (int32_t)(n_tap * 110.0f);
                    rattle_pulse += (0.55f + 0.55f * hard_tgt) * v->vel01;
                    v->scrape_left--;
                    v->scrape_cd = (uint16_t)flm_clampi((int32_t)base_gap + j_gap, 180, 1100);
                }
            }
            if (v->rattle_env > 0.004f) {
                float u_rnd = 0.5f * (fl_p2d_rng_uni(&v->rng) + 1.0f);
                if (u_rnd < (0.014f + 0.042f * inharm_tgt) * v->rattle_env) {
                    rattle_pulse += (0.40f + 0.55f * hard_tgt) * v->rattle_env * (n_tap >= 0.0f ? 1.0f : -0.85f);
                }
                v->rattle_env *= rattle_dec;
            }
        }

        /* Gentle continuous bowed sustain on ringing plates while gate is held */
        if ((mat == FL_P2D_MAT_GLASS || mat == FL_P2D_MAT_STEEL || mat == FL_P2D_MAT_BRONZE || mat == FL_P2D_MAT_GONG) && ctx->gate) {
            float pitch_comp = flm_clampf(dt_v / 0.006f, 0.25f, 1.0f);
            float fric;
            v->bow_ph += dt_v;
            if (v->bow_ph >= 1.0f) { v->bow_ph -= 1.0f; }
            fric = flm_sin_turns(v->bow_ph) + 0.22f * flm_sin_turns(v->bow_ph * 2.0f) + 0.025f * n_tap;
            bow_exc = fric * 0.25f * pitch_comp * (0.0018f + 0.90f * r_q_avg) * (0.65f + 0.35f * hard_tgt);
        }

        if (mat == FL_P2D_MAT_MYLAR && pos_tgt > 0.45f && v->exc_env > 0.002f) {
            mat_burst = n_tap * v->exc_env * (pos_tgt - 0.45f) * 1.6f * (0.35f + 0.65f * inharm_tgt) * 0.85f;
        } else if ((mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_GONG) && v->exc_env > 0.002f) {
            mat_burst = n_tap * v->exc_env * (mat == FL_P2D_MAT_CYMBAL ? 0.68f : 0.30f) * (0.45f + 0.55f * hard_tgt);
        }

        exc_in = (mallet_exc + bow_exc) * v->vel01 + rattle_pulse * 0.55f;
        v->exc_grid[ix_v][iy_v] = flm_clampf(v->exc_grid[ix_v][iy_v] + (exc_in + mat_burst * 0.40f) * 0.14f, -0.5f, 0.5f);

        v3 = fl_vfma4(fl_vsplat4(exc_in), v_mode_w, fl_vsub4(fl_vsplat4(0.0f), v_s2));
        v1 = fl_vfma4(v_mg_ma1, v3, fl_vmul4(v_ma1, v_s1));
        v2 = fl_vfma4(v_mg, v1, v_s2);
        v_s1 = fl_vclamp4(fl_vsub4(fl_vmul4(v_m_two, v1), v_s1), v_m_lo4, v_m_hi4);
        v_s2 = fl_vclamp4(fl_vsub4(fl_vmul4(v_m_two, v2), v_s2), v_m_lo4, v_m_hi4);
        mod_sum = fl_vhsum4(v1);
        post_noise = mat_burst * v->vel01;

        if (mat == FL_P2D_MAT_WOODBX) {
            float hv3 = exc_in * (0.65f + 0.35f * (1.0f - pos_tgt)) - v->helm_s2;
            float hv1 = a1h_base * v->helm_s1 + gh_base * a1h_base * hv3;
            float hv2 = v->helm_s2 + gh_base * hv1;
            v->helm_s1 = flm_clampf(2.0f * hv1 - v->helm_s1, -4.0f, 4.0f);
            v->helm_s2 = flm_clampf(2.0f * hv2 - v->helm_s2, -4.0f, 4.0f);
            mod_sum += hv1 * helm_mix;
            if (bordon_amt > 0.001f) {
                float p_vel = flm_fabsf(mod_sum) + 0.35f * v->bordon_env;
                float wire_in = (p_vel > 0.025f) ? (p_vel - 0.025f) * n_tap * (0.55f + 0.75f * v->vel01) : 0.0f;
                float bv3 = wire_in - v->bordon_s2;
                float bv1 = a1b_wire * v->bordon_s1 + gb_wire * a1b_wire * bv3;
                float bv2 = v->bordon_s2 + gb_wire * bv1;
                v->bordon_s1 = flm_clampf(2.0f * bv1 - v->bordon_s1, -4.0f, 4.0f);
                v->bordon_s2 = flm_clampf(2.0f * bv2 - v->bordon_s2, -4.0f, 4.0f);
                post_noise += bv1 * bordon_amt * 0.85f;
            }
            v->bordon_env *= bordon_dec;
        } else if (mat == FL_P2D_MAT_RATTLE) {
            if (helm_mix > 0.001f) {
                float hv3 = exc_in - v->helm_s2;
                float hv1 = a1h_base * v->helm_s1 + gh_base * a1h_base * hv3;
                float hv2 = v->helm_s2 + gh_base * hv1;
                v->helm_s1 = flm_clampf(2.0f * hv1 - v->helm_s1, -4.0f, 4.0f);
                v->helm_s2 = flm_clampf(2.0f * hv2 - v->helm_s2, -4.0f, 4.0f);
                mod_sum += hv1 * helm_mix;
            }
            if (inharm_tgt >= 0.25f) {
                float bv3 = rattle_pulse * 1.45f - v->bordon_s2;
                float bv1 = a1b_wire * v->bordon_s1 + gb_wire * a1b_wire * bv3;
                float bv2 = v->bordon_s2 + gb_wire * bv1;
                v->bordon_s1 = flm_clampf(2.0f * bv1 - v->bordon_s1, -4.0f, 4.0f);
                v->bordon_s2 = flm_clampf(2.0f * bv2 - v->bordon_s2, -4.0f, 4.0f);
                post_noise += bv1 * 0.65f;
            }
        }

        ms_sq = mod_sum * mod_sum;
        lvl_coef = (ms_sq > v->rms_sq) ? 0.0075f : 0.00023f;
        v->rms_sq += lvl_coef * (ms_sq - v->rms_sq);
        g_lvl = flm_clampf(0.64f / (0.12f + flm_sqrtf(v->rms_sq)), 0.85f, 3.00f);
        raw_l = (mod_sum * g_lvl + post_noise) * (1.0f + pan_s);
        raw_r = (mod_sum * g_lvl + post_noise) * (1.0f - pan_s);
        ar_l = raw_l < 0.0f ? -raw_l : raw_l;
        ar_r = raw_r < 0.0f ? -raw_r : raw_r;
        ml = (ar_l <= 0.85f) ? raw_l : (raw_l < 0.0f ? -(0.85f + 0.15f * flm_tanhf((ar_l - 0.85f) * 6.6f)) : (0.85f + 0.15f * flm_tanhf((ar_l - 0.85f) * 6.6f)));
        mr = (ar_r <= 0.85f) ? raw_r : (raw_r < 0.0f ? -(0.85f + 0.15f * flm_tanhf((ar_r - 0.85f) * 6.6f)) : (0.85f + 0.15f * flm_tanhf((ar_r - 0.85f) * 6.6f)));

        sum_l = blk_l[i] * plate_mix + ml * modal_mix;
        sum_r = blk_r[i] * plate_mix + mr * modal_mix;
        as_l = sum_l < 0.0f ? -sum_l : sum_l;
        as_r = sum_r < 0.0f ? -sum_r : sum_r;
        ol = (as_l <= 0.55f) ? sum_l : (sum_l < 0.0f ? -(0.55f + 0.055f * flm_tanhf((as_l - 0.55f) * 18.1818f)) : (0.55f + 0.055f * flm_tanhf((as_l - 0.55f) * 18.1818f)));
        or_v = (as_r <= 0.55f) ? sum_r : (sum_r < 0.0f ? -(0.55f + 0.055f * flm_tanhf((as_r - 0.55f) * 18.1818f)) : (0.55f + 0.055f * flm_tanhf((as_r - 0.55f) * 18.1818f)));
        out_l[i] = isfinite(ol) ? flm_clampf(ol * 0.95f, -1.0f, 1.0f) : 0.0f;
        out_r[i] = isfinite(or_v) ? flm_clampf(or_v * 0.95f, -1.0f, 1.0f) : 0.0f;
    }

    fl_vstoreu4(v->s1, v_s1);
    fl_vstoreu4(v->s2, v_s2);
    for (k = 0u; k < FL_P2D_MODES; ++k) {
        v->s1[k] = fl_p2d_flushf(v->s1[k]);
        v->s2[k] = fl_p2d_flushf(v->s2[k]);
    }
    v->dc_xl = fl_p2d_flushf(v->dc_xl);
    v->dc_yl = fl_p2d_flushf(v->dc_yl);
    v->dc_xr = fl_p2d_flushf(v->dc_xr);
    v->dc_yr = fl_p2d_flushf(v->dc_yr);
    v->rms_env = fl_p2d_flushf(v->rms_env);
    v->env_gate = fl_p2d_flushf(v->env_gate);
    v->helm_s1 = fl_p2d_flushf(v->helm_s1);
    v->helm_s2 = fl_p2d_flushf(v->helm_s2);
    v->bordon_s1 = fl_p2d_flushf(v->bordon_s1);
    v->bordon_s2 = fl_p2d_flushf(v->bordon_s2);
    v->bordon_env = fl_p2d_flushf(v->bordon_env);
    v->rattle_env = fl_p2d_flushf(v->rattle_env);
}

static void plate2d_v_render(void *state, const void *shared,
                             const fl_engine_render_ctx_t *ctx,
                             float *out_l, float *out_r, uint32_t frames)
{
    fl_plate2d_voice_t *v = (fl_plate2d_voice_t *)state;
    int16_t p[8];
    uint32_t done = 0u;
    (void)shared;

    if (out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    if (v == NULL || ctx == NULL) {
        return;
    }
    if (!v->inited) {
        plate2d_v_note_on(v, NULL, ctx, 1u);
    }
    plate2d_fill_params(ctx, p);
    while (done < frames) {
        uint32_t chunk = frames - done;
        if (chunk > FL_P2D_CTL) { chunk = FL_P2D_CTL; }
        plate2d_render_chunk(v, p, ctx, out_l + done, out_r + done, chunk);
        done += chunk;
    }
}

const fl_engine_vtable_t fl_vtable_plate2d = {
    FL_ENGINE_ABI_VERSION,
    "fl.plate_2d",
    "PLATE-2D",
    0u,
    sizeof(fl_plate2d_voice_t),
    NULL,
    plate2d_v_init,
    plate2d_v_note_on,
    plate2d_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_plate2d_vtable(void)
{
    return &fl_vtable_plate2d;
}
