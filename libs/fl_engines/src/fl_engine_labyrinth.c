/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine #78 (79th slot): LABYRINTH — Clean-room parallel East/West-Coast
 * generative synthesizer:
 *  - Main Sine VCO + wide-range Triangle MOD VCO + Cross-FM + Ring Mod + Noise
 *  - Parallel OR Series routing with continuous BLEND between:
 *      (a) ADAA2 Wavefolder (BIAS + FOLD, Parker et al. DAFx 2016)
 *      (b) 2-pole morphing ZDF/TPT SVF (LP <-> BP <-> HP, Zavalishin 2018)
 *  - Dual snappy decay-only envelopes + internal Dual 2..16-bit Shift-Register
 *    with BITS_A/B lengths, CHAINED Turing coupling, CORRUPT bit-flip probability,
 *    and live FREEZE hold (per-instance atomic shared state, zero globals).
 * Zero globals, zero heap allocation in process(), FS-invariant, FTZ/DAZ safe. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_spsc.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_LAB_TAU 6.28318530717958647692f

/* Per-instance lock-free extension state allocated inside engine_shared[FL_ENGINE_LABYRINTH]. */
typedef struct fl_labyrinth_shared {
    FL_ATOMIC(uint32_t) gen;          /* increments on every seed/cfg push */
    FL_ATOMIC(uint32_t) reg_pack;     /* reg_a[15:0] | (reg_b[15:0] << 16) */
    FL_ATOMIC(uint32_t) cfg_pack;     /* bits_a[7:0] | bits_b[15:8] | chained[16] | freeze[17] | has_ext[18] */
    FL_ATOMIC(uint32_t) corrupt_bits; /* IEEE-754 float bits [0..1] */
} fl_labyrinth_shared_t;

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
    uint32_t      last_ext_gen;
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

static uint32_t lab_f2u(float v)
{
    uint32_t b = 0u;
    memcpy(&b, &v, sizeof(b));
    return b;
}

static float lab_u2f(uint32_t b)
{
    float v = 0.0f;
    memcpy(&v, &b, sizeof(v));
    return v;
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

static uint32_t lab_mask_bits(uint32_t bits)
{
    if (bits < 2u) { bits = 2u; }
    if (bits >= 16u) { return 0xFFFFu; }
    return (1u << bits) - 1u;
}

/* Step a variable-length (2..16-bit) shift register.
 * If ext_fb >= 0, uses external bit (chained Turing coupling); else self-MSB. */
static uint32_t lab_step_register(uint16_t *reg, uint32_t bits, int ext_fb,
                                  float corrupt, uint32_t *rng)
{
    uint32_t b = (bits < 2u) ? 2u : ((bits > 16u) ? 16u : bits);
    uint32_t mask = lab_mask_bits(b);
    uint32_t msb = ((uint32_t)*reg >> (b - 1u)) & 1u;
    uint32_t fb = (ext_fb >= 0) ? ((uint32_t)ext_fb & 1u) : msb;
    float r = (float)(lab_rng(rng) & 0xFFFFu) * (1.0f / 65536.0f);
    if (r < corrupt) {
        fb ^= 1u; /* Controlled Turing/Labyrinth bit-flip corruption */
    }
    *reg = (uint16_t)(((((uint32_t)*reg) << 1u) | fb) & mask);
    return msb;
}

void fl_labyrinth_set_ext(void *shared, uint16_t reg_a, uint16_t reg_b,
                          uint8_t bits_a, uint8_t bits_b,
                          uint8_t chained, uint8_t freeze, float corrupt)
{
    fl_labyrinth_shared_t *sh = (fl_labyrinth_shared_t *)shared;
    uint32_t ba, bb, cfg, regp;
    float c;
    if (sh == NULL) { return; }
    ba = (bits_a < 2u) ? 2u : ((bits_a > 16u) ? 16u : (uint32_t)bits_a);
    bb = (bits_b < 2u) ? 2u : ((bits_b > 16u) ? 16u : (uint32_t)bits_b);
    c = lab_c01(corrupt, 0.0f);
    regp = (uint32_t)reg_a | ((uint32_t)reg_b << 16u);
    cfg = ba | (bb << 8u) |
          ((chained ? 1u : 0u) << 16u) |
          ((freeze  ? 1u : 0u) << 17u) |
          (1u << 18u); /* has_ext */
    FL_ATOMIC_STORE(&sh->reg_pack, regp, FL_MO_RELEASE);
    FL_ATOMIC_STORE(&sh->corrupt_bits, lab_f2u(c), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&sh->cfg_pack, cfg, FL_MO_RELEASE);
    (void)FL_ATOMIC_FETCH_ADD(&sh->gen, 1u, FL_MO_RELEASE);
}

static void lab_shared_init(void *shared, double sr)
{
    fl_labyrinth_shared_t *sh = (fl_labyrinth_shared_t *)shared;
    (void)sr;
    if (sh == NULL) { return; }
    memset(sh, 0, sizeof(*sh));
    FL_ATOMIC_INIT(&sh->gen, 0u);
    FL_ATOMIC_INIT(&sh->reg_pack, (uint32_t)0xA5C3u | ((uint32_t)0x39E7u << 16u));
    FL_ATOMIC_INIT(&sh->cfg_pack, 8u | (8u << 8u));
    FL_ATOMIC_INIT(&sh->corrupt_bits, lab_f2u(0.0f));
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
    v->last_ext_gen = 0u;
}

static void lab_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_labyrinth_voice_t *v = (fl_labyrinth_voice_t *)state;
    const fl_labyrinth_shared_t *sh = (const fl_labyrinth_shared_t *)shared;
    double fs = (ctx != NULL && isfinite(ctx->sample_rate) && ctx->sample_rate >= 8000.0)
        ? ctx->sample_rate : 48000.0;
    if (v == NULL) { return; }
    v->rng = seed ? (seed * 0x9E3779B1u ^ 0x51AB7029u) : 0x4C414259u;
    v->env_fold = 1.0f;
    v->env_flt = 1.0f;
    v->sr_phase = 0.0f;
    if (sh != NULL) {
        uint32_t cfg = FL_ATOMIC_LOAD(&((fl_labyrinth_shared_t *)sh)->cfg_pack, FL_MO_ACQUIRE);
        if ((cfg & (1u << 18u)) != 0u) {
            uint32_t regp = FL_ATOMIC_LOAD(&((fl_labyrinth_shared_t *)sh)->reg_pack, FL_MO_ACQUIRE);
            uint32_t ba = cfg & 0xFFu;
            uint32_t bb = (cfg >> 8u) & 0xFFu;
            v->reg_note = (uint16_t)((regp & 0xFFFFu) & lab_mask_bits(ba));
            v->reg_mod  = (uint16_t)(((regp >> 16u) & 0xFFFFu) & lab_mask_bits(bb));
            v->last_ext_gen = FL_ATOMIC_LOAD(&((fl_labyrinth_shared_t *)sh)->gen, FL_MO_ACQUIRE);
        }
    }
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
    const fl_labyrinth_shared_t *sh = (const fl_labyrinth_shared_t *)shared;
    float fs, f0, mod_ratio, fm_amt, fold_amt, bias, blend, cutoff_norm, reso, corrupt, sr_hz;
    float dec_fold, dec_flt, dc_r, sr_inc;
    int parallel, freeze, chained = 0;
    uint32_t bits_a = 8u, bits_b = 8u, mask_a = 0xFFu, mask_b = 0xFFu, i;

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

    /* Apply lock-free per-instance external dual shift-register config if pushed. */
    if (sh != NULL) {
        fl_labyrinth_shared_t *msh = (fl_labyrinth_shared_t *)sh;
        uint32_t cfg = FL_ATOMIC_LOAD(&msh->cfg_pack, FL_MO_ACQUIRE);
        if ((cfg & (1u << 18u)) != 0u) {
            uint32_t ext_gen = FL_ATOMIC_LOAD(&msh->gen, FL_MO_ACQUIRE);
            bits_a = cfg & 0xFFu;
            bits_b = (cfg >> 8u) & 0xFFu;
            if (bits_a < 2u || bits_a > 16u) { bits_a = 8u; }
            if (bits_b < 2u || bits_b > 16u) { bits_b = 8u; }
            mask_a = lab_mask_bits(bits_a);
            mask_b = lab_mask_bits(bits_b);
            chained = ((cfg & (1u << 16u)) != 0u) ? 1 : 0;
            if ((cfg & (1u << 17u)) != 0u) { freeze = 1; }
            corrupt = lab_c01(lab_u2f(FL_ATOMIC_LOAD(&msh->corrupt_bits, FL_MO_ACQUIRE)), corrupt);
            if (ext_gen != v->last_ext_gen) {
                uint32_t regp = FL_ATOMIC_LOAD(&msh->reg_pack, FL_MO_ACQUIRE);
                v->reg_note = (uint16_t)((regp & 0xFFFFu) & mask_a);
                v->reg_mod  = (uint16_t)(((regp >> 16u) & 0xFFFFu) & mask_b);
                v->last_ext_gen = ext_gen;
            }
        }
    }

    sr_hz = 1.5f + corrupt * 10.5f;
    sr_inc = sr_hz / fs;
    dc_r = expf(-FL_LAB_TAU * 20.0f / fs);

    for (i = 0u; i < frames; ++i) {
        float mod_vco, main_vco, noise, sig, reg_n01, reg_m01, sr_pulse;
        float fold_in_l, fold_in_r, f_out_l, f_out_r, svf_out_l, svf_out_r;
        float fc_hz, yl, yr;
        float dt_main, dt_mod;

        /* Dual 2..16-bit generative shift register clock (supports chained A->B coupling). */
        if (!freeze) {
            v->sr_phase += sr_inc;
            if (v->sr_phase >= 1.0f) {
                uint32_t msb_a;
                v->sr_phase -= floorf(v->sr_phase);
                msb_a = lab_step_register(&v->reg_note, bits_a, -1, corrupt, &v->rng);
                if (chained) {
                    (void)lab_step_register(&v->reg_mod, bits_b, (int)msb_a,
                                            corrupt * 0.85f, &v->rng);
                } else if ((v->reg_note & 1u) != 0u) {
                    (void)lab_step_register(&v->reg_mod, bits_b, -1,
                                            corrupt * 0.85f, &v->rng);
                }
            }
        }
        reg_n01 = (float)(v->reg_note & mask_a) / (float)mask_a;
        reg_m01 = (float)(v->reg_mod & mask_b) / (float)mask_b;
        sr_pulse = (((v->reg_note ^ v->reg_mod) & 1u) != 0u) ? 0.045f : -0.045f;

        /* Snappy dual decay-only envelopes (with sustain floor when gate held) */
        if (ctx->gate) {
            v->env_fold = 0.28f + (v->env_fold - 0.28f) * dec_fold;
            v->env_flt  = 0.32f + (v->env_flt - 0.32f) * dec_flt;
        } else {
            v->env_fold *= dec_fold;
            v->env_flt  *= dec_flt;
        }

        /* Main Sine VCO + wide-range Triangle MOD VCO + Cross-FM + Ring Mod + Noise + SR bit-audio */
        dt_mod = (f0 * mod_ratio) / fs;
        if (dt_mod > 0.44f) { dt_mod = 0.44f; }
        mod_vco = lab_tri(v->ph_mod);
        dt_main = (f0 * (1.0f + fm_amt * 1.4f * mod_vco + 0.08f * (reg_n01 - 0.5f) * (0.25f + corrupt))) / fs;
        if (dt_main < 0.0001f) { dt_main = 0.0001f; }
        if (dt_main > 0.44f) { dt_main = 0.44f; }
        main_vco = sinf(FL_LAB_TAU * v->ph_main);
        noise = (((float)(lab_rng(&v->rng) & 0xFFFFu) * (1.0f / 32768.0f)) - 1.0f) * 0.06f * (0.2f + corrupt);

        sig = main_vco * 0.80f + (main_vco * mod_vco) * (0.35f * fm_amt) + noise +
              sr_pulse * (0.25f + 0.75f * corrupt);

        /* Path A: ADAA2 Wavefolder (West Coast) */
        {
            float drive = 1.0f + (fold_amt * 4.8f + reg_m01 * 1.8f * (0.2f + corrupt)) * v->env_fold;
            fold_in_l = sig * drive + bias;
            fold_in_r = sig * drive - bias * 0.65f;
            f_out_l = flm_fold_adaa2(fold_in_l, &v->fold_l) * v->env_fold;
            f_out_r = flm_fold_adaa2(fold_in_r, &v->fold_r) * v->env_fold;
        }

        /* Path B: 2-pole morphing ZDF Oberheim SEM (East Coast: LP <-> BP <-> HP via morph_01) */
        fc_hz = 65.0f * powf(2.0f, (cutoff_norm * 7.5f + v->env_flt * 1.6f +
                                    (reg_m01 - 0.5f) * (0.3f + corrupt) * 2.2f));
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
    sizeof(fl_labyrinth_shared_t), sizeof(fl_labyrinth_voice_t),
    lab_shared_init, lab_voice_init, lab_note_on, lab_render,
    NULL
};
