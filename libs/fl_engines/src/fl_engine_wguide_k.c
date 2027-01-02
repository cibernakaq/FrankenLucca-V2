/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 39: WGUIDE-K — Extended Karplus-Strong dual-string waveguide. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_WGK_LEN 2048u

typedef struct fl_wguide_k_voice {
    float    dl_a[FL_WGK_LEN];
    float    dl_b[FL_WGK_LEN];
    uint32_t wpos;
    float    lp_a, lp_b;
    float    ap_x1, ap_y1;
    uint32_t rng;
} fl_wguide_k_voice_t;

static float wgk_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float wgk_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0xCAFE3939u; }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x & 0xFFFFu) / 32767.5f - 1.0f;
}

static float wgk_read_hermite(const float *buf, uint32_t wpos, float delay)
{
    float rp = (float)wpos - delay;
    uint32_t i1, i0, i2, i3;
    float f, y0, y1, y2, y3, c0, c1, c2, c3;
    while (rp < 0.0f) { rp += (float)FL_WGK_LEN; }
    i1 = (uint32_t)rp;
    f = rp - (float)i1;
    i1 &= (FL_WGK_LEN - 1u);
    i0 = (i1 + FL_WGK_LEN - 1u) & (FL_WGK_LEN - 1u);
    i2 = (i1 + 1u) & (FL_WGK_LEN - 1u);
    i3 = (i1 + 2u) & (FL_WGK_LEN - 1u);

    y0 = buf[i0]; y1 = buf[i1]; y2 = buf[i2]; y3 = buf[i3];
    c0 = y1;
    c1 = 0.5f * (y2 - y0);
    c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + c0;
}

static void wgk_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_wguide_k_voice_t *v = (fl_wguide_k_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0xCAFE3939u;
}

static void wgk_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_wguide_k_voice_t *v = (fl_wguide_k_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * wgk_clamp01(ctx->velocity, 0.85f);
    float pick = 0.12f + 0.38f * wgk_clamp01(ctx->macro[0], 0.30f);
    uint32_t len = (uint32_t)(sr / (double)fc);
    uint32_t pick_lag;
    uint32_t i;
    (void)shared;

    if (len < 16u) { len = 16u; }
    if (len > FL_WGK_LEN - 8u) { len = FL_WGK_LEN - 8u; }
    pick_lag = (uint32_t)((float)len * pick);
    if (pick_lag < 1u) { pick_lag = 1u; }

    v->rng = (seed != 0u) ? seed : 0xCAFE3939u;
    memset(v->dl_a, 0, sizeof(v->dl_a));
    memset(v->dl_b, 0, sizeof(v->dl_b));
    v->lp_a = 0.0f;
    v->lp_b = 0.0f;
    v->ap_x1 = 0.0f;
    v->ap_y1 = 0.0f;
    v->wpos = len;

    for (i = 0u; i < len; ++i) {
        float exc = wgk_noise(&v->rng) * vel * 0.72f;
        float delayed = (i >= pick_lag) ? v->dl_a[i - pick_lag] : 0.0f;
        float val = exc - 0.65f * delayed;
        v->dl_a[i] = val;
        v->dl_b[i] = val * 0.92f;
    }
}

static void wgk_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_wguide_k_voice_t *v = (fl_wguide_k_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m1 = wgk_clamp01(ctx->macro[1], 0.65f); /* feedback sustain */
    float m2 = wgk_clamp01(ctx->macro[2], 0.45f); /* loop brightness damping */
    float m3 = wgk_clamp01(ctx->macro[3], 0.25f); /* dispersion stiffness */
    float m4 = wgk_clamp01(ctx->macro[4], 0.35f); /* sympathetic second string mix */
    float m5 = wgk_clamp01(ctx->macro[5], 0.30f); /* sympathetic detune */
    float m6 = wgk_clamp01(ctx->macro[6], 0.35f); /* soft bow sustain excitation */
    float m7 = wgk_clamp01(ctx->macro[7], 0.50f); /* stereo string spread */

    float delay_a = (float)sr / fc;
    float delay_b = (float)sr / (fc * (1.0f + 0.008f * m5));
    /* Strict passive feedback gain <= 0.996 */
    float fb = 0.94f + 0.056f * m1;
    float damp = 0.15f + 0.72f * m2;
    float ap_c = 0.15f * m3;
    uint32_t i;
    (void)shared;

    if (delay_a < 8.0f) { delay_a = 8.0f; }
    if (delay_a > (float)(FL_WGK_LEN - 8u)) { delay_a = (float)(FL_WGK_LEN - 8u); }
    if (delay_b < 8.0f) { delay_b = 8.0f; }
    if (delay_b > (float)(FL_WGK_LEN - 8u)) { delay_b = (float)(FL_WGK_LEN - 8u); }

    for (i = 0u; i < frames; ++i) {
        float ra = wgk_read_hermite(v->dl_a, v->wpos, delay_a);
        float rb = wgk_read_hermite(v->dl_b, v->wpos, delay_b);
        float bow = ctx->gate ? (wgk_noise(&v->rng) * 0.018f * m6) : 0.0f;
        float ap_out;
        float fa, fb_sig;
        float sl, sr_sig;

        v->lp_a = v->lp_a * (1.0f - damp) + ra * damp;
        v->lp_b = v->lp_b * (1.0f - damp) + rb * damp;
        ap_out = ap_c * v->lp_a + v->ap_x1 - ap_c * v->ap_y1;
        v->ap_x1 = v->lp_a;
        v->ap_y1 = isfinite(ap_out) ? ap_out : 0.0f;

        fa = tanhf((v->ap_y1 * fb + bow) * 1.05f);
        fb_sig = tanhf((v->lp_b * fb + bow) * 1.05f);
        v->dl_a[v->wpos] = fa;
        v->dl_b[v->wpos] = fb_sig;
        v->wpos = (v->wpos + 1u) & (FL_WGK_LEN - 1u);

        sl = (ra + 0.55f * m4 * rb * (1.0f - m7)) * 0.72f;
        sr_sig = (ra * (1.0f - 0.55f * m7) + (0.55f * m7 + 0.45f * m4) * rb) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_wguide_k = {
    FL_ENGINE_ABI_VERSION,
    "wguide_k",
    "WGUIDE-K",
    0u,
    sizeof(fl_wguide_k_voice_t),
    NULL,
    wgk_voice_init,
    wgk_note_on,
    wgk_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_wguide_k_vtable(void)
{
    return &fl_vtable_wguide_k;
}
