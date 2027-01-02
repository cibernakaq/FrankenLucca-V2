/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 76: STRING-BBD — Clean-room divide-down polyphonic string machine
 * inspired by Solina / VP-330 architecture: 16'/8'/4'/2' phase-locked octave
 * dividers, resonant formant tone shaper, vocal choir blend & 3-phase 120-deg
 * BBD stereo Ensemble chorus. Cited in docs/ACADEMIC_REFERENCES.md (Section 82). */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define STB_TAU   6.28318530717958647692f
#define STB_DLY_N 1024u
#define STB_MASK  (STB_DLY_N - 1u)

typedef struct fl_string_bbd_voice {
    float    ph_top;
    float    lfo_ph;
    float    dly_l[STB_DLY_N];
    float    dly_r[STB_DLY_N];
    uint32_t wpos;
    float    lp_s[2];
    float    choir_s[2];
    float    dc_x[2];
    float    dc_y[2];
} fl_string_bbd_voice_t;

static float stb_c01(float v, float fb)
{
    if (!isfinite(v)) return fb;
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static float stb_read_lin(const float *buf, uint32_t wpos, float delay_smp)
{
    float rp = (float)wpos - delay_smp;
    int32_t idx;
    float frac;
    while (rp < 0.0f) rp += (float)STB_DLY_N;
    idx = (int32_t)floorf(rp);
    frac = rp - (float)idx;
    return buf[(uint32_t)idx & STB_MASK] * (1.0f - frac) +
           buf[(uint32_t)(idx + 1) & STB_MASK] * frac;
}

static void stb_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_string_bbd_voice_t));
}

static void stb_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_string_bbd_voice_t *v = (fl_string_bbd_voice_t *)state;
    (void)shared; (void)ctx;
    memset(v, 0, sizeof(*v));
    v->lfo_ph = (float)(seed & 0xFFu) / 256.0f;
}

static void stb_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_string_bbd_voice_t *v = (fl_string_bbd_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 25.0f) ? ctx->freq_hz : 220.0f;
    float reg16_8 = stb_c01(ctx->macro[0], 0.65f);
    float reg4_2 = stb_c01(ctx->macro[1], 0.35f);
    float choir = stb_c01(ctx->macro[2], 0.30f);
    float ensemble = stb_c01(ctx->macro[3], 0.72f);
    float ens_rate = 0.25f + stb_c01(ctx->macro[4], 0.40f) * 2.2f;
    float bright = stb_c01(ctx->macro[5], 0.55f);
    float warmth = stb_c01(ctx->macro[6], 0.40f);
    float width = stb_c01(ctx->macro[7], 0.75f);
    float lp_c = 1.0f - expf(-STB_TAU * (550.0f + 5800.0f * bright * bright) / fs);
    float dc_r = expf(-STB_TAU * 35.0f / fs);
    float base_dly = 0.0045f * fs;
    uint32_t i;
    (void)shared;

    if (base_dly > 420.0f) base_dly = 420.0f;

    for (i = 0u; i < frames; ++i) {
        /* Phase-locked divide-down sawtooth stack (16', 8', 4', 2') */
        float p16 = v->ph_top * 0.5f; p16 -= floorf(p16);
        float p8  = v->ph_top; p8 -= floorf(p8);
        float p4  = v->ph_top * 2.0f; p4 -= floorf(p4);
        float p2  = v->ph_top * 4.0f; p2 -= floorf(p2);
        float saw16 = (2.0f * p16 - 1.0f) * (1.0f - 0.5f * reg16_8);
        float saw8  = (2.0f * p8  - 1.0f) * (0.4f + 0.6f * reg16_8);
        float saw4  = (2.0f * p4  - 1.0f) * reg4_2;
        float saw2  = (2.0f * p2  - 1.0f) * reg4_2 * 0.45f;
        float raw = (saw16 + saw8 + saw4 + saw2) * 0.42f;
        float l1, l2, l3, wet_l, wet_r, ch_l, ch_r, yl, yr;

        /* Choir formant resonance accent */
        v->choir_s[0] += (raw - v->choir_s[0]) * (0.08f + 0.14f * bright);
        v->choir_s[1] += (v->choir_s[0] - v->choir_s[1]) * 0.05f;
        raw = raw * (1.0f - 0.4f * choir) + (v->choir_s[0] - v->choir_s[1]) * 2.4f * choir;

        v->lp_s[0] += (raw - v->lp_s[0]) * lp_c;
        v->lp_s[1] += (v->lp_s[0] - v->lp_s[1]) * lp_c;
        raw = v->lp_s[1];

        /* 3-phase 120-deg BBD Ensemble Chorus */
        l1 = sinf(STB_TAU * v->lfo_ph);
        l2 = sinf(STB_TAU * v->lfo_ph + 2.0943951f);
        l3 = sinf(STB_TAU * v->lfo_ph + 4.1887902f);
        v->dly_l[v->wpos] = raw;
        v->dly_r[v->wpos] = raw;
        wet_l = (stb_read_lin(v->dly_l, v->wpos, base_dly + (68.0f * ensemble) * (0.65f * l1 + 0.35f * l3))
               + stb_read_lin(v->dly_l, v->wpos, base_dly * 1.35f + (42.0f * ensemble) * l2)) * 0.5f;
        wet_r = (stb_read_lin(v->dly_r, v->wpos, base_dly + (68.0f * ensemble) * (0.65f * l2 + 0.35f * l1))
               + stb_read_lin(v->dly_r, v->wpos, base_dly * 1.35f + (42.0f * ensemble) * l3)) * 0.5f;

        ch_l = raw * (1.0f - 0.65f * ensemble) + wet_l * (0.65f * ensemble);
        ch_r = raw * (1.0f - 0.65f * ensemble) + wet_r * (0.65f * ensemble);
        yl = tanhf((ch_l + (ch_l - ch_r) * 0.35f * width) * (1.0f + 0.9f * warmth));
        yr = tanhf((ch_r - (ch_l - ch_r) * 0.35f * width) * (1.0f + 0.9f * warmth));

        v->dc_y[0] = yl - v->dc_x[0] + dc_r * v->dc_y[0]; v->dc_x[0] = yl;
        v->dc_y[1] = yr - v->dc_x[1] + dc_r * v->dc_y[1]; v->dc_x[1] = yr;
        out_l[i] = v->dc_y[0] * 0.85f;
        out_r[i] = v->dc_y[1] * 0.85f;

        v->wpos = (v->wpos + 1u) & STB_MASK;
        v->ph_top += f0 / fs;
        if (v->ph_top >= 2.0f) v->ph_top -= 2.0f;
        v->lfo_ph += ens_rate / fs;
        if (v->lfo_ph >= 1.0f) v->lfo_ph -= 1.0f;
    }
}

const fl_engine_vtable_t fl_vtable_string_bbd = {
    FL_ENGINE_ABI_VERSION, "string_bbd", "STRING-BBD",
    0u, sizeof(fl_string_bbd_voice_t),
    NULL, stb_voice_init, stb_note_on, stb_render,
    NULL
};
