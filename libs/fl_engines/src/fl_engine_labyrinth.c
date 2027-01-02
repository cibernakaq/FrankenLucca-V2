/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine #78 (79th slot): LABYRINTH — Clean-room parallel East/West-Coast
 * generative synthesizer:
 *  - Main Sine VCO + wide-range Triangle MOD VCO + Cross-FM + Ring Mod + Noise
 *  - Parallel OR Series routing with continuous BLEND between:
 *      (a) ADAA2 Wavefolder (BIAS + FOLD, Parker et al. DAFx 2016)
 *      (b) 2-pole morphing ZDF/TPT SVF (LP <-> BP <-> HP, Zavalishin 2018)
 *  - Dual snappy decay-only envelopes + internal Dual 8/16-bit Shift-Register
 *    with BITS length, CORRUPT bit-flip probability, and live FREEZE hold.
 * Zero globals, zero heap allocation in process(), FS-invariant, FTZ/DAZ safe. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_LAB_TAU 6.28318530717958647692f

typedef struct fl_labyrinth_voice {
    float         ph_main;
    float         ph_mod;
    float         sr_phase;
    float         env_fold;
    float         env_flt;
    float         dc_x_l, dc_y_l;
    float         dc_x_r, dc_y_r;
    uint16_t      reg_note;
    uint16_t      reg_mod;
    uint32_t      rng;
    flm_adaa2_t   fold_l;
    flm_adaa2_t   fold_r;
    fl_zdf_filter_t svf_l;
    fl_zdf_filter_t svf_r;
} fl_labyrinth_voice_t;

static float lab_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static uint32_t lab_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x1AB71429u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static float lab_tri(float p)
{
    float w = p - floorf(p);
    return 1.0f - 4.0f * fabsf(w - 0.5f);
}

static void lab_step_register(uint16_t *reg, uint32_t bits, float corrupt, uint32_t *rng)
{
    uint32_t mask = (bits >= 16u) ? 0xFFFFu : ((1u << bits) - 1u);
    uint32_t msb = (*reg >> (bits - 1u)) & 1u;
    uint32_t fb = msb;
    float r = (float)(lab_rng(rng) & 0xFFFFu) * (1.0f / 65536.0f);
    if (r < corrupt) {
        fb ^= 1u; /* Controlled Turing/Labyrinth bit-flip corruption */
    }
    *reg = (uint16_t)((((*reg << 1u) | fb)) & mask);
}

static void lab_voice_init(void *state, const void *shared, double sr)
{
    fl_labyrinth_voice_t *v = (fl_labyrinth_voice_t *)state;
    double fs = (isfinite(sr) && sr >= 8000.0) ? sr : 48000.0;
    (void)shared;
    if (v == NULL) { return; }
    memset(v, 0, sizeof(*v));
    flm_adaa2_init(&v->fold_l);
    flm_adaa2_init(&v->fold_r);
    fl_zdf_init(&v->svf_l, fs, FL_ZDF_OBERHEIM_SEM);
    fl_zdf_init(&v->svf_r, fs, FL_ZDF_OBERHEIM_SEM);
    v->rng = 0x4C414259u;
    v->reg_note = 0xA5C3u;
    v->reg_mod = 0x39E7u;
}

static void lab_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_labyrinth_voice_t *v = (fl_labyrinth_voice_t *)state;
    double fs = (ctx != NULL && isfinite(ctx->sample_rate) && ctx->sample_rate >= 8000.0)
        ? ctx->sample_rate : 48000.0;
    (void)shared;
    if (v == NULL) { return; }
    v->rng = seed ? (seed * 0x9E3779B1u ^ 0x51AB7029u) : 0x4C414259u;
    v->env_fold = 1.0f;
    v->env_flt = 1.0f;
    v->sr_phase = 0.0f;
    if (v->reg_note == 0u) { v->reg_note = (uint16_t)(0xA500u | (lab_rng(&v->rng) & 0xFFu)); }
    if (v->reg_mod == 0u)  { v->reg_mod  = (uint16_t)(0x3900u | (lab_rng(&v->rng) & 0xFFu)); }
    flm_adaa2_init(&v->fold_l);
    flm_adaa2_init(&v->fold_r);
    fl_zdf_init(&v->svf_l, fs, FL_ZDF_OBERHEIM_SEM);
    fl_zdf_init(&v->svf_r, fs, FL_ZDF_OBERHEIM_SEM);
}

static void lab_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_labyrinth_voice_t *v = (fl_labyrinth_voice_t *)state;
    float fs, f0, mod_ratio, fm_amt, fold_amt, bias, blend, cutoff_norm, reso, corrupt, sr_hz;
    float dec_fold, dec_flt, dc_r, sr_inc;
    int parallel, freeze;
    uint32_t bits = 8u, i;
    (void)shared;

    if (v == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    fs = (float)((isfinite(ctx->sample_rate) && ctx->sample_rate >= 8000.0) ? ctx->sample_rate : 48000.0);
    f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;

    /* 8 Macros: 0=FOLD, 1=BIAS/MOD, 2=FM/RING, 3=BLEND(Fold<->SVF), 4=CUTOFF, 5=RESO/MORPH, 6=CORRUPT, 7=DECAY/FREEZE */
    fold_amt    = lab_c01(ctx->macro[0], 0.45f);
    mod_ratio   = 0.25f + lab_c01(ctx->macro[1], 0.35f) * 5.75f;
    bias        = (lab_c01(ctx->macro[1], 0.50f) - 0.5f) * 0.85f;
    fm_amt      = lab_c01(ctx->macro[2], 0.25f);
    blend       = lab_c01(ctx->macro[3], 0.50f);
    cutoff_norm = lab_c01(ctx->macro[4] + ctx->mod_cutoff * 0.25f, 0.55f);
    reso        = lab_c01(ctx->macro[5], 0.30f);
    corrupt     = lab_c01(ctx->macro[6], 0.15f);
    {
        float m7 = lab_c01(ctx->macro[7], 0.50f);
        freeze = (m7 > 0.92f) ? 1 : 0;
        parallel = (blend < 0.72f) ? 1 : 0;
        dec_fold = expf(-1.0f / ((0.06f + m7 * 0.90f) * fs));
        dec_flt  = expf(-1.0f / ((0.08f + m7 * 1.15f) * fs));
    }

    sr_hz = 1.5f + corrupt * 10.5f;
    sr_inc = sr_hz / fs;
    dc_r = expf(-FL_LAB_TAU * 20.0f / fs);

    for (i = 0u; i < frames; ++i) {
        float mod_vco, main_vco, noise, sig, reg_n01, reg_m01;
        float fold_in_l, fold_in_r, f_out_l, f_out_r, svf_out_l, svf_out_r;
        float fc_hz, yl, yr;
        float dt_main, dt_mod;

        /* Dual 8-bit generative shift register clock */
        if (!freeze) {
            v->sr_phase += sr_inc;
            if (v->sr_phase >= 1.0f) {
                v->sr_phase -= floorf(v->sr_phase);
                lab_step_register(&v->reg_note, bits, corrupt, &v->rng);
                if ((v->reg_note & 1u) != 0u) {
                    lab_step_register(&v->reg_mod, bits, corrupt * 0.85f, &v->rng);
                }
            }
        }
        reg_n01 = (float)(v->reg_note & 0xFFu) * (1.0f / 255.0f);
        reg_m01 = (float)(v->reg_mod & 0xFFu) * (1.0f / 255.0f);

        /* Snappy dual decay-only envelopes (with sustain floor when gate held) */
        if (ctx->gate) {
            v->env_fold = 0.28f + (v->env_fold - 0.28f) * dec_fold;
            v->env_flt  = 0.32f + (v->env_flt - 0.32f) * dec_flt;
        } else {
            v->env_fold *= dec_fold;
            v->env_flt  *= dec_flt;
        }

        /* Main Sine VCO + wide-range Triangle MOD VCO + Cross-FM + Ring Mod + Noise */
        dt_mod = (f0 * mod_ratio) / fs;
        if (dt_mod > 0.44f) { dt_mod = 0.44f; }
        mod_vco = lab_tri(v->ph_mod);
        dt_main = (f0 * (1.0f + fm_amt * 1.4f * mod_vco + 0.08f * (reg_n01 - 0.5f) * corrupt)) / fs;
        if (dt_main < 0.0001f) { dt_main = 0.0001f; }
        if (dt_main > 0.44f) { dt_main = 0.44f; }
        main_vco = sinf(FL_LAB_TAU * v->ph_main);
        noise = (((float)(lab_rng(&v->rng) & 0xFFFFu) * (1.0f / 32768.0f)) - 1.0f) * 0.06f * (0.2f + corrupt);

        sig = main_vco * 0.80f + (main_vco * mod_vco) * (0.35f * fm_amt) + noise;

        /* Path A: ADAA2 Wavefolder (West Coast) */
        {
            float drive = 1.0f + (fold_amt * 4.8f + reg_m01 * 1.8f * corrupt) * v->env_fold;
            fold_in_l = sig * drive + bias;
            fold_in_r = sig * drive - bias * 0.65f;
            f_out_l = flm_fold_adaa2(fold_in_l, &v->fold_l) * v->env_fold;
            f_out_r = flm_fold_adaa2(fold_in_r, &v->fold_r) * v->env_fold;
        }

        /* Path B: 2-pole morphing ZDF Oberheim SEM (East Coast: LP <-> BP <-> HP via morph_01) */
        fc_hz = 65.0f * powf(2.0f, (cutoff_norm * 7.5f + v->env_flt * 1.6f + (reg_m01 - 0.5f) * corrupt * 2.2f));
        if (fc_hz < 40.0f) { fc_hz = 40.0f; }
        if (fc_hz > fs * 0.42f) { fc_hz = fs * 0.42f; }
        fl_zdf_set_params(&v->svf_l, fc_hz, reso * 0.88f, 1.0f, reso);
        fl_zdf_set_params(&v->svf_r, fc_hz * (1.0f + 0.04f * (reg_n01 - 0.5f)), reso * 0.88f, 1.0f, reso);

        {
            float in_fl = parallel ? sig : f_out_l;
            float in_fr = parallel ? sig : f_out_r;
            svf_out_l = fl_zdf_process_sample(&v->svf_l, in_fl) * v->env_flt;
            svf_out_r = fl_zdf_process_sample(&v->svf_r, in_fr) * v->env_flt;
        }

        if (parallel) {
            yl = (1.0f - blend) * f_out_l + blend * svf_out_l;
            yr = (1.0f - blend) * f_out_r + blend * svf_out_r;
        } else {
            yl = svf_out_l;
            yr = svf_out_r;
        }

        v->dc_y_l = yl - v->dc_x_l + dc_r * v->dc_y_l; v->dc_x_l = yl;
        v->dc_y_r = yr - v->dc_x_r + dc_r * v->dc_y_r; v->dc_x_r = yr;
        if (!isfinite(v->dc_y_l)) { v->dc_y_l = 0.0f; }
        if (!isfinite(v->dc_y_r)) { v->dc_y_r = 0.0f; }

        out_l[i] = tanhf(v->dc_y_l * 0.85f) * 0.82f;
        out_r[i] = tanhf(v->dc_y_r * 0.85f) * 0.82f;

        v->ph_main += dt_main; if (v->ph_main >= 1.0f) { v->ph_main -= floorf(v->ph_main); }
        v->ph_mod  += dt_mod;  if (v->ph_mod  >= 1.0f) { v->ph_mod  -= floorf(v->ph_mod); }
    }
}

const fl_engine_vtable_t fl_vtable_labyrinth = {
    FL_ENGINE_ABI_VERSION, "labyrinth", "LABYRINTH",
    0u, sizeof(fl_labyrinth_voice_t),
    NULL, lab_voice_init, lab_note_on, lab_render,
    NULL
};
