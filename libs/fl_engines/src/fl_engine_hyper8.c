/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 hyper8_kernel.h) */
/* #55 HYPER8 v2 vtable adapter: 8-op morphed FM/PM/PW/Sync/PD synth with dual filter. */

#include "fl_hyper8_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_H8_CHUNK 64u

static void h8_shared_init(void *shared, double sample_rate)
{
    fl_h8_shared_t *sh = (fl_h8_shared_t *)shared;
    (void)sample_rate;
    if (sh == NULL) {
        return;
    }
    memset(sh, 0, sizeof(*sh));
    fl_h8_build_ext_tables(sh->ext_wt);
    fl_h8_build_op_lvl_lut(sh->op_lvl_lut);
}

static void h8_v_init(void *state, const void *shared, double sample_rate)
{
    fl_h8_voice_t *v = (fl_h8_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    if (v == NULL) {
        return;
    }
    memset(v, 0, sizeof(*v));
    fl_h8_voice_state_init(&v->vs, 60u, 0u);
    v->rnd = 0x48595038u;
}

static void h8_v_note_on(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_h8_voice_t *v = (fl_h8_voice_t *)state;
    uint32_t k;
    uint32_t note = (ctx != NULL) ? (uint32_t)ctx->note : 60u;
    (void)shared;
    if (v == NULL) {
        return;
    }
    memset(v, 0, sizeof(*v));
    fl_h8_voice_state_init(&v->vs, note, seed);
    v->rnd = seed ? seed : 0x48595038u;
    for (k = 0u; k < FL_H8_NOP; ++k) {
        v->st[k] = 1u; /* Attack */
        v->env[k] = 0;
    }
}

static void h8_v_render(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx,
                        float *out_l, float *out_r, uint32_t frames)
{
    static const uint8_t k_morph_algs[FL_H8_MORPH_SLOTS] = { 0, 2, 4, 5, 7, 10, 12, 15 };
    static const uint8_t k_wave_bank[8] = {
        FL_H8W_SINE, FL_H8W_TX2, FL_H8W_TRI, FL_H8W_BELL17,
        FL_H8W_SAW, FL_H8W_CLARINET, FL_H8W_STR_ENSEM, FL_H8W_GLASS_PURE
    };
    static const float k_base_ratios[FL_H8_NOP] = {
        1.0f, 2.0f, 1.0f, 3.0f, 0.5f, 4.0f, 1.5f, 7.0f
    };
    static const uint8_t k_op_pan[FL_H8_NOP] = {
        56u, 72u, 44u, 84u, 64u, 36u, 92u, 64u
    };

    fl_h8_voice_t *v = (fl_h8_voice_t *)state;
    const fl_h8_shared_t *sh = (const fl_h8_shared_t *)shared;
    fl_h8_op_t ops[FL_H8_NOP];
    fl_h8_grp_env_t grp_env[FL_H8_GRP_ENV_N];
    fl_h8_lfo_t lfos[FL_H8_LFO_N];
    int8_t lfo3_step[FL_H8_LFO_STEPS];
    uint8_t mat[FL_H8_NOP][FL_H8_NOP];
    uint8_t direct_out[FL_H8_NOP];
    uint8_t n_src[FL_H8_NOP];
    uint8_t src[FL_H8_NOP][FL_H8_NOP];
    int16_t amt[FL_H8_NOP][FL_H8_NOP];
    int16_t outg[FL_H8_NOP];
    uint32_t ratio[FL_H8_NOP];
    uint8_t wave[FL_H8_NOP];
    uint8_t mode[FL_H8_NOP];
    uint8_t adsr[FL_H8_NOP][4];
    int16_t e_cache[4];
    fl_h8_render_cfg_t cfg;
    fl_h8_frame_in_t fin;
    fl_h8_voice_io_t vio;
    float fs, f0, m_morph, m_mod, m_ratio, m_wave, m_cut1, m_res1, m_drv2, m_fb;
    float m_pos, frac, modk, fbk, car_sum = 0.0f;
    uint32_t sl0, a0, a1, wsel, k, done = 0u;

    if (v == NULL || sh == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    f0 = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));

    m_morph = flm_clampf(ctx->macro[0], 0.0f, 1.0f);
    if (ctx->track_params != NULL && ctx->track_param_count > (uint32_t)FL_PARAM_FM_ALG_MORPH) {
        m_morph = flm_clampf(m_morph + ctx->track_params[FL_PARAM_FM_ALG_MORPH] * 0.85f, 0.0f, 1.0f);
    }
    m_mod   = flm_clampf(ctx->macro[1], 0.0f, 1.0f);
    m_ratio = flm_clampf(ctx->macro[2], 0.0f, 1.0f);
    m_wave  = flm_clampf(ctx->macro[3], 0.0f, 1.0f);
    m_cut1  = flm_clampf(ctx->macro[4] + ctx->mod_cutoff, 0.0f, 1.0f);
    m_res1  = flm_clampf(ctx->macro[5], 0.0f, 1.0f);
    m_drv2  = flm_clampf(ctx->macro[6], 0.0f, 1.0f);
    m_fb    = flm_clampf(ctx->macro[7], 0.0f, 1.0f);

    memset(grp_env, 0, sizeof(grp_env));
    memset(lfos, 0, sizeof(lfos));
    memset(lfo3_step, 0, sizeof(lfo3_step));
    memset(mat, 0, sizeof(mat));
    memset(direct_out, 0, sizeof(direct_out));

    wsel = (uint32_t)(m_wave * 7.99f);
    m_pos = m_morph * (float)(FL_H8_MORPH_SLOTS - 1u);
    sl0 = (uint32_t)m_pos;
    if (sl0 >= FL_H8_MORPH_SLOTS - 1u) { sl0 = FL_H8_MORPH_SLOTS - 2u; }
    frac = m_pos - (float)sl0;
    a0 = k_morph_algs[sl0];
    a1 = k_morph_algs[sl0 + 1u];
    modk = m_mod * 2.0f;
    fbk = (m_fb - 0.5f) * 126.0f;

    e_cache[0] = (int16_t)a0;
    e_cache[1] = (int16_t)(m_morph * 127.0f);
    e_cache[2] = (int16_t)(m_mod * 127.0f);
    e_cache[3] = (int16_t)(fbk);

    for (k = 0u; k < FL_H8_NOP; ++k) {
        float c0 = ((FL_H8_ALGS[a0][8] >> k) & 1u) ? 100.0f : 0.0f;
        float c1 = ((FL_H8_ALGS[a1][8] >> k) & 1u) ? 100.0f : 0.0f;
        float cf = (c0 + (c1 - c0) * frac) * (1.0f / 127.0f);
        uint32_t s;
        uint8_t alg_mask = (uint8_t)(FL_H8_ALGS[a0][k] | FL_H8_ALGS[a1][k]);
        float r = k_base_ratios[k] * (1.0f + (m_ratio - 0.5f) * (0.04f * (float)(k + 1u)));
        if (r < 0.25f) { r = 0.25f; }

        memset(&ops[k], 0, sizeof(ops[k]));
        wave[k] = (k == 0u) ? k_wave_bank[wsel] : k_wave_bank[(wsel + k) & 7u];
        ops[k].wave = wave[k];
        mode[k] = (k == 3u) ? FL_H8M_FM : FL_H8M_PM;
        ops[k].mode = mode[k];
        ops[k].level = (k == 0u) ? 120u : (uint8_t)(106u - k * 3u);
        ops[k].fb_amt = (uint8_t)((k == 7u || k == 1u) ? (m_fb * 96.0f) : 0.0f);
        ops[k].pan = k_op_pan[k];
        ops[k].vel_sens = 40u;
        adsr[k][0] = 6u;
        adsr[k][1] = 48u;
        adsr[k][2] = 104u;
        adsr[k][3] = 52u;
        ops[k].adsr[0] = adsr[k][0];
        ops[k].adsr[1] = adsr[k][1];
        ops[k].adsr[2] = adsr[k][2];
        ops[k].adsr[3] = adsr[k][3];
        ratio[k] = (uint32_t)(r * 65536.0f);

        outg[k] = (int16_t)(flm_clampf(cf, 0.0f, 1.0f) * 32512.0f);
        car_sum += cf;

        n_src[k] = 0u;
        for (s = 0u; s < FL_H8_NOP; ++s) {
            float w0, w1, w;
            if (!((alg_mask >> s) & 1u)) { continue; }
            w0 = ((FL_H8_ALGS[a0][k] >> s) & 1u) ? (s == k ? 46.0f : 96.0f) : 0.0f;
            w1 = ((FL_H8_ALGS[a1][k] >> s) & 1u) ? (s == k ? 46.0f : 96.0f) : 0.0f;
            w = w0 + (w1 - w0) * frac;
            if (s == k) {
                if (w > 0.0f) {
                    src[k][n_src[k]] = (uint8_t)s;
                    amt[k][n_src[k]++] = (int16_t)flm_clampf(w + fbk, 0.0f, 140.0f);
                }
            } else {
                w *= modk;
                if (w > 0.5f) {
                    src[k][n_src[k]] = (uint8_t)s;
                    amt[k][n_src[k]++] = (int16_t)flm_clampf(w * 2.5f, 0.0f, 800.0f);
                }
            }
        }
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.op = ops;
    cfg.grp_env = grp_env;
    cfg.lfo = lfos;
    cfg.lfo3_step = lfo3_step;
    cfg.morph_algs = k_morph_algs;
    cfg.mat = mat;
    cfg.direct_out = direct_out;
    cfg.n_src = n_src;
    cfg.src = src;
    cfg.amt = amt;
    cfg.outg = outg;
    cfg.ratio = ratio;
    cfg.wave = wave;
    cfg.mode = mode;
    cfg.adsr = adsr;
    cfg.e_cache = e_cache;
    cfg.pw_bias = 64;
    cfg.gain_f = (car_sum > 0.5f) ? (0.85f / flm_sqrtf(car_sum)) : 0.85f;
    cfg.kfb_norm = m_fb * 0.45f;
    cfg.v2_flags = 1u;
    cfg.flt_mode = FL_H8F_LP12;
    cfg.flt_cut = (uint8_t)(flm_clampf(0.18f + m_cut1 * 0.82f, 0.0f, 1.0f) * 127.0f);
    cfg.flt_res = (uint8_t)(m_res1 * 112.0f);
    cfg.flt_env = 24u;
    cfg.flt2_mode = (m_drv2 > 0.15f) ? FL_H8_FLT2_LP24 : FL_H8_FLT2_BYPASS;
    cfg.flt2_cut = (uint8_t)(flm_clampf(0.35f + m_cut1 * 0.65f, 0.0f, 1.0f) * 127.0f);
    cfg.flt2_res = (uint8_t)(m_res1 * 88.0f);
    cfg.flt2_drive = (uint8_t)(m_drv2 * 127.0f);
    cfg.flt2_env = 16u;
    cfg.flt_route = FL_H8_FLT_SERIES;
    cfg.flt_mix = (uint8_t)(m_drv2 * 127.0f);
    cfg.op_lvl_lut = sh->op_lvl_lut;
    cfg.ext_wt = sh->ext_wt;
    cfg.env_lin_fn = fl_h8_env_lin_rate;
    cfg.env_exp_fn = fl_h8_env_exp_rate;

    memset(&fin, 0, sizeof(fin));
    fin.fs = fs;
    fin.block_ctl = FL_H8_CHUNK;
    fin.base_inc = (uint32_t)((f0 / fs) * 4294967296.0f);
    fin.vel01 = flm_clampf(ctx->velocity, 0.0f, 1.0f);
    fin.note = (float)ctx->note;
    fin.gate = ctx->gate ? 1 : 0;
    fin.amp0 = 0.85f;
    fin.amp1 = 0.85f;
    fin.vfs_scale = 1.0f;

    vio.ph = v->ph;
    vio.env = v->env;
    vio.g = v->g;
    vio.env_tmr = v->env_tmr;
    vio.st = v->st;
    vio.rnd = &v->rnd;
    vio.vs = &v->vs;

    while (done < frames) {
        float pre_ws[FL_H8_NOP * FL_H8_CHUNK * 2u];
        float chunk_l[FL_H8_CHUNK];
        float chunk_r[FL_H8_CHUNK];
        uint32_t chunk = frames - done;
        uint32_t i;
        if (chunk > FL_H8_CHUNK) {
            chunk = FL_H8_CHUNK;
        }
        memset(chunk_l, 0, chunk * sizeof(float));
        memset(chunk_r, 0, chunk * sizeof(float));
        fin.block_ctl = chunk;
        fl_hyper8_render_f32(&cfg, &fin, &vio, pre_ws, chunk * 2u, chunk_l, chunk_r, chunk);
        for (i = 0u; i < chunk; ++i) {
            float l = flm_clampf(chunk_l[i], -1.0f, 1.0f);
            float r = flm_clampf(chunk_r[i], -1.0f, 1.0f);
            out_l[done + i] = isfinite(l) ? l : 0.0f;
            out_r[done + i] = isfinite(r) ? r : 0.0f;
        }
        done += chunk;
    }
}

const fl_engine_vtable_t fl_vtable_hyper8 = {
    FL_ENGINE_ABI_VERSION,
    "fl.hyper8",
    "HYPER8",
    sizeof(fl_h8_shared_t),
    sizeof(fl_h8_voice_t),
    h8_shared_init,
    h8_v_init,
    h8_v_note_on,
    h8_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_hyper8_vtable(void)
{
    return &fl_vtable_hyper8;
}
