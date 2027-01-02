/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Unified zero-malloc stereo FX rack dispatcher (31 types) & loudness meter. */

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
    "UPOLS CNV",
    "EQ 4-BAND",
    "BUS COMP",
    "BITCRUSH",
    "RING/HILB",
    "TRANSIENT",
    "ROTARY",
    "M-S WIDTH",
    "PHASER 8P",
    "TZ-FLANGE",
    "DIM CHORUS",
    "PING-PONG",
    "SHIMMER",
    "AIR-VERB",
    "VOCODER24",
    "WDF CLIP",
    "NN-PREAMP",
    "STRETCH",
    "GRAN CLOUD",
    "OVERDRIVE",
    "FUZZ",
    "WAVEFOLD",
    "AMP / CAB",
    "EXCITER",
    "SUB-BASS",
    "ADAA CLIP",
    "TAPE+",
    "AUTO-WAH",
    "FORMANT",
    "COMB FLT",
    "PAN / TREM",
    "VIBRATO",
    "STEP GATE",
    "FREQ SHFT",
    "VINYL LOFI",
    "DE-ESSER",
    "NOISE GATE",
    "MB SAT",
    "PAR COMP",
    "TRANS PRO",
    "STEREO IMG",
    "SPRING REV",
    "PLATE DATT",
    "REV DELAY",
    "JUNO CHOR",
    "SPACE ECHO",
    "DUB DELAY",
    "914 F-BANK",
    "MB-SPLT LR",
    "MICRO-LOOP"
};

const char *fl_fx_type_name(fl_fx_type_t type)
{
    if ((int)type < 0 || type >= FL_FX_TYPE_COUNT) {
        return "Unknown";
    }
    return k_fx_names[type];
}

void fl_fx_dispatch_common(double sample_rate, uint32_t *active_type,
                           fl_dispr_st_t dispr[2], fl_dyneq_st_t dyneq[2],
                           fl_tube_rack_t *tube, fl_fem_trk_cfg_t *fem,
                           fl_spfrz_st_t spfrz[2], fl_htune_state_t *htune,
                           fl_magls_state_t *ambi, fl_fx_studio_mem_t *studio,
                           fl_fx_type_t type, float mix01,
                           float p0, float p1, float p2,
                           float *io_l, float *io_r, uint32_t frames)
{
    float fs, w, q0, q1, q2;
    uint32_t i;

    if (io_l == NULL || io_r == NULL || frames == 0u || active_type == NULL) {
        return;
    }
    w = flm_clampf(isfinite(mix01) ? mix01 : 0.0f, 0.0f, 1.0f);
    if (type == FL_FX_BYPASS || (int)type < 0 || type >= FL_FX_TYPE_COUNT || w <= 0.0f) {
        *active_type = (uint32_t)FL_FX_BYPASS;
        return;
    }

    fs = (float)sample_rate;
    q0 = flm_clampf(isfinite(p0) ? p0 : 0.5f, 0.0f, 1.0f);
    q1 = flm_clampf(isfinite(p1) ? p1 : 0.5f, 0.0f, 1.0f);
    q2 = flm_clampf(isfinite(p2) ? p2 : 0.5f, 0.0f, 1.0f);
    if (*active_type != (uint32_t)type && (uint32_t)type >= (uint32_t)FL_FX_FDN8_REVERB) {
        memset(studio, 0, sizeof(*studio));
    }
    *active_type = (uint32_t)type;

    switch (type) {
    case FL_FX_DISPR: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_dispr_process_f32(&dispr[0], io_l, frames, fs, a, b, c, w);
        fl_dispr_process_f32(&dispr[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_DYNEQ: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_dyneq_process_f32(&dyneq[0], io_l, frames, fs, a, b, c, w);
        fl_dyneq_process_f32(&dyneq[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_TUBE_RACK: {
        uint8_t model = (uint8_t)(1u + (uint32_t)(q0 * 4.99f));
        if (model >= FL_TUBE_N) { model = FL_TUBE_CASCODE; }
        tube->model = model;
        tube->adaa2 = (uint8_t)((model != FL_TUBE_6L6_GRID) ? 1u : 0u);
        tube->drive = (uint8_t)(q1 * 127.0f + 0.5f);
        tube->bias  = (uint8_t)(q2 * 127.0f + 0.5f);
        tube->sag   = 40u;
        tube->mix   = (uint8_t)(w * 127.0f + 0.5f);
        fl_tube_rack_process_f32(tube, 0u, io_l, frames, 0.0f);
        fl_tube_rack_process_f32(tube, 1u, io_r, frames, 0.0f);
        break;
    }
    case FL_FX_FEM_3D: {
        uint8_t cav = (uint8_t)(q0 * (float)FL_FEM_CAVITIES);
        uint8_t sc = (uint8_t)(q1 * 127.0f + 0.5f);
        uint8_t dm = (uint8_t)(q2 * 127.0f + 0.5f);
        if (cav >= FL_FEM_CAVITIES) { cav = FL_FEM_CAVITIES - 1u; }
        if (fem->cav_id != cav || fem->scale_q7 != sc || fem->damp_q7 != dm) {
            fem->cav_id = cav;
            fem->scale_q7 = sc;
            fem->damp_q7 = dm;
            fem->dirty = 1u;
        }
        fem->enabled = 1u;
        fem->mix = (uint8_t)(w * 127.0f + 0.5f);
        fl_fem_cavity_track_f32(fem, 0u, io_l, frames, fs, 0.0f);
        fl_fem_cavity_track_f32(fem, 1u, io_r, frames, fs, 0.0f);
        break;
    }
    case FL_FX_SPFRZ: {
        int32_t a = (int32_t)(q0 * 127.0f + 0.5f);
        int32_t b = (int32_t)(q1 * 127.0f + 0.5f);
        int32_t c = (int32_t)(q2 * 127.0f + 0.5f);
        fl_spfrz_process_f32(&spfrz[0], io_l, frames, fs, a, b, c, w);
        fl_spfrz_process_f32(&spfrz[1], io_r, frames, fs, a, b, c, w);
        break;
    }
    case FL_FX_HTUNE: {
        int scale_idx = (int)(q2 * 22.99f);
        uint16_t mask = fl_htune_scale_mask(scale_idx);
        fl_htune_process_f32(htune, io_l, io_r, frames, fs, q0, q1, w, 0, mask);
        break;
    }
    case FL_FX_AMBI_VBAP:   fl_ambi_vbap_process_f32(ambi, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_FDN8_REVERB: fl_fdn8_process_f32(&studio->fdn8, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_BBD_MOD:     fl_bbd_mod_process_f32(&studio->bbd, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_TAPE_DELAY:  fl_tape_delay_process_f32(&studio->tdly, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_OTT3B:       fl_ott3b_process_f32(&studio->ott, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_UPOLS_CONV:  fl_upols_conv_process_f32(&studio->conv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_EQ4B:        fl_eq4b_process_f32(&studio->eq4b, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_BUS_COMP:    fl_bus_comp_process_f32(&studio->bcomp, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_BITCRUSH:    fl_bitcrush_process_f32(&studio->crush, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_RING_HILB:   fl_ring_hilb_process_f32(&studio->rhilb, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_TRANSIENT:   fl_transient_process_f32(&studio->trans, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_ROTARY:      fl_rotary_process_f32(&studio->rot, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_MS_WIDTH:    fl_ms_width_process_f32(&studio->msw, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_PHASER_ST:   fl_phaser_st_process_f32(&studio->phaser, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_FLANGER_TZ:  fl_flanger_tz_process_f32(&studio->flng, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_CHORUS_DIM:  fl_chorus_dim_process_f32(&studio->cdim, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_PINGPONG:    fl_pingpong_process_f32(&studio->ppong, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_SHIMMER:     fl_shimmer_process_f32(&studio->shim, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_HOUSEHOLDER: fl_householder_process_f32(&studio->hhold, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_VOCODER:     fl_vocoder_process_ext_f32(&studio->voc, io_l, io_r, NULL, frames, fs, q0, q1, q2, w); break;
    case FL_FX_WDF_DIODE:   fl_wdf_diode_process_f32(&studio->wdf, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_NN_PREAMP:   fl_nn_preamp_process_f32(&studio->nnp, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_PITCH_STR:   fl_pitch_str_process_f32(&studio->pstr, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_GRAN_CLOUD:  fl_gran_cloud_process_f32(&studio->gcld, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_OVERDRIVE:   fl_fx_overdrive_process_f32(&studio->drv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_FUZZ:        fl_fx_fuzz_process_f32(&studio->drv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_WAVEFOLDER:  fl_fx_wavefolder_process_f32(&studio->drv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_AMP_CAB:     fl_fx_amp_cab_process_f32(&studio->drv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_EXCITER:     fl_fx_exciter_process_f32(&studio->drv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_SUB_BASS:    fl_fx_sub_bass_process_f32(&studio->drv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_ADAA_CLIP:   fl_fx_adaa_clip_process_f32(&studio->drv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_TAPE_PLUS:   fl_fx_tape_plus_process_f32(&studio->drv, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_AUTO_WAH:    fl_fx_auto_wah_process_f32(&studio->fmod, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_FORMANT:     fl_fx_formant_process_f32(&studio->fmod, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_COMB:        fl_fx_comb_process_f32(&studio->fmod, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_AUTOPAN_TREM:fl_fx_autopan_trem_process_f32(&studio->fmod, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_VIBRATO:     fl_fx_vibrato_process_f32(&studio->fmod, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_STEP_GATE:   fl_fx_step_gate_process_f32(&studio->fmod, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_FREQ_SHIFT:  fl_fx_freq_shift_process_f32(&studio->fmod, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_LOFI_VINYL:  fl_fx_lofi_vinyl_process_f32(&studio->fmod, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_DE_ESSER:    fl_fx_de_esser_process_f32(&studio->dyne, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_NOISE_GATE:  fl_fx_noise_gate_process_f32(&studio->dyne, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_MB_SAT:      fl_fx_mb_sat_process_f32(&studio->dyne, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_PAR_COMP:    fl_fx_par_comp_process_f32(&studio->dyne, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_TRANSIENT_PRO:fl_fx_transient_pro_process_f32(&studio->dyne, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_STEREO_IMG:  fl_fx_stereo_img_process_f32(&studio->dyne, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_SPRING_REV:  fl_fx_spring_rev_process_f32(&studio->spc, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_PLATE_DATT:  fl_fx_plate_datt_process_f32(&studio->spc, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_REV_DELAY:   fl_fx_rev_delay_process_f32(&studio->spc, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_JUNO_CHORUS: fl_fx_juno_chorus_process_f32(&studio->spc, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_SPACE_ECHO:  fl_fx_space_echo_process_f32(&studio->spc, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_DUB_DELAY:   fl_fx_dub_delay_process_f32(&studio->spc, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_914FB:       fl_fx_914fb_process_f32(&studio->v24, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_MB_SPLT:     fl_fx_mb_splt_process_f32(&studio->v24, io_l, io_r, frames, fs, q0, q1, q2, w); break;
    case FL_FX_MICRO_LOOP:  fl_fx_microloop_process_f32(&studio->mloop, io_l, io_r, frames, fs, q0, q1, q2, w); break;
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
    if (rack == NULL) { return; }
    fl_fx_dispatch_common(rack->sample_rate, &rack->active_type,
                          rack->dispr, rack->dyneq, &rack->tube, &rack->fem,
                          rack->spfrz, &rack->htune, &rack->ambi, &rack->studio,
                          type, mix01, p0, p1, p2, io_l, io_r, frames);
}

void fl_fx_rack_meter_stereo(fl_fx_rack_t *rack, const float *in_l,
                             const float *in_r, uint32_t frames)
{
    if (rack == NULL || in_l == NULL || in_r == NULL || frames == 0u) {
        return;
    }
    fl_lufs_process_stereo_f32(&rack->lufs, in_l, in_r, frames);
}
