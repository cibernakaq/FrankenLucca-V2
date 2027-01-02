/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 modular_x_kernel.h) */
/* #88 MODULAR-X vtable adapter with 4 curated Eurorack patch scenes. */

#include "fl_modularx_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static void modx_build_scene_cfg(fl_modx_cfg_t *cfg, uint32_t scene)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->active = 1u;
    cfg->vco1_oct = 2u;
    cfg->vco2_oct = 2u;
    cfg->vco3_oct = 1u;
    cfg->sh_rate = 48u;
    cfg->lfo2_rate = 36u;
    cfg->env2_dec = 64u;
    cfg->cp3_drive = (uint8_t)(0x80u | 56u); /* asym fold + CP3 warmth */
    cfg->rung_cfg = (uint8_t)((2u << 6u) | (1u << 4u) | 6u);
    cfg->seq960_cfg = 4u;

    switch (scene & 3u) {
    case 0u: /* West-Coast Buchla Fold + LPG */
        cfg->svf_mode = FL_MODX_FLT_SVF_LP | (FL_MODX_LOG_RING << 3u);
        cfg->vco_cfg = (3u) | (0u << 3u) | (0u << 5u) | (1u << 7u);
        cfg->cords[0] = (fl_modx_cord_t){ FL_MODX_SRC_VCO2, FL_MODX_DST_VCO1_FM,  48, 1u };
        cfg->cords[1] = (fl_modx_cord_t){ FL_MODX_SRC_VCO1, FL_MODX_DST_FOLD_IN,  96, 1u };
        cfg->cords[2] = (fl_modx_cord_t){ FL_MODX_SRC_ENV2, FL_MODX_DST_FOLD_AMT, 64, 1u };
        cfg->cords[3] = (fl_modx_cord_t){ FL_MODX_SRC_FOLD, FL_MODX_DST_LPG_IN,   92, 1u };
        cfg->cords[4] = (fl_modx_cord_t){ FL_MODX_SRC_LPG,  FL_MODX_DST_VCA_IN,   98, 1u };
        cfg->cords[5] = (fl_modx_cord_t){ FL_MODX_SRC_LFO1, FL_MODX_DST_FOLD_AMT, 28, 1u };
        cfg->n_cords = 6u;
        break;
    case 1u: /* Moog 904A Ladder + CP3 Drive */
        cfg->svf_mode = FL_MODX_FLT_904A | (FL_MODX_LOG_MAX << 3u);
        cfg->vco_cfg = (0u) | (1u << 3u) | (0u << 5u);
        cfg->cp3_drive = (uint8_t)(0x80u | 78u);
        cfg->cords[0] = (fl_modx_cord_t){ FL_MODX_SRC_VCO1, FL_MODX_DST_SVF_IN,   76, 1u };
        cfg->cords[1] = (fl_modx_cord_t){ FL_MODX_SRC_VCO2, FL_MODX_DST_SVF_IN,   56, 1u };
        cfg->cords[2] = (fl_modx_cord_t){ FL_MODX_SRC_VCO3, FL_MODX_DST_SVF_IN,   42, 1u };
        cfg->cords[3] = (fl_modx_cord_t){ FL_MODX_SRC_ENV1, FL_MODX_DST_SVF_CUT,  54, 1u };
        cfg->cords[4] = (fl_modx_cord_t){ FL_MODX_SRC_SVF,  FL_MODX_DST_VCA_IN,   98, 1u };
        cfg->n_cords = 5u;
        break;
    case 2u: /* TZFM + Ring Logic + SVF */
        cfg->svf_mode = FL_MODX_FLT_SVF_BP | (FL_MODX_LOG_RING << 3u);
        cfg->vco_cfg = (2u) | (3u << 3u) | (0u << 5u) | (1u << 7u);
        cfg->cords[0] = (fl_modx_cord_t){ FL_MODX_SRC_VCO1, FL_MODX_DST_RING_A,   92, 1u };
        cfg->cords[1] = (fl_modx_cord_t){ FL_MODX_SRC_VCO2, FL_MODX_DST_RING_B,   92, 1u };
        cfg->cords[2] = (fl_modx_cord_t){ FL_MODX_SRC_RING, FL_MODX_DST_SVF_IN,   90, 1u };
        cfg->cords[3] = (fl_modx_cord_t){ FL_MODX_SRC_VCO3, FL_MODX_DST_VCO1_FM,  44, 1u };
        cfg->cords[4] = (fl_modx_cord_t){ FL_MODX_SRC_SVF,  FL_MODX_DST_VCA_IN,   96, 1u };
        cfg->cords[5] = (fl_modx_cord_t){ FL_MODX_SRC_LFO1, FL_MODX_DST_SVF_CUT,  34, 1u };
        cfg->n_cords = 6u;
        break;
    case 3u: /* Rungler + 904C BP + Hard Sync */
    default:
        cfg->svf_mode = FL_MODX_FLT_904C_BP | (FL_MODX_LOG_XOR << 3u) | (1u << 7u);
        cfg->vco_cfg = (0u) | (1u << 3u) | (0u << 5u);
        cfg->slope_cfg = 2u | (2u << 2u) | (2u << 5u);
        cfg->rung_cfg = (uint8_t)((2u << 6u) | (1u << 4u) | 15u);
        cfg->cords[0] = (fl_modx_cord_t){ FL_MODX_SRC_VCO1, FL_MODX_DST_FOLD_IN,  78, 1u };
        cfg->cords[1] = (fl_modx_cord_t){ FL_MODX_SRC_VCO2, FL_MODX_DST_SVF_IN,   52, 1u };
        cfg->cords[2] = (fl_modx_cord_t){ FL_MODX_SRC_FOLD, FL_MODX_DST_SVF_IN,   74, 1u };
        cfg->cords[3] = (fl_modx_cord_t){ FL_MODX_SRC_RUNG, FL_MODX_DST_SVF_CUT,  48, 1u };
        cfg->cords[4] = (fl_modx_cord_t){ FL_MODX_SRC_SVF,  FL_MODX_DST_VCA_IN,   98, 1u };
        cfg->n_cords = 5u;
        break;
    }
}

static void modx_v_init(void *state, const void *shared, double sample_rate)
{
    fl_modx_voice_t *vs = (fl_modx_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    if (vs == NULL) { return; }
    memset(vs, 0, sizeof(*vs));
}

static void modx_v_note_on(void *state, const void *shared,
                           const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_modx_voice_t *vs = (fl_modx_voice_t *)state;
    uint8_t vel;
    (void)shared;
    if (vs == NULL || ctx == NULL) { return; }
    vel = (uint8_t)flm_clampf(ctx->velocity * 127.0f, 1.0f, 127.0f);
    fl_modx_note_on(vs, ctx->voice_index, vel, ctx->note, seed, 0);
}

static void modx_v_render(void *state, const void *shared,
                          const fl_engine_render_ctx_t *ctx,
                          float *out_l, float *out_r, uint32_t frames)
{
    fl_modx_voice_t *vs = (fl_modx_voice_t *)state;
    fl_modx_cfg_t cfg;
    fl_modx_frame_in_t fin;
    uint32_t scene, i;
    float fs, f0;
    (void)shared;

    if (vs == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    f0 = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));
    scene = (uint32_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * 4.0f);
    modx_build_scene_cfg(&cfg, scene);

    memset(&fin, 0, sizeof(fin));
    fin.fs = fs;
    fin.base_inc = (uint32_t)((f0 / fs) * 4294967296.0f);
    fin.amp0 = 0.90f;
    fin.amp1 = 0.90f;
    fin.vfs_scale = 0.92f;
    fin.cut_mod = ctx->mod_cutoff;
    fin.bpm = 120.0f;
    fin.mw01 = flm_clampf(ctx->macro[7], 0.0f, 1.0f);
    fin.act_v = (ctx->active_voices > 0u) ? ctx->active_voices : 1u;
    fin.vi = ctx->voice_index;
    fin.note = (int32_t)ctx->note;

    fin.p[0] = (int16_t)(scene & 3u);
    fin.p[1] = (int16_t)(flm_clampf(ctx->macro[1], 0.0f, 1.0f) * 127.0f);
    fin.p[2] = (int16_t)(flm_clampf(ctx->macro[2], 0.0f, 1.0f) * 127.0f);
    fin.p[3] = (int16_t)(flm_clampf(ctx->macro[3], 0.0f, 1.0f) * 127.0f);
    fin.p[4] = (int16_t)(flm_clampf(ctx->macro[4], 0.0f, 1.0f) * 127.0f);
    fin.p[5] = (int16_t)(flm_clampf(ctx->macro[5], 0.0f, 1.0f) * 127.0f);
    fin.p[6] = (int16_t)(flm_clampf(ctx->macro[6], 0.0f, 1.0f) * 127.0f);
    fin.p[7] = (int16_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 127.0f);

    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    fl_modx_render_f32(vs, &cfg, &fin, out_l, out_r, frames);
    for (i = 0u; i < frames; ++i) {
        out_l[i] = isfinite(out_l[i]) ? flm_clampf(out_l[i], -1.0f, 1.0f) : 0.0f;
        out_r[i] = isfinite(out_r[i]) ? flm_clampf(out_r[i], -1.0f, 1.0f) : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_modularx = {
    FL_ENGINE_ABI_VERSION,
    "fl.modularx",
    "MODULAR-X",
    0u,
    sizeof(fl_modx_voice_t),
    NULL,
    modx_v_init,
    modx_v_note_on,
    modx_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_modularx_vtable(void)
{
    return &fl_vtable_modularx;
}
