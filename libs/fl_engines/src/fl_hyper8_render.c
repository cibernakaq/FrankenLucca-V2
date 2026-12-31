/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 hyper8_kernel.h) */
/* Main per-voice renderer for #55 HYPER8 v2 (1x/2x HIIR OS, dual filter, DAG + FB loop). */

#include "fl_hyper8_internal.h"

#include <stddef.h>

void fl_hyper8_render_f32(const fl_h8_render_cfg_t *cfg,
                          const fl_h8_frame_in_t *in,
                          fl_h8_voice_io_t *vio,
                          float *op_pre_ws,
                          uint32_t op_pre_stride,
                          float *out_l, float *out_r, uint32_t n)
{
    uint32_t i, k;
    fl_h8_voice_state_t *x;
    float fs, inv_fs, vel01, dt_blk;
    uint32_t fs_u;
    float grp_flt1_oct = 0.0f, grp_flt2_oct = 0.0f;
    float grp_pitch_st = 0.0f, grp_fm_mod = 0.0f;
    float grp_morph_mod = 0.0f, grp_pan_mod = 0.0f;
    float lfo_flt1_oct = 0.0f, lfo_flt2_oct = 0.0f;
    float lfo_pitch_st = 0.0f, lfo_fm_mod = 0.0f;
    float lfo_morph_mod = 0.0f, lfo_pw_mod = 0.0f, lfo_amp_mod = 0.0f;
    float fm_depth_mul, shp_mod, mod_scale, morph_mod_tot;
    float amt_f[FL_H8_NOP][FL_H8_NOP];
    float outg_f[FL_H8_NOP];
    uint8_t n_mod[FL_H8_NOP];
    uint8_t src_mod[FL_H8_NOP][FL_H8_NOP];
    float self_fb_pm[FL_H8_NOP];
    int all_pan_zero, has_stereo = 0;
    float pan_width, pitch_st_tot, pitch_mul, semi_c4, inv_n;
    uint32_t base_inc, act = 0u, os_n = 1u, pre_mask;
    float g0_f[FL_H8_NOP], dg_f[FL_H8_NOP], dt_os[FL_H8_NOP], pan_l[FL_H8_NOP], pan_r[FL_H8_NOP];
    uint32_t inc_os_u32[FL_H8_NOP], inc_1x_u32[FL_H8_NOP];
    uint8_t band_s[FL_H8_NOP], has_fb[FL_H8_NOP];
    float fb_drv_k[FL_H8_NOP], fb_gain_k[FL_H8_NOP], mod_taper_k[FL_H8_NOP];
    float inv_dt_os[FL_H8_NOP], nyq_bl_k[FL_H8_NOP];
    const int16_t *wt_ptr[FL_H8_NOP];
    float kfb_norm, env01, m_cut_oct, c1_raw, c2_raw;
    fl_h8_flt1_coeff_t flt1_c;
    uint8_t flt2_mode, flt_route;
    float f2_G = 0.0f, f2_G2 = 0.0f, f2_G3 = 0.0f, f2_inv_den = 1.0f;
    float f2_k = 0.0f, f2_drv = 1.0f, f2_comp = 1.0f, flt_mix01;
    float pw_eff, amp0, amp1, d_amp, vfs_scale, lfo_amp_mul, gain_f;
    float fade_f = 1.0f, fade_df = 0.0f;
    FL_ALIGN16 float outg_l[FL_H8_NOP], outg_r[FL_H8_NOP];
    FL_ALIGN16 float g_cur_a[FL_H8_NOP], dg_a[FL_H8_NOP], y_a[FL_H8_NOP];
    uint8_t is_pre[FL_H8_NOP];
    fl_h8_dag_ctx_t dc;
    fl_f32x4_t v_ol0, v_ol1, v_or0, v_or1, v_dg0, v_dg1, v_y_lo, v_y_hi, v_g0, v_g1;

    if (cfg == NULL || in == NULL || vio == NULL || vio->vs == NULL ||
        op_pre_ws == NULL || out_l == NULL || out_r == NULL ||
        n == 0u || op_pre_stride < n * 2u) {
        return;
    }

    x = vio->vs;
    fs = in->fs;
    inv_fs = 1.0f / fs;
    fs_u = (uint32_t)fs;
    vel01 = in->vel01;
    dt_blk = (float)n * inv_fs;

    /* 1. 5 Assignable Group DAHDSRs */
    for (k = 0u; k < FL_H8_GRP_ENV_N; ++k) {
        const fl_h8_grp_env_t *ge = &cfg->grp_env[k];
        uint8_t adsr_g[4];
        int32_t eq15;
        float ev, val;
        if (ge->dst == FL_H8G_DST_NONE || ge->amt == 0) {
            x->grp_g[k] = 0.0f;
            continue;
        }
        adsr_g[0] = ge->atk; adsr_g[1] = ge->dec; adsr_g[2] = ge->sus; adsr_g[3] = ge->rel;
        eq15 = fl_h8_dahdsr_step(&x->grp_env[k], &x->grp_st[k], &x->grp_tmr[k],
                                 adsr_g, ge->delay, ge->hold, 0u, 0u, 0u, in->gate,
                                 fs_u, in->block_ctl, cfg->env_lin_fn, cfg->env_exp_fn);
        ev = (float)eq15 * (1.0f / 32768.0f);
        if (ge->vel_sens) {
            ev *= 1.0f - ((float)ge->vel_sens * (1.0f / 127.0f)) * (1.0f - vel01);
        }
        x->grp_g[k] = ev;
        val = ev * ((float)ge->amt * (1.0f / 63.0f));
        switch (ge->dst) {
        case FL_H8G_DST_FLT1_CUT:   grp_flt1_oct  += val * 4.0f;  break;
        case FL_H8G_DST_FLT2_CUT:   grp_flt2_oct  += val * 4.0f;  break;
        case FL_H8G_DST_PITCH:      grp_pitch_st  += val * 12.0f; break;
        case FL_H8G_DST_FM_DEPTH:   grp_fm_mod    += val * 1.25f; break;
        case FL_H8G_DST_FOLD_MORPH: grp_morph_mod += val * 0.50f; break;
        case FL_H8G_DST_PAN_WIDTH:  grp_pan_mod   += val * 1.00f; break;
        default: break;
        }
    }

    /* 2. 3 Per-Voice Polyphonic LFOs */
    for (k = 0u; k < FL_H8_LFO_N; ++k) {
        const fl_h8_lfo_t *lf = &cfg->lfo[k];
        float hz, nph, raw, val;
        if (lf->dst == FL_H8L_DST_NONE || lf->depth == 0) {
            x->lfo_val[k] = 0.0f;
            continue;
        }
        hz = 0.05f * flm_exp2f((float)lf->rate * (9.12f / 127.0f));
        nph = x->lfo_ph[k] + hz * dt_blk;
        if (nph >= 1.0f) {
            nph -= flm_floorf(nph);
            x->lfo_prev[k] = x->lfo_sh[k];
            x->lfo_rnd[k] = x->lfo_rnd[k] * 1664525u + 1013904223u;
            x->lfo_sh[k] = ((float)(int32_t)(x->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
        }
        x->lfo_ph[k] = nph;
        if (lf->fade_in == 0u) {
            x->lfo_fade[k] = 1.0f;
        } else {
            float fade_s = 0.02f + ((float)lf->fade_in * (1.0f / 127.0f)) * 3.98f;
            x->lfo_fade[k] = flm_minf(1.0f, x->lfo_fade[k] + dt_blk / fade_s);
        }
        raw = fl_h8_lfo_eval_shape(lf, cfg->lfo3_step, nph, x->lfo_sh[k], x->lfo_prev[k]);
        val = raw * ((float)lf->depth * (1.0f / 63.0f)) * x->lfo_fade[k];
        x->lfo_val[k] = val;
        switch (lf->dst) {
        case FL_H8L_DST_FLT1_CUT: lfo_flt1_oct  += val * 3.0f;  break;
        case FL_H8L_DST_FLT2_CUT: lfo_flt2_oct  += val * 3.0f;  break;
        case FL_H8L_DST_PITCH:    lfo_pitch_st  += val * 2.0f;  break;
        case FL_H8L_DST_FM_DEPTH: lfo_fm_mod    += val * 0.85f; break;
        case FL_H8L_DST_MORPH:    lfo_morph_mod += val * 0.50f; break;
        case FL_H8L_DST_PW_SYNC:  lfo_pw_mod    += val * 48.0f; break;
        case FL_H8L_DST_AMP:      lfo_amp_mod   += val * 0.45f; break;
        default: break;
        }
    }

    /* 3. Resolve Mod Matrix & Carrier Gains */
    fm_depth_mul = flm_clampf(1.0f + grp_fm_mod + lfo_fm_mod, 0.0f, 3.0f);
    shp_mod = in->has_mod
            ? flm_clampf(((float)((in->mod_shape - (64 << 8)) >> 8) + (float)(in->mod_cutoff >> 8)) * (1.0f / 64.0f), -0.92f, 0.98f)
            : 0.0f;
    mod_scale = flm_clampf((1.0f + shp_mod) * fm_depth_mul, 0.0f, 3.5f);
    morph_mod_tot = grp_morph_mod + lfo_morph_mod;

    if (flm_fabsf(morph_mod_tot) > 1e-3f && !cfg->active_custom) {
        float morph01 = flm_clampf((float)cfg->e_cache[1] * (1.0f / 127.0f) + morph_mod_tot, 0.0f, 1.0f);
        float m_pos = morph01 * (float)(FL_H8_MORPH_SLOTS - 1u);
        uint32_t sl0 = (uint32_t)m_pos;
        float frac, modk, fbk;
        uint32_t a0, a1;
        if (sl0 >= FL_H8_MORPH_SLOTS - 1u) { sl0 = FL_H8_MORPH_SLOTS - 2u; }
        frac = m_pos - (float)sl0;
        a0 = cfg->morph_algs[sl0] % FL_H8_NALG;
        a1 = cfg->morph_algs[sl0 + 1u] % FL_H8_NALG;
        modk = (float)flm_clampi((int32_t)cfg->e_cache[2], 0, 127) * (1.0f / 64.0f);
        fbk = (float)flm_clampi((int32_t)cfg->e_cache[3], -64, 63);
        for (k = 0u; k < FL_H8_NOP; ++k) {
            float c0 = ((FL_H8_ALGS[a0][8] >> k) & 1u) ? 100.0f : (float)cfg->direct_out[k];
            float c1 = ((FL_H8_ALGS[a1][8] >> k) & 1u) ? 100.0f : (float)cfg->direct_out[k];
            uint8_t alg_mask = (uint8_t)(FL_H8_ALGS[a0][k] | FL_H8_ALGS[a1][k]);
            uint32_t s;
            outg_f[k] = flm_clampf((c0 + (c1 - c0) * frac) * (1.0f / 127.0f), 0.0f, 1.0f);
            n_mod[k] = 0u;
            self_fb_pm[k] = 0.0f;
            if (alg_mask || cfg->active_custom) {
                for (s = 0u; s < FL_H8_NOP; ++s) {
                    float w0, w1, w;
                    if (!((alg_mask >> s) & 1u) && cfg->mat[k][s] == 0u) { continue; }
                    w0 = ((FL_H8_ALGS[a0][k] >> s) & 1u) ? (s == k ? 46.0f : 96.0f) : 0.0f;
                    w1 = ((FL_H8_ALGS[a1][k] >> s) & 1u) ? (s == k ? 46.0f : 96.0f) : 0.0f;
                    w = w0 + (w1 - w0) * frac;
                    if (cfg->mat[k][s]) { w = 0.5f * (w + (float)cfg->mat[k][s]); }
                    if (s == k) {
                        if (w > 0.0f) { self_fb_pm[k] = flm_clampf(w + fbk, 0.0f, 140.0f) * (1.0f / 256.0f); }
                    } else {
                        w *= modk;
                        if (w > 0.5f) {
                            src_mod[k][n_mod[k]] = (uint8_t)s;
                            amt_f[k][n_mod[k]++] = flm_clampf(w * 2.5f * (1.0f / 256.0f) * mod_scale, 0.0f, 3.2f);
                        }
                    }
                }
            }
        }
    } else {
        for (k = 0u; k < FL_H8_NOP; ++k) {
            uint32_t j;
            outg_f[k] = (float)cfg->outg[k] * (1.0f / 32512.0f);
            n_mod[k] = 0u;
            self_fb_pm[k] = 0.0f;
            for (j = 0u; j < cfg->n_src[k]; ++j) {
                uint32_t s = cfg->src[k][j];
                if (s == k) {
                    self_fb_pm[k] = (float)cfg->amt[k][j] * (1.0f / 256.0f);
                } else {
                    src_mod[k][n_mod[k]] = (uint8_t)s;
                    amt_f[k][n_mod[k]++] = (float)cfg->amt[k][j] * (1.0f / 256.0f) * mod_scale;
                }
            }
        }
    }

    /* 4. 8 Operator DAHDSRs, Pan & Phase Increments */
    all_pan_zero = (cfg->v2_flags & 1u) ? 0 : 1;
    if (all_pan_zero) {
        for (k = 0u; k < FL_H8_NOP; ++k) {
            if (cfg->op[k].pan != 0u) { all_pan_zero = 0; break; }
        }
    }
    pan_width = flm_clampf(1.0f + grp_pan_mod, 0.0f, 2.0f);
    pitch_st_tot = grp_pitch_st + lfo_pitch_st;
    pitch_mul = (flm_fabsf(pitch_st_tot) > 1e-4f)
              ? flm_exp2f(flm_clampf(pitch_st_tot * (1.0f / 12.0f), -4.0f, 4.0f))
              : 1.0f;
    base_inc = in->base_inc;
    semi_c4 = in->note - 60.0f;
    inv_n = 1.0f / (float)n;

    for (k = 0u; k < FL_H8_NOP; ++k) {
        const fl_h8_op_t *op = &cfg->op[k];
        int32_t e_q15 = fl_h8_dahdsr_step(&vio->env[k], &vio->st[k], &vio->env_tmr[k],
                                          cfg->adsr[k], op->delay, op->hold,
                                          op->env_loop, op->env_quant, op->dec_shape,
                                          in->gate, fs_u, in->block_ctl,
                                          cfg->env_lin_fn, cfg->env_exp_fn);
        int32_t lv = (int32_t)op->level;
        float g;
        uint32_t inc_1x;
        if (outg_f[k] <= 0.01f) { lv += cfg->elvl_bias; }
        g = (float)cfg->op_lvl_lut[flm_clampi(lv, 0, 127)] * (1.0f / 32768.0f);
        g *= (float)e_q15 * (1.0f / 32768.0f);
        if (op->vel_sens) {
            float vs_w = (outg_f[k] > 0.01f) ? 0.22f : 0.85f;
            g *= 1.0f - ((float)op->vel_sens * (1.0f / 127.0f)) * (1.0f - vel01) * vs_w;
        }
        if (op->kbd_scale != 0) {
            g *= flm_exp2f(flm_clampf((float)op->kbd_scale * (1.0f / 64.0f) * (semi_c4 * (1.0f / 12.0f)) * 0.5f, -3.0f, 1.5f));
        }

        g0_f[k] = x->g_f[k];
        dg_f[k] = (g - g0_f[k]) * inv_n;
        x->g_f[k] = g;
        vio->g[k] = (int32_t)(g * 32768.0f);

        if (all_pan_zero) {
            pan_l[k] = 1.0f;
            pan_r[k] = 1.0f;
        } else {
            float pan_norm = flm_clampf(0.5f + (((float)op->pan - 64.0f) * (1.0f / 63.0f)) * 0.5f * pan_width, 0.0f, 1.0f);
            float ang = pan_norm * (0.5f * FLM_PI);
            pan_l[k] = flm_cosf(ang) * 1.41421356f;
            pan_r[k] = flm_sinf(ang) * 1.41421356f;
            if (outg_f[k] > 0.001f && flm_fabsf(pan_l[k] - pan_r[k]) > 1e-3f) {
                has_stereo = 1;
            }
        }

        if (cfg->mode[k] & 0x80u) {
            float f_hz = 25.0f * flm_exp2f((float)op->coarse * 0.28f + (float)op->fine * 0.0028f);
            f_hz = flm_clampf(f_hz * pitch_mul, 10.0f, fs * 0.42f);
            inc_1x = (uint32_t)((f_hz * inv_fs) * 4294967296.0f);
        } else {
            double r_tot = ((double)base_inc * (double)cfg->ratio[k] / 65536.0) * (double)pitch_mul;
            if (r_tot > (double)0x7FFFFFFFu) { r_tot = (double)0x7FFFFFFFu; }
            inc_1x = (uint32_t)r_tot;
        }
        inc_1x_u32[k] = inc_1x;
        inc_os_u32[k] = inc_1x >> 1u;
        dt_os[k] = flm_clampf((float)inc_os_u32[k] * (1.0f / 4294967296.0f), 1e-6f, 0.44f);
        band_s[k] = (cfg->mip_band_fn != NULL) ? cfg->mip_band_fn(inc_os_u32[k]) : 0u;

        if (g0_f[k] > 1e-5f || g > 1e-5f) {
            act |= (1u << k);
        } else {
            vio->ph[k] += inc_1x * n;
            x->y1_f[k] = 0.0f;
            x->y2_f[k] = 0.0f;
        }
    }

    kfb_norm = cfg->kfb_norm;
    {
        uint32_t used = 0u, pass;
        for (k = 0u; k < FL_H8_NOP; ++k) {
            if (outg_f[k] > 0.001f) { used |= (1u << k); }
        }
        for (pass = 0u; pass < 3u; ++pass) {
            for (k = 0u; k < FL_H8_NOP; ++k) {
                if ((used >> k) & 1u) {
                    uint32_t j;
                    for (j = 0u; j < n_mod[k]; ++j) {
                        used |= (1u << src_mod[k][j]);
                    }
                }
            }
        }
        if (kfb_norm > 0.0f) { used = 0xFFu; }
        act &= used;
    }

    for (k = 0u; k < FL_H8_NOP; ++k) {
        uint8_t nw = 0u;
        uint32_t j;
        if (!((act >> k) & 1u) || (cfg->mode[k] & 7u) == FL_H8M_SYNC) { continue; }
        for (j = 0u; j < n_mod[k]; ++j) {
            uint32_t q = src_mod[k][j];
            if (flm_fabsf(amt_f[k][j]) > 1e-7f && (((act >> q) & 1u) || x->y1_f[q] != 0.0f)) {
                src_mod[k][nw] = (uint8_t)q;
                amt_f[k][nw] = amt_f[k][j];
                nw++;
            }
        }
        n_mod[k] = nw;
    }

    if (kfb_norm > 0.0f) { os_n = 2u; }
    for (k = 0u; k < FL_H8_NOP; ++k) {
        if ((act >> k) & 1u) {
            uint32_t md = cfg->mode[k] & 7u;
            if (md == FL_H8M_FM || (md == FL_H8M_PM && n_mod[k] > 0u) || md >= FL_H8M_PW ||
                self_fb_pm[k] > 0.0f || cfg->op[k].fb_amt > 0u) {
                os_n = 2u;
                break;
            }
        }
    }
    if (os_n == 1u) {
        for (k = 0u; k < FL_H8_NOP; ++k) {
            inc_os_u32[k] = inc_1x_u32[k];
            dt_os[k] = flm_clampf((float)inc_1x_u32[k] * (1.0f / 4294967296.0f), 1e-6f, 0.44f);
            band_s[k] = (cfg->mip_band_fn != NULL) ? cfg->mip_band_fn(inc_1x_u32[k]) : 0u;
        }
    }

    /* 5. Dual Filter Coefficients */
    env01 = (float)vio->env[0] * (1.0f / 16777216.0f);
    m_cut_oct = in->has_mod ? ((float)(in->mod_cutoff >> 8) * (1.0f / 32.0f)) : 0.0f;
    c1_raw = (float)cfg->flt_cut * (1.0f / 127.0f);
    c2_raw = (float)cfg->flt2_cut * (1.0f / 127.0f);
    if (!x->flt_slew_init) {
        x->f1_cut_prev = c1_raw;
        x->f2_cut_prev = c2_raw;
        x->flt_slew_init = 1u;
    } else {
        x->f1_cut_prev += 0.45f * (c1_raw - x->f1_cut_prev);
        x->f2_cut_prev += 0.45f * (c2_raw - x->f2_cut_prev);
    }

    fl_h8_flt1_calc(cfg->flt_mode, x->f1_cut_prev,
                    flm_clampf((float)cfg->flt_res * (1.0f / 127.0f), 0.0f, 0.92f),
                    ((float)cfg->flt_env * (1.0f / 127.0f)) * env01 * 4.0f,
                    m_cut_oct + grp_flt1_oct + lfo_flt1_oct, fs, &flt1_c);

    flt2_mode = (uint8_t)(cfg->flt2_mode % FL_H8_FLT2_N);
    if (flt2_mode != FL_H8_FLT2_BYPASS) {
        float c2_norm = x->f2_cut_prev;
        float e2_oct = ((float)cfg->flt2_env * (1.0f / 127.0f)) * env01 * 4.2f;
        float fc2 = flm_clampf(110.0f * flm_exp2f(flm_clampf(c2_norm * 7.2f + e2_oct + m_cut_oct + grp_flt2_oct + lfo_flt2_oct, 0.0f, 8.2f)),
                               45.0f, fs * 0.42f);
        float g2 = flm_tanf(FLM_PI * fc2 * inv_fs);
        float f2_G4;
        f2_G = g2 / (1.0f + g2);
        f2_G2 = f2_G * f2_G;
        f2_G3 = f2_G2 * f2_G;
        f2_G4 = f2_G3 * f2_G;
        f2_k = 3.85f * flm_clampf((float)cfg->flt2_res * (1.0f / 127.0f), 0.0f, 0.96f);
        f2_inv_den = 1.0f / (1.0f + f2_k * f2_G4);
        f2_drv = 1.0f + 2.8f * ((float)cfg->flt2_drive * (1.0f / 127.0f));
        f2_comp = 1.0f / (1.0f + 0.36f * (f2_drv - 1.0f));
    }

    flt_route = (uint8_t)(cfg->flt_route % FL_H8_FLT_ROUTE_N);
    flt_mix01 = (float)cfg->flt_mix * (1.0f / 127.0f);
    if (flt_route == FL_H8_FLT_SERIES && cfg->flt_mix == 0u) { flt_mix01 = 1.0f; }

    pw_eff = flm_clampf((float)cfg->pw_bias + lfo_pw_mod, 0.0f, 127.0f);
    amp0 = in->amp0;
    amp1 = in->amp1;
    d_amp = (amp1 - amp0) * inv_n;
    vfs_scale = in->vfs_scale;
    lfo_amp_mul = flm_clampf(1.0f + lfo_amp_mod, 0.05f, 1.45f);
    gain_f = cfg->gain_f;

    for (k = 0u; k < FL_H8_NOP; ++k) {
        uint8_t fba = cfg->op[k].fb_amt;
        uint32_t wv = cfg->wave[k];
        if (self_fb_pm[k] > 0.0f || fba > 0u || kfb_norm > 0.0f) {
            float op_fb01 = (float)fba * (1.0f / 127.0f);
            float nyq_taper = (dt_os[k] > 0.06f) ? flm_clampf((0.40f - dt_os[k]) / 0.34f, 0.14f, 1.0f) : 1.0f;
            float fg = (self_fb_pm[k] + op_fb01 * 0.88f + kfb_norm * 0.55f) * nyq_taper;
            has_fb[k] = (fg > 1e-6f) ? 1u : 0u;
            fb_drv_k[k] = 1.0f + 2.4f * op_fb01 + 1.4f * kfb_norm;
            fb_gain_k[k] = fg;
        } else {
            has_fb[k] = 0u;
            fb_drv_k[k] = 1.0f;
            fb_gain_k[k] = 0.0f;
        }
        mod_taper_k[k] = (dt_os[k] > 0.08f) ? flm_clampf((0.42f - dt_os[k]) / 0.34f, 0.15f, 1.0f) : 1.0f;
        inv_dt_os[k] = 1.0f / dt_os[k];
        wt_ptr[k] = (cfg->ext_wt != NULL && wv >= FL_H8_EXT_WT_OFF && wv < FL_H8W_N &&
                     (wv < FL_H8W_NOISE_LP || wv > FL_H8W_NOISE_VELV))
                  ? cfg->ext_wt[wv - FL_H8_EXT_WT_OFF] : NULL;
        nyq_bl_k[k] = (dt_os[k] > 0.05f && (cfg->mode[k] & 7u) != FL_H8M_FM)
                    ? flm_clampf((dt_os[k] - 0.05f) * 3.8f, 0.0f, 0.88f) : 0.0f;
        outg_l[k] = has_stereo ? (outg_f[k] * pan_l[k]) : outg_f[k];
        outg_r[k] = has_stereo ? (outg_f[k] * pan_r[k]) : outg_f[k];
        g_cur_a[k] = g0_f[k];
        dg_a[k] = dg_f[k];
        y_a[k] = 0.0f;
    }

    if (x->fade_pos < x->fade_len && x->fade_len > 0u) {
        float inv_fl = 1.0f / (float)x->fade_len;
        fade_f = (float)x->fade_pos * inv_fl;
        fade_df = inv_fl;
    }

    dc.cfg = cfg; dc.in = in; dc.vio = vio;
    dc.n_mod = n_mod; dc.src_mod = src_mod; dc.amt_f = amt_f;
    dc.has_fb = has_fb; dc.g0_f = g0_f; dc.dg_f = dg_f;
    dc.inc_os_u32 = inc_os_u32; dc.dt_os = dt_os; dc.inv_dt_os = inv_dt_os;
    dc.band_s = band_s; dc.mod_taper_k = mod_taper_k; dc.nyq_bl_k = nyq_bl_k;
    dc.wt_ptr = wt_ptr; dc.outg_l = outg_l; dc.outg_r = outg_r;
    dc.flt1_c = &flt1_c; dc.flt2_mode = flt2_mode;
    dc.f2_G = f2_G; dc.f2_G2 = f2_G2; dc.f2_G3 = f2_G3;
    dc.f2_inv_den = f2_inv_den; dc.f2_k = f2_k; dc.f2_drv = f2_drv; dc.f2_comp = f2_comp;
    dc.flt_route = flt_route; dc.flt_mix01 = flt_mix01;
    dc.act = act; dc.os_n = os_n; dc.has_stereo = has_stereo;
    dc.gain_f = gain_f; dc.amp0 = amp0; dc.d_amp = d_amp;
    dc.vfs_scale = vfs_scale; dc.lfo_amp_mul = lfo_amp_mul;
    dc.fade_f = &fade_f; dc.fade_df = &fade_df;
    dc.op_pre_ws = op_pre_ws; dc.op_pre_stride = op_pre_stride; dc.n = n;

    pre_mask = fl_h8_dag_prerender(&dc, is_pre);
    if ((act & ~pre_mask) == 0u) {
        fl_h8_dag_reduce_all_pre(&dc, is_pre, out_l, out_r);
        return;
    }

    v_ol0 = fl_vload4(&outg_l[0]); v_ol1 = fl_vload4(&outg_l[4]);
    v_or0 = fl_vload4(&outg_r[0]); v_or1 = fl_vload4(&outg_r[4]);
    v_dg0 = fl_vload4(&dg_a[0]);   v_dg1 = fl_vload4(&dg_a[4]);
    v_y_lo = fl_vsplat4(-1.5f);    v_y_hi = fl_vsplat4(1.5f);
    v_g0 = fl_vload4(&g_cur_a[0]); v_g1 = fl_vload4(&g_cur_a[4]);

    for (i = 0u; i < n; ++i) {
        float lo_os_l[2] = {0.0f, 0.0f}, lo_os_r[2] = {0.0f, 0.0f};
        float hi_os_l[2] = {0.0f, 0.0f}, hi_os_r[2] = {0.0f, 0.0f};
        uint32_t os;
        float amp_cur;

        if (i > 0u) {
            v_g0 = fl_vadd4(v_g0, v_dg0);
            v_g1 = fl_vadd4(v_g1, v_dg1);
            fl_vstore4(&g_cur_a[0], v_g0);
            fl_vstore4(&g_cur_a[4], v_g1);
        }

        for (os = 0u; os < os_n; ++os) {
            uint32_t os_idx = i * os_n + os;
            fl_f32x4_t vy0, vy1;
            float ll, hl;

            for (k = FL_H8_NOP; k-- > 0u;) {
                uint32_t ph_u, md, ph_eval, j;
                float acc = 0.0f, sb = 0.0f, dt_eval, w;

                if (!((act >> k) & 1u)) {
                    y_a[k] = 0.0f;
                    continue;
                }
                if (is_pre[k]) {
                    y_a[k] = op_pre_ws[(size_t)k * (size_t)op_pre_stride + os_idx];
                    continue;
                }
                ph_u = vio->ph[k];
                md = cfg->mode[k] & 7u;
                dt_eval = dt_os[k];
                ph_eval = ph_u;

                for (j = 0u; j < n_mod[k]; ++j) {
                    uint32_t q = src_mod[k][j];
                    float in_q = (q > k) ? y_a[q] : x->y1_f[q];
                    acc += in_q * amt_f[k][j];
                }

                if (has_fb[k]) {
                    float self_s = 0.5f * (x->y1_f[k] + x->y2_f[k]);
                    float fb_raw = (kfb_norm > 0.0f) ? (0.75f * self_s + 0.25f * x->y1_f[k ^ 1u]) : self_s;
                    acc += fl_h8_softclip_adaa2_4f(fb_raw * fb_drv_k[k], x->fb_adaa[k]) * fb_gain_k[k];
                }

                if (md == FL_H8M_FM) {
                    float dt_inst = flm_clampf(dt_os[k] * (1.0f + acc * 1.15f * mod_taper_k[k]), -0.45f, 0.45f);
                    dt_eval = flm_fabsf(dt_inst);
                    vio->ph[k] = ph_u + (uint32_t)(int32_t)(dt_inst * 4294967296.0f);
                } else if (md == FL_H8M_SYNC) {
                    uint32_t m_q = n_mod[k] ? src_mod[k][0] : k;
                    float m_sig = (m_q > k) ? y_a[m_q] : x->y1_f[m_q];
                    if (n_mod[k] && m_sig >= 0.0f && x->sync_prev[k] < 0.0f) {
                        float denom = m_sig - x->sync_prev[k];
                        float frac = (denom > 1e-6f) ? flm_clampf(m_sig / denom, 0.0f, 1.0f) : 0.0f;
                        float rem = 1.0f - frac;
                        float ph_aft = dt_os[k] * frac;
                        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
                        uint32_t ph_bef_u = (uint32_t)(fl_h8_wrap01_f32(ph01 - ph_aft) * 4294967296.0f);
                        float step = fl_h8_wave_eval_f32(cfg->wave[k], 0u, dt_os[k], band_s[k], vio->rnd, &x->n_lp[k],
                                                         cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx)
                                   - fl_h8_wave_eval_f32(cfg->wave[k], ph_bef_u, dt_os[k], band_s[k], vio->rnd, &x->n_lp[k],
                                                         cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                        sb = -0.5f * step * (rem * rem);
                        ph_u = (uint32_t)(ph_aft * 4294967296.0f);
                        ph_eval = ph_u;
                    }
                    x->sync_prev[k] = m_sig;
                    vio->ph[k] = ph_u + inc_os_u32[k];
                } else if (md >= FL_H8M_PW && md <= FL_H8M_PD3) {
                    float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
                    ph_eval = (uint32_t)(fl_h8_warp_phase_f32(md, ph01, acc, pw_eff, dt_os[k], inv_dt_os[k]) * 4294967296.0f);
                    vio->ph[k] = ph_u + inc_os_u32[k];
                } else {
                    ph_eval = ph_u + (uint32_t)(int32_t)(acc * (0.48f * 4294967296.0f) * mod_taper_k[k]);
                    vio->ph[k] = ph_u + inc_os_u32[k];
                }

                if (in->ws_on && md != FL_H8M_FM) {
                    float w0 = fl_h8_wave_eval_f32((uint32_t)(in->ws0 % FL_H8W_N), ph_eval, dt_eval, band_s[k],
                                                    vio->rnd, &x->n_lp[k], cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                    float w1 = fl_h8_wave_eval_f32((uint32_t)(in->ws1 % FL_H8W_N), ph_eval, dt_eval, band_s[k],
                                                    vio->rnd, &x->n_lp[k], cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                    w = w0 + in->wmu * (w1 - w0);
                } else {
                    const int16_t *T = wt_ptr[k];
                    if (T != NULL && md != FL_H8M_FM) {
                        uint32_t i0 = ph_eval >> 24;
                        uint32_t i1 = (i0 + 1u) & 255u;
                        float mu = (float)((ph_eval >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
                        float a = (float)T[i0];
                        w = (a + ((float)T[i1] - a) * mu) * (1.0f / 32768.0f);
                        if (nyq_bl_k[k] > 0.0f) {
                            float s = flm_sin_pi((float)(int32_t)ph_eval * (FLM_TAU * (1.0f / 4294967296.0f)));
                            w += nyq_bl_k[k] * (s - w);
                        }
                    } else if (cfg->wave[k] == FL_H8W_SINE) {
                        w = flm_sin_pi((float)(int32_t)ph_eval * (FLM_TAU * (1.0f / 4294967296.0f)));
                    } else {
                        w = fl_h8_wave_eval_f32(cfg->wave[k], ph_eval, dt_eval, band_s[k], vio->rnd, &x->n_lp[k],
                                                cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                    }
                }
                if (sb != 0.0f) {
                    w = flm_clampf(w + sb, -1.0f, 1.0f);
                }
                y_a[k] = w * g_cur_a[k];
            }

            vy0 = fl_vload4(&y_a[0]);
            vy1 = fl_vload4(&y_a[4]);
            fl_vstoreu4(&x->y2_f[0], fl_vloadu4(&x->y1_f[0]));
            fl_vstoreu4(&x->y2_f[4], fl_vloadu4(&x->y1_f[4]));
            fl_vstoreu4(&x->y1_f[0], fl_vclamp4(vy0, v_y_lo, v_y_hi));
            fl_vstoreu4(&x->y1_f[4], fl_vclamp4(vy1, v_y_lo, v_y_hi));

            ll = fl_vhsum4(fl_vmul4(vy0, v_ol0));
            hl = fl_vhsum4(fl_vmul4(vy1, v_ol1));
            if (flt_route == FL_H8_FLT_SPLIT_OP_03_47) {
                lo_os_l[os] = ll;
                hi_os_l[os] = hl;
                if (has_stereo) {
                    lo_os_r[os] = fl_vhsum4(fl_vmul4(vy0, v_or0));
                    hi_os_r[os] = fl_vhsum4(fl_vmul4(vy1, v_or1));
                } else {
                    lo_os_r[os] = ll;
                    hi_os_r[os] = hl;
                }
            } else {
                lo_os_l[os] = ll + hl;
                if (has_stereo) {
                    lo_os_r[os] = fl_vhsum4(fl_vmul4(vy0, v_or0)) + fl_vhsum4(fl_vmul4(vy1, v_or1));
                } else {
                    lo_os_r[os] = lo_os_l[os];
                }
            }
        }

        amp_cur = (amp0 + d_amp * (float)i) * vfs_scale * lfo_amp_mul;
        fl_h8_finish_sample(x, &flt1_c, flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                            f2_drv, f2_comp, flt_route, cfg->flt_mix, flt_mix01,
                            os_n, has_stereo, gain_f, amp_cur, fade_f,
                            lo_os_l, lo_os_r, hi_os_l, hi_os_r, &out_l[i], &out_r[i]);
        if (fade_df > 0.0f) {
            fade_f += fade_df;
            if (fade_f >= 1.0f) { fade_f = 1.0f; fade_df = 0.0f; }
        }
    }
    if (x->fade_pos < x->fade_len) {
        uint32_t np_pos = (uint32_t)x->fade_pos + n;
        x->fade_pos = (np_pos > x->fade_len) ? x->fade_len : (uint16_t)np_pos;
    }
}
