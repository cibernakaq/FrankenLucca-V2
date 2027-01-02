/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 voxpro_kernel.h) */
/* #52 VOX PRO v2 DSP core: parallel 4-lane SIMD formant SVF bank + FOF + vocal registers. */

#include "fl_voxpro_internal.h"

#include <math.h>
#include <string.h>

void fl_vxp2_default_cfg(fl_vxp2_cfg_t *cfg)
{
    if (cfg != NULL) {
        memset(cfg, 0, sizeof(*cfg));
    }
}

void fl_vxp2_note_on(fl_vxp2_voice_t *vs, const fl_vxp2_cfg_t *cfg,
                     const fl_orig_voice_in_t *in, uint32_t age,
                     uint32_t ti, uint32_t vi)
{
    fl_vxp2_cfg_t dflt;
    float hum;
    if (vs == NULL || in == NULL) { return; }
    if (cfg == NULL) {
        fl_vxp2_default_cfg(&dflt);
        cfg = &dflt;
    }
    memset(vs, 0, sizeof(*vs));
    vs->rng = (age * 2654435761u) ^ ((uint32_t)in->note * 1597334677u)
            ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x56505832u;
    hum = (float)cfg->humanize * (1.0f / 127.0f);
    if (cfg->poly_mode >= FL_VXP2_POLY_SATB && hum < 0.32f) { hum = 0.32f; }
    vs->vib_ph = (float)(fl_vxp_rng(&vs->rng) & 0xFFFFu) * (1.0f / 65536.0f);
    vs->drift_ph = (float)(fl_vxp_rng(&vs->rng) & 0xFFFFu) * (1.0f / 65536.0f);
    vs->drift_g0 = fl_vxp2_bipo(&vs->rng);
    vs->drift_g1 = fl_vxp2_bipo(&vs->rng);
    vs->stagger_sec = (vi > 0u && hum > 0.05f)
                    ? (0.0012f + 0.0075f * hum * ((float)(fl_vxp_rng(&vs->rng) & 255u) * (1.0f / 255.0f)))
                    : 0.0f;
    vs->dip_q = in->p[2] ? 1.0f : 0.0f;
    vs->rms_env = 0.008f;
    vs->fof_e1 = 1.0f;
    vs->fof_e2 = 1.0f;
    vs->inited = 1u;
    fl_tpt_smooth_snap(&vs->sm_tilt, 2600.0f);
    fl_tpt_smooth_snap(&vs->sm_oq, 0.54f);
}

void fl_vxp2_render_core(fl_vxp2_voice_t *vs, const fl_vxp2_cfg_t *cfg,
                         const fl_orig_voice_in_t *in,
                         float f0_base_hz, float amp0, float amp1,
                         float mw01, uint32_t act_voices, uint32_t ti, uint32_t vi,
                         float *out_l, float *out_r, uint32_t n)
{
    static const float BASE_W[5] = { 1.00f, 0.76f, 0.52f, 0.24f, 0.10f };
    static const FL_ALIGN16 float FS_PAN[4] = { 0.0f, -0.22f, 0.22f, -0.35f };
    fl_vxp2_cfg_t dflt;
    uint32_t i, k, base_tract, eff_tract, reg, artic;
    float vow_base, fshft_p, fs, inv_fs, block_sec, poly_comp;
    int32_t glide_p, nasal_p, cons_p, growl_p, choir_p;
    uint8_t vel_u8;
    float t_el, f_target[5], cons01, cons_dur, u_cons, locus_w;
    float mel_scale, mel_in_st = 0.0f, mel_out_st = 0.0f, rel_vib_boost = 1.0f, rel_falsetto_blend = 0.0f;
    float hum, det_cents, vib_hz, vib_depth_st, vib_delay_sec, vib_tgt;
    float tract_scl, shft_scl, total_scl, bw_scl, f0_est;
    float f_hz[5], bw_hz[5], f_w[5], fa1[5], fa2[5], fa3[5], fkq[5];
    float vel01, env01, effort;
    float reg_oq = 0.54f, reg_ta = 0.045f, reg_tilt_hz = 2600.0f, reg_asp = 0.03f, reg_fry = 0.0f;
    float reg_gain = 1.0f, singers_boost = 0.15f, gv, asp_base, eff_nasal;
    float nas_a1, nas_a2, nas_a3, nas_k, sib1_a1, sib1_a2, sib1_a3, sib1_k;
    float sib2_a1, sib2_a2, sib2_a3, sib2_k, ch_a1, ch_a2, ch_a3, ch_k;
    float choir01, ch_det, rob_dt, pan_pos = 0.0f, ang, pan_l, pan_r;
    float da, voice_sc, g_sm, fof_dt1, fof_dt2;
    float f0_dt_base, vib_inc, drift_inc, drift_amp, base_st, dt_ch1_mul, dt_ch2_mul, tilt_c_k;
    float fry_amt, fry_bias, fry_drive, growl_01, sub_g_satb;
    int use_choir, use_ot, has_artic, is_nas_art, is_liq_art, use_fry, is_monstr;
    float ot_mul, ot_qw, ot_nas, ot_sgn, satb_sgn, side_pan_s, c_str;
    float f1_nas_static, nas_cons_mul, f1_nas_cons_ratio, liq_f3_mul, tilt_pi6;
    FL_ALIGN16 float fwk_a[4];
    fl_f32x4_t v_fa1, v_fa2, v_fa3, v_fwk, v_fspan, v_neg6, v_pos6, v_s1, v_s2;
    float f5_s1, f5_s2, f5_a1, f5_a2, f5_a3, f5_wk;
    float tilt_cached = -1.0f, tilt_g = 0.25f;
    float adaa_lx1, adaa_rx1, adaa_lF1, adaa_rF1, dc_x, dc_y, rms_env;
    float asym_b, fry_x1;
    double fry_tb = 0.0, fry_inv_d0 = 1.0, fry_lb = 0.0, fry_F1_d = 0.0;
    float age_sec, vib_env, vib_ph, drift_ph, drift_g0, drift_g1, pitch_st_cur;
    float ph, ph_ch1, ph_ch2, ph_oct, sub_ph, rob_ph, ot_ph;
    float fof_p1, fof_p2, fof_e1, fof_e2, tilt_lp, ch_lp, pink0, pink1, pink2, br_lp;
    uint32_t rng;

    if (vs == NULL || in == NULL || out_l == NULL || out_r == NULL || n == 0u) { return; }
    if (cfg == NULL) { fl_vxp2_default_cfg(&dflt); cfg = &dflt; }
    if (!vs->inited) { fl_vxp2_note_on(vs, cfg, in, 1u, ti, vi); }

    base_tract = (uint32_t)flm_clampi((int32_t)in->p[0], 0, FL_VXT_N - 1);
    vow_base = flm_clampf((float)in->p[1] + (float)((in->mod_timbre >> 8) - 64), 0.0f, 127.0f);
    glide_p = flm_clampi((int32_t)in->p[2], 0, 127);
    nasal_p = flm_clampi((int32_t)in->p[3], 0, 127);
    fshft_p = flm_clampf((float)in->p[4] + (float)((in->mod_cutoff >> 8) - 64) * 0.5f, 0.0f, 127.0f);
    cons_p  = flm_clampi((int32_t)in->p[5], 0, 127);
    growl_p = flm_clampi((int32_t)in->p[6], 0, 127);
    choir_p = flm_clampi((int32_t)in->p[7], 0, 127);
    vel_u8 = (uint8_t)flm_clampi((int32_t)(in->vel_raw > 0.0f ? in->vel_raw : (in->vel * 127.0f)), 1, 127);
    eff_tract = fl_vxp2_resolve_tract(base_tract, cfg->poly_mode, in->note);
    reg = fl_vxp2_resolve_reg(cfg, eff_tract, in->note, vel_u8, growl_p);

    fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 48000.0f;
    inv_fs = 1.0f / fs;
    block_sec = (float)n * inv_fs;
    if (act_voices < 1u) { act_voices = 1u; }
    poly_comp = 1.0f / flm_sqrtf(1.0f + 0.45f * (float)(act_voices - 1u));

    if (!in->gate) { vs->rel_sec += block_sec; }
    else { vs->rel_sec = 0.0f; }
    t_el = vs->age_sec - vs->stagger_sec;
    if (t_el < 0.0f) { t_el = 0.0f; }

    if (cfg->diphthong_id >= FL_VXP2_DIPH_AI && cfg->diphthong_id < FL_VXP2_DIPH_N) {
        float f_v1[5], f_v2[5];
        float dur = 0.20f + 0.30f * ((float)glide_p * (1.0f / 127.0f));
        float u = flm_clampf((t_el - 0.035f) / dur, 0.0f, 1.0f);
        float s = u * u * (3.0f - 2.0f * u);
        fl_vxp2_interp_vowel((float)FL_VXP2_DIPH_V[cfg->diphthong_id][0], f_v1);
        fl_vxp2_interp_vowel((float)FL_VXP2_DIPH_V[cfg->diphthong_id][1], f_v2);
        for (k = 0u; k < 5u; ++k) { f_target[k] = f_v1[k] + s * (f_v2[k] - f_v1[k]); }
    } else {
        float dip_off, vpos;
        if (vs->dip_q > 0.0f) {
            vs->dip_q -= (1.8f + 10.0f * (1.0f - (float)glide_p * (1.0f / 127.0f))) * block_sec;
            if (vs->dip_q < 0.0f) { vs->dip_q = 0.0f; }
        }
        dip_off = vs->dip_q * (12.0f + (float)glide_p * (44.0f / 127.0f));
        vpos = flm_clampf(vow_base + (vow_base > 64.0f ? -dip_off : dip_off), 0.0f, 127.0f);
        fl_vxp2_interp_vowel(vpos * (7.0f / 127.0f), f_target);
    }

    artic = cfg->artic_type % FL_VXP2_ARTIC_N;
    cons01 = (float)cons_p * (1.0f / 127.0f);
    cons_dur = (artic == FL_VXP2_ARTIC_SIB) ? (0.075f + 0.045f * cons01)
             : (artic == FL_VXP2_ARTIC_UNV_PLOS) ? (0.068f + 0.036f * cons01)
             : (artic == FL_VXP2_ARTIC_VOI_PLOS) ? (0.055f + 0.025f * cons01)
             : (artic == FL_VXP2_ARTIC_NASAL) ? (0.060f + 0.030f * cons01)
             : (artic == FL_VXP2_ARTIC_LIQUID) ? (0.068f + 0.032f * cons01)
             : (artic == FL_VXP2_ARTIC_BREATHY) ? (0.070f + 0.045f * cons01) : 0.0f;
    u_cons = (cons_dur > 0.0f) ? flm_clampf(t_el / cons_dur, 0.0f, 1.0f) : 1.0f;
    locus_w = (1.0f - u_cons) * (1.0f - u_cons);
    if (artic != FL_VXP2_ARTIC_NONE && locus_w > 0.001f) {
        float l_f1 = 260.0f, l_f2 = 1350.0f, l_f3 = 2450.0f;
        if (artic == FL_VXP2_ARTIC_NASAL) { l_f1 = 250.0f; l_f2 = 1220.0f; l_f3 = 2380.0f; }
        else if (artic == FL_VXP2_ARTIC_LIQUID) { l_f1 = 340.0f; l_f2 = 980.0f; l_f3 = 2180.0f; }
        else if (artic == FL_VXP2_ARTIC_SIB) { l_f1 = 300.0f; l_f2 = 1780.0f; l_f3 = 2720.0f; }
        else if (artic == FL_VXP2_ARTIC_UNV_PLOS) { l_f1 = 240.0f; l_f2 = 1650.0f; l_f3 = 2580.0f; }
        else if (artic == FL_VXP2_ARTIC_VOI_PLOS) { l_f1 = 220.0f; l_f2 = 1480.0f; l_f3 = 2480.0f; }
        f_target[0] += locus_w * (l_f1 - f_target[0]);
        f_target[1] += locus_w * (l_f2 - f_target[1]);
        f_target[2] += locus_w * (l_f3 - f_target[2]);
    }

    f0_base_hz = flm_clampf(f0_base_hz, 24.0f, 4500.0f);
    mel_scale = (cfg->melisma_amt > 0u) ? ((float)cfg->melisma_amt * (1.0f / 127.0f)) : 0.55f;
    if (cfg->melisma_in == FL_VXP2_MEL_IN_SCOOP) {
        float u = flm_clampf(t_el / (0.09f + 0.11f * mel_scale), 0.0f, 1.0f);
        mel_in_st = -(1.2f + 2.2f * mel_scale) * (1.0f - u) * (1.0f - u);
    } else if (cfg->melisma_in == FL_VXP2_MEL_IN_TURN && t_el < (0.16f + 0.12f * mel_scale)) {
        mel_in_st = (1.1f + 1.2f * mel_scale) * flm_sin_turns(t_el / (0.16f + 0.12f * mel_scale));
    }
    if (!in->gate && cfg->melisma_out == FL_VXP2_MEL_OUT_FALL_OFF) {
        mel_out_st = -(2.0f + 3.0f * mel_scale) * flm_clampf(vs->rel_sec / (0.11f + 0.08f * mel_scale), 0.0f, 1.0f);
    } else if (!in->gate && cfg->melisma_out == FL_VXP2_MEL_OUT_TRAILING_VIB) {
        rel_vib_boost = 1.0f + (0.65f + 1.15f * mel_scale) * flm_clampf(vs->rel_sec / 0.15f, 0.0f, 1.0f);
    } else if (!in->gate && cfg->melisma_out == FL_VXP2_MEL_OUT_FLIP_UP) {
        float u = flm_clampf(vs->rel_sec / 0.08f, 0.0f, 1.0f);
        mel_out_st = (2.2f + 2.8f * mel_scale) * u;
        rel_falsetto_blend = u;
    }

    hum = (float)cfg->humanize * (1.0f / 127.0f);
    if (cfg->poly_mode >= FL_VXP2_POLY_SATB && hum < 0.32f) { hum = 0.32f; }
    det_cents = (vi > 0u) ? ((((float)(vi & 3u) - 1.5f) * 3.5f) * hum) : 0.0f;
    vib_hz = (cfg->vib_rate > 0u) ? (2.5f + 6.0f * ((float)cfg->vib_rate * (1.0f / 127.0f)))
           : (5.1f + 1.5f * ((float)choir_p * (1.0f / 127.0f)));
    if (vi > 0u) { vib_hz *= (1.0f + (((float)(vi & 3u) - 1.5f) * 0.035f) * (0.3f + 0.7f * hum)); }
    vib_depth_st = ((cfg->vib_depth > 0u) ? ((float)cfg->vib_depth * (0.80f / 127.0f))
                  : ((float)choir_p * (0.28f / 127.0f))) + 0.40f * mw01;
    vib_depth_st *= rel_vib_boost;
    vib_delay_sec = (cfg->vib_delay > 0u) ? (0.01f + 0.85f * ((float)cfg->vib_delay * (1.0f / 127.0f)))
                  : ((cfg->vib_depth > 0u) ? 0.07f : 0.0f);
    vib_tgt = (vib_delay_sec > 0.005f) ? flm_clampf((t_el - vib_delay_sec) / (0.12f + 0.25f * vib_delay_sec), 0.0f, 1.0f) : 1.0f;
    vib_tgt = vib_tgt * vib_tgt * (3.0f - 2.0f * vib_tgt);

    tract_scl = (float)FL_VXP_TRACT_SCL[eff_tract] * (1.0f / 256.0f);
    shft_scl = 0.625f + 0.75f * (fshft_p * (1.0f / 127.0f));
    total_scl = tract_scl * shft_scl;
    bw_scl = (float)FL_VXP_TRACT_BW[eff_tract] * (1.0f / 256.0f);
    f0_est = f0_base_hz * flm_exp2f((mel_in_st + mel_out_st) * (1.0f / 12.0f));
    for (k = 0u; k < 5u; ++k) {
        float f_sc = flm_clampf(f_target[k] * total_scl, 140.0f, fs * 0.42f);
        if (k == 0u && f_sc < f0_est * 1.08f) { f_sc = flm_clampf(f0_est * 1.08f, 140.0f, fs * 0.42f); }
        f_hz[k] = f_sc;
        bw_hz[k] = flm_clampf((float)FL_VXP_BASE_BW[k] * bw_scl, 28.0f, 650.0f);
        f_w[k] = BASE_W[k];
    }

    vel01 = (float)vel_u8 * (1.0f / 127.0f);
    env01 = flm_clampf((float)in->env_amp_q15 * (1.0f / 32768.0f), 0.0f, 1.0f);
    if (in->env_amp_q15 <= 0) { env01 = 1.0f; }
    effort = 0.62f * vel01 + 0.38f * env01;

    switch (reg) {
    case FL_VXP2_REG_CHEST:
        reg_oq = 0.42f - 0.05f * effort; reg_ta = 0.014f + 0.012f * (1.0f - effort);
        reg_tilt_hz = 4400.0f + 900.0f * effort; reg_asp = 0.015f; reg_gain = 0.86f; singers_boost = 0.28f;
        f_w[0] *= 1.12f; f_w[1] *= 1.06f; break;
    case FL_VXP2_REG_MIXED:
        reg_oq = 0.52f - 0.04f * effort; reg_ta = 0.034f + 0.016f * (1.0f - effort);
        reg_tilt_hz = 2750.0f + 650.0f * effort; reg_asp = 0.035f; reg_gain = 0.96f; singers_boost = 0.24f; break;
    case FL_VXP2_REG_HEAD:
        reg_oq = 0.64f; reg_ta = 0.072f + 0.018f * (1.0f - effort);
        reg_tilt_hz = 1520.0f + 350.0f * effort; reg_asp = 0.05f; reg_gain = 1.12f; singers_boost = 0.32f;
        f_w[0] *= 1.15f; f_w[1] *= 0.82f; break;
    case FL_VXP2_REG_FALSETTO:
        reg_oq = 0.80f; reg_ta = 0.125f; reg_tilt_hz = 780.0f + 220.0f * effort;
        reg_asp = 0.22f; reg_gain = 1.32f; singers_boost = 0.04f;
        f_w[0] *= 1.24f; f_w[1] *= 0.68f; f_w[2] *= 0.50f; break;
    case FL_VXP2_REG_FRY:
        reg_oq = 0.36f; reg_ta = 0.016f; reg_tilt_hz = 2050.0f + 500.0f * effort;
        reg_asp = 0.02f; reg_fry = 0.58f + 0.42f * ((float)growl_p * (1.0f / 127.0f));
        reg_gain = 0.90f; singers_boost = 0.14f; f_w[0] *= 1.18f; break;
    default: break;
    }
    if (rel_falsetto_blend > 0.01f) {
        reg_oq += rel_falsetto_blend * (0.80f - reg_oq);
        reg_ta += rel_falsetto_blend * (0.12f - reg_ta);
        reg_tilt_hz += rel_falsetto_blend * (850.0f - reg_tilt_hz);
        reg_asp += rel_falsetto_blend * (0.20f - reg_asp);
    }
    if (eff_tract == FL_VXT_ROBT || eff_tract == FL_VXT_CYBG) { reg_ta = 0.004f; reg_tilt_hz = 6500.0f; }
    else if (eff_tract == FL_VXT_SPECTR) { reg_asp += 0.14f; reg_tilt_hz *= 0.78f; }
    f_w[2] *= (1.0f + singers_boost);
    f_w[3] *= (1.0f + singers_boost * 1.15f);

    gv = (cons_p >= 112) ? 0.0f : (cons_p > 76 ? flm_clampf(1.0f - (float)((cons_p - 76) * (cons_p - 76)) * 0.00080f, 0.0f, 1.0f) : 1.0f);
    asp_base = reg_asp + (cons_p > 16 ? (float)(cons_p - 16) * (0.18f / 111.0f) : 0.0f);
    if (gv < 0.05f) { asp_base = 0.72f; }

    eff_nasal = (eff_tract == FL_VXT_MONSTR) ? flm_clampf((float)(nasal_p + 44) * (1.0f / 127.0f), 0.0f, 1.0f)
                                             : ((float)nasal_p * (1.0f / 127.0f));
    fl_vxp2_svf_coef((eff_tract == FL_VXT_MONSTR) ? 185.0f : 275.0f,
                     (eff_tract == FL_VXT_MONSTR) ? 95.0f : 72.0f, fs, &nas_a1, &nas_a2, &nas_a3, &nas_k);
    fl_vxp2_svf_coef((artic == FL_VXP2_ARTIC_UNV_PLOS) ? 2400.0f : 4400.0f,
                     ((artic == FL_VXP2_ARTIC_UNV_PLOS) ? 2400.0f : 4400.0f) * 0.32f,
                     fs, &sib1_a1, &sib1_a2, &sib1_a3, &sib1_k);
    fl_vxp2_svf_coef((artic == FL_VXP2_ARTIC_UNV_PLOS) ? 950.0f : 2700.0f,
                     ((artic == FL_VXP2_ARTIC_UNV_PLOS) ? 950.0f : 2700.0f) * 0.40f,
                     fs, &sib2_a1, &sib2_a2, &sib2_a3, &sib2_k);

    if (!vs->svf_primed) {
        for (k = 0u; k < 5u; ++k) {
            vs->prev_f[k] = f_hz[k]; vs->prev_k[k] = bw_hz[k]; vs->prev_w[k] = f_w[k];
        }
        vs->svf_primed = 1u;
    }
    for (k = 0u; k < 5u; ++k) {
        fl_vxp2_svf_coef(0.5f * (vs->prev_f[k] + f_hz[k]), 0.5f * (vs->prev_k[k] + bw_hz[k]),
                         fs, &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    }
    fl_vxp2_svf_coef(f_hz[1], bw_hz[1] * 1.15f, fs, &ch_a1, &ch_a2, &ch_a3, &ch_k);

    choir01 = (float)choir_p * (1.0f / 127.0f);
    ch_det = 0.0012f + 0.0068f * choir01 + 0.0025f * hum;
    rob_dt = ((eff_tract == FL_VXT_ROBT) ? 96.0f : (eff_tract == FL_VXT_MONSTR) ? 34.0f
            : (eff_tract == FL_VXT_SPECTR) ? 4.0f : 210.0f) * inv_fs;

    if (cfg->poly_mode >= FL_VXP2_POLY_SATB) {
        float sec_pan = (in->note < 52u) ? +0.62f : (in->note <= 62u) ? +0.22f : (in->note <= 71u) ? -0.22f : -0.62f;
        float w = (cfg->stage_pan == 0u) ? 0.72f : ((float)cfg->stage_pan * (1.0f / 127.0f));
        pan_pos = flm_clampf((sec_pan + ((float)(vi & 3u) - 1.5f) * 0.09f) * w, -0.95f, 0.95f);
    }
    ang = (pan_pos + 1.0f) * 0.25f * FLM_PI;
    pan_l = flm_cosf(ang) * 1.41421356f;
    pan_r = flm_sinf(ang) * 1.41421356f;
    da = (amp1 - amp0) / (float)n;
    voice_sc = (24000.0f / 32768.0f) * 1.15f * poly_comp;
    g_sm = fl_tpt_smooth_G(85.0f, fs);
    fof_dt1 = flm_clampf(f_hz[0] * inv_fs, 0.002f, 0.42f);
    fof_dt2 = flm_clampf(f_hz[1] * inv_fs, 0.002f, 0.42f);

    f0_dt_base = f0_base_hz * inv_fs;
    vib_inc = vib_hz * inv_fs;
    drift_inc = (0.65f + 0.8f * hum) * inv_fs;
    drift_amp = 0.14f * hum;
    base_st = mel_in_st + mel_out_st + det_cents * 0.01f;
    dt_ch1_mul = 1.0f + ch_det;
    dt_ch2_mul = 1.0f - ch_det;
    tilt_c_k = -FLM_TAU * inv_fs;
    fry_amt = (reg_fry > 0.0f) ? reg_fry : ((float)growl_p * (0.65f / 127.0f));
    fry_bias = 0.18f * fry_amt;
    fry_drive = 1.0f + 0.85f * fry_amt;
    growl_01 = (float)growl_p * (1.0f / 127.0f);
    sub_g_satb = (in->note < 40u) ? 0.0f : (in->note < 48u ? ((float)(in->note - 40u) * (1.0f / 8.0f)) : 1.0f);
    use_choir = (choir01 > 0.01f);
    use_ot = (eff_nasal > 0.45f && fshft_p != 64.0f);
    ot_mul = (fshft_p > 64.0f) ? flm_minf((float)((int32_t)(2.0f + (fshft_p - 64.0f) * (11.0f / 63.0f) + mw01 * 3.0f + 0.5f)), 13.0f)
                               : (0.5f + fshft_p * (0.5f / 64.0f));
    ot_qw = (fshft_p > 64.0f) ? (0.48f + 0.34f * mw01) : 0.42f;
    ot_nas = eff_nasal - 0.42f;
    ot_sgn = (vi & 1u) ? 0.28f : -0.28f;
    satb_sgn = (vi & 1u) ? 0.14f : -0.14f;
    side_pan_s = ((vi & 1u) ? -0.16f : 0.16f) * (0.25f + 0.75f * choir01);
    c_str = 0.45f + 0.55f * cons01;
    has_artic = (artic != FL_VXP2_ARTIC_NONE);
    is_nas_art = (artic == FL_VXP2_ARTIC_NASAL);
    is_liq_art = (artic == FL_VXP2_ARTIC_LIQUID);
    f1_nas_static = 1.0f - 0.26f * eff_nasal;
    nas_cons_mul = flm_clampf(eff_nasal + 0.85f * (1.0f - u_cons), 0.0f, 1.0f);
    f1_nas_cons_ratio = (1.0f - 0.26f * nas_cons_mul) / f1_nas_static;
    liq_f3_mul = 0.45f + 0.55f * u_cons;
    tilt_pi6 = FLM_PI / 6.0f;

    fwk_a[0] = fkq[0] * f_w[0] * f1_nas_static;
    fwk_a[1] = fkq[1] * f_w[1];
    fwk_a[2] = fkq[2] * f_w[2];
    fwk_a[3] = fkq[3] * f_w[3];
    v_fa1 = fl_vloadu4(fa1); v_fa2 = fl_vloadu4(fa2); v_fa3 = fl_vloadu4(fa3);
    v_fwk = fl_vload4(fwk_a); v_fspan = fl_vload4(FS_PAN);
    v_neg6 = fl_vsplat4(-6.0f); v_pos6 = fl_vsplat4(6.0f);
    v_s1 = fl_vloadu4(vs->s1); v_s2 = fl_vloadu4(vs->s2);
    f5_s1 = vs->s1[4]; f5_s2 = vs->s2[4];
    f5_a1 = fa1[4]; f5_a2 = fa2[4]; f5_a3 = fa3[4]; f5_wk = fkq[4] * f_w[4];

    adaa_lx1 = vs->adaa_l_x1; adaa_rx1 = vs->adaa_r_x1;
    adaa_lF1 = (float)fl_vxp2_tanh_F1_d((double)adaa_lx1);
    adaa_rF1 = (float)fl_vxp2_tanh_F1_d((double)adaa_rx1);
    dc_x = vs->dc_x; dc_y = vs->dc_y; rms_env = vs->rms_env;
    use_fry = (reg_fry > 0.001f || growl_p > 0);
    is_monstr = (eff_tract == FL_VXT_MONSTR);
    asym_b = is_monstr ? 0.20f : fry_bias;
    fry_x1 = vs->fry_x1;
    if (is_monstr || use_fry) {
        double bd = (double)flm_clampf(asym_b, -0.55f, 0.55f);
        double d0;
        fry_tb = tanh(bd);
        d0 = 1.0 - fry_tb * fry_tb;
        if (d0 < 0.25) { d0 = 0.25; }
        fry_inv_d0 = 1.0 / d0;
        fry_lb = fl_vxp2_tanh_F1_d(bd);
        fry_F1_d = (fl_vxp2_tanh_F1_d((double)fry_x1 + bd) - fry_lb - fry_tb * (double)fry_x1) * fry_inv_d0;
    }

    age_sec = vs->age_sec; vib_env = vs->vib_env; vib_ph = vs->vib_ph;
    drift_ph = vs->drift_ph; drift_g0 = vs->drift_g0; drift_g1 = vs->drift_g1;
    pitch_st_cur = vs->pitch_st_cur; ph = vs->ph; ph_ch1 = vs->ph_ch1; ph_ch2 = vs->ph_ch2;
    ph_oct = vs->ph_oct; sub_ph = vs->sub_ph; rob_ph = vs->rob_ph; ot_ph = vs->ot_ph;
    fof_p1 = vs->fof_p1; fof_p2 = vs->fof_p2; fof_e1 = vs->fof_e1; fof_e2 = vs->fof_e2;
    tilt_lp = vs->tilt_lp; ch_lp = vs->ch_lp;
    pink0 = vs->pink0; pink1 = vs->pink1; pink2 = vs->pink2; br_lp = vs->br_lp;
    rng = vs->rng;

    for (i = 0u; i < n; ++i) {
        float drift_st, oq_cur, tilt_cur, te, tp, ta, inv_tp, inv_te, inv_te_tp, inv_ta, a_pos;
        float dt, prev_ph, e0, e_side = 0.0f, glot, voi_g, nz_w, nz_pink;
        float cons_tract_inj = 0.0f, sib_post_inj = 0.0f, nasal_mul = eff_nasal, asp, x_in;
        fl_f32x4_t vx, v3, v1, v2, v_fw;
        float f5_v3, f5_v1, f5_v2, form_sum, form_side, fof_sk, fof_mix, nas_out = 0.0f;
        float y_post, rms_cur, norm_g, y_mono, side_v, dc_out, sat_l, sat_r, amp;
        FL_ALIGN16 float sp_in[4], sp_out[4];

        age_sec += inv_fs;
        if (age_sec - vs->stagger_sec < 0.0f) { continue; }

        vib_env += (vib_tgt - vib_env) * 0.0045f;
        vib_ph += vib_inc; if (vib_ph >= 1.0f) { vib_ph -= 1.0f; }
        drift_st = fl_vxp2_perlin(&drift_ph, &drift_g0, &drift_g1, drift_inc, &rng) * drift_amp;
        oq_cur = fl_tpt_smooth_step(&vs->sm_oq, reg_oq, g_sm);
        tilt_cur = fl_tpt_smooth_step(&vs->sm_tilt, reg_tilt_hz, g_sm);
        te = flm_clampf(oq_cur, 0.25f, 0.88f);
        tp = te * 0.65f;
        ta = flm_clampf(reg_ta, 0.002f, 0.96f - te);
        inv_tp = 1.0f / tp; inv_te = 1.0f / te; inv_te_tp = 1.0f / (te - tp);
        inv_ta = (ta > 1e-5f) ? (1.0f / ta) : 0.0f;
        a_pos = ((te - tp) + tilt_pi6 * ta) / (tp > 0.05f ? tp : 0.05f);
        if (flm_fabsf(tilt_cur - tilt_cached) > 4.0f) {
            tilt_g = flm_clampf(1.0f - fl_vxp2_fast_expf(tilt_c_k * tilt_cur), 0.02f, 0.85f);
            tilt_cached = tilt_cur;
        }

        pitch_st_cur += ((base_st + fl_vxp2_sin_turns(vib_ph) * vib_depth_st * vib_env + drift_st) - pitch_st_cur) * 0.065f;
        dt = flm_clampf(f0_dt_base * fl_vxp2_fast_exp2f(pitch_st_cur * (1.0f / 12.0f)), 0.0004f, 0.42f);
        prev_ph = ph;
        ph += dt; if (ph >= 1.0f) { ph -= 1.0f; }
        ph_ch1 += dt * dt_ch1_mul; if (ph_ch1 >= 1.0f) { ph_ch1 -= 1.0f; }
        ph_ch2 += dt * dt_ch2_mul; if (ph_ch2 >= 1.0f) { ph_ch2 -= 1.0f; }
        ph_oct += dt * 0.5f; if (ph_oct >= 1.0f) { ph_oct -= 1.0f; }
        sub_ph += 0.5f * dt; if (sub_ph >= 1.0f) { sub_ph -= 1.0f; }
        rob_ph += rob_dt; if (rob_ph >= 1.0f) { rob_ph -= 1.0f; }
        if (ph < prev_ph) { fof_e1 = 1.0f; fof_e2 = 1.0f; fof_p1 = 0.0f; fof_p2 = 0.0f; }
        fof_p1 += fof_dt1; if (fof_p1 >= 1.0f) { fof_p1 -= 1.0f; }
        fof_p2 += fof_dt2; if (fof_p2 >= 1.0f) { fof_p2 -= 1.0f; }
        fof_e1 *= 0.9924f; fof_e2 *= 0.9852f;

        sp_in[0] = fof_p1; sp_in[1] = fof_p2; sp_in[2] = (ph < te) ? (0.5f * ph * inv_te) : 0.0f; sp_in[3] = sub_ph;
        fl_vstore4(sp_out, fl_vsin_turns4(fl_vload4(sp_in)));

        if (use_choir) {
            FL_ALIGN16 float ph_a[4], ev_a[4];
            ph_a[0] = ph; ph_a[1] = ph_ch1; ph_a[2] = ph_ch2; ph_a[3] = 0.0f;
            fl_vstore4(ev_a, fl_vxp2_lf_pulse4(fl_vload4(ph_a), dt, tp, te, ta, inv_tp, inv_te_tp, inv_ta, a_pos));
            e0 = ev_a[0] + choir01 * 0.72f * (0.5f * (ev_a[1] + ev_a[2]) - ev_a[0]);
            e_side = (ev_a[1] - ev_a[2]) * choir01 * 0.5f;
        } else {
            e0 = fl_vxp2_lf_pulse_fast(ph, dt, tp, te, ta, inv_tp, inv_te_tp, inv_ta, a_pos);
        }
        if (cfg->poly_mode == FL_VXP2_POLY_SATB_OCT && sub_g_satb > 0.001f) {
            float ta_o = ta * 1.25f;
            float eo = fl_vxp2_lf_pulse_fast(ph_oct, dt * 0.5f, tp, te, ta_o, inv_tp, inv_te_tp,
                                             ta_o > 1e-5f ? 1.0f / ta_o : 0.0f,
                                             ((te - tp) + tilt_pi6 * ta_o) / (tp > 0.05f ? tp : 0.05f)) * sub_g_satb;
            e0 += 0.22f * eo; e_side += satb_sgn * eo;
        }
        if (use_ot && dt * ot_mul < 0.42f) {
            float e_b;
            ot_ph += dt * ot_mul;
            if (ot_ph >= 1.0f) { ot_ph -= flm_floorf(ot_ph); }
            e_b = fl_vxp2_sin_turns(ot_ph) * ot_nas * ot_qw;
            e0 += e_b; e_side += ot_sgn * e_b;
        }

        tilt_lp += (e0 - tilt_lp) * tilt_g;
        ch_lp += (e_side - ch_lp) * tilt_g;
        glot = tilt_lp;
        if (eff_tract == FL_VXT_ROBT) {
            float sq = (ph < 0.28f) ? 0.72f : -0.28f;
            glot = 0.30f * glot + 0.45f * sq + 0.25f * sq * fl_vxp2_sin_turns(rob_ph);
        } else if (eff_tract == FL_VXT_CYBG) {
            float saw = 1.0f - 2.0f * ph;
            glot = 0.45f * glot + 0.25f * saw + 0.40f * saw * fl_vxp2_sin_turns(rob_ph);
        } else if (is_monstr) {
            float diplo = sp_out[3] * (0.5f + 0.25f * fl_vxp2_sin_turns(rob_ph));
            glot = fl_vxp2_asym_tanh_adaa1_hoisted(glot * 1.35f + diplo * (0.28f + 0.35f * growl_01),
                                                   0.20f, fry_tb, fry_inv_d0, fry_lb, &fry_x1, &fry_F1_d);
        }
        if (use_fry) {
            float sub_lf = fl_vxp2_lf_pulse_fast(sub_ph, 0.5f * dt, 0.42f, 0.64f, 0.04f,
                                                 1.0f / 0.42f, 1.0f / 0.22f, 25.0f, (0.22f + tilt_pi6 * 0.04f) / 0.42f);
            float combined = glot * (0.65f + 0.35f * sp_out[3]) + fry_amt * 0.48f * sub_lf;
            if (is_monstr) {
                glot = flm_asym_tanh_adaa1(combined * fry_drive, fry_bias, &fry_x1, &vs->fry_F1) * 0.85f;
                fry_F1_d = (double)vs->fry_F1;
            } else {
                glot = fl_vxp2_asym_tanh_adaa1_hoisted(combined * fry_drive, fry_bias,
                                                       fry_tb, fry_inv_d0, fry_lb, &fry_x1, &fry_F1_d) * 0.85f;
            }
        }

        voi_g = gv;
        nz_w = fl_vxp2_bipo(&rng);
        pink0 = 0.99765f * pink0 + nz_w * 0.0990460f;
        pink1 = 0.96300f * pink1 + nz_w * 0.2965164f;
        pink2 = 0.57000f * pink2 + nz_w * 1.0526913f;
        nz_pink = (pink0 + pink1 + pink2 + nz_w * 0.1848f) * 0.24f;
        br_lp += (nz_w - br_lp) * 0.35f;

        if (has_artic && (age_sec - vs->stagger_sec) < cons_dur) {
            if (is_nas_art) { nasal_mul = flm_clampf(eff_nasal + 0.85f * (1.0f - u_cons), 0.0f, 1.0f); }
            else if (is_liq_art) { voi_g *= (0.78f + 0.22f * u_cons); }
            else if (artic == FL_VXP2_ARTIC_SIB) {
                float lp1, bp1, lp2, bp2;
                fl_vxp2_svf_step(nz_w, sib1_a1, sib1_a2, sib1_a3, &vs->sib_s1, &vs->sib_s2, &lp1, &bp1);
                fl_vxp2_svf_step(nz_w, sib2_a1, sib2_a2, sib2_a3, &vs->sib2_s1, &vs->sib2_s2, &lp2, &bp2);
                sib_post_inj = (bp1 * sib1_k * 0.65f + bp2 * sib2_k * 0.35f) * fl_vxp2_sin_turns(0.5f * u_cons) * c_str * 0.42f;
                voi_g *= flm_clampf((u_cons - 0.35f) / 0.65f, 0.0f, 1.0f);
            } else if (artic == FL_VXP2_ARTIC_BREATHY) {
                cons_tract_inj = nz_pink * (1.0f - u_cons) * c_str * 0.80f;
                voi_g *= (0.35f + 0.65f * u_cons);
            }
        }

        asp = nz_pink * asp_base * (0.35f + 0.95f * sp_out[2]);
        x_in = glot * voi_g + asp + cons_tract_inj;

        vx = fl_vsplat4(x_in);
        v3 = fl_vsub4(vx, v_s2);
        v1 = fl_vfma4(v_fa1, v_s1, fl_vmul4(v_fa2, v3));
        v2 = fl_vfma4(v_fa2, v_s1, fl_vfma4(v_fa3, v3, v_s2));
        v_s1 = fl_vclamp4(fl_vsub4(fl_vadd4(v1, v1), v_s1), v_neg6, v_pos6);
        v_s2 = fl_vclamp4(fl_vsub4(fl_vadd4(v2, v2), v_s2), v_neg6, v_pos6);
        v_fw = fl_vmul4(v1, v_fwk);
        if (has_artic && (age_sec - vs->stagger_sec) < cons_dur && (is_nas_art || is_liq_art)) {
            FL_ALIGN16 float tmp_fw[4];
            fl_vstore4(tmp_fw, v_fw);
            if (is_nas_art) { tmp_fw[0] *= f1_nas_cons_ratio; }
            if (is_liq_art) { tmp_fw[2] *= liq_f3_mul; }
            v_fw = fl_vload4(tmp_fw);
        }

        f5_v3 = x_in - f5_s2;
        f5_v1 = f5_a1 * f5_s1 + f5_a2 * f5_v3;
        f5_v2 = f5_s2 + f5_a2 * f5_s1 + f5_a3 * f5_v3;
        f5_s1 = flm_clampf(2.0f * f5_v1 - f5_s1, -6.0f, 6.0f);
        f5_s2 = flm_clampf(2.0f * f5_v2 - f5_s2, -6.0f, 6.0f);

        form_sum = fl_vhsum4(v_fw) + f5_v1 * f5_wk;
        form_side = fl_vhsum4(fl_vmul4(v_fw, v_fspan));
        fof_sk = (fof_e1 > 0.90f) ? (1.0f - (fof_e1 - 0.90f) * 10.0f) : 1.0f;
        fof_mix = (sp_out[0] * fof_e1 * 0.16f + sp_out[1] * fof_e2 * 0.09f) * fof_sk * voi_g;
        if (nasal_mul > 0.005f) {
            float nlp, nbp;
            fl_vxp2_svf_step(x_in, nas_a1, nas_a2, nas_a3, &vs->nas_s1, &vs->nas_s2, &nlp, &nbp);
            nas_out = nbp * nas_k * nasal_mul * 0.48f;
        }

        y_post = (form_sum * 0.56f + fof_mix * 0.36f + nas_out + sib_post_inj) * reg_gain;
        rms_env += 0.00120f * (y_post * y_post - rms_env);
        rms_cur = flm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f);
        norm_g = flm_clampf(0.39f / (0.065f + rms_cur), 0.72f, (growl_p == 0 && !is_monstr) ? 1.95f : 2.60f);
        y_mono = y_post * norm_g;
        side_v = form_side * side_pan_s;
        if (use_choir) {
            float clp, cbp;
            fl_vxp2_svf_step(ch_lp * voi_g, ch_a1, ch_a2, ch_a3, &vs->ch_s1, &vs->ch_s2, &clp, &cbp);
            side_v += cbp * ch_k * 0.35f;
        }
        side_v *= norm_g * 0.48f;
        dc_out = y_mono - dc_x + 0.9915f * dc_y;
        dc_x = y_mono; dc_y = dc_out;
        {
            float pre_drv = (growl_p == 0 && !is_monstr) ? 1.12f : 1.60f;
            fl_vxp2_tanh_adaa1_pair((dc_out * pan_l + side_v) * pre_drv,
                                    (dc_out * pan_r - side_v) * pre_drv,
                                    &adaa_lx1, &adaa_lF1, &adaa_rx1, &adaa_rF1, &sat_l, &sat_r);
        }
        amp = (amp0 + da * (float)i) * voice_sc;
        out_l[i] += flm_clampf(sat_l * 0.54f * amp, -0.92f, 0.92f);
        out_r[i] += flm_clampf(sat_r * 0.54f * amp, -0.92f, 0.92f);
    }

    vs->age_sec = age_sec; vs->vib_env = vib_env; vs->vib_ph = vib_ph;
    vs->drift_ph = drift_ph; vs->drift_g0 = drift_g0; vs->drift_g1 = drift_g1;
    vs->pitch_st_cur = pitch_st_cur; vs->ph = ph; vs->ph_ch1 = ph_ch1; vs->ph_ch2 = ph_ch2;
    vs->ph_oct = ph_oct; vs->sub_ph = sub_ph; vs->rob_ph = rob_ph; vs->ot_ph = ot_ph;
    vs->fof_p1 = fof_p1; vs->fof_p2 = fof_p2; vs->fof_e1 = fof_e1; vs->fof_e2 = fof_e2;
    vs->tilt_lp = fl_vxp2_flushf(tilt_lp); vs->ch_lp = fl_vxp2_flushf(ch_lp);
    vs->pink0 = fl_vxp2_flushf(pink0); vs->pink1 = fl_vxp2_flushf(pink1);
    vs->pink2 = fl_vxp2_flushf(pink2); vs->br_lp = fl_vxp2_flushf(br_lp);
    vs->rng = rng; vs->fry_x1 = fry_x1; vs->fry_F1 = (float)fry_F1_d;
    fl_vstoreu4(vs->s1, v_s1); fl_vstoreu4(vs->s2, v_s2);
    vs->s1[4] = f5_s1; vs->s2[4] = f5_s2;
    vs->adaa_l_x1 = adaa_lx1; vs->adaa_r_x1 = adaa_rx1;
    vs->adaa_l_F1 = adaa_lF1; vs->adaa_r_F1 = adaa_rF1;
    vs->dc_x = fl_vxp2_flushf(dc_x); vs->dc_y = fl_vxp2_flushf(dc_y);
    vs->rms_env = rms_env;
    for (k = 0u; k < 5u; ++k) {
        vs->prev_f[k] = f_hz[k]; vs->prev_k[k] = bw_hz[k]; vs->prev_w[k] = f_w[k];
        vs->s1[k] = fl_vxp2_flushf(vs->s1[k]); vs->s2[k] = fl_vxp2_flushf(vs->s2[k]);
    }
    vs->nas_s1 = fl_vxp2_flushf(vs->nas_s1); vs->nas_s2 = fl_vxp2_flushf(vs->nas_s2);
    vs->sib_s1 = fl_vxp2_flushf(vs->sib_s1); vs->sib_s2 = fl_vxp2_flushf(vs->sib_s2);
    vs->sib2_s1 = fl_vxp2_flushf(vs->sib2_s1); vs->sib2_s2 = fl_vxp2_flushf(vs->sib2_s2);
    vs->ch_s1 = fl_vxp2_flushf(vs->ch_s1); vs->ch_s2 = fl_vxp2_flushf(vs->ch_s2);
}
