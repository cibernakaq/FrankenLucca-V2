/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 add512_neon_kernel.h) */
/* Hi-Density Additive Bank (256 active partials, 4-wide SIMD coupled-form oscillators). */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_simd.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_ADD512_PARTIALS 512u
#define FL_ADD512_ACTIVE   256u

typedef struct fl_add512_voice {
    float    c[FL_ADD512_PARTIALS];
    float    s[FL_ADD512_PARTIALS];
    float    cw[FL_ADD512_PARTIALS];
    float    sw[FL_ADD512_PARTIALS];
    float    base_hz[FL_ADD512_PARTIALS];
    float    amp[FL_ADD512_PARTIALS];
    float    dec[FL_ADD512_PARTIALS];
    float    dec_env[FL_ADD512_PARTIALS];
    float    fs;
    float    last_pm;
    uint32_t active_n;
    uint32_t active_raw;
    uint32_t renorm_ctr;
    uint8_t  active;
} fl_add512_voice_t;

typedef struct fl_add512_state {
    fl_add512_voice_t v;
    float             last_macro[8];
    float             last_f0;
    uint8_t           built;
} fl_add512_state_t;

static void fl_add512_update_omega(fl_add512_voice_t *v, float pitch_mul)
{
    float fs = v->fs > 8000.0f ? v->fs : 48000.0f;
    float nyq = fs * 0.48f;
    float pm = pitch_mul < 0.25f ? 0.25f : (pitch_mul > 4.0f ? 4.0f : pitch_mul);
    uint32_t k, n4 = v->active_n;
    for (k = 0u; k < n4; ++k) {
        float fk = v->base_hz[k] * pm;
        if (fk <= 0.0f || fk >= nyq) {
            v->cw[k] = 1.0f;
            v->sw[k] = 0.0f;
        } else {
            float w = FLM_TAU * fk / fs;
            v->cw[k] = flm_cosf(w);
            v->sw[k] = flm_sinf(w);
        }
    }
    v->last_pm = pm;
}

static void fl_add512_build_full(fl_add512_voice_t *v, float f0_hz, float fs, uint32_t max_partials,
                                 uint32_t shape, float tilt01, float oddev01, float stretch01,
                                 float comb01, float warp01, float decay01,
                                 int seth_on, float period_exp, int reset_phase)
{
    static const float BELL_RATIOS[12] = { 0.500f, 1.000f, 1.189f, 1.500f, 2.000f, 2.514f, 3.000f, 3.742f, 4.205f, 5.146f, 6.082f, 7.210f };
    static const float METL_RATIOS[12] = { 1.000f, 1.593f, 2.136f, 2.295f, 2.653f, 2.756f, 3.155f, 3.647f, 5.404f, 6.512f, 8.933f, 11.41f };
    static const float PRSM_RATIOS[12] = { 1.000f, 1.618f, 2.618f, 3.236f, 4.236f, 5.236f, 6.854f, 8.090f, 9.708f, 11.09f, 13.71f, 16.18f };
    static const float DMASK[12] = { 1.0f, 0.85f, 0.6f, 0.9f, 0.15f, 0.55f, 0.1f, 0.7f, 0.08f, 0.2f, 0.06f, 0.4f };

    uint32_t n_cap = max_partials > FL_ADD512_PARTIALS ? FL_ADD512_PARTIALS : max_partials;
    float nyq = fs * 0.48f;
    float slope = 0.55f + (1.0f - tilt01) * 1.45f;
    float st_b = stretch01 * stretch01 * 0.025f;
    float warp_exp = (warp01 >= 0.5f)
                   ? (1.0f + (warp01 - 0.5f) * 2.0f)
                   : (0.55f + warp01 * 2.0f * 0.45f);
    float exp_tot = (seth_on ? period_exp : 1.0f) * warp_exp;
    float sum_sq = 0.0f;
    uint32_t k, active = 0u, n4;
    float pm_cur = (!reset_phase && v->last_pm > 0.25f) ? v->last_pm : 1.0f;

    v->fs = fs > 8000.0f ? fs : 48000.0f;
    for (k = 0u; k < n_cap; ++k) {
        float h = (float)(k + 1u);
        float h_phys = h;
        float h_base, h_eff, fk, fkp, a, odd_g, d_rate, df;

        if (shape == 3u) {
            float pr = (k < 12u) ? BELL_RATIOS[k] : (0.5f + 0.58f * h);
            h_phys = h + stretch01 * (pr - h);
        } else if (shape == 6u) {
            float pr = (k < 12u) ? METL_RATIOS[k] : (h * (1.0f + 0.045f * stretch01 * h));
            h_phys = h + stretch01 * (pr - h);
        } else if (shape == 7u) {
            float h_pair = (float)((k >> 1u) + 1u);
            float ombak = (k & 1u) ? (1.0f + 0.012f * stretch01) : (1.0f - 0.008f * stretch01);
            h_phys = h_pair * ombak;
        } else if (shape == 5u) {
            float pr = (k < 12u) ? PRSM_RATIOS[k] : (h * 1.12f);
            h_phys = h + 0.65f * stretch01 * (pr - h);
        }
        h_base = (k > 0u) ? flm_powf(h_phys > 0.25f ? h_phys : 0.25f, exp_tot) : h_phys;
        h_eff = h_base * flm_sqrtf(1.0f + st_b * h * h);
        fk = f0_hz * (h_eff > 0.25f ? h_eff : 0.25f);
        if (fk >= nyq || fk < 1.0f) {
            v->base_hz[k] = 0.0f;
            v->cw[k] = 1.0f; v->sw[k] = 0.0f;
            v->amp[k] = reset_phase ? 0.0f : (v->amp[k] * 0.65f);
            v->dec[k] = 0.999f;
            if (reset_phase) { v->c[k] = 1.0f; v->s[k] = 0.0f; v->dec_env[k] = 0.0f; }
            continue;
        }
        v->base_hz[k] = fk;
        if (reset_phase) {
            float ph = (float)((k * 37u) & 255u) * (FLM_TAU / 256.0f);
            v->c[k] = flm_cosf(ph);
            v->s[k] = flm_sinf(ph);
            v->dec_env[k] = 1.0f;
        }
        fkp = fk * pm_cur;
        if (fkp >= nyq) {
            v->cw[k] = 1.0f; v->sw[k] = 0.0f;
        } else {
            float w = FLM_TAU * fkp / v->fs;
            v->cw[k] = flm_cosf(w);
            v->sw[k] = flm_sinf(w);
        }
        a = flm_powf(h, -slope);
        switch (shape) {
        case 1u: a *= (k & 1u) ? 0.12f : 1.15f; break;
        case 2u: a = (k < 12u) ? DMASK[k] : a * 0.18f; break;
        case 3u: a *= (0.45f + 0.55f * flm_fabsf(flm_sinf(FLM_TAU * h * 0.37f))); break;
        case 4u: {
            float d1 = (fk - 620.0f) * (1.0f / 220.0f);
            float d2 = (fk - 1250.0f) * (1.0f / 320.0f);
            float d3 = (fk - 2650.0f) * (1.0f / 500.0f);
            a *= (0.12f + flm_expf(-d1 * d1) + 0.75f * flm_expf(-d2 * d2) + 0.45f * flm_expf(-d3 * d3));
            break;
        }
        case 5u: a *= 0.3f + 0.7f * flm_fabsf(flm_sinf(FLM_TAU * (h * 0.21f + 0.12f))); break;
        case 6u: a *= (k < 2u ? 0.85f : (0.25f + 0.85f * flm_fabsf(flm_sinf(FLM_TAU * h * 0.618f)))); break;
        case 7u: a *= ((k == 0u || k == 2u || k == 4u || k == 7u || k == 11u || k == 16u || k == 23u) ? 1.0f : 0.14f); break;
        default: break;
        }
        odd_g = (k & 1u) ? (oddev01 * 1.6f) : ((1.0f - oddev01) * 1.6f);
        odd_g = flm_clampf(odd_g, 0.0f, 1.5f);
        a *= 0.25f + 0.75f * odd_g;
        if (comb01 > 0.02f) {
            float cw = 0.5f + 0.5f * flm_sinf(FLM_TAU * h * (0.08f + comb01 * 0.45f));
            a *= (1.0f - comb01 * 0.80f) + comb01 * 0.95f * cw;
        }
        if (fk > nyq * 0.85f) {
            a *= (nyq - fk) / (nyq * 0.15f);
        }
        sum_sq += a * a;
        if (reset_phase) {
            v->amp[k] = a;
        } else {
            v->amp[k] = v->amp[k] + 0.35f * (a - v->amp[k]);
        }
        d_rate = (0.000004f + decay01 * 0.000055f) * (1.0f + 0.06f * h);
        df = 1.0f - d_rate;
        v->dec[k] = flm_clampf(df, 0.995f, 0.99999f);
        active = k + 1u;
    }

    n4 = (active + 3u) & ~3u;
    if (n4 > FL_ADD512_PARTIALS) { n4 = FL_ADD512_PARTIALS; }
    for (k = active; k < n4; ++k) {
        v->base_hz[k] = 0.0f;
        v->c[k] = 1.0f; v->s[k] = 0.0f; v->cw[k] = 1.0f; v->sw[k] = 0.0f;
        v->amp[k] = 0.0f; v->dec[k] = 1.0f; v->dec_env[k] = 0.0f;
    }
    if (reset_phase) {
        float norm = (sum_sq > 1e-6f) ? (0.45f / flm_sqrtf(sum_sq)) : 0.0f;
        for (k = 0u; k < n4; ++k) {
            v->amp[k] *= norm;
        }
        v->renorm_ctr = 0u;
    }
    v->active_raw = active;
    v->active_n = n4;
    v->last_pm = pm_cur;
    v->active = (n4 > 0u) ? 1u : 0u;
}

static void fl_add512_render_block_spread_mod(fl_add512_voice_t *v, float *out_l, float *out_r,
                                              uint32_t n, float spread01, float pitch_mul)
{
    uint32_t n4, i, k;
    float pan_l, pan_r;
    fl_f32x4_t v_evn_l, v_evn_r, v_odd_l, v_odd_r;

    if (v == NULL || !v->active || out_l == NULL || out_r == NULL) {
        return;
    }
    if (flm_fabsf(pitch_mul - v->last_pm) > 1e-4f) {
        fl_add512_update_omega(v, pitch_mul);
    }

    n4 = v->active_n;
    pan_l = 1.0f - spread01 * 0.45f;
    pan_r = 1.0f + spread01 * 0.45f;
    {
        static const float k_ones[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        const float arr_el[4] = { 1.0f, pan_l, 1.0f, pan_l };
        const float arr_er[4] = { 1.0f, pan_r, 1.0f, pan_r };
        const float arr_ol[4] = { pan_r, 1.0f, pan_r, 1.0f };
        const float arr_or[4] = { pan_l, 1.0f, pan_l, 1.0f };
        (void)k_ones;
        v_evn_l = fl_vloadu4(arr_el);
        v_evn_r = fl_vloadu4(arr_er);
        v_odd_l = fl_vloadu4(arr_ol);
        v_odd_r = fl_vloadu4(arr_or);
    }

    for (i = 0u; i < n; ++i) {
        fl_f32x4_t acc_l = fl_vsplat4(0.0f);
        fl_f32x4_t acc_r = fl_vsplat4(0.0f);
        for (k = 0u; k < n4; k += 4u) {
            fl_f32x4_t c   = fl_vloadu4(&v->c[k]);
            fl_f32x4_t s   = fl_vloadu4(&v->s[k]);
            fl_f32x4_t cw  = fl_vloadu4(&v->cw[k]);
            fl_f32x4_t sw  = fl_vloadu4(&v->sw[k]);
            fl_f32x4_t a   = fl_vloadu4(&v->amp[k]);
            fl_f32x4_t env = fl_vloadu4(&v->dec_env[k]);
            fl_f32x4_t dec = fl_vloadu4(&v->dec[k]);
            fl_f32x4_t nc  = fl_vsub4(fl_vmul4(c, cw), fl_vmul4(s, sw));
            fl_f32x4_t ns  = fl_vadd4(fl_vmul4(s, cw), fl_vmul4(c, sw));
            fl_f32x4_t sa  = fl_vmul4(ns, fl_vmul4(a, env));
            env = fl_vmul4(env, dec);
            if ((k >> 2u) & 1u) {
                acc_l = fl_vadd4(acc_l, fl_vmul4(sa, v_odd_l));
                acc_r = fl_vadd4(acc_r, fl_vmul4(sa, v_odd_r));
            } else {
                acc_l = fl_vadd4(acc_l, fl_vmul4(sa, v_evn_l));
                acc_r = fl_vadd4(acc_r, fl_vmul4(sa, v_evn_r));
            }
            fl_vstoreu4(&v->c[k], nc);
            fl_vstoreu4(&v->s[k], ns);
            fl_vstoreu4(&v->dec_env[k], env);
        }
        out_l[i] += fl_vhsum4(acc_l);
        out_r[i] += fl_vhsum4(acc_r);

        if ((++v->renorm_ctr & 63u) == 0u) {
            const fl_f32x4_t v15 = fl_vsplat4(1.5f);
            const fl_f32x4_t v05 = fl_vsplat4(0.5f);
            for (k = 0u; k < n4; k += 4u) {
                fl_f32x4_t c = fl_vloadu4(&v->c[k]);
                fl_f32x4_t s = fl_vloadu4(&v->s[k]);
                fl_f32x4_t r2 = fl_vadd4(fl_vmul4(c, c), fl_vmul4(s, s));
                fl_f32x4_t g = fl_vsub4(v15, fl_vmul4(v05, r2));
                fl_vstoreu4(&v->c[k], fl_vmul4(c, g));
                fl_vstoreu4(&v->s[k], fl_vmul4(s, g));
            }
        }
    }
}

static void add512_v_init(void *state, const void *shared, double sample_rate)
{
    fl_add512_state_t *st = (fl_add512_state_t *)state;
    (void)shared;
    if (st == NULL) { return; }
    memset(st, 0, sizeof(*st));
    st->v.fs = (float)(sample_rate > 8000.0 ? sample_rate : 48000.0);
}

static void add512_v_note_on(void *state, const void *shared,
                             const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_add512_state_t *st = (fl_add512_state_t *)state;
    float fs, f0;
    uint32_t shape, m;
    (void)shared;
    (void)seed;
    if (st == NULL || ctx == NULL) { return; }
    fs = (float)(ctx->sample_rate > 8000.0 ? ctx->sample_rate : 48000.0);
    f0 = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));
    shape = (uint32_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * 8.0f);
    memset(&st->v, 0, sizeof(st->v));
    fl_add512_build_full(&st->v, f0, fs, FL_ADD512_ACTIVE, shape,
                         flm_clampf(ctx->macro[1], 0.0f, 1.0f),
                         flm_clampf(ctx->macro[2], 0.0f, 1.0f),
                         flm_clampf(ctx->macro[3], 0.0f, 1.0f),
                         flm_clampf(ctx->macro[4], 0.0f, 1.0f),
                         flm_clampf(ctx->macro[5], 0.0f, 1.0f),
                         flm_clampf(ctx->macro[6], 0.0f, 1.0f),
                         0, 1.0f, 1);
    for (m = 0u; m < 8u; ++m) {
        st->last_macro[m] = ctx->macro[m];
    }
    st->last_f0 = f0;
    st->built = 1u;
}

static void add512_v_render(void *state, const void *shared,
                            const fl_engine_render_ctx_t *ctx,
                            float *out_l, float *out_r, uint32_t frames)
{
    fl_add512_state_t *st = (fl_add512_state_t *)state;
    float fs, f0, pm, spread;
    int dirty = 0;
    uint32_t m, i;
    (void)shared;

    if (st == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    fs = (float)(ctx->sample_rate > 8000.0 ? ctx->sample_rate : 48000.0);
    f0 = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));
    for (m = 0u; m < 7u; ++m) {
        if (flm_fabsf(ctx->macro[m] - st->last_macro[m]) > 0.01f) {
            dirty = 1;
            break;
        }
    }
    if (!st->built || dirty) {
        uint32_t shape = (uint32_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * 8.0f);
        float tilt = flm_clampf(ctx->macro[1] + ctx->mod_cutoff * 0.5f, 0.0f, 1.0f);
        fl_add512_build_full(&st->v, f0, fs, FL_ADD512_ACTIVE, shape, tilt,
                             flm_clampf(ctx->macro[2], 0.0f, 1.0f),
                             flm_clampf(ctx->macro[3], 0.0f, 1.0f),
                             flm_clampf(ctx->macro[4], 0.0f, 1.0f),
                             flm_clampf(ctx->macro[5], 0.0f, 1.0f),
                             flm_clampf(ctx->macro[6], 0.0f, 1.0f),
                             0, 1.0f, st->built ? 0 : 1);
        for (m = 0u; m < 8u; ++m) {
            st->last_macro[m] = ctx->macro[m];
        }
        st->last_f0 = f0;
        st->built = 1u;
    }

    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    pm = (st->last_f0 > 1.0f) ? (f0 / st->last_f0) : 1.0f;
    spread = flm_clampf(ctx->macro[7], 0.0f, 1.0f);
    fl_add512_render_block_spread_mod(&st->v, out_l, out_r, frames, spread, pm);
    for (i = 0u; i < frames; ++i) {
        float l = flm_tanhf(out_l[i] * 1.15f);
        float r = flm_tanhf(out_r[i] * 1.15f);
        out_l[i] = isfinite(l) ? l : 0.0f;
        out_r[i] = isfinite(r) ? r : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_add512 = {
    FL_ENGINE_ABI_VERSION,
    "fl.add512",
    "ADDITIVE-512",
    0u,
    sizeof(fl_add512_state_t),
    NULL,
    add512_v_init,
    add512_v_note_on,
    add512_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_add512_vtable(void)
{
    return &fl_vtable_add512;
}
