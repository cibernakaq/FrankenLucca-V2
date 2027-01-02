/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 Lote 11 Dual-Scene DSP core by sole author cibernakaq; 100% original presets and procedural wavetables) */
/* TIDAL-DS (#56): Dual-Scene 12-Oscillator Hybrid Synthesizer vtable.
 * Zero mutable globals, zero heap allocations in process(), FS-invariant. */

#include "fl_tidal_ds_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

static void tds_extract_params(const fl_engine_render_ctx_t *ctx, tds_params_t *p)
{
    memset(p, 0, sizeof(*p));
    p->scene_mix  = tds_clamp01(ctx->macro[0]);
    p->osc_shape  = tds_clamp01(ctx->macro[1]);
    p->wt_mod     = tds_clamp01(ctx->macro[2]);
    p->unison     = tds_clamp01(ctx->macro[3]);
    p->cutoff     = tds_clamp01(ctx->macro[4] + ctx->mod_cutoff * 0.25f);
    p->reso       = tds_clamp01(ctx->macro[5]);
    p->drive      = tds_clamp01(ctx->macro[6]);
    p->width      = tds_clamp01(ctx->macro[7]);
    p->pw         = tds_clampf(ctx->pulse_width, 0.06f, 0.94f);
    p->detune_cents = ctx->detune_cents;

    p->scene_mode = TDS_SCENE_DUAL;
    p->osc_type[0] = TDS_OSC_CLSC;
    p->osc_type[1] = TDS_OSC_MODRN;
    p->osc_type[2] = TDS_OSC_SINE;
    p->flt_route = TDS_RT_SER1;
    p->flt1_type = TDS_FLT_LP24;
    p->flt2_type = TDS_FLT_OBXD;
    p->ws_type = TDS_WS_TANH;
    p->cross_mod = 0.15f;

    if (ctx->track_params != NULL && ctx->track_param_count >= (uint32_t)FL_PARAM_COUNT) {
        p->scene_mode  = (int)tds_clampf(floorf(ctx->track_params[FL_PARAM_DS_SCENE_MODE] + 0.5f), 0.0f, (float)(TDS_SCENE_MODE_COUNT - 1));
        p->osc_type[0] = (int)tds_clampf(floorf(ctx->track_params[FL_PARAM_DS_OSC1_TYPE] + 0.5f), 0.0f, (float)(TDS_OSC_COUNT - 1));
        p->osc_type[1] = (int)tds_clampf(floorf(ctx->track_params[FL_PARAM_DS_OSC2_TYPE] + 0.5f), 0.0f, (float)(TDS_OSC_COUNT - 1));
        p->osc_type[2] = (int)tds_clampf(floorf(ctx->track_params[FL_PARAM_DS_OSC3_TYPE] + 0.5f), 0.0f, (float)(TDS_OSC_COUNT - 1));
        p->flt_route   = (int)tds_clampf(floorf(ctx->track_params[FL_PARAM_DS_FLT_ROUTE] + 0.5f), 0.0f, (float)(TDS_RT_COUNT - 1));
        p->flt1_type   = (int)tds_clampf(floorf(ctx->track_params[FL_PARAM_DS_FLT1_TYPE] + 0.5f), 0.0f, (float)(TDS_FLT_COUNT - 1));
        p->flt2_type   = (int)tds_clampf(floorf(ctx->track_params[FL_PARAM_DS_FLT2_TYPE] + 0.5f), 0.0f, (float)(TDS_FLT_COUNT - 1));
        p->ws_type     = (int)tds_clampf(floorf(ctx->track_params[FL_PARAM_DS_WS_TYPE] + 0.5f), 0.0f, (float)(TDS_WS_COUNT - 1));
        p->cross_mod   = tds_clamp01(ctx->track_params[FL_PARAM_DS_CROSS_MOD]);
    }
}

static void tds_shared_init(void *shared, double sample_rate)
{
    fl_tidal_ds_init_tables((fl_tidal_ds_shared_t *)shared, sample_rate);
}

static void tds_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_tidal_ds_voice_t *v = (fl_tidal_ds_voice_t *)state;
    double sr = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    (void)shared;
    if (v == NULL) {
        return;
    }
    memset(v, 0, sizeof(*v));
    v->sample_rate = sr;
    fl_tidal_ds_osc_init(&v->scene[0], sr, 1u);
    fl_tidal_ds_osc_init(&v->scene[1], sr, 2u);
    fl_tidal_ds_flt_init(&v->scene[0], sr);
    fl_tidal_ds_flt_init(&v->scene[1], sr);
}

static void tds_voice_note_on(void *state, const void *shared,
                              const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_tidal_ds_voice_t *v = (fl_tidal_ds_voice_t *)state;
    const fl_tidal_ds_shared_t *sh = (const fl_tidal_ds_shared_t *)shared;
    double sr;
    float freq;

    if (v == NULL || ctx == NULL) {
        return;
    }
    sr = (sh != NULL && sh->sample_rate >= 8000.0) ? sh->sample_rate : v->sample_rate;
    freq = (ctx->freq_hz > 16.0f) ? ctx->freq_hz : 261.63f;
    v->seed = seed;
    fl_tidal_ds_osc_note_on(&v->scene[0], freq, sr, ctx->velocity, seed * 2u + 1u);
    fl_tidal_ds_osc_note_on(&v->scene[1], freq * 1.0035f, sr, ctx->velocity, seed * 2u + 2u);
    fl_tidal_ds_flt_reset(&v->scene[0]);
    fl_tidal_ds_flt_reset(&v->scene[1]);
    v->out_dc_x_l = v->out_dc_y_l = 0.0f;
    v->out_dc_x_r = v->out_dc_y_r = 0.0f;
}

static void tds_render_scene(tds_scene_state_t *sc,
                             const fl_tidal_ds_shared_t *sh,
                             const fl_engine_render_ctx_t *ctx,
                             const tds_params_t *p,
                             float freq_hz,
                             int scene_idx,
                             float *out_l,
                             float *out_r,
                             uint32_t frames)
{
    float m_buf[TDS_SUBBLOCK];
    float s_buf[TDS_SUBBLOCK];
    uint32_t i;
    tds_params_t sp = *p;

    if (scene_idx == 1) {
        /* Scene B runs independently: rotated oscillator voices, swapped filter order,
         * complementary cutoff/resonance offset, subtle stereo detune & analog character tilt. */
        int tmp = sp.flt1_type;
        int o0 = sp.osc_type[0];
        sp.osc_type[0] = sp.osc_type[1];
        sp.osc_type[1] = sp.osc_type[2];
        sp.osc_type[2] = o0;
        sp.flt1_type = sp.flt2_type;
        sp.flt2_type = tmp;
        sp.osc_shape = tds_clamp01(sp.osc_shape * 0.78f + 0.18f);
        sp.wt_mod = tds_clamp01(sp.wt_mod + 0.27f);
        sp.cutoff = tds_clamp01(sp.cutoff * 0.92f + 0.06f);
        sp.detune_cents += 6.5f;
        freq_hz *= 1.00376f; /* ~+6.5 cents independent chorus depth */
    }

    fl_tidal_ds_render_osc_bank(sc, sh, ctx, &sp, freq_hz, scene_idx, m_buf, s_buf, frames);
    for (i = 0u; i < frames; ++i) {
        out_l[i] = m_buf[i] + s_buf[i];
        out_r[i] = m_buf[i] - s_buf[i];
    }
    fl_tidal_ds_process_filters(sc, sh, &sp, freq_hz, scene_idx, out_l, out_r, frames);
}

static void tds_voice_render(void *state, const void *shared,
                             const fl_engine_render_ctx_t *ctx,
                             float *out_l, float *out_r, uint32_t frames)
{
    fl_tidal_ds_voice_t *v = (fl_tidal_ds_voice_t *)state;
    const fl_tidal_ds_shared_t *sh = (const fl_tidal_ds_shared_t *)shared;
    tds_params_t p;
    float base_freq, det_mul;
    float w_a = 1.0f, w_b = 0.0f;
    uint32_t pos = 0u;

    if (v == NULL || sh == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    tds_extract_params(ctx, &p);
    det_mul = powf(2.0f, tds_clampf(p.detune_cents, -1200.0f, 1200.0f) / 1200.0f);
    base_freq = tds_clampf(ctx->freq_hz * det_mul, 16.0f, (float)(0.42 * sh->sample_rate));

    switch (p.scene_mode) {
    case TDS_SCENE_A:
        w_a = 1.0f;
        w_b = 0.0f;
        break;
    case TDS_SCENE_B:
        w_a = 0.0f;
        w_b = 1.0f;
        break;
    case TDS_SCENE_SPLIT: {
        /* Smooth split around Middle C (MIDI 60 +/- 3 semitones). */
        float t = tds_clamp01(((float)ctx->note - 57.0f) / 6.0f);
        w_a = cosf(t * 1.57079632679f);
        w_b = sinf(t * 1.57079632679f);
        break;
    }
    case TDS_SCENE_DUAL:
    default: {
        float t = p.scene_mix;
        w_a = cosf(t * 1.57079632679f);
        w_b = sinf(t * 1.57079632679f);
        break;
    }
    }

    while (pos < frames) {
        uint32_t chunk = frames - pos;
        float al[TDS_SUBBLOCK], ar[TDS_SUBBLOCK];
        float bl[TDS_SUBBLOCK], br[TDS_SUBBLOCK];
        fl_engine_render_ctx_t sctx = *ctx;
        uint32_t i;

        if (chunk > TDS_SUBBLOCK) {
            chunk = TDS_SUBBLOCK;
        }
        if (ctx->audio_in_l != NULL) { sctx.audio_in_l = ctx->audio_in_l + pos; }
        if (ctx->audio_in_r != NULL) { sctx.audio_in_r = ctx->audio_in_r + pos; }

        if (w_a > 0.001f) {
            tds_render_scene(&v->scene[0], sh, &sctx, &p, base_freq, 0, al, ar, chunk);
        } else {
            memset(al, 0, chunk * sizeof(float));
            memset(ar, 0, chunk * sizeof(float));
        }
        if (w_b > 0.001f) {
            tds_render_scene(&v->scene[1], sh, &sctx, &p, base_freq, 1, bl, br, chunk);
        } else {
            memset(bl, 0, chunk * sizeof(float));
            memset(br, 0, chunk * sizeof(float));
        }

        for (i = 0u; i < chunk; ++i) {
            float l = (al[i] * w_a + bl[i] * w_b) * 0.78f;
            float r = (ar[i] * w_a + br[i] * w_b) * 0.78f;
            float yl = l - v->out_dc_x_l + sh->dc_r * v->out_dc_y_l;
            float yr = r - v->out_dc_x_r + sh->dc_r * v->out_dc_y_r;
            v->out_dc_x_l = l;
            v->out_dc_y_l = fabsf(yl) < 1e-20f ? 0.0f : yl;
            v->out_dc_x_r = r;
            v->out_dc_y_r = fabsf(yr) < 1e-20f ? 0.0f : yr;
            out_l[pos + i] = isfinite(v->out_dc_y_l) ? tds_clampf(v->out_dc_y_l, -1.2f, 1.2f) : 0.0f;
            out_r[pos + i] = isfinite(v->out_dc_y_r) ? tds_clampf(v->out_dc_y_r, -1.2f, 1.2f) : 0.0f;
        }
        pos += chunk;
    }
}

const fl_engine_vtable_t fl_vtable_tidal_ds = {
    FL_ENGINE_ABI_VERSION,
    "tidal_ds",
    "TIDAL-DS",
    sizeof(fl_tidal_ds_shared_t),
    sizeof(fl_tidal_ds_voice_t),
    tds_shared_init,
    tds_voice_init,
    tds_voice_note_on,
    tds_voice_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_tidal_ds_vtable(void)
{
    return &fl_vtable_tidal_ds;
}
