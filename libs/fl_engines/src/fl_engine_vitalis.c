/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 vitalis_spectral_kernel.h) */
/* #61 VITALIS vtable adapter: spectral morphing, PADsynth, warps, 2x HIIR OS, ZDF SVF. */

#include "fl_vitalis_internal.h"
#include "fl_v2/fl_eng_vitalis_ext.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_spsc.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_VTL_CHUNK    64u
#define FL_VTL_USR_NONE 0xFFu

/* Per-instance extended shared/voice structs keeping fl_vitalis_internal.h unchanged. */
typedef struct fl_vitalis_shared_ext {
    fl_vitalis_shared_t   base;
    fl_vitalis_ext_bank_t ext_bank;
    FL_ATOMIC(uint32_t)   user_wt_seq;
    FL_ATOMIC(uint32_t)   active_usr_slot;
} fl_vitalis_shared_ext_t;

typedef struct fl_vitalis_voice_ext {
    fl_vitalis_voice_t base;
    uint32_t           last_usr_seq;
    uint32_t           last_usr_slot;
} fl_vitalis_voice_ext_t;

int fl_vitalis_set_user_wt(void *shared, uint32_t slot,
                           const float *wt_samples, uint32_t len)
{
    fl_vitalis_shared_ext_t *sh = (fl_vitalis_shared_ext_t *)shared;
    uint32_t s;
    if (sh == NULL) { return 0; }
    if (wt_samples == NULL || len < 16u) {
        s = FL_ATOMIC_LOAD(&sh->user_wt_seq, FL_MO_RELAXED);
        if ((s & 1u) != 0u) { s += 1u; }
        FL_ATOMIC_STORE(&sh->user_wt_seq, s + 1u, FL_MO_RELEASE);
        FL_ATOMIC_STORE(&sh->active_usr_slot, FL_VTL_USR_NONE, FL_MO_RELEASE);
        FL_ATOMIC_STORE(&sh->user_wt_seq, s + 2u, FL_MO_RELEASE);
        return 1;
    }
    if (slot >= FL_VTL_USR_SLOTS) { return 0; }
    s = FL_ATOMIC_LOAD(&sh->user_wt_seq, FL_MO_RELAXED);
    if ((s & 1u) != 0u) { s += 1u; }
    FL_ATOMIC_STORE(&sh->user_wt_seq, s + 1u, FL_MO_RELEASE);
    if (!fl_vitalis_ext_audio_to_wt(&sh->ext_bank, slot, wt_samples, len)) {
        FL_ATOMIC_STORE(&sh->user_wt_seq, s + 2u, FL_MO_RELEASE);
        return 0;
    }
    FL_ATOMIC_STORE(&sh->active_usr_slot, slot, FL_MO_RELEASE);
    FL_ATOMIC_STORE(&sh->user_wt_seq, s + 2u, FL_MO_RELEASE);
    return 1;
}

static float fl_vtl_wt_lookup(const float *wt, float ph)
{
    float p = fl_vtl_wrap01(ph);
    float fidx = p * (float)FL_VTL_WT_N;
    uint32_t i1 = (uint32_t)fidx & (FL_VTL_WT_N - 1u);
    uint32_t i0 = (i1 - 1u) & (FL_VTL_WT_N - 1u);
    uint32_t i2 = (i1 + 1u) & (FL_VTL_WT_N - 1u);
    uint32_t i3 = (i1 + 2u) & (FL_VTL_WT_N - 1u);
    float frac = fidx - (float)(uint32_t)fidx;
    return flm_hermite4(frac, wt[i0], wt[i1], wt[i2], wt[i3]);
}

static float fl_vtl_polyblep_step(float p, float jump_ph, float dt, float step)
{
    float d = p - jump_ph;
    if (d < -0.5f) { d += 1.0f; }
    else if (d > 0.5f) { d -= 1.0f; }
    if (d >= 0.0f && d < dt) {
        return (step * 0.5f) * flm_blep_after(d / dt);
    }
    if (d < 0.0f && d > -dt) {
        return (step * 0.5f) * flm_blep_before(d / dt);
    }
    return 0.0f;
}

static float fl_vtl_polyblamp_corner(float p, float corner_ph, float dt, float slope_jump)
{
    float d = p - corner_ph;
    float ad;
    if (d < -0.5f) { d += 1.0f; }
    else if (d > 0.5f) { d -= 1.0f; }
    ad = d < 0.0f ? -d : d;
    if (dt > 1e-6f && dt < 0.45f && ad < dt) {
        float c = 1.0f - ad / dt;
        return (1.0f / 6.0f) * slope_jump * dt * (c * c * c);
    }
    return 0.0f;
}

static float fl_vtl_warp_sample(const float *wt, float ph, uint32_t warp_m, float w, float dt)
{
    float p = fl_vtl_wrap01(ph);
    if (warp_m == FL_VTL_WARP_NONE || w < 1e-4f) {
        return fl_vtl_wt_lookup(wt, p);
    }
    switch (warp_m) {
    case FL_VTL_WARP_SYNC: {
        float ratio = 1.0f + 5.0f * w;
        float ps = fl_vtl_wrap01(p * ratio);
        float y = fl_vtl_wt_lookup(wt, ps);
        if (dt > 1e-6f && dt < 0.45f) {
            float step = fl_vtl_wt_lookup(wt, 0.0f) - fl_vtl_wt_lookup(wt, fl_vtl_wrap01(ratio));
            y += fl_vtl_polyblep_step(p, 0.0f, dt, step);
        } else if (p > 0.88f) {
            float fade = (p - 0.88f) * (1.0f / 0.12f);
            y += fade * (fl_vtl_wt_lookup(wt, 0.0f) - y);
        }
        return y;
    }
    case FL_VTL_WARP_FM_SLF:
        return fl_vtl_wt_lookup(wt, p + w * 0.11f * fl_vtl_wt_lookup(wt, p));
    case FL_VTL_WARP_BEND: {
        float b = 0.5f + 0.42f * w;
        float m1 = 0.5f / b;
        float m2 = 0.5f / (1.0f - b);
        float pb = (p < b) ? (p * m1) : (0.5f + (p - b) * m2);
        pb += fl_vtl_polyblamp_corner(p, b, dt, m2 - m1);
        pb += fl_vtl_polyblamp_corner(p, 0.0f, dt, m1 - m2);
        return fl_vtl_wt_lookup(wt, pb);
    }
    case FL_VTL_WARP_SQUEEZ: {
        float c = p - 0.5f;
        float sign = c < 0.0f ? -1.0f : 1.0f;
        float ac = (c < 0.0f ? -c : c) * 2.0f;
        float ac_w = ac * (1.0f - w * 0.82f * (1.0f - ac * ac));
        return fl_vtl_wt_lookup(wt, 0.5f + 0.5f * sign * ac_w);
    }
    case FL_VTL_WARP_PWM: {
        float pw = 1.0f - 0.78f * w;
        float hold = fl_vtl_wt_lookup(wt, 0.996f);
        float raw = (p < pw) ? fl_vtl_wt_lookup(wt, p / pw) : hold;
        if (dt > 1e-6f && dt < 0.45f) {
            float step = hold - fl_vtl_wt_lookup(wt, 0.0f);
            raw += fl_vtl_polyblep_step(p, pw, dt, step);
            raw += fl_vtl_polyblep_step(p, 0.0f, dt, -step);
        }
        return raw - (1.0f - pw) * hold;
    }
    case FL_VTL_WARP_QUANT: {
        float steps = 48.0f * flm_exp2f(-3.8f * w);
        float pq = (flm_floorf(p * steps) + 0.5f) / steps;
        float mix = w < 0.08f ? (w * 12.5f) : 1.0f;
        return fl_vtl_wt_lookup(wt, p + mix * (pq - p));
    }
    case FL_VTL_WARP_FM_OSC:
        return fl_vtl_wt_lookup(wt, p + w * 0.45f * flm_sin_turns(p * 2.0f));
    case FL_VTL_WARP_RM_OSC:
        return fl_vtl_wt_lookup(wt, p) * ((1.0f - w) + w * 1.35f * flm_sin_turns(p * 1.5f + 0.25f));
    default:
        return fl_vtl_wt_lookup(wt, p);
    }
}

static void fl_vtl_calc_svf_coef(fl_vtl_svf_coef_t *c, float cut_param,
                                 float res01, uint8_t ftype, float fs)
{
    float cut_c = fl_vtl_clampf(cut_param, 0.0f, 127.0f);
    float fc_hz = 32.0f * flm_exp2f(cut_c * (9.20f / 127.0f));
    float f_lim = fs * 0.42f;
    float g, k, a1, a2;
    if (fc_hz > f_lim) { fc_hz = f_lim; }
    g = flm_tanf(FLM_PI * fc_hz / fs);
    k = 2.0f - res01 * 1.88f;
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    c->a1 = a1;
    c->a2 = a2;
    c->a3 = g * a2;
    c->k = k;
    c->res01 = res01;
    c->ftype = ftype;
}

static void fl_vtl_render_block_f32(const fl_vtl_render_cfg_t *cfg,
                                    fl_vtl_render_state_t *st,
                                    float *out_mid, float *out_side, uint32_t n)
{
    const float inv_n = 1.0f / (float)n;
    const float a1_svf = cfg->svf.a1, a2_svf = cfg->svf.a2, a3_svf = cfg->svf.a3;
    const float k_svf = cfg->svf.k, res01 = cfg->svf.res01;
    const uint8_t ftype = cfg->svf.ftype;
    float svf_s1 = *st->svf_s1, svf_s2 = *st->svf_s2;
    float dc_x = *st->dc_x, dc_y = *st->dc_y, dc_lp = *st->dc_lp;
    float s_svf1 = *st->side_svf1, s_svf2 = *st->side_svf2;
    float s_dc_x = *st->side_dc_x, s_dc_y = *st->side_dc_y;
    float mod_ph = *st->mod_ph;
    float w_cur = cfg->warp_prev;
    float dw = (cfg->warp_tgt - cfg->warp_prev) * inv_n;
    float xf = 0.0f;
    float dxf = cfg->crossfade ? inv_n : 0.0f;
    float rms_est_cur = flm_sqrtf(*st->rms_sq + 1e-6f);
    float agc_tgt = fl_vtl_clampf(0.70f / (rms_est_cur > 0.03f ? rms_est_cur : 0.03f), 1.15f, 4.20f);
    float agc = fl_vtl_u16_agc(*st->agc_g16);
    float dagc = (agc_tgt - agc) * inv_n;
    float blk_sq = 0.0f;
    int use_hb = (cfg->sample_warp_m != FL_VTL_WARP_NONE && w_cur > 1e-4f) ||
                 (cfg->warp_m == FL_VTL_WARP_FM_OSC && w_cur > 1e-4f);
    uint32_t i, u;

    for (i = 0u; i < n; ++i) {
        float mod_s = 0.0f, mod_c = 1.0f, mod_s2 = 0.0f, mod_c2 = 1.0f;
        float acc = 0.0f, acc2 = 0.0f, side_acc = 0.0f, side_acc2 = 0.0f;
        float sig, side_sig, xin, v3, v1, v2, v1_sat, fout, y_lim, dc;

        if (cfg->use_osc_mod) {
            float mph2 = fl_vtl_wrap01(mod_ph + 0.5f * cfg->dt_mod);
            mod_s = flm_sin_turns(mod_ph);
            mod_c = flm_sin_turns(mod_ph + 0.25f);
            mod_s2 = flm_sin_turns(mph2);
            mod_c2 = flm_sin_turns(mph2 + 0.25f);
            mod_ph = fl_vtl_wrap01(mod_ph + cfg->dt_mod);
        }

        for (u = 0u; u < cfg->uni_n; ++u) {
            float ph = st->uni_ph[u];
            float wu = (cfg->uni_n > 1u) ? fl_vtl_clampf(w_cur + cfg->u_norm[u] * 0.07f, 0.0f, 1.0f) : w_cur;
            float ph_eff = (cfg->uni_n > 1u && cfg->warp_m == FL_VTL_WARP_NONE)
                         ? (ph + cfg->u_norm[u] * 0.025f * flm_sin_turns(ph)) : ph;
            float ph_1 = ph_eff;
            float ph_2 = ph_eff + 0.5f * cfg->dt_u[u];
            float s, s2;

            if (cfg->warp_m == FL_VTL_WARP_FM_OSC) {
                ph_1 += wu * 0.45f * mod_s + (cfg->uni_n > 1u ? cfg->u_norm[u] * 0.08f * mod_c : 0.0f);
                ph_2 += wu * 0.45f * mod_s2 + (cfg->uni_n > 1u ? cfg->u_norm[u] * 0.08f * mod_c2 : 0.0f);
            }
            if (use_hb) {
                float dt_h = 0.5f * cfg->dt_u[u];
                s  = fl_vtl_warp_sample(cfg->wt_cur, ph_1, cfg->sample_warp_m, wu, dt_h);
                s2 = fl_vtl_warp_sample(cfg->wt_cur, ph_2, cfg->sample_warp_m, wu, dt_h);
                if (cfg->crossfade) {
                    float sp  = fl_vtl_warp_sample(cfg->wt_prev, ph_1, cfg->sample_warp_m, wu, dt_h);
                    float sp2 = fl_vtl_warp_sample(cfg->wt_prev, ph_2, cfg->sample_warp_m, wu, dt_h);
                    s  = sp  + xf * (s  - sp);
                    s2 = sp2 + xf * (s2 - sp2);
                }
            } else {
                s = fl_vtl_warp_sample(cfg->wt_cur, ph_1, cfg->sample_warp_m, wu, cfg->dt_u[u]);
                if (cfg->crossfade) {
                    float sp = fl_vtl_warp_sample(cfg->wt_prev, ph_1, cfg->sample_warp_m, wu, cfg->dt_u[u]);
                    s = sp + xf * (s - sp);
                }
                s2 = s;
            }
            if (cfg->warp_m == FL_VTL_WARP_RM_OSC) {
                s  *= (1.0f - wu) + wu * 1.35f * mod_c;
                s2 *= (1.0f - wu) + wu * 1.35f * mod_c2;
            }
            acc  += s;
            acc2 += s2;
            if (cfg->stereo_un) {
                side_acc  += s  * (cfg->u_norm[u] * 0.55f);
                side_acc2 += s2 * (cfg->u_norm[u] * 0.55f);
            }
            st->uni_ph[u] = fl_vtl_wrap01(ph + cfg->dt_u[u]);
        }

        sig = use_hb ? flm_hiir_2x_down(st->hiir, acc * cfg->uni_gain, acc2 * cfg->uni_gain)
                     : (acc * cfg->uni_gain);
        side_sig = cfg->stereo_un
                 ? (use_hb ? (0.5f * (side_acc + side_acc2) * cfg->uni_gain) : (side_acc * cfg->uni_gain))
                 : 0.0f;

        xin = sig * (1.0f + 0.16f * res01);
        v3 = xin - svf_s2;
        v1 = a1_svf * svf_s1 + a2_svf * v3;
        v2 = svf_s2 + a2_svf * svf_s1 + a3_svf * v3;
        v1_sat = flm_tanh_adaa1(v1 * 0.90f, st->adaa_svf_x1, st->adaa_svf_F1) * 1.11f;
        svf_s1 = 2.0f * v1_sat - svf_s1;
        svf_s2 = 2.0f * v2 - svf_s2;
        fout = (ftype == 1u) ? v1_sat : (ftype == 2u ? (xin - k_svf * v1_sat - v2) : v2);

        blk_sq += fout * fout;
        y_lim = flm_tanh_adaa1(fout * agc, st->adaa_x1, st->adaa_F1);
        dc = y_lim - dc_x + 0.9965f * dc_y;
        dc_x = y_lim;
        dc_y = dc;
        dc_lp = dc;
        out_mid[i] = fl_vtl_clampf(dc, -0.95f, 0.95f);

        if (cfg->stereo_un && out_side != NULL) {
            float sxin = side_sig * (1.0f + 0.16f * res01);
            float sv3 = sxin - s_svf2;
            float sv1 = a1_svf * s_svf1 + a2_svf * sv3;
            float sv2 = s_svf2 + a2_svf * s_svf1 + a3_svf * sv3;
            float sv1_d = flm_tanhf(sv1 * 0.90f) * 1.11f;
            float sfout, ys, sdc;
            s_svf1 = 2.0f * sv1_d - s_svf1;
            s_svf2 = 2.0f * sv2 - s_svf2;
            sfout = (ftype == 1u) ? sv1_d : (ftype == 2u ? (sxin - k_svf * sv1_d - sv2) : sv2);
            ys = flm_tanhf(sfout * agc);
            sdc = ys - s_dc_x + 0.9965f * s_dc_y;
            s_dc_x = ys;
            s_dc_y = sdc;
            out_side[i] = fl_vtl_clampf(sdc, -0.95f, 0.95f);
        } else if (out_side != NULL) {
            out_side[i] = 0.0f;
        }
        agc += dagc;
        w_cur += dw;
        xf += dxf;
    }

    {
        float blk_ms = blk_sq * inv_n;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) { blk_ms = 0.050f; }
        *st->rms_sq = fl_vtl_flushf(*st->rms_sq + 0.12f * (blk_ms - *st->rms_sq));
        *st->agc_g16 = fl_vtl_agc_u16(agc);
    }
    *st->mod_ph = mod_ph;
    *st->svf_s1 = fl_vtl_flushf(svf_s1);
    *st->svf_s2 = fl_vtl_flushf(svf_s2);
    *st->dc_x = fl_vtl_flushf(dc_x);
    *st->dc_y = fl_vtl_flushf(dc_y);
    *st->dc_lp = fl_vtl_flushf(dc_lp);
    if (cfg->stereo_un) {
        *st->side_svf1 = fl_vtl_flushf(s_svf1);
        *st->side_svf2 = fl_vtl_flushf(s_svf2);
        *st->side_dc_x = fl_vtl_flushf(s_dc_x);
        *st->side_dc_y = fl_vtl_flushf(s_dc_y);
    }
}

static void vitalis_shared_init(void *shared, double sample_rate)
{
    fl_vitalis_shared_ext_t *sh = (fl_vitalis_shared_ext_t *)shared;
    (void)sample_rate;
    if (sh == NULL) { return; }
    memset(sh, 0, sizeof(*sh));
    fl_vitalis_build_default_bank(sh->base.bank_q14);
    fl_vitalis_ext_init(&sh->ext_bank);
    FL_ATOMIC_INIT(&sh->user_wt_seq, 0u);
    FL_ATOMIC_INIT(&sh->active_usr_slot, FL_VTL_USR_NONE);
}

static void vitalis_v_init(void *state, const void *shared, double sample_rate)
{
    fl_vitalis_voice_ext_t *vx = (fl_vitalis_voice_ext_t *)state;
    (void)shared;
    (void)sample_rate;
    if (vx == NULL) { return; }
    memset(vx, 0, sizeof(*vx));
    vx->base.rms_sq = 0.05f;
    vx->base.agc_g16 = fl_vtl_agc_u16(1.6f);
    vx->last_usr_slot = FL_VTL_USR_NONE;
    flm_hiir_2x_init(&vx->base.hiir);
}

static void vitalis_v_note_on(void *state, const void *shared,
                              const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_vitalis_voice_ext_t *vx = (fl_vitalis_voice_ext_t *)state;
    uint32_t u;
    (void)shared;
    (void)ctx;
    if (vx == NULL) { return; }
    memset(vx, 0, sizeof(*vx));
    for (u = 0u; u < FL_VTL_UNISON_MAX; ++u) {
        uint32_t h = (seed + u * 2654435761u) ^ 0x56544C01u;
        vx->base.uni_ph[u] = (float)(h & 0xFFFFu) * (1.0f / 65536.0f);
    }
    vx->base.rms_sq = 0.05f;
    vx->base.agc_g16 = fl_vtl_agc_u16(1.6f);
    vx->last_usr_slot = FL_VTL_USR_NONE;
    flm_hiir_2x_init(&vx->base.hiir);
}

static void vitalis_v_render(void *state, const void *shared,
                             const fl_engine_render_ctx_t *ctx,
                             float *out_l, float *out_r, uint32_t frames)
{
    fl_vitalis_voice_ext_t *vx = (fl_vitalis_voice_ext_t *)state;
    fl_vitalis_voice_t *v = (vx != NULL) ? &vx->base : NULL;
    fl_vitalis_shared_ext_t *shx = (fl_vitalis_shared_ext_t *)shared;
    const fl_vitalis_shared_t *sh = (shx != NULL) ? &shx->base : NULL;
    float fs, f0, dt0;
    float frame01, spct_amt, warp_amt, uni01, cut01, res01;
    uint32_t spct_m, warp_m, max_h, uni_n, u, done = 0u;
    uint32_t usr_seq = 0u, usr_slot = FL_VTL_USR_NONE;
    uint8_t crossfade = 0u;
    float dt_u[FL_VTL_UNISON_MAX];
    float u_norm[FL_VTL_UNISON_MAX];
    fl_vtl_render_cfg_t rcfg;
    fl_vtl_render_state_t rst;

    if (v == NULL || sh == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    usr_seq = FL_ATOMIC_LOAD(&shx->user_wt_seq, FL_MO_ACQUIRE);
    if ((usr_seq & 1u) == 0u) {
        usr_slot = FL_ATOMIC_LOAD(&shx->active_usr_slot, FL_MO_ACQUIRE);
    } else {
        usr_slot = vx->last_usr_slot;
        usr_seq = vx->last_usr_seq;
    }

    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    f0 = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));
    dt0 = fl_vtl_clampf(f0 / fs, 1e-5f, 0.42f);
    max_h = (uint32_t)(0.45f / dt0);
    if (max_h > FL_VTL_FFT_M - 1u) { max_h = FL_VTL_FFT_M - 1u; }
    if (max_h < 2u) { max_h = 2u; }

    frame01  = fl_vtl_clampf(ctx->macro[0], 0.0f, 1.0f);
    spct_m   = (uint32_t)(fl_vtl_clampf(ctx->macro[1], 0.0f, 0.999f) * (float)FL_VTL_SPCT_N);
    spct_amt = fl_vtl_clampf(ctx->macro[2], 0.0f, 1.0f);
    warp_m   = (uint32_t)(fl_vtl_clampf(ctx->macro[3], 0.0f, 0.999f) * (float)FL_VTL_WARP_N);
    warp_amt = fl_vtl_clampf(ctx->macro[4], 0.0f, 1.0f);
    uni01    = fl_vtl_clampf(ctx->macro[5], 0.0f, 1.0f);
    cut01    = fl_vtl_clampf(ctx->macro[6] + ctx->mod_cutoff, 0.0f, 1.0f);
    res01    = fl_vtl_clampf(ctx->macro[7], 0.0f, 0.92f);

    if (!v->spec_valid ||
        flm_fabsf(frame01 - v->last_frame) > 0.008f ||
        spct_m != v->last_spct_m ||
        flm_fabsf(spct_amt - v->last_spct_amt) > 0.01f ||
        max_h != v->last_max_h ||
        usr_seq != vx->last_usr_seq ||
        usr_slot != vx->last_usr_slot) {
        float in_re[FL_VTL_HARM + 1u], in_im[FL_VTL_HARM + 1u];
        float sp_re[FL_VTL_FFT_M], sp_im[FL_VTL_FFT_M];
        uint8_t next_idx = v->spec_valid ? (uint8_t)(v->wt_cur_idx ^ 1u) : 0u;
        fl_vtl_eval_bank_q14(sh->bank_q14, FL_VTL_BANK_FRAMES, frame01, 1, in_re, in_im);
        fl_vitalis_spectral_morph(spct_m, spct_amt, max_h, in_re, in_im, sp_re, sp_im);
        fl_vitalis_ifft256(sp_re, sp_im, v->wt[next_idx]);
        if (usr_slot < FL_VTL_USR_SLOTS && shx->ext_bank.usr_valid[usr_slot]) {
            uint32_t s0 = FL_ATOMIC_LOAD(&shx->user_wt_seq, FL_MO_ACQUIRE);
            if ((s0 & 1u) == 0u) {
                float usr256[FL_VTL_WT_N];
                fl_vitalis_ext_downsample_256(shx->ext_bank.usr_wt[usr_slot], usr256);
                if (s0 == FL_ATOMIC_LOAD(&shx->user_wt_seq, FL_MO_ACQUIRE)) {
                    /* Blend user wavetable via frame01 (at least 0.65 mix so user WT is unmistakable). */
                    float mix = 0.65f + 0.35f * frame01;
                    fl_vitalis_ext_morph_wt(v->wt[next_idx], usr256, FL_VTL_WT_N, mix);
                }
            }
        }
        if (v->spec_valid) {
            crossfade = 1u;
        } else {
            memcpy(v->wt[1], v->wt[0], sizeof(v->wt[0]));
        }
        v->wt_cur_idx = next_idx;
        v->spec_valid = 1u;
        v->last_frame = frame01;
        v->last_spct_m = spct_m;
        v->last_spct_amt = spct_amt;
        v->last_max_h = max_h;
        vx->last_usr_seq = usr_seq;
        vx->last_usr_slot = usr_slot;
    }

    uni_n = 1u + (uint32_t)(uni01 * 4.0f);
    if (uni_n > 5u) { uni_n = 5u; }
    for (u = 0u; u < uni_n; ++u) {
        float un = (uni_n > 1u) ? (2.0f * (float)u / (float)(uni_n - 1u) - 1.0f) : 0.0f;
        float det_cents = un * (24.0f * uni01);
        u_norm[u] = un;
        dt_u[u] = fl_vtl_clampf(dt0 * flm_exp2f(det_cents * (1.0f / 1200.0f)), 1e-5f, 0.44f);
    }

    memset(&rcfg, 0, sizeof(rcfg));
    rcfg.wt_cur = v->wt[v->wt_cur_idx];
    rcfg.wt_prev = v->wt[v->wt_cur_idx ^ 1u];
    rcfg.dt_u = dt_u;
    rcfg.u_norm = u_norm;
    rcfg.uni_n = uni_n;
    rcfg.uni_gain = 1.0f / flm_sqrtf((float)uni_n);
    rcfg.warp_m = warp_m;
    rcfg.sample_warp_m = (warp_m == FL_VTL_WARP_FM_OSC || warp_m == FL_VTL_WARP_RM_OSC) ? FL_VTL_WARP_NONE : warp_m;
    rcfg.warp_prev = v->last_warp_amt;
    rcfg.warp_tgt = warp_amt;
    rcfg.crossfade = crossfade;
    rcfg.use_osc_mod = (warp_m == FL_VTL_WARP_FM_OSC || warp_m == FL_VTL_WARP_RM_OSC);
    rcfg.dt_mod = fl_vtl_clampf(dt0 * 1.5f, 1e-5f, 0.42f);
    rcfg.stereo_un = (uni_n > 1u);
    fl_vtl_calc_svf_coef(&rcfg.svf, cut01 * 127.0f, res01, 0u, fs);
    v->last_warp_amt = warp_amt;

    rst.uni_ph = v->uni_ph;
    rst.mod_ph = &v->mod_ph;
    rst.osc2_ph = &v->osc2_ph;
    rst.svf_s1 = &v->svf_s1;
    rst.svf_s2 = &v->svf_s2;
    rst.dc_x = &v->dc_x;
    rst.dc_y = &v->dc_y;
    rst.dc_lp = &v->dc_lp;
    rst.rms_sq = &v->rms_sq;
    rst.adaa_x1 = &v->adaa_x1;
    rst.adaa_F1 = &v->adaa_F1;
    rst.adaa_svf_x1 = &v->adaa_svf_x1;
    rst.adaa_svf_F1 = &v->adaa_svf_F1;
    rst.side_svf1 = &v->side_svf1;
    rst.side_svf2 = &v->side_svf2;
    rst.side_dc_x = &v->side_dc_x;
    rst.side_dc_y = &v->side_dc_y;
    rst.agc_g16 = &v->agc_g16;
    rst.hiir = &v->hiir;

    while (done < frames) {
        float mid[FL_VTL_CHUNK];
        float side[FL_VTL_CHUNK];
        uint32_t chunk = frames - done;
        uint32_t i;
        if (chunk > FL_VTL_CHUNK) { chunk = FL_VTL_CHUNK; }
        fl_vtl_render_block_f32(&rcfg, &rst, mid, side, chunk);
        rcfg.crossfade = 0u;
        rcfg.warp_prev = rcfg.warp_tgt;
        for (i = 0u; i < chunk; ++i) {
            float l = fl_vtl_clampf(mid[i] + side[i], -1.0f, 1.0f);
            float r = fl_vtl_clampf(mid[i] - side[i], -1.0f, 1.0f);
            out_l[done + i] = isfinite(l) ? l : 0.0f;
            out_r[done + i] = isfinite(r) ? r : 0.0f;
        }
        done += chunk;
    }
}

const fl_engine_vtable_t fl_vtable_vitalis = {
    FL_ENGINE_ABI_VERSION,
    "fl.vitalis",
    "VITALIS",
    sizeof(fl_vitalis_shared_ext_t),
    sizeof(fl_vitalis_voice_ext_t),
    vitalis_shared_init,
    vitalis_v_init,
    vitalis_v_note_on,
    vitalis_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_vitalis_vtable(void)
{
    return &fl_vtable_vitalis;
}
