/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fl_orig/kernels/grnsm_kernel.h by sole author cibernakaq) */
/* Engine 60: GRNSM — Polyphonic granular/WSOLA synth over 8 procedural corpora
 * with 6 overlapping Hann-windowed grains & TPT ZDF SVF stereo filter. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_GRN_TAU      6.28318530717958647692f
#define FL_GRN_CORPORA  8u
#define FL_GRN_TAB_LEN  512u
#define FL_GRN_N_GRAINS 6u

typedef struct fl_grnsm_shared {
    float corpora[FL_GRN_CORPORA][FL_GRN_TAB_LEN];
} fl_grnsm_shared_t;

typedef struct fl_grnsm_grain {
    float   pos;
    float   rate;
    float   phase;
    float   inc;
    float   pan;
    uint8_t active;
} fl_grnsm_grain_t;

typedef struct fl_grnsm_voice {
    fl_grnsm_grain_t g[FL_GRN_N_GRAINS];
    fl_zdf_filter_t  flt_l;
    fl_zdf_filter_t  flt_r;
    float            scan_ph;
    float            spawn_acc;
    float            dc_l, dc_r, dc_xl, dc_xr;
    uint32_t         rng;
} fl_grnsm_voice_t;

static float grn_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static uint32_t grn_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x51A7BEEFu;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static void grn_shared_init(void *shared, double sr)
{
    fl_grnsm_shared_t *sh = (fl_grnsm_shared_t *)shared;
    uint32_t c, i;
    (void)sr;
    for (c = 0u; c < FL_GRN_CORPORA; ++c) {
        for (i = 0u; i < FL_GRN_TAB_LEN; ++i) {
            float t = (float)i / (float)FL_GRN_TAB_LEN;
            float s = 0.0f;
            switch (c) {
            case 0u: s = 0.6f * sinf(t * FL_GRN_TAU) + 0.3f * sinf(t * FL_GRN_TAU * 2.0f) + 0.15f * sinf(t * FL_GRN_TAU * 5.0f); break;
            case 1u: s = 0.5f * sinf(t * FL_GRN_TAU) + 0.35f * sinf(t * FL_GRN_TAU * 3.0f) + 0.2f * sinf(t * FL_GRN_TAU * 7.0f); break;
            case 2u: s = 0.5f * sinf(t * FL_GRN_TAU * (1.0f + 0.5f * sinf(t * FL_GRN_TAU))) + 0.3f * sinf(t * FL_GRN_TAU * 2.0f); break;
            case 3u: s = 0.55f * sinf(t * FL_GRN_TAU * 1.0f) * (0.6f + 0.4f * cosf(t * FL_GRN_TAU * 3.0f)) + 0.3f * sinf(t * FL_GRN_TAU * 4.0f); break;
            case 4u: s = 0.45f * sinf(t * FL_GRN_TAU) + 0.45f * sinf(t * FL_GRN_TAU * 1.5f) * expf(-t * 2.0f) + 0.25f * sinf(t * FL_GRN_TAU * 6.0f); break;
            case 5u: s = tanhf(2.2f * (sinf(t * FL_GRN_TAU) + 0.4f * sinf(t * FL_GRN_TAU * 2.5f))); break;
            case 6u: s = 0.4f * sinf(t * FL_GRN_TAU) + 0.3f * sinf(t * FL_GRN_TAU * 2.0f) + 0.25f * sinf(t * FL_GRN_TAU * 3.0f) + 0.15f * sinf(t * FL_GRN_TAU * 4.0f); break;
            default: s = 0.5f * cosf(t * FL_GRN_TAU * (2.0f + sinf(t * FL_GRN_TAU * 2.0f))) + 0.25f * sinf(t * FL_GRN_TAU * 5.0f); break;
            }
            sh->corpora[c][i] = flm_clampf(s, -1.0f, 1.0f);
        }
    }
}

static void grn_voice_init(void *state, const void *shared, double sr)
{
    fl_grnsm_voice_t *v = (fl_grnsm_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->flt_l, sr, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->flt_r, sr, FL_ZDF_SVF_LP);
}

static void grn_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_grnsm_voice_t *v = (fl_grnsm_voice_t *)state;
    double sr = (ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = seed ? seed : 0x51A7BEEFu;
    v->spawn_acc = 1.0f; /* Immediate grain onset for crisp staccato. */
    fl_zdf_init(&v->flt_l, sr, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->flt_r, sr, FL_ZDF_SVF_LP);
}

static void grn_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_grnsm_voice_t *v = (fl_grnsm_voice_t *)state;
    const fl_grnsm_shared_t *sh = (const fl_grnsm_shared_t *)shared;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    uint32_t corp = (uint32_t)(grn_c01(ctx->macro[0], 0.0f) * 7.99f);
    float pos0 = grn_c01(ctx->macro[1], 0.25f) * (float)FL_GRN_TAB_LEN;
    float spray = grn_c01(ctx->macro[2], 0.15f) * 180.0f;
    float density = 18.0f + grn_c01(ctx->macro[3], 0.55f) * 90.0f;
    float dur_s = 0.025f + grn_c01(ctx->macro[4], 0.45f) * 0.120f;
    float cutoff = 250.0f * powf(48.0f, grn_c01(ctx->macro[5], 0.72f));
    float drive = 1.0f + grn_c01(ctx->macro[6], 0.15f) * 2.5f;
    float width = grn_c01(ctx->macro[7], 0.6f);
    float rate = (f0 * (float)FL_GRN_TAB_LEN) / fs;
    float dc_r = expf(-FL_GRN_TAU * 20.0f / fs);
    const float *tab = sh->corpora[corp];
    uint32_t i, k;

    fl_zdf_set_params(&v->flt_l, flm_clampf(cutoff, 80.0f, 0.42f * fs), 0.2f, drive, 0.0f);
    fl_zdf_set_params(&v->flt_r, flm_clampf(cutoff, 80.0f, 0.42f * fs), 0.2f, drive, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float sl = 0.0f, sr_v = 0.0f;
        v->spawn_acc += density / fs;
        if (v->spawn_acc >= 1.0f) {
            v->spawn_acc -= 1.0f;
            for (k = 0u; k < FL_GRN_N_GRAINS; ++k) {
                if (!v->g[k].active) {
                    float rnd = (float)(grn_rng(&v->rng) >> 8u) * (1.0f / 16777216.0f);
                    float p = pos0 + (rnd - 0.5f) * spray;
                    while (p < 0.0f) { p += (float)FL_GRN_TAB_LEN; }
                    while (p >= (float)FL_GRN_TAB_LEN) { p -= (float)FL_GRN_TAB_LEN; }
                    v->g[k].pos = p;
                    v->g[k].rate = rate;
                    v->g[k].phase = 0.0f;
                    v->g[k].inc = 1.0f / (dur_s * fs);
                    v->g[k].pan = 0.5f + (rnd - 0.5f) * width;
                    v->g[k].active = 1u;
                    break;
                }
            }
        }
        for (k = 0u; k < FL_GRN_N_GRAINS; ++k) {
            fl_grnsm_grain_t *gr = &v->g[k];
            uint32_t i0, i1;
            float frac, w, s;
            if (!gr->active) { continue; }
            w = 0.5f * (1.0f - cosf(gr->phase * FL_GRN_TAU));
            i0 = ((uint32_t)gr->pos) & (FL_GRN_TAB_LEN - 1u);
            i1 = (i0 + 1u) & (FL_GRN_TAB_LEN - 1u);
            frac = gr->pos - floorf(gr->pos);
            s = (tab[i0] + frac * (tab[i1] - tab[i0])) * w;
            sl += s * (1.0f - 0.5f * gr->pan);
            sr_v += s * (0.5f + 0.5f * gr->pan);
            gr->pos += gr->rate;
            while (gr->pos >= (float)FL_GRN_TAB_LEN) { gr->pos -= (float)FL_GRN_TAB_LEN; }
            gr->phase += gr->inc;
            if (gr->phase >= 1.0f) { gr->active = 0u; }
        }
        {
            float yl = fl_zdf_process_sample(&v->flt_l, tanhf(sl * 0.65f * drive));
            float yr = fl_zdf_process_sample(&v->flt_r, tanhf(sr_v * 0.65f * drive));
            float dl = yl - v->dc_xl + dc_r * v->dc_l;
            float dr = yr - v->dc_xr + dc_r * v->dc_r;
            v->dc_xl = yl; v->dc_l = dl;
            v->dc_xr = yr; v->dc_r = dr;
            out_l[i] = tanhf(dl * 0.9f);
            out_r[i] = tanhf(dr * 0.9f);
        }
    }
}

const fl_engine_vtable_t fl_vtable_grnsm = {
    FL_ENGINE_ABI_VERSION, "grnsm", "GRNSM",
    sizeof(fl_grnsm_shared_t), sizeof(fl_grnsm_voice_t),
    grn_shared_init, grn_voice_init, grn_note_on, grn_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_grnsm_vtable(void) { return &fl_vtable_grnsm; }
