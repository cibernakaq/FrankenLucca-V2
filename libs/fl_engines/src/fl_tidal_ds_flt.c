/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 Lote 11 Dual-Scene DSP core by sole author cibernakaq; 100% original presets and procedural wavetables) */
/* 11 ZDF/TPT filter modes (reusing V2 NR2 Ladder, coupled Diode 303, K35, SEM SVF),
 * 8 double-precision ADAA2 waveshapers, and 8 filter routing topologies. */

#include "fl_tidal_ds_internal.h"

#include <math.h>
#include <string.h>

static float tds_eval_ws_sample(float x, int ws_type, float drive,
                                flm_adaa2_t *st, double *x1_d, double *x2_d)
{
    float g = 1.0f + drive * 3.5f;
    float xg = x * g;
    float y;

    if (ws_type == TDS_WS_BYPASS) {
        return x;
    }
    switch (ws_type) {
    case TDS_WS_TANH:
        y = flm_tanh_adaa2(xg, st);
        break;
    case TDS_WS_SOFT:
        y = flm_softclip_adaa2(xg, st);
        break;
    case TDS_WS_FOLD:
        y = flm_fold_adaa2(xg * 0.72f, st);
        break;
    case TDS_WS_HARD: {
        double xd = (double)xg;
        double d0 = xd - *x1_d;
        double d1 = *x1_d - *x2_d;
        double f0, f1, f2, y0, y1;
        double ax0 = fabs(xd), ax1 = fabs(*x1_d), ax2 = fabs(*x2_d);
        f0 = (ax0 <= 1.0) ? (0.5 * xd * xd) : (ax0 - 0.5);
        f1 = (ax1 <= 1.0) ? (0.5 * (*x1_d) * (*x1_d)) : (ax1 - 0.5);
        f2 = (ax2 <= 1.0) ? (0.5 * (*x2_d) * (*x2_d)) : (ax2 - 0.5);
        y0 = (fabs(d0) < 1e-4) ? tds_clampf((float)(0.5 * (xd + *x1_d)), -1.0f, 1.0f)
                               : ((f0 - f1) / d0);
        y1 = (fabs(d1) < 1e-4) ? tds_clampf((float)(0.5 * (*x1_d + *x2_d)), -1.0f, 1.0f)
                               : ((f1 - f2) / d1);
        *x2_d = *x1_d;
        *x1_d = xd;
        y = (float)(0.5 * (y0 + y1));
        break;
    }
    case TDS_WS_ASYM: {
        double bias = 0.22;
        double tb = tanh(bias);
        double xd = (double)(xg + 0.22f);
        double x1 = *x1_d + bias;
        double x2 = *x2_d + bias;
        double d0 = xd - x1;
        double d1 = x1 - x2;
        double y0 = (fabs(d0) < 1e-4) ? (tanh(0.5 * (xd + x1)) - tb)
                                      : (((flm_tanh_F1_d(xd) - flm_tanh_F1_d(x1)) / d0) - tb);
        double y1 = (fabs(d1) < 1e-4) ? (tanh(0.5 * (x1 + x2)) - tb)
                                      : (((flm_tanh_F1_d(x1) - flm_tanh_F1_d(x2)) / d1) - tb);
        *x2_d = *x1_d;
        *x1_d = (double)xg;
        y = (float)(0.5 * (y0 + y1));
        break;
    }
    case TDS_WS_FUZZ: {
        double xd = (double)(xg * 1.45f);
        double d0 = xd - *x1_d;
        double d1 = *x1_d - *x2_d;
        double y0, y1;
        y0 = (fabs(d0) < 1e-4)
            ? tanh(0.5 * (xd + *x1_d) * 1.8)
            : (flm_tanh_F1_d(xd * 1.8) - flm_tanh_F1_d((*x1_d) * 1.8)) / (d0 * 1.8);
        y1 = (fabs(d1) < 1e-4)
            ? tanh(0.5 * (*x1_d + *x2_d) * 1.8)
            : (flm_tanh_F1_d((*x1_d) * 1.8) - flm_tanh_F1_d((*x2_d) * 1.8)) / (d1 * 1.8);
        *x2_d = *x1_d;
        *x1_d = xd;
        y = (float)(0.5 * (y0 + y1));
        break;
    }
    case TDS_WS_SINE:
    default: {
        double xd = (double)xg;
        double d0 = xd - *x1_d;
        double d1 = *x1_d - *x2_d;
        double y0 = (fabs(d0) < 1e-4) ? sin(0.5 * (xd + *x1_d))
                                      : ((-cos(xd) + cos(*x1_d)) / d0);
        double y1 = (fabs(d1) < 1e-4) ? sin(0.5 * (*x1_d + *x2_d))
                                      : ((-cos(*x1_d) + cos(*x2_d)) / d1);
        *x2_d = *x1_d;
        *x1_d = xd;
        y = (float)(0.5 * (y0 + y1));
        break;
    }
    }
    if (!isfinite(y)) {
        return 0.0f;
    }
    return tds_clampf(y * (1.0f / (1.0f + 0.25f * drive)), -1.4f, 1.4f);
}

static void tds_init_single_flt(tds_flt_state_t *f, double sr)
{
    uint32_t k;
    memset(f, 0, sizeof(*f));
    fl_zdf_init(&f->zdf_l, sr, FL_ZDF_LADDER_4P);
    fl_zdf_init(&f->zdf_r, sr, FL_ZDF_LADDER_4P);
    fl_zdf_init(&f->zdf2_l, sr, FL_ZDF_SVF_HP);
    fl_zdf_init(&f->zdf2_r, sr, FL_ZDF_SVF_HP);
    for (k = 0u; k < 3u; ++k) {
        fl_zdf_init(&f->fmt_l[k], sr, FL_ZDF_SVF_BP);
        fl_zdf_init(&f->fmt_r[k], sr, FL_ZDF_SVF_BP);
    }
}

void fl_tidal_ds_flt_init(tds_scene_state_t *sc, double sr)
{
    flm_adaa2_init(&sc->ws_l);
    flm_adaa2_init(&sc->ws_r);
    sc->ws_d_x1_l = sc->ws_d_x2_l = 0.0;
    sc->ws_d_x1_r = sc->ws_d_x2_r = 0.0;
    sc->dc_x_l = sc->dc_y_l = 0.0f;
    sc->dc_x_r = sc->dc_y_r = 0.0f;
    tds_init_single_flt(&sc->flt[0], sr);
    tds_init_single_flt(&sc->flt[1], sr);
}

void fl_tidal_ds_flt_reset(tds_scene_state_t *sc)
{
    uint32_t i, k;
    for (i = 0u; i < 2u; ++i) {
        fl_zdf_reset(&sc->flt[i].zdf_l);
        fl_zdf_reset(&sc->flt[i].zdf_r);
        fl_zdf_reset(&sc->flt[i].zdf2_l);
        fl_zdf_reset(&sc->flt[i].zdf2_r);
        for (k = 0u; k < 3u; ++k) {
            fl_zdf_reset(&sc->flt[i].fmt_l[k]);
            fl_zdf_reset(&sc->flt[i].fmt_r[k]);
        }
        sc->flt[i].comb_lp_l = 0.0f;
        sc->flt[i].comb_lp_r = 0.0f;
        sc->flt[i].comb_w = 0u;
        memset(sc->flt[i].comb_buf_l, 0, sizeof(sc->flt[i].comb_buf_l));
        memset(sc->flt[i].comb_buf_r, 0, sizeof(sc->flt[i].comb_buf_r));
    }
    flm_adaa2_init(&sc->ws_l);
    flm_adaa2_init(&sc->ws_r);
    sc->ws_d_x1_l = sc->ws_d_x2_l = 0.0;
    sc->ws_d_x1_r = sc->ws_d_x2_r = 0.0;
    sc->dc_x_l = sc->dc_y_l = 0.0f;
    sc->dc_x_r = sc->dc_y_r = 0.0f;
}

static fl_zdf_mode_t tds_map_zdf_mode(int flt_type)
{
    switch (flt_type) {
    case TDS_FLT_LP24:  return FL_ZDF_LADDER_4P;
    case TDS_FLT_LP12:  return FL_ZDF_SVF_LP;
    case TDS_FLT_HP24:  return FL_ZDF_SVF_HP;
    case TDS_FLT_HP12:  return FL_ZDF_SVF_HP;
    case TDS_FLT_BP:    return FL_ZDF_SVF_BP;
    case TDS_FLT_OBXD:  return FL_ZDF_OBERHEIM_SEM;
    case TDS_FLT_K35:   return FL_ZDF_SALLEN_KEY_LP;
    case TDS_FLT_DIODE: return FL_ZDF_DIODE_303;
    case TDS_FLT_NOTCH: return FL_ZDF_SVF_NOTCH;
    default:            return FL_ZDF_LADDER_4P;
    }
}

static void tds_cfg_flt(tds_flt_state_t *f, int flt_type, float fc_hz,
                        float reso_01, float drive, float morph, double sr)
{
    float max_fc = (float)(0.45 * sr);
    float fc = tds_clampf(fc_hz, 24.0f, max_fc);
    float res = tds_clampf(reso_01, 0.0f, 0.96f);
    float drv = tds_clampf(drive, 0.5f, 3.0f);

    if (flt_type == TDS_FLT_FORMANT) {
        static const float k_v1[5] = { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
        static const float k_v2[5] = { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
        static const float k_v3[5] = { 2440.0f, 2480.0f, 3010.0f, 2410.0f, 2240.0f };
        float pos = tds_clamp01((log2f(fc / 80.0f)) / 7.5f) * 4.0f;
        uint32_t i0 = (uint32_t)pos;
        uint32_t i1 = (i0 + 1u < 5u) ? (i0 + 1u) : i0;
        float frac = pos - (float)i0;
        float ff[3];
        uint32_t k;
        ff[0] = k_v1[i0] + (k_v1[i1] - k_v1[i0]) * frac;
        ff[1] = k_v2[i0] + (k_v2[i1] - k_v2[i0]) * frac;
        ff[2] = k_v3[i0] + (k_v3[i1] - k_v3[i0]) * frac;
        for (k = 0u; k < 3u; ++k) {
            fl_zdf_set_params(&f->fmt_l[k], ff[k], 0.65f + 0.25f * res, drv, 0.0f);
            fl_zdf_set_params(&f->fmt_r[k], ff[k], 0.65f + 0.25f * res, drv, 0.0f);
        }
        return;
    }

    if (flt_type != TDS_FLT_COMB) {
        fl_zdf_mode_t zm = tds_map_zdf_mode(flt_type);
        f->zdf_l.mode = zm;
        f->zdf_r.mode = zm;
        fl_zdf_set_params(&f->zdf_l, fc, res, drv, morph);
        fl_zdf_set_params(&f->zdf_r, fc, res, drv, morph);
        if (flt_type == TDS_FLT_HP24) {
            f->zdf2_l.mode = FL_ZDF_SVF_HP;
            f->zdf2_r.mode = FL_ZDF_SVF_HP;
            fl_zdf_set_params(&f->zdf2_l, fc, res * 0.5f, 1.0f, 0.0f);
            fl_zdf_set_params(&f->zdf2_r, fc, res * 0.5f, 1.0f, 0.0f);
        }
    }
}

static void tds_step_comb_block(tds_flt_state_t *f, float fc_hz, float reso_01, double sr,
                                const float *in_l, const float *in_r,
                                float *out_l, float *out_r, uint32_t frames)
{
    double delay_s = sr / (double)(fc_hz > 52.0f ? fc_hz : 52.0f);
    uint32_t d_int, i;
    float frac, fb;
    if (delay_s < 4.0) { delay_s = 4.0; }
    if (delay_s > (double)(TDS_COMB_MAX - 4u)) { delay_s = (double)(TDS_COMB_MAX - 4u); }
    d_int = (uint32_t)delay_s;
    frac = (float)(delay_s - (double)d_int);
    fb = tds_clampf(0.15f + 0.77f * reso_01, 0.0f, 0.92f);
    for (i = 0u; i < frames; ++i) {
        uint32_t r0 = (f->comb_w + TDS_COMB_MAX - d_int) & (TDS_COMB_MAX - 1u);
        uint32_t r1 = (r0 + TDS_COMB_MAX - 1u) & (TDS_COMB_MAX - 1u);
        float dl = f->comb_buf_l[r0] + (f->comb_buf_l[r1] - f->comb_buf_l[r0]) * frac;
        float dr = f->comb_buf_r[r0] + (f->comb_buf_r[r1] - f->comb_buf_r[r0]) * frac;
        float yl, yr;
        f->comb_lp_l += 0.42f * (dl - f->comb_lp_l);
        f->comb_lp_r += 0.42f * (dr - f->comb_lp_r);
        yl = flm_tanhf(in_l[i] + f->comb_lp_l * fb);
        yr = flm_tanhf(in_r[i] + f->comb_lp_r * fb);
        f->comb_buf_l[f->comb_w] = yl;
        f->comb_buf_r[f->comb_w] = yr;
        f->comb_w = (f->comb_w + 1u) & (TDS_COMB_MAX - 1u);
        out_l[i] = 0.65f * yl + 0.35f * in_l[i];
        out_r[i] = 0.65f * yr + 0.35f * in_r[i];
    }
}

static void tds_step_flt_block(tds_flt_state_t *f, int flt_type, float fc_hz,
                               float reso_01, double sr,
                               const float *in_l, const float *in_r,
                               float *out_l, float *out_r, uint32_t frames)
{
    uint32_t i;
    if (flt_type == TDS_FLT_COMB) {
        tds_step_comb_block(f, fc_hz, reso_01, sr, in_l, in_r, out_l, out_r, frames);
        return;
    }
    if (flt_type == TDS_FLT_FORMANT) {
        for (i = 0u; i < frames; ++i) {
            float l = 0.45f * fl_zdf_process_sample(&f->fmt_l[0], in_l[i]) +
                      0.35f * fl_zdf_process_sample(&f->fmt_l[1], in_l[i]) +
                      0.22f * fl_zdf_process_sample(&f->fmt_l[2], in_l[i]);
            float r = 0.45f * fl_zdf_process_sample(&f->fmt_r[0], in_r[i]) +
                      0.35f * fl_zdf_process_sample(&f->fmt_r[1], in_r[i]) +
                      0.22f * fl_zdf_process_sample(&f->fmt_r[2], in_r[i]);
            out_l[i] = l * 1.1f + in_l[i] * 0.2f;
            out_r[i] = r * 1.1f + in_r[i] * 0.2f;
        }
        return;
    }
    fl_zdf_process_block(&f->zdf_l, in_l, out_l, frames);
    fl_zdf_process_block(&f->zdf_r, in_r, out_r, frames);
    if (flt_type == TDS_FLT_HP24) {
        fl_zdf_process_block(&f->zdf2_l, out_l, out_l, frames);
        fl_zdf_process_block(&f->zdf2_r, out_r, out_r, frames);
    }
}

static void tds_ws_block(float *io_l, float *io_r, uint32_t frames,
                         int ws_type, float drive, tds_scene_state_t *sc)
{
    uint32_t i;
    if (ws_type == TDS_WS_BYPASS) { return; }
    for (i = 0u; i < frames; ++i) {
        io_l[i] = tds_eval_ws_sample(io_l[i], ws_type, drive, &sc->ws_l, &sc->ws_d_x1_l, &sc->ws_d_x2_l);
        io_r[i] = tds_eval_ws_sample(io_r[i], ws_type, drive, &sc->ws_r, &sc->ws_d_x1_r, &sc->ws_d_x2_r);
    }
}

void fl_tidal_ds_process_filters(tds_scene_state_t *sc,
                                 const fl_tidal_ds_shared_t *sh,
                                 const tds_params_t *p,
                                 float freq_hz,
                                 int scene_idx,
                                 float *buf_l,
                                 float *buf_r,
                                 uint32_t frames)
{
    float a_l[TDS_SUBBLOCK], a_r[TDS_SUBBLOCK];
    float b_l[TDS_SUBBLOCK], b_r[TDS_SUBBLOCK];
    uint32_t i, lut_i, n = (frames <= TDS_SUBBLOCK) ? frames : TDS_SUBBLOCK;
    float base_cut = tds_clamp01(p->cutoff);
    float env_cut, fc1, fc2, reso1, reso2, drv, morph;

    if (sc->fenv > 1e-6f) {
        sc->fenv *= powf(1.0f - sc->fenv_alpha, (float)n);
    }
    env_cut = tds_clamp01(base_cut * 0.82f + 0.18f + sc->fenv * 0.24f);
    lut_i = (uint32_t)(env_cut * 127.0f + 0.5f);
    if (lut_i > 127u) { lut_i = 127u; }
    fc1 = sh->fc_lut[lut_i];
    if (fc1 < freq_hz * 1.1f && p->flt1_type <= TDS_FLT_LP12) {
        fc1 = freq_hz * 1.1f;
    }
    fc2 = sh->fc_lut[(lut_i + (scene_idx == 1 ? 14u : 8u)) < 128u
                         ? (lut_i + (scene_idx == 1 ? 14u : 8u)) : 127u];
    reso1 = tds_clampf(p->reso * 0.92f, 0.0f, 0.92f);
    reso2 = tds_clampf(p->reso * 0.72f, 0.0f, 0.85f);
    drv = 1.0f + p->drive * 1.8f;
    morph = p->osc_shape;

    tds_cfg_flt(&sc->flt[0], p->flt1_type, fc1, reso1, drv, morph, sh->sample_rate);
    tds_cfg_flt(&sc->flt[1], p->flt2_type, fc2, reso2, 1.0f + p->drive * 1.2f, 1.0f - morph, sh->sample_rate);

    switch (p->flt_route) {
    case TDS_RT_SER1:
        tds_step_flt_block(&sc->flt[0], p->flt1_type, fc1, reso1, sh->sample_rate, buf_l, buf_r, a_l, a_r, n);
        tds_ws_block(a_l, a_r, n, p->ws_type, p->drive, sc);
        tds_step_flt_block(&sc->flt[1], p->flt2_type, fc2, reso2, sh->sample_rate, a_l, a_r, buf_l, buf_r, n);
        break;
    case TDS_RT_SER2:
        tds_step_flt_block(&sc->flt[0], p->flt1_type, fc1, reso1, sh->sample_rate, buf_l, buf_r, a_l, a_r, n);
        tds_step_flt_block(&sc->flt[1], p->flt2_type, fc2, reso2, sh->sample_rate, a_l, a_r, buf_l, buf_r, n);
        tds_ws_block(buf_l, buf_r, n, p->ws_type, p->drive, sc);
        break;
    case TDS_RT_SER3:
        tds_ws_block(buf_l, buf_r, n, p->ws_type, p->drive, sc);
        tds_step_flt_block(&sc->flt[0], p->flt1_type, fc1, reso1, sh->sample_rate, buf_l, buf_r, a_l, a_r, n);
        tds_step_flt_block(&sc->flt[1], p->flt2_type, fc2, reso2, sh->sample_rate, a_l, a_r, buf_l, buf_r, n);
        break;
    case TDS_RT_DUAL1:
        tds_step_flt_block(&sc->flt[0], p->flt1_type, fc1, reso1, sh->sample_rate, buf_l, buf_r, a_l, a_r, n);
        tds_step_flt_block(&sc->flt[1], p->flt2_type, fc2, reso2, sh->sample_rate, buf_l, buf_r, b_l, b_r, n);
        for (i = 0u; i < n; ++i) {
            buf_l[i] = 0.55f * a_l[i] + 0.45f * b_l[i];
            buf_r[i] = 0.55f * a_r[i] + 0.45f * b_r[i];
        }
        tds_ws_block(buf_l, buf_r, n, p->ws_type, p->drive, sc);
        break;
    case TDS_RT_DUAL2:
        tds_ws_block(buf_l, buf_r, n, p->ws_type, p->drive, sc);
        tds_step_flt_block(&sc->flt[0], p->flt1_type, fc1, reso1, sh->sample_rate, buf_l, buf_r, a_l, a_r, n);
        tds_step_flt_block(&sc->flt[1], p->flt2_type, fc2, reso2, sh->sample_rate, buf_l, buf_r, b_l, b_r, n);
        for (i = 0u; i < n; ++i) {
            buf_l[i] = 0.5f * (a_l[i] + b_l[i]);
            buf_r[i] = 0.5f * (a_r[i] + b_r[i]);
        }
        break;
    case TDS_RT_STEREO:
        tds_step_flt_block(&sc->flt[0], p->flt1_type, fc1, reso1, sh->sample_rate, buf_l, buf_l, a_l, a_r, n);
        tds_step_flt_block(&sc->flt[1], p->flt2_type, fc2, reso2, sh->sample_rate, buf_r, buf_r, b_l, b_r, n);
        for (i = 0u; i < n; ++i) { buf_l[i] = a_l[i]; buf_r[i] = b_r[i]; }
        tds_ws_block(buf_l, buf_r, n, p->ws_type, p->drive, sc);
        break;
    case TDS_RT_RING:
        tds_step_flt_block(&sc->flt[0], p->flt1_type, fc1, reso1, sh->sample_rate, buf_l, buf_r, a_l, a_r, n);
        tds_step_flt_block(&sc->flt[1], p->flt2_type, fc2, reso2, sh->sample_rate, buf_l, buf_r, b_l, b_r, n);
        for (i = 0u; i < n; ++i) {
            buf_l[i] = 0.55f * a_l[i] + 0.45f * flm_tanhf(a_l[i] * b_l[i] * 2.2f);
            buf_r[i] = 0.55f * a_r[i] + 0.45f * flm_tanhf(a_r[i] * b_r[i] * 2.2f);
        }
        tds_ws_block(buf_l, buf_r, n, p->ws_type, p->drive * 0.7f, sc);
        break;
    case TDS_RT_WIDE:
    default:
        for (i = 0u; i < n; ++i) {
            float mid = 0.5f * (buf_l[i] + buf_r[i]);
            float sid = 0.5f * (buf_l[i] - buf_r[i]);
            a_l[i] = mid;
            a_r[i] = sid;
        }
        tds_step_flt_block(&sc->flt[0], p->flt1_type, fc1, reso1, sh->sample_rate, a_l, a_r, b_l, b_r, n);
        for (i = 0u; i < n; ++i) { b_r[i] *= 1.15f; }
        tds_step_flt_block(&sc->flt[1], p->flt2_type, fc2, reso2, sh->sample_rate, b_l, b_r, a_l, a_r, n);
        for (i = 0u; i < n; ++i) {
            buf_l[i] = a_l[i] + a_r[i];
            buf_r[i] = a_l[i] - a_r[i];
        }
        tds_ws_block(buf_l, buf_r, n, p->ws_type, p->drive, sc);
        break;
    }

    /* Per-scene FS-invariant DC blocker (fc = 20 Hz). */
    for (i = 0u; i < n; ++i) {
        float yl = buf_l[i], yr = buf_r[i];
        float dyl = yl - sc->dc_x_l + sh->dc_r * sc->dc_y_l;
        float dyr = yr - sc->dc_x_r + sh->dc_r * sc->dc_y_r;
        sc->dc_x_l = yl;
        sc->dc_y_l = fabsf(dyl) < 1e-20f ? 0.0f : dyl;
        sc->dc_x_r = yr;
        sc->dc_y_r = fabsf(dyr) < 1e-20f ? 0.0f : dyr;
        buf_l[i] = isfinite(sc->dc_y_l) ? tds_clampf(sc->dc_y_l, -1.5f, 1.5f) : 0.0f;
        buf_r[i] = isfinite(sc->dc_y_r) ? tds_clampf(sc->dc_y_r, -1.5f, 1.5f) : 0.0f;
    }
}
