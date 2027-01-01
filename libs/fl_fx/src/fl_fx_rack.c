/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Unified zero-malloc stereo FX rack dispatcher & master loudness meter. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static const char *const k_fx_names[FL_FX_TYPE_COUNT] = {
    "Bypass",
    "DISPR",
    "DYNEQ",
    "TUBE RACK",
    "FEM 3D",
    "SPFRZ",
    "HTUNE",
    "AMBI-VBAP",
    "FDN8 REV",
    "BBD MOD",
    "TAPE DLY",
    "OTT3B",
    "UPOLS CNV"
};

const char *fl_fx_type_name(fl_fx_type_t type)
{
    if ((int)type < 0 || type >= FL_FX_TYPE_COUNT) {
        return "Unknown";
    }
    return k_fx_names[type];
}

void fl_fx_rack_init(fl_fx_rack_t *rack, double sample_rate)
{
    uint32_t sr;
    if (rack == NULL) {
        return;
    }
    memset(rack, 0, sizeof(*rack));
    rack->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0) ? sample_rate : 48000.0;
    sr = (uint32_t)(rack->sample_rate + 0.5);
    fl_fx_rack_reset(rack);
    fl_lufs_init(&rack->lufs, sr);
}

void fl_fx_rack_reset(fl_fx_rack_t *rack)
{
    if (rack == NULL) {
        return;
    }
    fl_dispr_reset(&rack->dispr[0]);
    fl_dispr_reset(&rack->dispr[1]);
    fl_dyneq_reset(&rack->dyneq[0]);
    fl_dyneq_reset(&rack->dyneq[1]);
    fl_tube_rack_reset(&rack->tube);
    fl_fem_trk_reset(&rack->fem, FL_CAV_CONCERT);
    fl_spfrz_reset(&rack->spfrz[0]);
    fl_spfrz_reset(&rack->spfrz[1]);
    fl_htune_reset(&rack->htune);
    fl_ambi_reset(&rack->ambi);
    memset(&rack->studio, 0, sizeof(rack->studio));
}

void fl_fx_rack_process_stereo(fl_fx_rack_t *rack, fl_fx_type_t type,
                               float mix01, float p0, float p1, float p2,
                               float *io_l, float *io_r, uint32_t frames)
{
    float fs, w, q0, q1, q2;
    uint32_t i;

    if (rack == NULL || io_l == NULL || io_r == NULL || frames == 0u) {
        return;
    }
    w = flm_clampf(isfinite(mix01) ? mix01 : 0.0f, 0.0f, 1.0f);
    if (type == FL_FX_BYPASS || (int)type < 0 || type >= FL_FX_TYPE_COUNT || w <= 0.0f) {
        rack->active_type = (uint32_t)FL_FX_BYPASS;
        return;
    }

    fs = (float)rack->sample_rate;
    q0 = flm_clampf(isfinite(p0) ? p0 : 0.5f, 0.0f, 1.0f);
    q1 = flm_clampf(isfinite(p1) ? p1 : 0.5f, 0.0f, 1.0f);
    q2 = flm_clampf(isfinite(p2) ? p2 : 0.5f, 0.0f, 1.0f);
    if (rack->active_type != (uint32_t)type && (uint32_t)type >= (uint32_t)FL_FX_FDN8_REVERB) {
        memset(&rack->studio, 0, sizeof(rack->studio));
    }
    rack->active_type = (uint32_t)type;

    switch (type) {
    case FL_FX_DISPR: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_dispr_process_f32(&rack->dispr[0], io_l, frames, fs, a, b, c, w);
        fl_dispr_process_f32(&rack->dispr[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_DYNEQ: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_dyneq_process_f32(&rack->dyneq[0], io_l, frames, fs, a, b, c, w);
        fl_dyneq_process_f32(&rack->dyneq[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_TUBE_RACK: {
        uint8_t model = (uint8_t)(1u + (uint32_t)(q0 * 4.99f));
        if (model >= FL_TUBE_N) { model = FL_TUBE_CASCODE; }
        rack->tube.model = model;
        rack->tube.adaa2 = (uint8_t)((model != FL_TUBE_6L6_GRID) ? 1u : 0u);
        rack->tube.drive = (uint8_t)(q1 * 127.0f + 0.5f);
        rack->tube.bias  = (uint8_t)(q2 * 127.0f + 0.5f);
        rack->tube.sag   = 40u;
        rack->tube.mix   = (uint8_t)(w * 127.0f + 0.5f);
        fl_tube_rack_process_f32(&rack->tube, 0u, io_l, frames, 0.0f);
        fl_tube_rack_process_f32(&rack->tube, 1u, io_r, frames, 0.0f);
        break;
    }
    case FL_FX_FEM_3D: {
        uint8_t cav = (uint8_t)(q0 * (float)FL_FEM_CAVITIES);
        uint8_t sc = (uint8_t)(q1 * 127.0f + 0.5f);
        uint8_t dm = (uint8_t)(q2 * 127.0f + 0.5f);
        if (cav >= FL_FEM_CAVITIES) { cav = FL_FEM_CAVITIES - 1u; }
        if (rack->fem.cav_id != cav || rack->fem.scale_q7 != sc || rack->fem.damp_q7 != dm) {
            rack->fem.cav_id = cav;
            rack->fem.scale_q7 = sc;
            rack->fem.damp_q7 = dm;
            rack->fem.dirty = 1u;
        }
        rack->fem.enabled = 1u;
        rack->fem.mix = (uint8_t)(w * 127.0f + 0.5f);
        fl_fem_cavity_track_f32(&rack->fem, 0u, io_l, frames, fs, 0.0f);
        fl_fem_cavity_track_f32(&rack->fem, 1u, io_r, frames, fs, 0.0f);
        break;
    }
    case FL_FX_SPFRZ: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_spfrz_process_f32(&rack->spfrz[0], io_l, frames, fs, a, b, c, w);
        fl_spfrz_process_f32(&rack->spfrz[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_HTUNE: {
        int scale_idx = (int)(q2 * 22.99f);
        uint16_t mask = fl_htune_scale_mask(scale_idx);
        fl_htune_process_f32(&rack->htune, io_l, io_r, frames, fs, q0, q1, w, 0, mask);
        break;
    }
    case FL_FX_AMBI_VBAP:
        fl_ambi_vbap_process_f32(&rack->ambi, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_FDN8_REVERB:
        fl_fdn8_process_f32(&rack->studio.fdn8, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_BBD_MOD:
        fl_bbd_mod_process_f32(&rack->studio.bbd, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_TAPE_DELAY:
        fl_tape_delay_process_f32(&rack->studio.tdly, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_OTT3B:
        fl_ott3b_process_f32(&rack->studio.ott, io_l, io_r, frames, fs, q0, q1, q2, w);
        break;
    case FL_FX_UPOLS_CONV:
        fl_upols_conv_process_f32(&rack->studio.conv, io_l, io_r, frames, fs, q0, q1, q2, w);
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

void fl_fx_rack_meter_stereo(fl_fx_rack_t *rack, const float *in_l,
                             const float *in_r, uint32_t frames)
{
    if (rack == NULL || in_l == NULL || in_r == NULL || frames == 0u) {
        return;
    }
    fl_lufs_process_stereo_f32(&rack->lufs, in_l, in_r, frames);
}
