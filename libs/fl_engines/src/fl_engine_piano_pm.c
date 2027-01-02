/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 piano_pm_kernel.h) */
/* #89 PIANO-PM: 3-string unison stiff-string waveguide, Chaigne hammer & 4-band soundboard. */

#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_PPM_STRINGS 3u
#define FL_PPM_DL_LEN  2048u
#define FL_PPM_DL_MASK (FL_PPM_DL_LEN - 1u)

typedef struct fl_ppm_voice {
    uint16_t wp[FL_PPM_STRINGS];
    float    ap_x[FL_PPM_STRINGS];
    float    ap_y[FL_PPM_STRINGS];
    float    lp_y[FL_PPM_STRINGS];
    float    sb_y1[4];
    float    sb_y2[4];
    float    sb_c1[4];
    float    sb_c2[4];
    float    sb_g[4];
    float    h_phase;
    float    h_inc;
    float    h_amp;
    float    h_pow;
    float    symp_y;
    float    symp_lp;
    float    damper_env;
    float    dc_x;
    float    dc_y;
    float    f0;
    float    vel_g;
    uint8_t  prev_gate;
    uint8_t  note;
    uint8_t  active;
    uint8_t  rsv;
} fl_ppm_voice_t;

typedef struct fl_ppm_state {
    fl_ppm_voice_t vs;
    float          dl[FL_PPM_STRINGS][FL_PPM_DL_LEN];
} fl_ppm_state_t;

static void fl_ppm_init_soundboard(fl_ppm_voice_t *vs, uint32_t model, float fs)
{
    static const float SB_FREQ[6][4] = {
        { 108.0f, 232.0f, 488.0f, 1140.0f },
        { 138.0f, 286.0f, 590.0f, 1320.0f },
        {  96.0f, 204.0f, 412.0f,  860.0f },
        { 165.0f, 430.0f, 980.0f, 2240.0f },
        { 148.0f, 360.0f, 820.0f, 1980.0f },
        { 195.0f, 490.0f, 1080.0f, 2400.0f }
    };
    static const float SB_R[6][4] = {
        { 0.994f, 0.992f, 0.988f, 0.982f },
        { 0.992f, 0.990f, 0.985f, 0.978f },
        { 0.995f, 0.992f, 0.986f, 0.976f },
        { 0.996f, 0.994f, 0.991f, 0.988f },
        { 0.990f, 0.987f, 0.982f, 0.975f },
        { 0.996f, 0.994f, 0.990f, 0.984f }
    };
    static const float SB_G[6][4] = {
        { 0.042f, 0.036f, 0.028f, 0.022f },
        { 0.038f, 0.040f, 0.030f, 0.020f },
        { 0.046f, 0.032f, 0.020f, 0.012f },
        { 0.036f, 0.042f, 0.038f, 0.032f },
        { 0.034f, 0.038f, 0.036f, 0.034f },
        { 0.040f, 0.034f, 0.026f, 0.018f }
    };
    uint32_t m = model < 6u ? model : 0u;
    float inv_fs = 1.0f / fs;
    uint32_t b;
    for (b = 0u; b < 4u; ++b) {
        float w = SB_FREQ[m][b] * inv_fs;
        float r = SB_R[m][b];
        vs->sb_c1[b] = 2.0f * r * flm_cosf(w * FLM_TAU);
        vs->sb_c2[b] = -(r * r);
        vs->sb_g[b]  = SB_G[m][b];
        vs->sb_y1[b] = 0.0f;
        vs->sb_y2[b] = 0.0f;
    }
}

static float fl_ppm_lagrange_read(const float *buf, uint16_t wp, float delay)
{
    int32_t d_int = (int32_t)delay;
    float frac = delay - (float)d_int;
    float y0, y1, y2, y3, fm1, fm2, fm3;
    if (d_int < 2) { d_int = 2; frac = 0.0f; }
    if (d_int > (int32_t)(FL_PPM_DL_LEN - 4u)) { d_int = (int32_t)(FL_PPM_DL_LEN - 4u); frac = 0.0f; }
    y0 = buf[(wp + FL_PPM_DL_LEN - (uint32_t)(d_int - 1)) & FL_PPM_DL_MASK];
    y1 = buf[(wp + FL_PPM_DL_LEN - (uint32_t)d_int) & FL_PPM_DL_MASK];
    y2 = buf[(wp + FL_PPM_DL_LEN - (uint32_t)(d_int + 1)) & FL_PPM_DL_MASK];
    y3 = buf[(wp + FL_PPM_DL_LEN - (uint32_t)(d_int + 2)) & FL_PPM_DL_MASK];
    fm1 = frac + 1.0f;
    fm2 = frac - 1.0f;
    fm3 = frac - 2.0f;
    return (-frac * fm2 * fm3 * (1.0f / 6.0f)) * y0 +
           (fm1 * fm2 * fm3 * 0.5f) * y1 +
           (-fm1 * frac * fm3 * 0.5f) * y2 +
           (fm1 * frac * fm2 * (1.0f / 6.0f)) * y3;
}

static void fl_ppm_fill_params(const fl_engine_render_ctx_t *ctx, int16_t p[8])
{
    uint32_t model = (uint32_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * 6.0f);
    p[0] = (int16_t)flm_clampi((int32_t)model, 0, 5);
    p[1] = (int16_t)(flm_clampf(ctx->macro[1], 0.0f, 1.0f) * 127.0f);
    p[2] = (int16_t)(flm_clampf(ctx->macro[2], 0.0f, 1.0f) * 127.0f);
    p[3] = (int16_t)(flm_clampf(ctx->macro[3], 0.0f, 1.0f) * 127.0f);
    p[4] = (int16_t)(flm_clampf(ctx->macro[4], 0.0f, 1.0f) * 127.0f);
    p[5] = (int16_t)(flm_clampf(ctx->macro[5], 0.0f, 1.0f) * 127.0f);
    p[6] = (int16_t)(flm_clampf(ctx->macro[6], 0.0f, 1.0f) * 127.0f);
    p[7] = (int16_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 127.0f);
}

static void fl_ppm_note_on_impl(fl_ppm_state_t *st, const int16_t p[8], float fs, uint8_t note, uint8_t vel)
{
    fl_ppm_voice_t *vs = &st->vs;
    uint32_t model = (uint32_t)flm_clampi(p[0], 0, 5);
    float hammer01 = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    float vel01 = (float)(vel ? vel : 100u) * (1.0f / 127.0f);
    float f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    float dur_ms, p_scale;
    uint32_t s;

    for (s = 0u; s < FL_PPM_STRINGS; ++s) {
        memset(st->dl[s], 0, FL_PPM_DL_LEN * sizeof(float));
        vs->wp[s] = 0u;
        vs->ap_x[s] = 0.0f;
        vs->ap_y[s] = 0.0f;
        vs->lp_y[s] = 0.0f;
    }

    fl_ppm_init_soundboard(vs, model, fs);
    vs->f0 = f0;
    vs->note = note;
    vs->vel_g = 0.25f + 0.75f * vel01;

    dur_ms = 4.2f - 2.6f * hammer01 - 0.9f * vel01;
    if (model == 2u) { dur_ms += 1.6f; }
    else if (model == 4u) { dur_ms -= 1.2f; }
    p_scale = flm_powf(f0 / 130.81f, -0.65f);
    dur_ms = flm_clampf(dur_ms * p_scale, 0.28f, 5.5f);
    vs->h_phase = 0.0f;
    vs->h_inc = 1000.0f / (dur_ms * fs);
    vs->h_amp = (0.48f + 0.34f * vel01) * (model == 4u ? 1.15f : 1.0f);
    vs->h_pow = 2.4f - 1.3f * hammer01;
    vs->symp_y = 0.0f;
    vs->symp_lp = 0.0f;
    vs->damper_env = 0.0f;
    vs->dc_x = 0.0f;
    vs->dc_y = 0.0f;
    vs->prev_gate = 1u;
    vs->active = 1u;
}

static void ppm_v_init(void *state, const void *shared, double sample_rate)
{
    (void)shared;
    (void)sample_rate;
    if (state != NULL) {
        memset(state, 0, sizeof(fl_ppm_state_t));
    }
}

static void ppm_v_note_on(void *state, const void *shared,
                          const fl_engine_render_ctx_t *ctx, uint32_t age)
{
    fl_ppm_state_t *st = (fl_ppm_state_t *)state;
    int16_t p[8];
    float fs;
    uint8_t vel;
    (void)shared;
    (void)age;
    if (st == NULL || ctx == NULL) {
        return;
    }
    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    vel = (uint8_t)flm_clampi((int32_t)(ctx->velocity * 127.0f), 1, 127);
    fl_ppm_fill_params(ctx, p);
    fl_ppm_note_on_impl(st, p, fs, ctx->note, vel);
}

static void ppm_v_render(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx,
                         float *out_l, float *out_r, uint32_t frames)
{
    fl_ppm_state_t *st = (fl_ppm_state_t *)state;
    fl_ppm_voice_t *vs;
    int16_t p[8];
    float fs, f0, det, ap_a, ap_pd, base_lp, hi_comp, lp_g, lp_pd, base_dl, fb_hi, fb_g;
    float stiff01, uni01, body01, symp01, damp01, tone01;
    float dls[FL_PPM_STRINGS];
    float dcx, dcy, lid_lp, lid_c, gain_cur;
    uint32_t model, i, s;
    fl_f32x4_t vc1, vc2, vg, vy1, vy2;
    (void)shared;

    if (out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    if (st == NULL || ctx == NULL || !st->vs.active) {
        return;
    }

    vs = &st->vs;
    fl_ppm_fill_params(ctx, p);
    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    model = (uint32_t)flm_clampi(p[0], 0, 5);
    stiff01 = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    uni01   = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    body01  = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    symp01  = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    damp01  = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);
    tone01  = (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f);

    f0 = (ctx->freq_hz > 20.0f && ctx->freq_hz < 6000.0f) ? ctx->freq_hz : vs->f0;
    det = uni01 * (0.00045f + 0.0018f * (model == 3u ? 2.8f : 1.0f));
    ap_a = flm_clampf(-0.08f - stiff01 * 0.58f * (0.35f + 0.65f * flm_clampf(f0 / 1200.0f, 0.0f, 1.0f)), -0.78f, -0.02f);
    ap_pd = (1.0f - ap_a) / (1.0f + ap_a);
    if (vs->prev_gate && !ctx->gate && model <= 2u) {
        vs->damper_env = 0.055f * (0.4f + 0.6f * vs->vel_g);
    }
    vs->prev_gate = (uint8_t)(ctx->gate ? 1u : 0u);
    base_lp = flm_clampf(0.58f + (1.0f - damp01) * 0.30f - (model == 2u ? 0.08f : 0.0f), 0.32f, 0.92f);
    hi_comp = flm_clampf((f0 - 440.0f) / 3200.0f, 0.0f, 1.0f);
    lp_g = flm_clampf(base_lp + hi_comp * (0.94f - base_lp) * 0.85f, 0.32f, 0.95f);
    lp_pd = (1.0f - lp_g) / lp_g;
    base_dl = flm_clampf(fs / f0 - ap_pd - lp_pd, 4.0f, (float)(FL_PPM_DL_LEN - 8u));
    dls[0] = base_dl * (1.0f - det);
    dls[1] = base_dl;
    dls[2] = base_dl * (1.0f + det * 1.13f);
    fb_hi = flm_clampf((f0 - 520.0f) / 3000.0f, 0.0f, 1.0f) * 0.00045f;
    fb_g = flm_clampf(0.9995f - damp01 * 0.0017f + (f0 < 180.0f ? 0.0002f : 0.0f) + fb_hi, 0.9945f, 0.99985f);
    if (!ctx->gate) { fb_g *= 0.9965f; }

    gain_cur = vs->vel_g;
    vc1 = fl_vloadu4(vs->sb_c1);
    vc2 = fl_vloadu4(vs->sb_c2);
    vg  = fl_vloadu4(vs->sb_g);
    vy1 = fl_vloadu4(vs->sb_y1);
    vy2 = fl_vloadu4(vs->sb_y2);
    dcx = vs->dc_x;
    dcy = vs->dc_y;
    lid_lp = vs->symp_lp;
    lid_c = 0.14f + 0.72f * tone01;

    for (i = 0u; i < frames; ++i) {
        float exc = 0.0f;
        float str_l = 0.0f, str_r = 0.0f, str_sum = 0.0f;
        float sb_att, strike_tap, str_comb, sb, symp = 0.0f;
        float ml, mr, diff, yl, yr, dc_in, dc_o, corr, ol, or_v;
        fl_f32x4_t vexc, vnew, vout;

        if (vs->h_phase < 1.0f) {
            float s_h = flm_sin_turns(vs->h_phase * 0.5f);
            float h_env = flm_powf(flm_clampf(s_h, 0.0f, 1.0f), vs->h_pow);
            float h_bi = h_env * (1.0f - 2.0f * vs->h_phase);
            exc = vs->h_amp * 1.35f * h_bi;
            if (model == 4u && vs->h_phase < 0.28f) {
                exc += 0.35f * vs->h_amp * flm_sin_turns(vs->h_phase * 3.5f);
            }
            vs->h_phase += vs->h_inc;
        }
        if (vs->damper_env > 1e-4f) {
            exc += vs->damper_env * flm_sin_turns(vs->damper_env * 6.0f);
            vs->damper_env *= 0.968f;
        }

        for (s = 0u; s < FL_PPM_STRINGS; ++s) {
            float y = fl_ppm_lagrange_read(st->dl[s], vs->wp[s], dls[s]);
            float ap = ap_a * y + vs->ap_x[s] - ap_a * vs->ap_y[s];
            float w;
            vs->ap_x[s] = y;
            vs->ap_y[s] = ap;
            vs->lp_y[s] += lp_g * (ap - vs->lp_y[s]);
            w = flm_clampf(exc * (s == 1u ? 0.42f : 0.34f) + vs->lp_y[s] * fb_g, -2.5f, 2.5f);
            st->dl[s][vs->wp[s]] = w;
            vs->wp[s] = (uint16_t)((vs->wp[s] + 1u) & FL_PPM_DL_MASK);
            str_sum += y;
            if (s == 0u) { str_l += y * 0.85f; }
            else if (s == 1u) { str_l += y * 0.5f; str_r += y * 0.5f; }
            else { str_r += y * 0.85f; }
        }
        str_sum *= (1.0f / 3.0f);

        sb_att = (vs->h_phase < 1.0f) ? 0.30f : 1.0f;
        strike_tap = fl_ppm_lagrange_read(st->dl[1], vs->wp[1], dls[1] * (1.0f / 7.0f));
        str_comb = (str_sum - 0.22f * strike_tap) * sb_att;
        vexc = fl_vsplat4(str_comb);
        vnew = fl_vfma4(vc1, vy1, fl_vfma4(vc2, vy2, vexc));
        vout = fl_vmul4(vnew, vg);
        vy2 = vy1;
        vy1 = vnew;
        sb = fl_vhsum4(vout) * (0.45f + 1.15f * body01);

        if (symp01 > 0.01f) {
            vs->symp_y = vs->symp_y * 0.9965f + (str_sum + sb * 0.4f) * 0.018f * symp01;
            symp = vs->symp_y;
        }

        ml = (str_l * 0.90f + sb * 0.80f + symp) * 2.05f;
        mr = (str_r * 0.90f + sb * 0.80f + symp * 0.85f) * 2.05f;
        lid_lp += lid_c * (0.5f * (ml + mr) - lid_lp);
        diff = 0.5f * (ml - mr);
        yl = flm_tanhf((lid_lp + diff) * 0.88f) * 1.05f;
        yr = flm_tanhf((lid_lp - diff) * 0.88f) * 1.05f;
        dc_in = 0.5f * (yl + yr);
        dc_o = dc_in - dcx + 0.996f * dcy;
        dcx = dc_in;
        dcy = dc_o;
        corr = dc_o - dc_in;
        ol = flm_clampf((yl + corr) * gain_cur, -1.0f, 1.0f);
        or_v = flm_clampf((yr + corr) * gain_cur, -1.0f, 1.0f);
        out_l[i] = isfinite(ol) ? ol : 0.0f;
        out_r[i] = isfinite(or_v) ? or_v : 0.0f;
    }

    fl_vstoreu4(vs->sb_y1, vy1);
    fl_vstoreu4(vs->sb_y2, vy2);
    vs->symp_lp = flm_flush(lid_lp);
    vs->dc_x = flm_flush(dcx);
    vs->dc_y = flm_flush(dcy);
}

const fl_engine_vtable_t fl_vtable_piano_pm = {
    FL_ENGINE_ABI_VERSION,
    "fl.piano_pm",
    "PIANO-PM",
    0u,
    sizeof(fl_ppm_state_t),
    NULL,
    ppm_v_init,
    ppm_v_note_on,
    ppm_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_piano_pm_vtable(void)
{
    return &fl_vtable_piano_pm;
}
