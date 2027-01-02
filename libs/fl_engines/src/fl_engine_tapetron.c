/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 tapetron_kernel.h) */
/* #85 TAPE-TRON renderer and vtable adapter (cached double ADAA1 + wow/flutter). */

#include "fl_tapetron_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

typedef struct fl_tt_adaa1_cfg {
    double b;
    double tb;
    double inv_d0;
    double lb;
    int    is_sym;
} fl_tt_adaa1_cfg_t;

typedef struct fl_tt_adaa1_reg {
    double x1;
    double F1;
} fl_tt_adaa1_reg_t;

static double fl_tt_tanh_d(double x)
{
    double a = x < 0.0 ? -x : x;
    double e, r;
    if (a < 1e-4) { return x; }
    if (a > 9.5) { return x > 0.0 ? 1.0 : -1.0; }
    e = flm_exp_d(-2.0 * a);
    r = (1.0 - e) / (1.0 + e);
    return x > 0.0 ? r : -r;
}

static double fl_tt_tanh_F1_d(double u)
{
    double au = u < 0.0 ? -u : u;
    double t, v, v2, p;
    if (au < 0.05) {
        double u2 = u * u;
        return u2 * (0.5 + u2 * (-1.0 / 12.0 + u2 * (1.0 / 45.0)));
    }
    if (au > 18.0) { return au - 0.6931471805599453; }
    t = flm_exp_d(-2.0 * au);
    v = t / (2.0 + t);
    v2 = v * v;
    p = (((((1.0 / 13.0) * v2 + (1.0 / 11.0)) * v2 + (1.0 / 9.0)) * v2
        + (1.0 / 7.0)) * v2 + (1.0 / 5.0)) * v2 + (1.0 / 3.0);
    return au + (2.0 * v * (1.0 + v2 * p)) - 0.6931471805599453;
}

static void fl_tt_adaa1_cfg_init(fl_tt_adaa1_cfg_t *cfg, float bias)
{
    if (bias > -1e-4f && bias < 1e-4f) {
        cfg->is_sym = 1;
        cfg->b = 0.0;
        cfg->tb = 0.0;
        cfg->inv_d0 = 1.0;
        cfg->lb = 0.0;
    } else {
        double b = (double)flm_clampf(bias, -0.55f, 0.55f);
        double tb = fl_tt_tanh_d(b);
        double d0 = 1.0 - tb * tb;
        if (d0 < 0.25) { d0 = 0.25; }
        cfg->is_sym = 0;
        cfg->b = b;
        cfg->tb = tb;
        cfg->inv_d0 = 1.0 / d0;
        cfg->lb = fl_tt_tanh_F1_d(b);
    }
}

static void fl_tt_adaa1_load(fl_tt_adaa1_reg_t *r, const fl_tt_adaa1_cfg_t *cfg, float x1_f)
{
    double x1d = (double)x1_f;
    r->x1 = x1d;
    if (cfg->is_sym) {
        r->F1 = fl_tt_tanh_F1_d(x1d);
    } else {
        r->F1 = (fl_tt_tanh_F1_d(x1d + cfg->b) - cfg->lb - cfg->tb * x1d) * cfg->inv_d0;
    }
}

static float fl_tt_adaa1_step(fl_tt_adaa1_reg_t *r, const fl_tt_adaa1_cfg_t *cfg, float x)
{
    double xd = (double)x;
    double x1d = r->x1;
    double dx = xd - x1d;
    double Fx, y;
    if (cfg->is_sym) {
        Fx = fl_tt_tanh_F1_d(xd);
        y = ((dx < 0.0 ? -dx : dx) < 5e-3) ? fl_tt_tanh_d(0.5 * (xd + x1d)) : (Fx - r->F1) / dx;
    } else {
        Fx = (fl_tt_tanh_F1_d(xd + cfg->b) - cfg->lb - cfg->tb * xd) * cfg->inv_d0;
        y = ((dx < 0.0 ? -dx : dx) < 5e-3)
          ? (fl_tt_tanh_d(0.5 * (xd + x1d) + cfg->b) - cfg->tb) * cfg->inv_d0
          : (Fx - r->F1) / dx;
    }
    r->x1 = xd;
    r->F1 = Fx;
    return (float)y;
}

static void fl_tapetron_note_on(fl_tapetron_vst_t *vs, const int16_t p[8],
                                uint32_t voice_idx, uint32_t voice_age, uint8_t vel)
{
    float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.10f, 1.0f);
    uint32_t k;

    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        vs->tape_gain = 1.0f;
        fl_tpt_smooth_snap(&vs->sm_mix,  (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_tone, (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_wow,  (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_hiss, (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f));
    }

    vs->rng = (voice_age * 2654435761u) ^ (voice_idx * 2246822519u) ^ 0x7A9E7015u;
    if (vs->rng == 0u) { vs->rng = 0x13572469u; }

    for (k = 0u; k < 3u; ++k) {
        vs->ph_a[k] = fl_tt_wrap01((float)((voice_idx + k) & 7u) * 0.125f + 0.07f * (float)k);
        vs->ph_b[k] = fl_tt_wrap01(vs->ph_a[k] + 0.31f);
        vs->svf_a[k][0] = 0.0f; vs->svf_a[k][1] = 0.0f;
        vs->svf_b[k][0] = 0.0f; vs->svf_b[k][1] = 0.0f;
    }
    vs->noise_svf_a[0] = 0.0f; vs->noise_svf_a[1] = 0.0f;
    vs->noise_svf_b[0] = 0.0f; vs->noise_svf_b[1] = 0.0f;
    vs->wow_ph = fl_tt_wrap01(0.5f * (1.0f + fl_tt_rand_bi(&vs->rng)));
    vs->flt_ph = fl_tt_wrap01(0.5f * (1.0f + fl_tt_rand_bi(&vs->rng)));
    vs->trem_ph = fl_tt_wrap01((float)(voice_idx & 3u) * 0.25f);
    vs->note_elapsed_s = 0.0f;
    vs->tape_pos_s = 0.0f;
    vs->tape_stopped = 0u;
    vs->tape_gain = 1.0f;
    vs->prev_gate = 1u;
    vs->off_thump_env = 0.0f;
    vs->off_thump_ph = 0.0f;
    vs->dropout_env = 1.0f;
    vs->dropout_tgt = 1.0f;
    vs->head_bump_s1 = 0.0f;
    vs->head_bump_s2 = 0.0f;
    vs->az_lp_l = 0.0f;
    vs->az_lp_r = 0.0f;
    vs->mech_env = 0.55f + 0.45f * vel01;
    vs->mech_ph = 0.0f;
    vs->vel01 = vel01;
}

static void fl_tapetron_render_f32(fl_tapetron_vst_t *vs, const int16_t p[8], float fs,
                                   uint32_t voice_idx, float dt_1x_in, uint8_t note, uint8_t gate,
                                   float cut_mod, uint32_t n_act,
                                   float *out_l, float *out_r, uint32_t n)
{
    float inv_fs = 1.0f / fs;
    uint32_t strip_a = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_TT_STRIP_N - 1);
    uint32_t strip_b = (uint32_t)flm_clampi(p[1], 0, (int32_t)FL_TT_STRIP_N - 1);
    uint32_t play_mode = (uint32_t)flm_clampi(p[7], 0, (int32_t)FL_TT_PLAY_N - 1);
    float mix_tgt  = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float tone_tgt = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.0f, 1.0f);
    float wow_tgt  = flm_clampf((float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float hiss_tgt = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float mech01   = flm_clampf((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float g_sm = fl_tpt_smooth_G(75.0f, fs / (float)n);
    float mix_cur  = flm_clampf(fl_tpt_smooth_step(&vs->sm_mix,  mix_tgt,  g_sm), 0.0f, 1.0f);
    float tone_cur = flm_clampf(fl_tpt_smooth_step(&vs->sm_tone, tone_tgt, g_sm), 0.0f, 1.0f);
    float wow_cur  = flm_clampf(fl_tpt_smooth_step(&vs->sm_wow,  wow_tgt,  g_sm), 0.0f, 1.0f);
    float hiss_cur = flm_clampf(fl_tpt_smooth_step(&vs->sm_hiss, hiss_tgt, g_sm), 0.0f, 1.0f);
    float dt_1x = flm_clampf(dt_1x_in, 1e-5f, 0.42f);
    const fl_tt_strip_spec_t *sa = &FL_TT_STRIPS[strip_a];
    const fl_tt_strip_spec_t *sb = &FL_TT_STRIPS[strip_b];
    fl_tt_strip_coef_t ca, cb;
    int do_a = (mix_cur < 0.999f);
    int do_b = (mix_cur > 0.001f) && (strip_b != strip_a || !do_a);
    int dup_b = (mix_cur > 0.001f) && (strip_b == strip_a && do_a);
    float sag_tgt, capstan_mul, varispd_st, tone_eff;
    float hpf_rc, hb_g, hb_a1, hb_a2, hb_a3;
    float lpf_hz, lpf_g, lpf_a1, lpf_a2, lpf_a3;
    float box_g, box_a1, box_a2, box_a3;
    uint32_t rng = vs->rng;
    float wow_dt, flt_dt, trem_dt, off_thump_dt, poly_comp, vel_gain, vfs_scale;
    int stereo_on;
    float pan_sgn, az_shift, az_a_l, az_a_r;
    float mech_dec, splice_dec, mech_dt, sat_drive, sat_bias, sat_comp;
    float ab_eq, chf_mech_scale, hiss_scale, splice_scale, dropout_min;
    float dt_base_cap, wow_mod_0, wow_mod_1;
    fl_tt_adaa1_cfg_t adaa_cfg;
    fl_tt_adaa1_reg_t adaa_l, adaa_r;
    float eq_hpf_x1, eq_hpf_y1, eq_lpf_s1, eq_lpf_s2, eq_box_s1, eq_box_s2;
    float hb_s1, hb_s2, az_lp_l, az_lp_r, hiss_lp, hiss_hp_x, hiss_hp_y;
    float dc_xl, dc_yl, dc_xr, dc_yr;
    float wow_ph, flt_ph, trem_ph, mech_env, mech_ph, splice_env;
    float off_thump_env, off_thump_ph, dropout_env, dropout_tgt;
    float tape_pos_s, tape_gain, note_t;
    uint8_t tape_stopped;
    fl_tt_strip_env_t eva, evb;
    fl_tt_strip_reg_t sra, srb;
    FL_ALIGN16 float lfo_ph[4], lfo_s[4];
    uint32_t i;

    memset(&ca, 0, sizeof(ca));
    memset(&cb, 0, sizeof(cb));
    memset(&adaa_l, 0, sizeof(adaa_l));
    memset(&adaa_r, 0, sizeof(adaa_r));
    fl_tt_build_strip_coef(sa, fs, inv_fs, &ca);
    if (do_b) { fl_tt_build_strip_coef(sb, fs, inv_fs, &cb); }

    sag_tgt = flm_clampf((float)(n_act > 1u ? (n_act - 1u) : 0u) * 0.0024f * (0.35f + 0.65f * wow_cur), 0.0f, 0.012f);
    capstan_mul = 1.0f - sag_tgt;
    varispd_st = flm_clampf(((float)note - 60.0f) * (1.0f / 24.0f), -1.2f, 1.2f);
    tone_eff = flm_clampf(tone_cur + 0.14f * varispd_st - sag_tgt * 12.0f, 0.0f, 1.0f);

    hpf_rc = flm_expf(-FLM_TAU * 95.0f * inv_fs);
    hb_g = flm_tanf(FLM_PI * 82.0f * inv_fs);
    hb_a1 = 1.0f / (1.0f + hb_g * (hb_g + 1.15f));
    hb_a2 = hb_g * hb_a1;
    hb_a3 = hb_g * hb_a2;

    lpf_hz = flm_clampf(1150.0f * flm_exp2f(tone_eff * 2.80f), 1000.0f, fs * 0.39f);
    lpf_g = flm_tanf(FLM_PI * lpf_hz * inv_fs);
    lpf_a1 = 1.0f / (1.0f + lpf_g * (lpf_g + 1.25f));
    lpf_a2 = lpf_g * lpf_a1;
    lpf_a3 = lpf_g * lpf_a2;

    box_g = flm_tanf(FLM_PI * 860.0f * inv_fs);
    box_a1 = 1.0f / (1.0f + box_g * (box_g + 0.85f));
    box_a2 = box_g * box_a1;
    box_a3 = box_g * box_a2;

    vs->wow_rw = flm_clampf(vs->wow_rw * 0.985f + fl_tt_rand_bi(&rng) * 0.06f, -1.0f, 1.0f);
    vs->flt_rw = flm_clampf(vs->flt_rw * 0.960f + fl_tt_rand_bi(&rng) * 0.14f, -1.0f, 1.0f);
    vs->az_rw  = flm_clampf(vs->az_rw  * 0.992f + fl_tt_rand_bi(&rng) * 0.05f, -1.0f, 1.0f);

    wow_dt = flm_clampf((0.45f + 0.65f * ((float)(voice_idx & 7u) * (1.0f / 7.0f))) + 0.22f * vs->wow_rw, 0.35f, 1.30f) * inv_fs;
    flt_dt = flm_clampf((5.60f + 4.40f * ((float)((voice_idx * 3u) & 7u) * (1.0f / 7.0f))) + 1.15f * vs->flt_rw, 5.00f, 11.00f) * inv_fs;
    trem_dt = 5.20f * inv_fs;
    off_thump_dt = 78.0f * inv_fs;

    if (vs->prev_gate && !gate && mech01 > 0.02f) {
        vs->off_thump_env = 0.48f * mech01;
        vs->off_thump_ph = 0.0f;
    }
    vs->prev_gate = gate ? 1u : 0u;

    poly_comp = (n_act > 1u) ? flm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    vel_gain = 0.28f + 0.72f * vs->vel01;
    vfs_scale = 0.72f * poly_comp * vel_gain * 0.88f;
    stereo_on = (dt_1x * fs >= 78.0f);
    pan_sgn = (voice_idx & 1u) ? 1.0f : -1.0f;
    az_shift = stereo_on ? (0.08f + 0.14f * wow_cur) * vs->az_rw : 0.0f;
    az_a_l = flm_clampf(0.76f + 0.14f * az_shift, 0.50f, 0.94f);
    az_a_r = flm_clampf(0.76f - 0.14f * az_shift, 0.50f, 0.94f);
    mech_dec = flm_expf(-inv_fs / 0.016f);
    splice_dec = flm_expf(-inv_fs / 0.012f);
    mech_dt = 112.0f * inv_fs;
    sat_drive = 1.0f + hiss_cur * 0.82f;
    sat_bias = 0.12f * hiss_cur;
    sat_comp = 1.0f / (1.0f + 0.42f * hiss_cur);
    ab_eq = (strip_b != strip_a) ? (1.0f + 0.414f * (1.0f - flm_fabsf(2.0f * mix_cur - 1.0f))) : 1.0f;
    chf_mech_scale = 0.35f + 0.65f * mech01;
    hiss_scale = hiss_cur * 0.011f;
    splice_scale = 0.055f * hiss_cur;
    dropout_min = flm_clampf(1.0f - 0.25f * hiss_cur, 0.72f, 1.0f);
    dt_base_cap = dt_1x * capstan_mul;
    wow_mod_0 = wow_cur * 0.015f;
    wow_mod_1 = wow_cur * 0.0055f;

    fl_tt_adaa1_cfg_init(&adaa_cfg, sat_bias);
    fl_tt_adaa1_load(&adaa_l, &adaa_cfg, vs->adaa_l_x1);
    if (stereo_on) { fl_tt_adaa1_load(&adaa_r, &adaa_cfg, vs->adaa_r_x1); }

    eq_hpf_x1 = vs->eq_hpf_x1; eq_hpf_y1 = vs->eq_hpf_y1;
    eq_lpf_s1 = vs->eq_lpf_s1; eq_lpf_s2 = vs->eq_lpf_s2;
    eq_box_s1 = vs->eq_box_s1; eq_box_s2 = vs->eq_box_s2;
    hb_s1 = vs->head_bump_s1; hb_s2 = vs->head_bump_s2;
    az_lp_l = vs->az_lp_l; az_lp_r = vs->az_lp_r;
    hiss_lp = vs->hiss_lp; hiss_hp_x = vs->hiss_hp_x; hiss_hp_y = vs->hiss_hp_y;
    dc_xl = vs->dc_xl; dc_yl = vs->dc_yl; dc_xr = vs->dc_xr; dc_yr = vs->dc_yr;
    wow_ph = vs->wow_ph; flt_ph = vs->flt_ph; trem_ph = vs->trem_ph;
    mech_env = vs->mech_env; mech_ph = vs->mech_ph; splice_env = vs->splice_env;
    off_thump_env = vs->off_thump_env; off_thump_ph = vs->off_thump_ph;
    dropout_env = vs->dropout_env; dropout_tgt = vs->dropout_tgt;
    tape_pos_s = vs->tape_pos_s; tape_gain = vs->tape_gain;
    tape_stopped = vs->tape_stopped; note_t = vs->note_elapsed_s;

    fl_tt_strip_env_init(&eva, sa, note_t + inv_fs, inv_fs);
    fl_tt_strip_env_init(&evb, sb, note_t + inv_fs, inv_fs);
    if (do_a) { fl_tt_strip_reg_load(&sra, sa, &ca, &eva, vs->ph_a, vs->svf_a, vs->noise_svf_a, note_t + inv_fs, inv_fs); }
    if (do_b) { fl_tt_strip_reg_load(&srb, sb, &cb, &evb, vs->ph_b, vs->svf_b, vs->noise_svf_b, note_t + inv_fs, inv_fs); }

    for (i = 0u; i < n; ++i) {
        float pitch_mod, dt_mod, inv_dt_mod, wn, side_a = 0.0f, side_b = 0.0f;
        float sig_a = 0.0f, sig_b = 0.0f, sig_m, sig_s, hiss_hp;
        float hpf_y, hb_v3, hb_v1, hb_v2, bumped;
        float box_v3, box_v1, box_v2, eq_mid;
        float lpf_v3, lpf_v1, lpf_v2, head_sig;
        float l_in, r_in, l_sat, r_sat, dcl, dcr, out_lf, out_rf;

        if (gate) {
            if (play_mode == FL_TT_PLAY_LOOP) {
                tape_pos_s += inv_fs;
                if (tape_pos_s >= 8.0f) { tape_pos_s -= 8.0f; splice_env = 1.0f; }
                tape_gain = 1.0f;
            } else {
                tape_pos_s += inv_fs;
                if (tape_pos_s >= 8.0f) { tape_pos_s = 8.0f; tape_gain = 0.0f; tape_stopped = 1u; }
                else if (play_mode == FL_TT_PLAY_8S_STOP && tape_pos_s > 7.92f) { tape_gain = (8.0f - tape_pos_s) * (1.0f / 0.08f); }
                else if (play_mode == FL_TT_PLAY_8S_FADE && tape_pos_s > 6.0f) {
                    float u = (8.0f - tape_pos_s) * 0.5f;
                    tape_gain = u * u * (3.0f - 2.0f * u);
                } else { tape_gain = 1.0f; }
            }
        } else if (play_mode != FL_TT_PLAY_LOOP && tape_pos_s > 0.0f) {
            tape_pos_s -= 3.2f * inv_fs;
            if (tape_pos_s <= 0.0f) { tape_pos_s = 0.0f; tape_stopped = 0u; }
        }

        note_t += inv_fs;
        wow_ph = fl_tt_wrap01_inc(wow_ph + wow_dt);
        flt_ph = fl_tt_wrap01_inc(flt_ph + flt_dt);
        trem_ph = fl_tt_wrap01_inc(trem_ph + trem_dt);
        mech_ph = fl_tt_wrap01_inc(mech_ph + mech_dt);
        lfo_ph[0] = wow_ph; lfo_ph[1] = flt_ph; lfo_ph[2] = trem_ph; lfo_ph[3] = mech_ph;
        fl_vstore4(lfo_s, fl_vsin_turns4(fl_vload4(lfo_ph)));

        pitch_mod = 1.0f + wow_mod_0 * lfo_s[0] + wow_mod_1 * lfo_s[1];
        dt_mod = flm_clampf(dt_base_cap * pitch_mod, 1e-5f, 0.44f);
        inv_dt_mod = 1.0f / dt_mod;
        wn = fl_tt_rand_bi(&rng);

        if (do_a) { sig_a = fl_tt_eval_strip_fast(sa, &ca, &eva, &sra, dt_mod, inv_dt_mod, wn, chf_mech_scale, lfo_s[2], &side_a); }
        if (do_b) { sig_b = fl_tt_eval_strip_fast(sb, &cb, &evb, &srb, dt_mod, inv_dt_mod, wn, chf_mech_scale, lfo_s[2], &side_b); }
        else if (dup_b) { sig_b = sig_a; side_b = side_a; }

        sig_m = (sig_a + mix_cur * (sig_b - sig_a)) * ab_eq;
        sig_s = (side_a + mix_cur * (side_b - side_a)) * ab_eq;
        if (mech_env > 1e-4f && mech01 > 0.002f) { sig_m += (lfo_s[3] * 0.24f + wn * 0.10f) * mech_env * mech01; }
        mech_env *= mech_dec;
        if (splice_env > 1e-4f && hiss_cur > 0.02f) { sig_m += wn * splice_scale * splice_env; }
        splice_env *= splice_dec;
        if (off_thump_env > 1e-4f) {
            off_thump_ph = fl_tt_wrap01_inc(off_thump_ph + off_thump_dt);
            sig_m += (fl_tt_sin_turns_f(off_thump_ph) * 0.14f + wn * 0.05f) * off_thump_env;
            off_thump_env *= 0.9968f;
        }
        if (hiss_cur > 0.15f && fl_tt_rand_bi(&rng) > 0.99945f) { dropout_tgt = dropout_min; }
        else if (dropout_tgt < 1.0f && fl_tt_rand_bi(&rng) > 0.995f) { dropout_tgt = 1.0f; }
        dropout_env += 0.0045f * (dropout_tgt - dropout_env);

        hiss_lp += 0.36f * (wn - hiss_lp);
        hiss_hp = hiss_lp - hiss_hp_x + 0.94f * hiss_hp_y;
        hiss_hp_x = hiss_lp; hiss_hp_y = hiss_hp;
        sig_m += hiss_hp * hiss_scale;

        hpf_y = sig_m - eq_hpf_x1 + hpf_rc * eq_hpf_y1;
        eq_hpf_x1 = sig_m; eq_hpf_y1 = hpf_y;
        hb_v3 = hpf_y - hb_s2; hb_v1 = hb_a1 * hb_s1 + hb_a2 * hb_v3; hb_v2 = hb_s2 + hb_a2 * hb_s1 + hb_a3 * hb_v3;
        hb_s1 = flm_clampf(2.0f * hb_v1 - hb_s1, -6.0f, 6.0f); hb_s2 = flm_clampf(2.0f * hb_v2 - hb_s2, -6.0f, 6.0f);
        bumped = hpf_y + 0.24f * hb_v1;
        box_v3 = bumped - eq_box_s2; box_v1 = box_a1 * eq_box_s1 + box_a2 * box_v3; box_v2 = eq_box_s2 + box_a2 * eq_box_s1 + box_a3 * box_v3;
        eq_box_s1 = flm_clampf(2.0f * box_v1 - eq_box_s1, -6.0f, 6.0f); eq_box_s2 = flm_clampf(2.0f * box_v2 - eq_box_s2, -6.0f, 6.0f);
        eq_mid = bumped + 0.24f * box_v1;
        lpf_v3 = eq_mid - eq_lpf_s2; lpf_v1 = lpf_a1 * eq_lpf_s1 + lpf_a2 * lpf_v3; lpf_v2 = eq_lpf_s2 + lpf_a2 * eq_lpf_s1 + lpf_a3 * lpf_v3;
        eq_lpf_s1 = flm_clampf(2.0f * lpf_v1 - eq_lpf_s1, -6.0f, 6.0f); eq_lpf_s2 = flm_clampf(2.0f * lpf_v2 - eq_lpf_s2, -6.0f, 6.0f);
        head_sig = lpf_v2 * dropout_env * 1.45f * tape_gain;

        if (stereo_on) {
            float side_sig = (sig_s + az_shift * head_sig) * pan_sgn * tape_gain;
            az_lp_l += az_a_l * ((head_sig + side_sig * 0.42f) - az_lp_l);
            az_lp_r += az_a_r * ((head_sig - side_sig * 0.42f) - az_lp_r);
            l_in = az_lp_l; r_in = az_lp_r;
        } else {
            az_lp_l += az_a_l * (head_sig - az_lp_l);
            az_lp_r += az_a_r * (head_sig - az_lp_r);
            l_in = head_sig; r_in = head_sig;
        }
        l_sat = fl_tt_adaa1_step(&adaa_l, &adaa_cfg, l_in * sat_drive) * sat_comp;
        r_sat = stereo_on ? (fl_tt_adaa1_step(&adaa_r, &adaa_cfg, r_in * sat_drive) * sat_comp) : l_sat;
        dcl = l_sat - dc_xl + 0.9965f * dc_yl; dc_xl = l_sat; dc_yl = dcl;
        dcr = r_sat - dc_xr + 0.9965f * dc_yr; dc_xr = r_sat; dc_yr = dcr;
        out_lf = fl_tt_tanh_f(dcl * 0.96f);
        out_rf = stereo_on ? fl_tt_tanh_f(dcr * 0.96f) : out_lf;
        out_l[i] += out_lf * vfs_scale;
        out_r[i] += out_rf * vfs_scale;
    }

    if (do_a) { fl_tt_strip_reg_store(&sra, vs->ph_a, vs->svf_a, vs->noise_svf_a); }
    if (do_b) { fl_tt_strip_reg_store(&srb, vs->ph_b, vs->svf_b, vs->noise_svf_b); }
    vs->adaa_l_x1 = (float)adaa_l.x1; vs->adaa_l_F1 = (float)adaa_l.F1;
    if (stereo_on) { vs->adaa_r_x1 = (float)adaa_r.x1; vs->adaa_r_F1 = (float)adaa_r.F1; }
    vs->rng = rng;
    vs->eq_hpf_x1 = fl_tt_flushf(eq_hpf_x1); vs->eq_hpf_y1 = fl_tt_flushf(eq_hpf_y1);
    vs->eq_lpf_s1 = fl_tt_flushf(eq_lpf_s1); vs->eq_lpf_s2 = fl_tt_flushf(eq_lpf_s2);
    vs->eq_box_s1 = fl_tt_flushf(eq_box_s1); vs->eq_box_s2 = fl_tt_flushf(eq_box_s2);
    vs->head_bump_s1 = fl_tt_flushf(hb_s1); vs->head_bump_s2 = fl_tt_flushf(hb_s2);
    vs->az_lp_l = fl_tt_flushf(az_lp_l); vs->az_lp_r = fl_tt_flushf(az_lp_r);
    vs->hiss_lp = fl_tt_flushf(hiss_lp); vs->hiss_hp_x = fl_tt_flushf(hiss_hp_x); vs->hiss_hp_y = fl_tt_flushf(hiss_hp_y);
    vs->dc_xl = fl_tt_flushf(dc_xl); vs->dc_yl = fl_tt_flushf(dc_yl);
    vs->dc_xr = fl_tt_flushf(dc_xr); vs->dc_yr = fl_tt_flushf(dc_yr);
    vs->wow_ph = wow_ph; vs->flt_ph = flt_ph; vs->trem_ph = trem_ph;
    vs->mech_env = fl_tt_flushf(mech_env); vs->mech_ph = mech_ph; vs->splice_env = fl_tt_flushf(splice_env);
    vs->off_thump_env = fl_tt_flushf(off_thump_env); vs->off_thump_ph = off_thump_ph;
    vs->dropout_env = dropout_env; vs->dropout_tgt = dropout_tgt;
    vs->tape_pos_s = tape_pos_s; vs->tape_gain = tape_gain;
    vs->tape_stopped = tape_stopped; vs->note_elapsed_s = note_t;
}

static void tapetron_v_init(void *state, const void *shared, double sample_rate)
{
    fl_tapetron_vst_t *vs = (fl_tapetron_vst_t *)state;
    (void)shared;
    (void)sample_rate;
    if (vs == NULL) { return; }
    memset(vs, 0, sizeof(*vs));
}

static void tapetron_v_note_on(void *state, const void *shared,
                               const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_tapetron_vst_t *vs = (fl_tapetron_vst_t *)state;
    int16_t p[8];
    uint32_t m;
    (void)shared;
    if (vs == NULL || ctx == NULL) { return; }
    for (m = 0u; m < 8u; ++m) {
        p[m] = (int16_t)(flm_clampf(ctx->macro[m], 0.0f, 1.0f) * 127.0f);
    }
    fl_tapetron_note_on(vs, p, ctx->voice_index, seed, (uint8_t)flm_clampf(ctx->velocity * 127.0f, 1.0f, 127.0f));
}

static void tapetron_v_render(void *state, const void *shared,
                              const fl_engine_render_ctx_t *ctx,
                              float *out_l, float *out_r, uint32_t frames)
{
    fl_tapetron_vst_t *vs = (fl_tapetron_vst_t *)state;
    int16_t p[8];
    float fs, f0, dt;
    uint32_t i;
    (void)shared;
    if (vs == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    f0 = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));
    dt = f0 / fs;

    p[0] = (int16_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * (float)FL_TT_STRIP_N);
    p[1] = (int16_t)(flm_clampf(ctx->macro[1], 0.0f, 0.999f) * (float)FL_TT_STRIP_N);
    p[2] = (int16_t)(flm_clampf(ctx->macro[2], 0.0f, 1.0f) * 127.0f);
    p[3] = (int16_t)(flm_clampf(ctx->macro[3], 0.0f, 1.0f) * 127.0f);
    p[4] = (int16_t)(flm_clampf(ctx->macro[4], 0.0f, 1.0f) * 127.0f);
    p[5] = (int16_t)(flm_clampf(ctx->macro[5], 0.0f, 1.0f) * 127.0f);
    p[6] = (int16_t)(flm_clampf(ctx->macro[6], 0.0f, 1.0f) * 127.0f);
    p[7] = (int16_t)(flm_clampf(ctx->macro[7], 0.0f, 0.999f) * (float)FL_TT_PLAY_N);

    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    fl_tapetron_render_f32(vs, p, fs, ctx->voice_index, dt, ctx->note, ctx->gate,
                           ctx->mod_cutoff, ctx->active_voices > 0u ? ctx->active_voices : 1u,
                           out_l, out_r, frames);
    for (i = 0u; i < frames; ++i) {
        out_l[i] = isfinite(out_l[i]) ? flm_clampf(out_l[i], -1.0f, 1.0f) : 0.0f;
        out_r[i] = isfinite(out_r[i]) ? flm_clampf(out_r[i], -1.0f, 1.0f) : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_tapetron = {
    FL_ENGINE_ABI_VERSION,
    "fl.tapetron",
    "TAPE-TRON",
    0u,
    sizeof(fl_tapetron_vst_t),
    NULL,
    tapetron_v_init,
    tapetron_v_note_on,
    tapetron_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_tapetron_vtable(void)
{
    return &fl_vtable_tapetron;
}
