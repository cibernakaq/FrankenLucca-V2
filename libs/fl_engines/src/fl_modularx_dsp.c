/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 modular_x_kernel.h) */
/* #88 MODULAR-X DSP core: TZFM, Buchla ADAA1 fold, CP3 BJT drive, NR2 ladder, LPG. */

#include "fl_modularx_internal.h"

#include <string.h>

static const int8_t FL_MODX_S960_PAT[8][8] = {
    {  0,  7, 12,  7,  3, 10,  7,  5 },
    {  0,  4,  7, 12,  7,  4, 12, 16 },
    {  0,  0, 12,  0, 10,  0,  7,  5 },
    {  0,  5,  7, 12, 10,  0,  3,  7 },
    {  0,  3,  7, 10, 12,  7,  5,  3 },
    {  0, 12,  0, 12,  7, 19,  7, 12 },
    {  0,  4,  7, 11, 14, 11,  7,  4 },
    {  0,  7,  5, 10, 12,  3,  8,  0 }
};

static const uint16_t FL_MODX_QUANT_MASK[8] = {
    0x000u, 0xFFFu, 0x5A9u, 0x5ADu, 0xAB5u, 0x6ADu, 0x081u, 0x001u
};

static float fl_modx_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static float fl_modx_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) { return 0.0f; }
    return flm_flush(x);
}

static float fl_modx_wrap01(float p)
{
    float w = p - flm_floorf(p);
    return w < 0.0f ? (w + 1.0f) : w;
}

static float fl_modx_blep(float t, float dt)
{
    float adt = dt < 0.0f ? -dt : dt;
    if (adt < 1e-6f) { return 0.0f; }
    if (t < adt) {
        float x = t / adt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - adt) {
        float x = (t - 1.0f) / adt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static float fl_modx_osc(uint32_t wave, float ph, float dt)
{
    switch (wave & 3u) {
    case 0u: return (2.0f * ph - 1.0f) - fl_modx_blep(ph, dt);
    case 1u: return ((ph < 0.5f) ? 1.0f : -1.0f) + fl_modx_blep(ph, dt) - fl_modx_blep(fl_modx_wrap01(ph + 0.5f), dt);
    case 2u: return (ph < 0.5f) ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph);
    default: return flm_sin_turns(ph);
    }
}

static float fl_modx_cp3_sat(float x, float drv01, float *x1, float *F1)
{
    float g, bias, u, y;
    if (drv01 <= 0.01f) { return x; }
    g = 1.0f + drv01 * 3.6f;
    bias = 0.24f * drv01;
    u = fl_modx_clampf(x * g + bias, -6.0f, 6.0f);
    y = flm_tanh_adaa1(u, x1, F1) - fl_vp_tanhf(bias);
    return y * (1.12f / (1.0f + 0.42f * drv01));
}

static float fl_modx_quantize_semi(float semi, uint32_t qidx)
{
    uint16_t mask;
    int32_t note_i, step;
    if (qidx == 0u || qidx >= 8u) { return semi; }
    mask = FL_MODX_QUANT_MASK[qidx];
    if (qidx == 1u) { return (float)((int32_t)(semi + (semi >= 0.0f ? 0.5f : -0.5f))); }
    note_i = (int32_t)(semi + (semi >= 0.0f ? 0.5f : -0.5f));
    for (step = 0; step <= 6; ++step) {
        int32_t up = ((note_i + step) % 12 + 12) % 12;
        int32_t dn = ((note_i - step) % 12 + 12) % 12;
        if (mask & (uint16_t)(1u << up)) { return (float)(note_i + step); }
        if (mask & (uint16_t)(1u << dn)) { return (float)(note_i - step); }
    }
    return (float)note_i;
}

static uint32_t fl_modx_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x88F0D1A9u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static uint8_t fl_modx_s960_next_step(uint8_t cur, uint8_t len1_8, uint8_t skip_mask)
{
    uint32_t len = len1_8;
    uint32_t k;
    if (len < 1u) { len = 1u; }
    if (len > 8u) { len = 8u; }
    for (k = 1u; k <= len; ++k) {
        uint32_t next = ((uint32_t)cur + k) % len;
        if ((skip_mask & (uint8_t)(1u << next)) == 0u) {
            return (uint8_t)next;
        }
    }
    return 0u;
}

void fl_modx_note_on(fl_modx_voice_t *vs, uint32_t vi, uint8_t vel,
                     uint8_t note, uint32_t age, int env_active)
{
    float vel01;
    if (vs == NULL) { return; }
    if (!env_active) {
        memset(vs, 0, sizeof(*vs));
        vs->rung_sr = (uint8_t)(0xA5u ^ (vi * 29u));
    }
    vel01 = (float)flm_clampi((int32_t)vel, 1, 127) * (1.0f / 127.0f);
    vs->env1 = 1.0f;
    vs->env2 = 1.0f;
    vs->slope_dir = 1u;
    vs->lpg_env = 0.25f + 0.75f * vel01;
    vs->ping_imp = 0.90f * vel01;
    vs->s960_step = 0u;
    vs->s960_ph = 0.0f;
    vs->rng = (age * 2654435761u) ^ ((uint32_t)note * 40503u) ^ 0xA8801C3Du;
    vs->v_drift = (float)((int32_t)(fl_modx_rng(&vs->rng) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);
    vs->inited = 1u;
}

void fl_modx_render_f32(fl_modx_voice_t *vs, const fl_modx_cfg_t *cfg,
                        const fl_modx_frame_in_t *in,
                        float *out_l, float *out_r, uint32_t n)
{
    const int16_t *p;
    float fs, inv_fs;
    uint32_t flt_mode, log_mode, ping_en, sync_en;
    uint32_t asym_fold, wave1, v2w_raw, wave2, wave3, vco3_mode, tzfm_en;
    uint32_t env2_mode, env2_rise, quant_idx;
    uint32_t rung_chaos, rung_clk, st_drift;
    uint8_t s960_len, s960_skip;
    uint32_t s960_pat, s960_trp, s960_drf;
    float cp3_01, v2_semi, v2_ratio, fold01, ring01, cut01, res01, lpg_dec;
    float lfo1_hz, lfo2_hz, sh_hz;
    float drift_mul, dt1, dt2, dt3;
    float e1_coef, e2_dec_s, e2_rise_s, e2_coef, e2_r_inc, e2_f_inc, lpg_coef, ping_coef, k_svf;
    float bpm, s960_hz, mw01, a0, a1, da, voice_sc, pan_s, qpas_skew;
    int32_t note;
    uint8_t n_c = 0u;
    fl_modx_cord_t active_cords[FL_MODX_MAX_CORDS];
    float cord_w[FL_MODX_MAX_CORDS];
    float a1_s = 0.0f, a2_s = 0.0f, a3_s = 0.0f;
    float a1_sr = 0.0f, a2_sr = 0.0f, a3_sr = 0.0f;
    float a1_hp = 0.0f, a2_hp = 0.0f, a3_hp = 0.0f;
    float g_lad = 0.08f;
    uint32_t c, i;

    if (vs == NULL || cfg == NULL || in == NULL || out_l == NULL || out_r == NULL || n == 0u) {
        return;
    }
    if (!vs->inited) {
        fl_modx_note_on(vs, in->vi, 100u, (uint8_t)flm_clampi(in->note, 0, 127), 1u, 0);
    }

    p = in->p;
    fs = in->fs > 1000.0f ? in->fs : 48000.0f;
    inv_fs = 1.0f / fs;

    flt_mode = cfg->svf_mode & 7u;
    log_mode = (cfg->svf_mode >> 3u) & 7u;
    ping_en  = (cfg->svf_mode >> 6u) & 1u;
    sync_en  = (cfg->svf_mode >> 7u) & 1u;
    asym_fold = (cfg->cp3_drive >> 7u) & 1u;
    cp3_01 = (float)(cfg->cp3_drive & 0x7Fu) * (1.0f / 127.0f);
    wave1 = (uint32_t)flm_clampi(p[0], 0, 3);
    v2w_raw = cfg->vco_cfg & 7u;
    wave2 = (v2w_raw <= 3u) ? v2w_raw : ((wave1 + 1u) & 3u);
    wave3 = (cfg->vco_cfg >> 3u) & 3u;
    vco3_mode = (cfg->vco_cfg >> 5u) & 3u;
    tzfm_en = (cfg->vco_cfg >> 7u) & 1u;
    env2_mode = cfg->slope_cfg & 3u;
    env2_rise = (cfg->slope_cfg >> 2u) & 7u;
    quant_idx = (cfg->slope_cfg >> 5u) & 7u;
    rung_chaos = cfg->rung_cfg & 15u;
    rung_clk = (cfg->rung_cfg >> 4u) & 3u;
    st_drift = (cfg->rung_cfg >> 6u) & 3u;
    s960_len = (uint8_t)((cfg->seq960_cfg & 7u) + 1u);
    s960_pat = (cfg->seq960_cfg >> 3u) & 7u;
    s960_trp = (cfg->seq960_cfg >> 6u) & 1u;
    s960_drf = (cfg->seq960_cfg >> 7u) & 1u;
    s960_skip = cfg->seq960_skip;

    v2_semi = ((float)flm_clampi(p[1], 0, 127) - 64.0f) * 0.5f;
    v2_ratio = flm_exp2f(v2_semi * (1.0f / 12.0f));
    fold01 = fl_modx_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f) + in->shape_mod, 0.0f, 1.2f);
    ring01 = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    cut01 = fl_modx_clampf((float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f) + in->cut_mod, 0.0f, 1.0f);
    res01 = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    lpg_dec = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);
    lfo1_hz = 0.15f * flm_exp2f((float)flm_clampi(p[7], 0, 127) * (6.5f / 127.0f));
    lfo2_hz = 0.12f * flm_exp2f((float)cfg->lfo2_rate * (6.0f / 127.0f));
    sh_hz = 0.8f * flm_exp2f((float)cfg->sh_rate * (5.5f / 127.0f));

    drift_mul = (st_drift > 0u) ? (1.0f + vs->v_drift * (st_drift == 3u ? 0.0045f : 0.0022f)) : 1.0f;
    dt1 = fl_modx_clampf((float)in->base_inc * (1.0f / 4294967296.0f) * flm_exp2f((float)((int32_t)cfg->vco1_oct - 2)) * drift_mul, 1e-5f, 0.38f);
    dt2 = fl_modx_clampf((float)in->base_inc * (1.0f / 4294967296.0f) * flm_exp2f((float)((int32_t)cfg->vco2_oct - 2)) * v2_ratio * (1.0f - (drift_mul - 1.0f) * 0.5f), 1e-5f, 0.42f);
    if (vco3_mode == 1u) {
        float f3 = 55.0f * flm_exp2f((float)cfg->vco3_oct * 0.85f + (float)flm_clampi(p[1], 0, 127) * (1.0f / 64.0f));
        dt3 = fl_modx_clampf(f3 * inv_fs, 1e-5f, 0.38f);
    } else if (vco3_mode == 2u) {
        float f3 = 0.05f * flm_exp2f((float)cfg->vco3_oct * 1.4f + (float)flm_clampi(p[1], 0, 127) * (2.5f / 127.0f));
        dt3 = fl_modx_clampf(f3 * inv_fs, 1e-6f, 0.002f);
    } else if (vco3_mode == 3u) {
        uint32_t div = 2u + (cfg->vco3_oct % 5u) * 2u + ((uint32_t)flm_clampi(p[1], 0, 127) >> 5u);
        if (div > 16u) { div = 16u; }
        dt3 = fl_modx_clampf(dt1 / (float)div, 1e-5f, 0.30f);
    } else {
        dt3 = fl_modx_clampf((float)in->base_inc * (1.0f / 4294967296.0f) * flm_exp2f((float)((int32_t)cfg->vco3_oct - 2)), 1e-5f, 0.30f);
    }

    e1_coef = flm_expf(-inv_fs / (0.04f + 1.40f * lpg_dec));
    e2_dec_s = 0.02f + 0.90f * ((float)cfg->env2_dec * (1.0f / 127.0f));
    e2_rise_s = 0.004f + 0.08f * (float)env2_rise;
    e2_coef = flm_expf(-inv_fs / e2_dec_s);
    e2_r_inc = inv_fs / e2_rise_s;
    e2_f_inc = inv_fs / e2_dec_s;
    lpg_coef = flm_expf(-inv_fs / (0.03f + 1.80f * lpg_dec * lpg_dec));
    ping_coef = flm_expf(-inv_fs / 0.0035f);
    k_svf = 1.95f - 1.72f * res01;
    if (k_svf < 0.22f) { k_svf = 0.22f; }

    bpm = (in->bpm >= 40.0f && in->bpm <= 240.0f) ? in->bpm : 120.0f;
    s960_hz = s960_drf ? (lfo2_hz * 1.4f) : (bpm * (1.0f / 60.0f) * (1.0f + (float)cfg->lfo2_rate * (2.5f / 127.0f)));
    mw01 = fl_modx_clampf(in->mw01, 0.0f, 1.0f);
    a0 = in->amp0;
    a1 = in->amp1;
    da = (a1 - a0) / (float)n;
    voice_sc = in->vfs_scale * 1.15f / flm_sqrtf(1.0f + 0.42f * (float)((in->act_v < 1u ? 1u : in->act_v) - 1u));
    pan_s = (st_drift >= 1u) ? ((in->vi & 1u) ? 0.22f : -0.22f) : ((in->vi & 1u) ? 0.08f : -0.08f);
    qpas_skew = (st_drift >= 2u) ? (((in->vi & 1u) ? 0.06f : -0.06f) + 0.04f) : 0.0f;
    note = flm_clampi(in->note, 0, 127);

    for (c = 0u; c < FL_MODX_MAX_CORDS; ++c) {
        if ((cfg->cords[c].flags & 1u) && cfg->cords[c].src && cfg->cords[c].dst && cfg->cords[c].amt) {
            uint32_t sc;
            float sw;
            if (cfg->cords[c].src >= FL_MODX_SRC_N || cfg->cords[c].dst >= FL_MODX_DST_N) { continue; }
            sc = (cfg->cords[c].flags >> 1u) & 3u;
            sw = (sc == FL_MODX_SCENE_A) ? (1.0f - mw01) : (sc == FL_MODX_SCENE_B) ? mw01 : 1.0f;
            if (sw > 0.002f) {
                active_cords[n_c] = cfg->cords[c];
                cord_w[n_c] = ((float)cfg->cords[c].amt * 0.01f) * sw;
                n_c++;
            }
        }
    }

    for (i = 0u; i < n; ++i) {
        float cur[FL_MODX_SRC_N];
        float dst_sum[FL_MODX_DST_N];
        uint32_t k;
        float s960_rate, st_semi, clk_sig;
        float q_fm1 = 0.0f, q_fm2 = 0.0f, fm1_raw = 0.0f, fm2_raw = 0.0f, fm3_raw = 0.0f;
        float dt1_q, dt2_q, fm1_idx, fm2_idx, dt1_eff, dt2_eff, dt3_eff, next_p1;
        float ra, rb, lg, fd_amt, f_bias, fd_in, folded, cp3_eff, flt_in, flt_l, flt_r;
        float lpg_cv, lpg_fc, vca_cv, out_m, st_diff, dc_y, y, amp;

        for (k = 0u; k < FL_MODX_SRC_N; ++k) { cur[k] = vs->z1[k]; }
        for (k = 0u; k < FL_MODX_DST_N; ++k) { dst_sum[k] = 0.0f; }

        vs->lfo1_ph = fl_modx_wrap01(vs->lfo1_ph + lfo1_hz * inv_fs);
        vs->lfo2_ph = fl_modx_wrap01(vs->lfo2_ph + lfo2_hz * inv_fs);
        cur[FL_MODX_SRC_LFO1] = flm_sin_turns(vs->lfo1_ph);
        cur[FL_MODX_SRC_LFO2] = (vs->lfo2_ph < 0.5f) ? (4.0f * vs->lfo2_ph - 1.0f) : (3.0f - 4.0f * vs->lfo2_ph);
        vs->env1 *= e1_coef;
        cur[FL_MODX_SRC_ENV1] = vs->env1;

        s960_rate = s960_drf ? (s960_hz * (1.0f + 0.35f * cur[FL_MODX_SRC_LFO1])) : s960_hz;
        vs->s960_ph += fl_modx_clampf(s960_rate, 0.25f, 32.0f) * inv_fs;
        if (vs->s960_ph >= 1.0f) {
            vs->s960_ph -= 1.0f;
            vs->s960_step = fl_modx_s960_next_step(vs->s960_step, s960_len, s960_skip);
            if (ping_en) { vs->ping_imp = 0.85f; }
        }
        st_semi = (float)FL_MODX_S960_PAT[s960_pat][vs->s960_step & 7u];
        if (!s960_trp) { st_semi += (float)(60 - note); }
        if (quant_idx > 0u) { st_semi = fl_modx_quantize_semi(st_semi, quant_idx); }
        vs->s960_val = fl_modx_clampf(st_semi * (1.0f / 12.0f), -2.0f, 2.0f);
        cur[FL_MODX_SRC_S960] = vs->s960_val;

        vs->sh_ph += sh_hz * inv_fs;
        if (vs->sh_ph >= 1.0f) {
            vs->sh_ph -= 1.0f;
            vs->sh_val = (float)((int32_t)(fl_modx_rng(&vs->rng) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);
        }
        cur[FL_MODX_SRC_SH] = vs->sh_val;
        cur[FL_MODX_SRC_NOISE] = (float)((int32_t)(fl_modx_rng(&vs->rng) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);

        for (k = 0u; k < n_c; ++k) {
            dst_sum[active_cords[k].dst] += cur[active_cords[k].src] * cord_w[k];
        }

        if (env2_mode == 0u) {
            vs->env2 *= e2_coef;
            vs->slope_v = vs->env2;
        } else if (env2_mode == 1u) {
            if (vs->slope_dir) { vs->slope_v += e2_r_inc; if (vs->slope_v >= 1.0f) { vs->slope_v = 1.0f; vs->slope_dir = 0u; } }
            else { vs->slope_v -= e2_f_inc; if (vs->slope_v < 0.0f) { vs->slope_v = 0.0f; } }
        } else if (env2_mode == 2u) {
            if (vs->slope_dir) { vs->slope_v += e2_r_inc; if (vs->slope_v >= 1.0f) { vs->slope_v = 1.0f; vs->slope_dir = 0u; } }
            else { vs->slope_v -= e2_f_inc; if (vs->slope_v <= 0.0f) { vs->slope_v = 0.0f; vs->slope_dir = 1u; } }
        } else {
            float diff = dst_sum[FL_MODX_DST_SLIN] - vs->slope_v;
            if (diff > e2_r_inc) { vs->slope_v += e2_r_inc; }
            else if (diff < -e2_f_inc) { vs->slope_v -= e2_f_inc; }
            else { vs->slope_v = dst_sum[FL_MODX_DST_SLIN]; }
        }
        cur[FL_MODX_SRC_ENV2] = fl_modx_clampf(vs->slope_v, -2.0f, 2.0f);

        clk_sig = (rung_clk == 0u) ? cur[FL_MODX_SRC_VCO2]
                : (rung_clk == 1u) ? cur[FL_MODX_SRC_LFO2]
                : (rung_clk == 3u) ? cur[FL_MODX_SRC_VCO3]
                : (vs->s960_ph < 0.5f ? 1.0f : -1.0f);
        if (vs->rung_clk_prev <= 0.0f && clk_sig > 0.0f) {
            uint8_t fb = (vs->rung_sr >> 7u) & 1u;
            uint8_t bit = (rung_chaos == 15u) ? (uint8_t)((cur[FL_MODX_SRC_VCO1] > 0.0f ? 1u : 0u) ^ fb)
                        : (rung_chaos == 0u)  ? fb
                        : (uint8_t)(fb ^ ((fl_modx_rng(&vs->rng) & 15u) < rung_chaos ? 1u : 0u));
            vs->rung_sr = (uint8_t)(((vs->rung_sr << 1u) | bit) & 0xFFu);
        }
        vs->rung_clk_prev = clk_sig;
        vs->rung_lp += 0.25f * (((float)((vs->rung_sr >> 5u) & 7u) * (2.0f / 7.0f) - 1.0f) - vs->rung_lp);
        cur[FL_MODX_SRC_RUNG] = vs->rung_lp;

        for (k = 0u; k < n_c; ++k) {
            uint8_t c_src = active_cords[k].src;
            uint8_t c_dst = active_cords[k].dst;
            float v_c = cur[c_src] * cord_w[k];
            if (c_dst == FL_MODX_DST_VCO1_FM) {
                if (quant_idx > 0u && (c_src == FL_MODX_SRC_S960 || c_src == FL_MODX_SRC_SH || c_src == FL_MODX_SRC_RUNG)) {
                    q_fm1 += fl_modx_quantize_semi(v_c * 12.0f, quant_idx);
                } else { fm1_raw += v_c; }
            } else if (c_dst == FL_MODX_DST_VCO2_FM) {
                if (quant_idx > 0u && (c_src == FL_MODX_SRC_S960 || c_src == FL_MODX_SRC_SH || c_src == FL_MODX_SRC_RUNG)) {
                    q_fm2 += fl_modx_quantize_semi(v_c * 12.0f, quant_idx);
                } else { fm2_raw += v_c; }
            } else if (c_dst == FL_MODX_DST_VCO3_FM) {
                fm3_raw += v_c;
            }
        }
        dt1_q = (q_fm1 != 0.0f) ? (dt1 * flm_exp2f(fl_modx_clampf(q_fm1, -24.0f, 24.0f) * (1.0f / 12.0f))) : dt1;
        dt2_q = (q_fm2 != 0.0f) ? (dt2 * flm_exp2f(fl_modx_clampf(q_fm2, -24.0f, 24.0f) * (1.0f / 12.0f))) : dt2;
        fm1_idx = 0.25f + 2.40f * ring01;
        fm2_idx = 0.25f + 2.40f * ring01;
        dt1_eff = tzfm_en ? fl_modx_clampf(dt1_q * (1.0f + fm1_raw * fm1_idx), -0.42f, 0.42f)
                          : fl_modx_clampf(dt1_q * (1.0f + fm1_raw * (0.20f + 1.80f * ring01)), 1e-5f, 0.42f);
        dt2_eff = tzfm_en ? fl_modx_clampf(dt2_q * (1.0f + fm2_raw * fm2_idx), -0.42f, 0.42f)
                          : fl_modx_clampf(dt2_q * (1.0f + fm2_raw * (0.20f + 1.80f * ring01)), 1e-5f, 0.42f);
        dt3_eff = fl_modx_clampf(dt3 * (1.0f + fm3_raw * 0.80f), 1e-6f, 0.42f);

        next_p1 = vs->vco1_ph + dt1_eff;
        vs->vco1_ph = fl_modx_wrap01(next_p1);
        if (sync_en && next_p1 >= 1.0f) {
            vs->vco2_ph = fl_modx_wrap01(vs->vco1_ph * ((dt1_q > 1e-5f) ? (dt2_q / dt1_q) : 1.0f));
        } else {
            vs->vco2_ph = fl_modx_wrap01(vs->vco2_ph + dt2_eff);
        }
        vs->vco3_ph = fl_modx_wrap01(vs->vco3_ph + dt3_eff);
        cur[FL_MODX_SRC_VCO1] = fl_modx_osc(wave1, vs->vco1_ph, dt1_eff);
        cur[FL_MODX_SRC_VCO2] = fl_modx_osc(wave2, vs->vco2_ph, dt2_eff);
        cur[FL_MODX_SRC_VCO3] = fl_modx_osc(wave3, vs->vco3_ph, dt3_eff);

        dst_sum[FL_MODX_DST_FOLD_IN] = 0.0f;
        dst_sum[FL_MODX_DST_RING_A] = 0.0f;
        dst_sum[FL_MODX_DST_RING_B] = 0.0f;
        dst_sum[FL_MODX_DST_FBW] = 0.0f;
        for (k = 0u; k < n_c; ++k) {
            uint8_t c_dst = active_cords[k].dst;
            if (c_dst == FL_MODX_DST_FOLD_IN || c_dst == FL_MODX_DST_RING_A ||
                c_dst == FL_MODX_DST_RING_B || c_dst == FL_MODX_DST_FBW) {
                dst_sum[c_dst] += cur[active_cords[k].src] * cord_w[k];
            }
        }

        ra = dst_sum[FL_MODX_DST_RING_A];
        rb = dst_sum[FL_MODX_DST_RING_B];
        switch (log_mode) {
        case FL_MODX_LOG_MIN:   lg = ra < rb ? ra : rb; break;
        case FL_MODX_LOG_MAX:   lg = ra > rb ? ra : rb; break;
        case FL_MODX_LOG_XOR:   lg = flm_fabsf(ra - rb) - 0.5f * flm_fabsf(ra + rb); break;
        case FL_MODX_LOG_XFADE: lg = ra * (1.0f - ring01) + rb * ring01; break;
        default:                lg = ra * rb * (1.0f + 1.5f * ring01); break;
        }
        cur[FL_MODX_SRC_RING] = fl_modx_clampf(lg, -2.0f, 2.0f);

        fd_amt = fl_modx_clampf(1.0f + 3.2f * fold01 + 2.2f * dst_sum[FL_MODX_DST_FOLD_AMT], 0.5f, 5.5f);
        f_bias = asym_fold ? 0.18f : 0.0f;
        fd_in = dst_sum[FL_MODX_DST_FOLD_IN] * fd_amt + f_bias;
        folded = (flm_sin_turns(fd_in * 0.25f) - (asym_fold ? flm_sin_turns(f_bias * 0.25f) : 0.0f)) * 0.90f;
        cur[FL_MODX_SRC_FOLD] = flm_tanh_adaa1(folded * 1.15f, &vs->adaa_x1, &vs->adaa_F1);

        dst_sum[FL_MODX_DST_SVF_IN] = 0.0f;
        dst_sum[FL_MODX_DST_LPG_IN] = 0.0f;
        for (k = 0u; k < n_c; ++k) {
            uint8_t c_dst = active_cords[k].dst;
            if (c_dst == FL_MODX_DST_SVF_IN || c_dst == FL_MODX_DST_LPG_IN) {
                dst_sum[c_dst] += cur[active_cords[k].src] * cord_w[k];
            }
        }

        cp3_eff = fl_modx_clampf(cp3_01 + 0.45f * dst_sum[FL_MODX_DST_FBW], 0.0f, 1.0f);
        flt_in = fl_modx_cp3_sat(dst_sum[FL_MODX_DST_SVF_IN], cp3_eff, &vs->cp3_x1, &vs->cp3_F1);
        if (ping_en && vs->ping_imp > 1e-4f) {
            flt_in += vs->ping_imp;
            vs->ping_imp *= ping_coef;
        }

        if ((i & 7u) == 0u) {
            float fc_norm = fl_modx_clampf(cut01 + dst_sum[FL_MODX_DST_SVF_CUT] * 0.55f, 0.04f, 0.96f);
            float fc_hz = 75.0f * flm_exp2f(fc_norm * 7.6f);
            float g;
            if (fc_hz > fs * 0.42f) { fc_hz = fs * 0.42f; }
            g = flm_tanf(FLM_PI * fc_hz * inv_fs);
            g_lad = g;
            a1_s = 1.0f / (1.0f + g * (g + k_svf));
            a2_s = g * a1_s;
            a3_s = g * a2_s;
            if (qpas_skew != 0.0f) {
                float gr = flm_tanf(FLM_PI * fl_modx_clampf(fc_hz * (1.0f + qpas_skew), 45.0f, fs * 0.42f) * inv_fs);
                a1_sr = 1.0f / (1.0f + gr * (gr + k_svf));
                a2_sr = gr * a1_sr;
                a3_sr = gr * a2_sr;
            }
            if (flt_mode >= FL_MODX_FLT_904C_BP) {
                float bw = fl_modx_clampf(0.28f + 0.55f * (ring01 + dst_sum[FL_MODX_DST_FBW] * 0.5f), 0.12f, 0.90f);
                float gh = flm_tanf(FLM_PI * fl_modx_clampf(fc_hz * (1.0f - bw * 0.72f), 28.0f, fs * 0.36f) * inv_fs);
                a1_hp = 1.0f / (1.0f + gh * (gh + 1.35f));
                a2_hp = gh * a1_hp;
                a3_hp = gh * a2_hp;
            }
        }

        if (flt_mode >= FL_MODX_FLT_904A) {
            float lp4 = fl_nr2_ladder_tick(&vs->lad_s1, &vs->lad_s2, &vs->lad_s3, &vs->lad_s4,
                                           flt_in, g_lad, res01, 1.0f + 1.35f * cp3_eff, 0.55f) * 1.65f;
            if (flt_mode == FL_MODX_FLT_904A) {
                flt_l = lp4;
            } else {
                float hp_src = (flt_mode == FL_MODX_FLT_904C_BP) ? lp4 : flt_in;
                float v3h = hp_src - vs->hp_s2;
                float v1h = a1_hp * vs->hp_s1 + a2_hp * v3h;
                float v2h = vs->hp_s2 + a2_hp * vs->hp_s1 + a3_hp * v3h;
                float hp2;
                vs->hp_s1 = fl_modx_clampf(2.0f * v1h - vs->hp_s1, -6.0f, 6.0f);
                vs->hp_s2 = fl_modx_clampf(2.0f * v2h - vs->hp_s2, -6.0f, 6.0f);
                hp2 = hp_src - 1.35f * v1h - v2h;
                flt_l = (flt_mode == FL_MODX_FLT_904C_BP) ? (hp2 * 1.85f) : (0.85f * (lp4 + hp2));
            }
            flt_r = flt_l;
        } else {
            float v3 = flt_in - vs->svf_s2;
            float v1 = a1_s * vs->svf_s1 + a2_s * v3;
            float v2 = vs->svf_s2 + a2_s * vs->svf_s1 + a3_s * v3;
            vs->svf_s1 = fl_modx_clampf(2.0f * v1 - vs->svf_s1, -6.0f, 6.0f);
            vs->svf_s2 = fl_modx_clampf(2.0f * v2 - vs->svf_s2, -6.0f, 6.0f);
            flt_l = (flt_mode == FL_MODX_FLT_SVF_BP) ? (v1 * k_svf)
                  : (flt_mode == FL_MODX_FLT_SVF_HP) ? (flt_in - k_svf * v1 - v2) : v2;
            if (qpas_skew != 0.0f) {
                float v3r = flt_in - vs->svf_r_s2;
                float v1r = a1_sr * vs->svf_r_s1 + a2_sr * v3r;
                float v2r = vs->svf_r_s2 + a2_sr * vs->svf_r_s1 + a3_sr * v3r;
                vs->svf_r_s1 = fl_modx_clampf(2.0f * v1r - vs->svf_r_s1, -6.0f, 6.0f);
                vs->svf_r_s2 = fl_modx_clampf(2.0f * v2r - vs->svf_r_s2, -6.0f, 6.0f);
                flt_r = (flt_mode == FL_MODX_FLT_SVF_BP) ? (v1r * k_svf)
                      : (flt_mode == FL_MODX_FLT_SVF_HP) ? (flt_in - k_svf * v1r - v2r) : v2r;
            } else { flt_r = flt_l; }
        }
        cur[FL_MODX_SRC_SVF] = flt_l;

        vs->lpg_env *= lpg_coef;
        lpg_cv = fl_modx_clampf(vs->lpg_env + dst_sum[FL_MODX_DST_LPG_STRK] * 0.70f, 0.0f, 1.0f);
        lpg_fc = 0.04f + 0.62f * lpg_cv * lpg_cv;
        vs->lpg_lp += lpg_fc * (dst_sum[FL_MODX_DST_LPG_IN] - vs->lpg_lp);
        cur[FL_MODX_SRC_LPG] = vs->lpg_lp * (0.15f + 0.85f * lpg_cv);

        dst_sum[FL_MODX_DST_VCA_IN] = 0.0f;
        for (k = 0u; k < n_c; ++k) {
            if (active_cords[k].dst == FL_MODX_DST_VCA_IN) {
                dst_sum[FL_MODX_DST_VCA_IN] += cur[active_cords[k].src] * cord_w[k];
            }
        }
        vca_cv = fl_modx_clampf(1.0f + dst_sum[FL_MODX_DST_VCA_CV] * 0.5f, 0.0f, 1.4f);
        out_m = (n_c == 0u ? cur[FL_MODX_SRC_VCO1] * 0.7f : dst_sum[FL_MODX_DST_VCA_IN]) * vca_cv;
        st_diff = (flt_r - flt_l) * 0.5f * vca_cv;
        dc_y = out_m - vs->dc_x + 0.9965f * vs->dc_y;
        vs->dc_x = out_m; vs->dc_y = dc_y;
        y = flm_tanhf(dc_y * 1.15f) * 0.78f;
        amp = (a0 + da * (float)i) * voice_sc;
        out_l[i] += fl_modx_clampf((y - st_diff) * (1.0f - pan_s) * amp, -0.92f, 0.92f);
        out_r[i] += fl_modx_clampf((y + st_diff) * (1.0f + pan_s) * amp, -0.92f, 0.92f);

        for (k = 0u; k < FL_MODX_SRC_N; ++k) { vs->z1[k] = fl_modx_flushf(cur[k]); }
    }

    vs->svf_s1 = fl_modx_flushf(vs->svf_s1); vs->svf_s2 = fl_modx_flushf(vs->svf_s2);
    vs->svf_r_s1 = fl_modx_flushf(vs->svf_r_s1); vs->svf_r_s2 = fl_modx_flushf(vs->svf_r_s2);
    vs->lad_s1 = fl_modx_flushf(vs->lad_s1); vs->lad_s2 = fl_modx_flushf(vs->lad_s2);
    vs->lad_s3 = fl_modx_flushf(vs->lad_s3); vs->lad_s4 = fl_modx_flushf(vs->lad_s4);
    vs->hp_s1 = fl_modx_flushf(vs->hp_s1); vs->hp_s2 = fl_modx_flushf(vs->hp_s2);
    vs->lpg_lp = fl_modx_flushf(vs->lpg_lp);
    vs->dc_x = fl_modx_flushf(vs->dc_x); vs->dc_y = fl_modx_flushf(vs->dc_y);
    vs->rung_lp = fl_modx_flushf(vs->rung_lp);
}
