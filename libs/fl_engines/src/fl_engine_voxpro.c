/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 voxpro_kernel.h) */
/* #52 VOX PRO v2 vtable adapter: LF glottal source, formant/FOF, AUTO-SATB choir. */

#include "fl_voxpro_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static void vxp_fill_in(fl_orig_voice_in_t *in, const fl_engine_render_ctx_t *ctx)
{
    memset(in, 0, sizeof(*in));
    in->sample_rate = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    in->freq_hz = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));
    in->pitch_mul = 1.0f;
    in->vel = flm_clampf(ctx->velocity, 0.0f, 1.0f);
    in->vel_raw = flm_clampf(ctx->velocity * 127.0f, 1.0f, 127.0f);
    in->aftertouch = ctx->aftertouch;
    in->mod_cutoff = (int32_t)((ctx->mod_cutoff + 0.5f) * 127.0f * 256.0f);
    in->mod_timbre = 64 * 256;
    in->env_amp_q15 = 32767;
    in->note = ctx->note;
    in->gate = ctx->gate ? 1u : 0u;
    in->p[0] = (int16_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * (float)FL_VXT_N);
    in->p[1] = (int16_t)(flm_clampf(ctx->macro[1], 0.0f, 1.0f) * 127.0f);
    in->p[2] = (int16_t)(flm_clampf(ctx->macro[2], 0.0f, 1.0f) * 127.0f);
    in->p[3] = (int16_t)(flm_clampf(ctx->macro[3], 0.0f, 1.0f) * 127.0f);
    in->p[4] = (int16_t)(flm_clampf(ctx->macro[4], 0.0f, 1.0f) * 127.0f);
    in->p[5] = (int16_t)(flm_clampf(ctx->macro[5], 0.0f, 1.0f) * 127.0f);
    in->p[6] = (ctx->macro[6] < 0.08f) ? 0 : (int16_t)(flm_clampf(ctx->macro[6], 0.0f, 1.0f) * 127.0f);
    in->p[7] = (int16_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 127.0f);
}

static void vxp_fill_cfg(fl_vxp2_cfg_t *cfg, const fl_engine_render_ctx_t *ctx)
{
    fl_vxp2_default_cfg(cfg);
    cfg->poly_mode = (ctx->macro[7] > 0.40f) ? FL_VXP2_POLY_SATB : FL_VXP2_POLY_SOLO;
    cfg->stage_pan = 84u;
    cfg->humanize = (uint8_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 96.0f);
    cfg->vib_rate = 58u;
    cfg->vib_depth = (uint8_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 44.0f);
}

static void voxpro_v_init(void *state, const void *shared, double sample_rate)
{
    fl_vxp2_voice_t *vs = (fl_vxp2_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    if (vs == NULL) { return; }
    memset(vs, 0, sizeof(*vs));
}

static void voxpro_v_note_on(void *state, const void *shared,
                             const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_vxp2_voice_t *vs = (fl_vxp2_voice_t *)state;
    fl_orig_voice_in_t in;
    fl_vxp2_cfg_t cfg;
    (void)shared;
    if (vs == NULL || ctx == NULL) { return; }
    vxp_fill_in(&in, ctx);
    vxp_fill_cfg(&cfg, ctx);
    fl_vxp2_note_on(vs, &cfg, &in, seed, 0u, ctx->voice_index);
}

static void voxpro_v_render(void *state, const void *shared,
                            const fl_engine_render_ctx_t *ctx,
                            float *out_l, float *out_r, uint32_t frames)
{
    fl_vxp2_voice_t *vs = (fl_vxp2_voice_t *)state;
    fl_orig_voice_in_t in;
    fl_vxp2_cfg_t cfg;
    uint32_t i;
    (void)shared;
    if (vs == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    vxp_fill_in(&in, ctx);
    vxp_fill_cfg(&cfg, ctx);
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    fl_vxp2_render_core(vs, &cfg, &in, in.freq_hz, 1.0f, 1.0f,
                        flm_clampf(ctx->aftertouch, 0.0f, 1.0f),
                        ctx->active_voices > 0u ? ctx->active_voices : 1u,
                        0u, ctx->voice_index, out_l, out_r, frames);
    for (i = 0u; i < frames; ++i) {
        out_l[i] = isfinite(out_l[i]) ? flm_clampf(out_l[i], -1.0f, 1.0f) : 0.0f;
        out_r[i] = isfinite(out_r[i]) ? flm_clampf(out_r[i], -1.0f, 1.0f) : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_voxpro = {
    FL_ENGINE_ABI_VERSION,
    "fl.voxpro",
    "VOX PRO",
    0u,
    sizeof(fl_vxp2_voice_t),
    NULL,
    voxpro_v_init,
    voxpro_v_note_on,
    voxpro_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_voxpro_vtable(void)
{
    return &fl_vtable_voxpro;
}
