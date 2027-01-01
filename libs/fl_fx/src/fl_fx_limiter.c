/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Lightweight per-track stereo FX insert slot & zero-latency 4x FIR TP limiter. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

/* ITU-R BS.1770-4 Annex 2 48-tap (4x12) polyphase FIR coefficients for 4x True-Peak. */
static const FL_ALIGN16 float k_lim_tp4x_h[3][12] = {
    { -0.0001673617f, +0.0048936352f, -0.0185171216f, +0.0462428665f,
      -0.1034071121f, +0.2885449140f, +0.8960352402f, -0.1613810979f,
      +0.0691253039f, -0.0300933098f, +0.0103549867f, -0.0016309437f },
    { -0.0009851223f, +0.0103496175f, -0.0336731468f, +0.0800664905f,
      -0.1809659743f, +0.6252081353f, +0.6252081353f, -0.1809659743f,
      +0.0800664905f, -0.0336731468f, +0.0103496175f, -0.0009851223f },
    { -0.0016309437f, +0.0103549867f, -0.0300933098f, +0.0691253039f,
      -0.1613810979f, +0.8960352402f, +0.2885449140f, -0.1034071121f,
      +0.0462428665f, -0.0185171216f, +0.0048936352f, -0.0001673617f }
};

void fl_fx_insert_init(fl_fx_insert_t *ins, double sample_rate)
{
    if (ins == NULL) {
        return;
    }
    memset(ins, 0, sizeof(*ins));
    ins->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0) ? sample_rate : 48000.0;
    fl_fx_insert_reset(ins);
}

void fl_fx_insert_reset(fl_fx_insert_t *ins)
{
    if (ins == NULL) {
        return;
    }
    fl_dispr_reset(&ins->dispr[0]);
    fl_dispr_reset(&ins->dispr[1]);
    fl_dyneq_reset(&ins->dyneq[0]);
    fl_dyneq_reset(&ins->dyneq[1]);
    fl_tube_rack_reset(&ins->tube);
    fl_fem_trk_reset(&ins->fem, FL_CAV_CONCERT);
    fl_spfrz_reset(&ins->spfrz[0]);
    fl_spfrz_reset(&ins->spfrz[1]);
    fl_htune_reset(&ins->htune);
    fl_ambi_reset(&ins->ambi);
    memset(&ins->studio, 0, sizeof(ins->studio));
}

void fl_fx_insert_process_stereo(fl_fx_insert_t *ins, fl_fx_type_t type,
                                 float mix01, float p0, float p1, float p2,
                                 float *io_l, float *io_r, uint32_t frames)
{
    float fs, w, q0, q1, q2;
    uint32_t i;

    if (ins == NULL || io_l == NULL || io_r == NULL || frames == 0u) {
        return;
    }
    w = flm_clampf(isfinite(mix01) ? mix01 : 0.0f, 0.0f, 1.0f);
    if (type == FL_FX_BYPASS || (int)type < 0 || type >= FL_FX_TYPE_COUNT || w <= 0.0f) {
        ins->active_type = (uint32_t)FL_FX_BYPASS;
        return;
    }

    fs = (float)ins->sample_rate;
    q0 = flm_clampf(isfinite(p0) ? p0 : 0.5f, 0.0f, 1.0f);
    q1 = flm_clampf(isfinite(p1) ? p1 : 0.5f, 0.0f, 1.0f);
    q2 = flm_clampf(isfinite(p2) ? p2 : 0.5f, 0.0f, 1.0f);
    if (ins->active_type != (uint32_t)type && (uint32_t)type >= (uint32_t)FL_FX_FDN8_REVERB) {
        memset(&ins->studio, 0, sizeof(ins->studio));
    }
    ins->active_type = (uint32_t)type;

    switch (type) {
    case FL_FX_DISPR: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_dispr_process_f32(&ins->dispr[0], io_l, frames, fs, a, b, c, w);
        fl_dispr_process_f32(&ins->dispr[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_DYNEQ: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_dyneq_process_f32(&ins->dyneq[0], io_l, frames, fs, a, b, c, w);
        fl_dyneq_process_f32(&ins->dyneq[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_TUBE_RACK: {
        uint8_t model = (uint8_t)(1u + (uint32_t)(q0 * 4.99f));
        if (model >= FL_TUBE_N) { model = FL_TUBE_CASCODE; }
        ins->tube.model = model;
        ins->tube.adaa2 = (uint8_t)((model != FL_TUBE_6L6_GRID) ? 1u : 0u);
        ins->tube.drive = (uint8_t)(q1 * 127.0f + 0.5f);
        ins->tube.bias  = (uint8_t)(q2 * 127.0f + 0.5f);
        ins->tube.sag   = 40u;
        ins->tube.mix   = (uint8_t)(w * 127.0f + 0.5f);
        fl_tube_rack_process_f32(&ins->tube, 0u, io_l, frames, 0.0f);
        fl_tube_rack_process_f32(&ins->tube, 1u, io_r, frames, 0.0f);
        break;
    }
    case FL_FX_FEM_3D: {
        uint8_t cav = (uint8_t)(q0 * (float)FL_FEM_CAVITIES);
        uint8_t sc = (uint8_t)(q1 * 127.0f + 0.5f);
        uint8_t dm = (uint8_t)(q2 * 127.0f + 0.5f);
        if (cav >= FL_FEM_CAVITIES) { cav = FL_FEM_CAVITIES - 1u; }
        if (ins->fem.cav_id != cav || ins->fem.scale_q7 != sc || ins->fem.damp_q7 != dm) {
            ins->fem.cav_id = cav;
            ins->fem.scale_q7 = sc;
            ins->fem.damp_q7 = dm;
            ins->fem.dirty = 1u;
        }
        ins->fem.enabled = 1u;
        ins->fem.mix = (uint8_t)(w * 127.0f + 0.5f);
        fl_fem_cavity_track_f32(&ins->fem, 0u, io_l, frames, fs, 0.0f);
        fl_fem_cavity_track_f32(&ins->fem, 1u, io_r, frames, fs, 0.0f);
        break;
    }
    case FL_FX_SPFRZ: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_spfrz_process_f32(&ins->spfrz[0], io_l, frames, fs, a, b, c, w);
        fl_spfrz_process_f32(&ins->spfrz[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_HTUNE: {
        int scale_idx = (int)(q2 * 22.99f);
        uint16_t mask = fl_htune_scale_mask(scale_idx);
        fl_htune_process_f32(&ins->htune, io_l, io_r, frames, fs, q0, q1, w, 0, mask);
        break;
    }
    case FL_FX_AMBI_VBAP:
        fl_ambi_vbap_process_f32(&ins->ambi, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_FDN8_REVERB:
        fl_fdn8_process_f32(&ins->studio.fdn8, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_BBD_MOD:
        fl_bbd_mod_process_f32(&ins->studio.bbd, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_TAPE_DELAY:
        fl_tape_delay_process_f32(&ins->studio.tdly, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_OTT3B:
        fl_ott3b_process_f32(&ins->studio.ott, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_UPOLS_CONV:
        fl_upols_conv_process_f32(&ins->studio.conv, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_BYPASS:
    default:
        break;
    }

    for (i = 0u; i < frames; ++i) {
        if (!isfinite(io_l[i])) { io_l[i] = 0.0f; }
        else if (io_l[i] > 2.0f) { io_l[i] = 2.0f; }
        else if (io_l[i] < -2.0f) { io_l[i] = -2.0f; }

        if (!isfinite(io_r[i])) { io_r[i] = 0.0f; }
        else if (io_r[i] > 2.0f) { io_r[i] = 2.0f; }
        else if (io_r[i] < -2.0f) { io_r[i] = -2.0f; }
    }
}

static float fl_lim_tp4x_sample(fl_tp4x_t *tp, int ch, float x)
{
    uint32_t wp = (tp->wp[ch] == 0u) ? 11u : (tp->wp[ch] - 1u);
    const float *w;
    fl_f32x4_t w0, w1, w2;
    float mx, p0;
    uint32_t p;

    tp->wp[ch] = wp;
    tp->z[ch][wp] = x;
    tp->z[ch][wp + 12u] = x;

    w = &tp->z[ch][wp];
    w0 = fl_vloadu4(w);
    w1 = fl_vloadu4(w + 4u);
    w2 = fl_vloadu4(w + 8u);

    mx = fabsf(x);
    p0 = fabsf(w[6]);
    if (p0 > mx) { mx = p0; }

    for (p = 0u; p < 3u; ++p) {
        fl_f32x4_t acc = fl_vmul4(w0, fl_vload4(&k_lim_tp4x_h[p][0]));
        float ap;
        acc = fl_vfma4(w1, fl_vload4(&k_lim_tp4x_h[p][4]), acc);
        acc = fl_vfma4(w2, fl_vload4(&k_lim_tp4x_h[p][8]), acc);
        ap = fabsf(fl_vhsum4(acc));
        if (ap > mx) { mx = ap; }
    }
    return mx;
}

void fl_tp_limiter_init(fl_tp_limiter_t *lim, double sample_rate, float ceiling_dbtp)
{
    double sr;
    float cdb;
    if (lim == NULL) {
        return;
    }
    memset(lim, 0, sizeof(*lim));
    sr = (isfinite(sample_rate) && sample_rate >= 8000.0) ? sample_rate : 48000.0;
    cdb = isfinite(ceiling_dbtp) ? ceiling_dbtp : -1.0f;
    if (cdb > 0.0f) { cdb = 0.0f; }
    if (cdb < -24.0f) { cdb = -24.0f; }
    lim->sample_rate = sr;
    lim->ceiling_lin = powf(10.0f, cdb * 0.05f);
    lim->release_coeff = (float)(1.0 - exp(-1.0 / (sr * 0.080)));
    lim->env_gain = 1.0f;
    lim->gr_db = 0.0f;
}

void fl_tp_limiter_reset(fl_tp_limiter_t *lim)
{
    if (lim == NULL) {
        return;
    }
    memset(&lim->tp, 0, sizeof(lim->tp));
    lim->env_gain = 1.0f;
    lim->gr_db = 0.0f;
}

void fl_tp_limiter_process_stereo(fl_tp_limiter_t *lim,
                                  float *io_l, float *io_r, uint32_t frames)
{
    float ceiling, rel, env, min_g;
    uint32_t i;

    if (lim == NULL || io_l == NULL || io_r == NULL || frames == 0u) {
        return;
    }
    ceiling = lim->ceiling_lin;
    rel = lim->release_coeff;
    env = lim->env_gain;
    min_g = 1.0f;

    for (i = 0u; i < frames; ++i) {
        float xl = isfinite(io_l[i]) ? io_l[i] : 0.0f;
        float xr = isfinite(io_r[i]) ? io_r[i] : 0.0f;
        float tpl = fl_lim_tp4x_sample(&lim->tp, 0, xl);
        float tpr = fl_lim_tp4x_sample(&lim->tp, 1, xr);
        float pk = (tpl > tpr) ? tpl : tpr;

        if (pk > ceiling) {
            float g_tgt = ceiling / pk;
            if (g_tgt < env) {
                env = g_tgt;
            }
        } else if (env < 1.0f) {
            env += (1.0f - env) * rel;
            if (env > 0.999999f) {
                env = 1.0f;
            }
        }

        if (env < min_g) {
            min_g = env;
        }

        if (env < 0.999999f) {
            xl *= env;
            xr *= env;
        }
        /* Safety hard ceiling clamp for sub-sample overshoots. */
        if (xl > ceiling) { xl = ceiling; }
        else if (xl < -ceiling) { xl = -ceiling; }
        if (xr > ceiling) { xr = ceiling; }
        else if (xr < -ceiling) { xr = -ceiling; }

        io_l[i] = xl;
        io_r[i] = xr;
    }

    lim->env_gain = env;
    lim->gr_db = (min_g > 1.0e-5f) ? (20.0f * log10f(min_g)) : -100.0f;
}
