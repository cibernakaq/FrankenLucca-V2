/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 31: DRAWBAR-R — 9-drawbar tonewheel organ + stereo rotary speaker. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_deep_parity.h"

#include <math.h>
#include <string.h>

#define FL_DRB_TAU   6.28318530717958647692f
#define FL_DRB_BARS  9u
#define FL_DRB_DLEN  256u

typedef struct fl_drawbar_voice {
    float    phase[FL_DRB_BARS];
    float    rot_phase;
    float    click_env;
    float    perc_env;
    float    delay_l[FL_DRB_DLEN];
    float    delay_r[FL_DRB_DLEN];
    uint32_t dpos;
    uint32_t rng;
} fl_drawbar_voice_t;

static float drb_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float drb_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0xB3003131u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static float drb_read_delay(const float *buf, uint32_t wpos, float delay_samps)
{
    float rp = (float)wpos - delay_samps;
    uint32_t i0, i1;
    float f;
    while (rp < 0.0f) { rp += (float)FL_DRB_DLEN; }
    i0 = (uint32_t)rp & (FL_DRB_DLEN - 1u);
    i1 = (i0 + 1u) & (FL_DRB_DLEN - 1u);
    f = rp - floorf(rp);
    return buf[i0] * (1.0f - f) + buf[i1] * f;
}

static void drb_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_drawbar_voice_t *v = (fl_drawbar_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0xB3003131u;
}

static void drb_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_drawbar_voice_t *v = (fl_drawbar_voice_t *)state;
    (void)shared;
    (void)ctx;
    v->rng = (seed != 0u) ? seed : 0xB3003131u;
    v->click_env = 1.0f;
    v->perc_env = 1.0f;
}

static void drb_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_ratios[FL_DRB_BARS] = {
        0.5f, 1.5f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f
    };
    static const float k_regs[6][FL_DRB_BARS] = {
        { 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, /* 888000000 Jazz */
        { 1.0f, 1.0f, 1.0f, 1.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.2f }, /* Gospel */
        { 1.0f, 0.0f, 1.0f, 0.8f, 0.0f, 0.8f, 0.0f, 0.0f, 1.0f }, /* Rock/Full */
        { 0.5f, 0.0f, 1.0f, 0.6f, 0.4f, 0.2f, 0.0f, 0.0f, 0.0f }, /* Warm Ballad */
        { 0.8f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f }, /* Cathedral */
        { 0.0f, 0.0f, 1.0f, 1.0f, 0.6f, 0.8f, 0.0f, 0.5f, 0.7f }  /* Bright Combo */
    };
    fl_drawbar_voice_t *v = (fl_drawbar_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = drb_clamp01(ctx->macro[0], 0.0f);  /* registration preset */
    float m1 = drb_clamp01(ctx->macro[1], 0.60f); /* upper drawbar brightness */
    float m2 = drb_clamp01(ctx->macro[2], 0.35f); /* harmonic percussion */
    float m3 = drb_clamp01(ctx->macro[3], 0.25f); /* key click */
    float m4 = drb_clamp01(ctx->macro[4], 0.30f); /* tube overdrive */
    float m5 = drb_clamp01(ctx->macro[5], 0.40f); /* rotary speed (slow <-> fast) */
    float m6 = drb_clamp01(ctx->macro[6], 0.55f); /* rotary depth / doppler */
    float m7 = drb_clamp01(ctx->macro[7], 0.60f); /* stereo spread */

    uint32_t reg = (uint32_t)(m0 * 5.0f + 0.5f) % 6u;
    float dt[FL_DRB_BARS];
    float amp[FL_DRB_BARS];
    float norm = 0.0f;
    float max_f = 0.45f * (float)sr;
    float dt_rot = (0.7f + 6.1f * m5) / (float)sr;
    float click_coef = expf(-1.0f / (0.0045f * (float)sr));
    float perc_coef = expf(-1.0f / (0.095f * (float)sr));
    float drive = 1.0f + 2.4f * m4;
    const fl_b3_bars_cfg_t *b3 = (ctx->deep_parity != NULL && ctx->deep_parity->b3.custom_en != 0u)
        ? &ctx->deep_parity->b3 : NULL;
    float leslie_depth = m6;
    float cv_amt = 0.0f;
    uint32_t k, i;
    (void)shared;

    if (b3 != NULL) {
        if (b3->leslie_mic == 1u) { leslie_depth = m6 * 1.25f; }      /* CLOSE */
        else if (b3->leslie_mic == 3u) { leslie_depth = m6 * 0.55f; } /* FAR */
        if (b3->cv_mode >= 2u) {
            cv_amt = 0.002f * (float)(b3->cv_mode - 1u);
        }
    }

    for (k = 0u; k < FL_DRB_BARS; ++k) {
        float fk = fc * k_ratios[k];
        float tilt = (k >= 3u) ? (0.35f + 0.85f * m1) : 1.0f;
        float bar_lvl = (b3 != NULL) ? ((float)b3->bars[k] * (1.0f / 8.0f)) : k_regs[reg][k];
        dt[k] = fk / (float)sr;
        amp[k] = (fk < max_f) ? (bar_lvl * tilt) : 0.0f;
        norm += amp[k];
    }
    norm = (norm > 1e-4f) ? (1.0f / norm) : 1.0f;

    for (i = 0u; i < frames; ++i) {
        float s = 0.0f;
        float rs = sinf(FL_DRB_TAU * v->rot_phase);
        float rc = cosf(FL_DRB_TAU * v->rot_phase);
        float cv_mul = 1.0f + cv_amt * rs;
        float dl_samps = 42.0f + 26.0f * leslie_depth * rs;
        float dr_samps = 42.0f - 26.0f * leslie_depth * rs;
        float sl, sr_sig;

        for (k = 0u; k < FL_DRB_BARS; ++k) {
            if (amp[k] > 1e-4f) {
                s += amp[k] * sinf(FL_DRB_TAU * v->phase[k]);
            }
            v->phase[k] += dt[k] * cv_mul;
            if (v->phase[k] >= 1.0f) { v->phase[k] -= 1.0f; }
        }
        s *= norm;
        s += 0.35f * m2 * v->perc_env * sinf(FL_DRB_TAU * v->phase[4]);
        s += 0.28f * m3 * v->click_env * drb_noise(&v->rng);
        s = tanhf(s * drive * 1.15f);

        v->delay_l[v->dpos] = s;
        v->delay_r[v->dpos] = s;

        sl = drb_read_delay(v->delay_l, v->dpos, dl_samps) * (0.85f + 0.15f * leslie_depth * rc);
        sr_sig = drb_read_delay(v->delay_r, v->dpos, dr_samps) * (0.85f - 0.15f * leslie_depth * rc);
        sr_sig = sl * (1.0f - m7) + sr_sig * m7;

        out_l[i] = isfinite(sl) ? (sl * 0.72f) : 0.0f;
        out_r[i] = isfinite(sr_sig) ? (sr_sig * 0.72f) : 0.0f;

        v->dpos = (v->dpos + 1u) & (FL_DRB_DLEN - 1u);
        v->rot_phase += dt_rot;
        if (v->rot_phase >= 1.0f) { v->rot_phase -= 1.0f; }
        v->click_env *= click_coef;
        v->perc_env *= perc_coef;
    }
}

const fl_engine_vtable_t fl_vtable_drawbar = {
    FL_ENGINE_ABI_VERSION,
    "drawbar_r",
    "DRAWBAR-R",
    0u,
    sizeof(fl_drawbar_voice_t),
    NULL,
    drb_voice_init,
    drb_note_on,
    drb_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_drawbar_vtable(void)
{
    return &fl_vtable_drawbar;
}
