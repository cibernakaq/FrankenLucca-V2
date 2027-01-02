/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 69: WSEQ 2.0 — Clean-room 5-lane polymetric Wave Sequencer
 * (Wave, Timing, Pitch+Scale, Shape, Prob/Gate) with 4 user banks (USR1..USR4),
 * independent lane lengths (1..16), FWD/REV/PING/RND traversal, 32 procedural
 * bandlimited waveforms, equal-power cosine/sine crossfade & deterministic DICE. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_deep_parity.h"

#include <math.h>
#include <string.h>

#define FL_WSEQ_TAU      6.28318530717958647692f
#define FL_WSEQ_PI_2     1.57079632679489661923f
#define FL_WSEQ_MAX_STEP 16u

enum {
    WSEQ_DIR_FWD  = 0,
    WSEQ_DIR_REV  = 1,
    WSEQ_DIR_PING = 2,
    WSEQ_DIR_RND  = 3
};

typedef struct fl_wseq_lane_state {
    uint8_t step;
    int8_t  dir_sign;
} fl_wseq_lane_state_t;

typedef struct fl_wseq_voice {
    float                ph_a;
    float                ph_b;
    float                step_pos;
    float                shape_env;
    float                dc_x;
    float                dc_y;
    uint32_t             rng;
    uint8_t              cur_wave_a;
    uint8_t              cur_wave_b;
    int8_t               cur_semi_a;
    int8_t               cur_semi_b;
    uint8_t              cur_gate;
    uint8_t              cur_shape;
    float                cur_dur_mul;
    fl_wseq_lane_state_t lane_wave;
    fl_wseq_lane_state_t lane_time;
    fl_wseq_lane_state_t lane_pitch;
    fl_wseq_lane_state_t lane_shape;
    fl_wseq_lane_state_t lane_prob;
} fl_wseq_voice_t;

/* 4 factory/user bank lane tables (USR1..USR4): polymetric lengths create evolving sequences. */
static const uint8_t k_usr_wave[4][16] = {
    {  0,  4,  8, 12,  2, 16, 20,  6,  1, 10, 14, 24,  3, 18, 28,  7 }, /* USR1 Glass Horizon */
    {  1,  5,  9, 13, 17, 21, 25, 29,  3,  7, 11, 15, 19, 23, 27, 31 }, /* USR2 Metallic Drift */
    {  2,  2,  6, 10, 14, 14, 18, 22,  0,  4,  8, 12, 26, 28, 30,  6 }, /* USR3 Acid Arp Pulse */
    {  0,  8, 16, 24,  4, 12, 20, 28,  6, 14, 22, 30,  2, 10, 18, 26 }  /* USR4 Choir Shimmer */
};
static const float k_usr_dur[4][16] = {
    { 1.0f, 0.75f, 1.0f, 0.5f, 1.25f, 1.0f, 0.75f, 1.5f, 1.0f, 0.5f, 1.0f, 0.75f, 1.25f, 1.0f, 0.5f, 1.0f },
    { 0.5f, 0.5f, 1.0f, 0.5f, 1.5f, 0.75f, 0.5f, 1.0f, 0.5f, 1.0f, 0.5f, 0.75f, 1.25f, 0.5f, 0.5f, 1.0f },
    { 0.5f, 0.5f, 0.5f, 1.0f, 0.5f, 0.5f, 0.75f, 0.75f, 0.5f, 0.5f, 0.5f, 1.0f, 0.5f, 0.5f, 0.75f, 1.0f },
    { 1.5f, 1.0f, 2.0f, 1.25f, 1.5f, 1.0f, 1.75f, 1.25f, 1.5f, 1.0f, 2.0f, 1.25f, 1.5f, 1.0f, 1.5f, 1.25f }
};
static const int8_t k_usr_semi[4][16] = {
    { 0, 7, 12, 4, 0, 5, 7, 12, -5, 0, 4, 7, 12, 7, 4, 2 },
    { 0, 3, 7, 10, 12, 7, 3, -5, 0, 7, 10, 14, 12, 10, 7, 3 },
    { 0, 0, 12, 0, 7, 10, 0, 12, 3, 0, 12, 0, 7, 5, 3, -2 },
    { 0, 4, 7, 11, 14, 11, 7, 4, 0, 5, 9, 12, 16, 12, 9, 5 }
};
static const uint8_t k_usr_shape[4][16] = {
    { 0, 1, 2, 1, 3, 0, 1, 2, 0, 2, 1, 3, 0, 1, 2, 0 },
    { 1, 1, 0, 2, 1, 3, 1, 0, 1, 2, 0, 1, 3, 1, 0, 2 },
    { 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1 },
    { 2, 3, 2, 3, 2, 0, 2, 3, 2, 3, 2, 3, 2, 0, 2, 3 }
};
static const uint8_t k_usr_prob[4][16] = {
    { 100, 90, 95, 80, 100, 85, 90, 75, 100, 90, 85, 95, 100, 80, 90, 85 },
    { 100, 85, 100, 70, 95, 80, 90, 100, 85, 95, 75, 90, 100, 80, 85, 90 },
    { 100, 95, 100, 90, 85, 100, 90, 80, 100, 90, 100, 85, 95, 80, 90, 100 },
    { 100, 100, 90, 95, 100, 90, 95, 100, 100, 90, 95, 100, 100, 90, 95, 100 }
};

static float wseq_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static uint32_t wseq_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x7E5E0002u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static uint8_t wseq_advance_lane(fl_wseq_lane_state_t *ls, uint32_t len, uint32_t dir, uint32_t *rng)
{
    if (len <= 1u) { ls->step = 0u; return 0u; }
    switch (dir & 3u) {
    case WSEQ_DIR_REV:
        ls->step = (ls->step == 0u) ? (uint8_t)(len - 1u) : (uint8_t)(ls->step - 1u);
        break;
    case WSEQ_DIR_PING: {
        int next = (int)ls->step + (ls->dir_sign >= 0 ? 1 : -1);
        if (next >= (int)len) { ls->dir_sign = -1; next = (int)len - 2; }
        if (next < 0) { ls->dir_sign = 1; next = 1; }
        ls->step = (uint8_t)((next < 0) ? 0 : next);
        break;
    }
    case WSEQ_DIR_RND:
        ls->step = (uint8_t)(wseq_rng(rng) % len);
        break;
    case WSEQ_DIR_FWD:
    default:
        ls->step = (uint8_t)((ls->step + 1u) % len);
        break;
    }
    return ls->step;
}

static float wseq_wave(uint32_t idx, float ph, float timbre)
{
    float p = ph - floorf(ph);
    float t = wseq_c01(timbre, 0.5f);
    uint32_t fam = (idx >> 2u) & 7u;
    uint32_t v = idx & 3u;
    float s0 = sinf(FL_WSEQ_TAU * p);
    switch (fam) {
    case 0u: return (v == 0u) ? s0 : (v == 1u ? (2.0f * p - 1.0f) : ((p < 0.2f + 0.6f * t) ? 0.85f : -0.85f));
    case 1u: return 1.0f - 4.0f * fabsf(p - 0.5f) * (0.65f + 0.35f * (float)v * 0.33f);
    case 2u: return 0.55f * s0 + 0.30f * sinf((2.0f + (float)v) * FL_WSEQ_TAU * p) + 0.18f * t * sinf(5.0f * FL_WSEQ_TAU * p);
    case 3u: return sinf(FL_WSEQ_TAU * p + (0.8f + t * 2.6f) * sinf((1.0f + (float)v) * FL_WSEQ_TAU * p));
    case 4u: return s0 * (0.5f + 0.5f * cosf((2.0f + (float)v + floorf(t * 4.0f)) * FL_WSEQ_TAU * p));
    case 5u: return tanhf((1.4f + t * 4.2f) * sinf(FL_WSEQ_TAU * p + 0.4f * (float)v));
    case 6u: return 0.5f * sinf(FL_WSEQ_TAU * p) + 0.25f * sinf(FL_WSEQ_TAU * p * 1.5f) + 0.25f * sinf(FL_WSEQ_TAU * p * (2.0f + (float)(v & 1u)));
    default: return sinf(FL_WSEQ_TAU * p + 0.9f * sinf(FL_WSEQ_TAU * p * 3.0f) * (0.3f + 0.7f * t));
    }
}

static float wseq_shape_amp(uint32_t shape_id, float pos)
{
    switch (shape_id & 3u) {
    case 1u: return expf(-pos * 4.2f);                  /* PLUCK */
    case 2u: return sinf(pos * 3.14159265f);            /* SWELL */
    case 3u: return 0.35f + 0.65f * (1.0f - pos * pos); /* STEP RAMP */
    default: return 1.0f;                               /* GATE */
    }
}

static void wseq_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_wseq_voice_t));
}

static void wseq_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_wseq_voice_t *v = (fl_wseq_voice_t *)state;
    (void)shared; (void)ctx;
    memset(v, 0, sizeof(*v));
    v->rng = seed ? (seed * 0x9E3779B1u ^ 0x57534551u) : 0x57534551u;
    v->cur_gate = 1u;
    v->cur_dur_mul = 1.0f;
    v->lane_wave.dir_sign = 1;
    v->lane_time.dir_sign = 1;
    v->lane_pitch.dir_sign = 1;
    v->lane_shape.dir_sign = 1;
    v->lane_prob.dir_sign = 1;
}

static void wseq_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                        float *out_l, float *out_r, uint32_t frames)
{
    fl_wseq_voice_t *v = (fl_wseq_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    float rate_hz = 0.35f + wseq_c01(ctx->macro[0], 0.35f) * 11.65f;
    float xfade = wseq_c01(ctx->macro[1], 0.65f);
    uint32_t bank = (uint32_t)(wseq_c01(ctx->macro[2], 0.0f) * 3.99f);
    float timbre = wseq_c01(ctx->macro[3], 0.5f);
    float pitch_amt = wseq_c01(ctx->macro[4], 0.4f);
    uint32_t dir_mode = (uint32_t)(wseq_c01(ctx->macro[5], 0.0f) * 3.99f);
    uint32_t n_steps = 2u + (uint32_t)(wseq_c01(ctx->macro[6], 0.85f) * 14.99f);
    float width = wseq_c01(ctx->macro[7], 0.5f);
    float dc_r = expf(-FL_WSEQ_TAU * 20.0f / fs);
    /* Polymetric independent lane lengths derived from master length */
    uint32_t len_w = n_steps;
    uint32_t len_t = (n_steps > 3u) ? (n_steps - 1u) : n_steps;
    uint32_t len_p = (n_steps > 5u) ? (n_steps - 2u) : n_steps;
    uint32_t len_s = (n_steps > 4u) ? ((n_steps / 2u) + 2u) : n_steps;
    uint32_t len_g = (n_steps > 6u) ? (n_steps - 3u) : n_steps;
    const fl_wseq_user_cfg_t *uw = NULL;
    uint32_t dir_w = dir_mode, dir_t = dir_mode, dir_p = dir_mode, dir_s = dir_mode, dir_g = dir_mode;
    uint32_t i;
    (void)shared;

    if (bank > 3u) { bank = 3u; }
    if (n_steps > FL_WSEQ_MAX_STEP) { n_steps = FL_WSEQ_MAX_STEP; }
    if (ctx->deep_parity != NULL) {
        static const float k_sync_mul[8] = { 1.0f, 4.0f, 2.0f, 1.5f, 1.0f, 0.75f, 0.5f, 0.25f };
        uint32_t slot = ctx->deep_parity->wseq_active_slot % FL_DEEP_WSEQ_SLOTS;
        uw = &ctx->deep_parity->wseq[slot];
        rate_hz *= k_sync_mul[uw->sync_div & 7u];
        len_w = (uw->wave.length >= 1u && uw->wave.length <= FL_DEEP_WSEQ_STEPS) ? uw->wave.length : n_steps;
        len_t = (uw->timing.length >= 1u && uw->timing.length <= FL_DEEP_WSEQ_STEPS) ? uw->timing.length : n_steps;
        len_p = (uw->pitch.length >= 1u && uw->pitch.length <= FL_DEEP_WSEQ_STEPS) ? uw->pitch.length : n_steps;
        len_s = (uw->shape.length >= 1u && uw->shape.length <= FL_DEEP_WSEQ_STEPS) ? uw->shape.length : n_steps;
        len_g = (uw->prob.length >= 1u && uw->prob.length <= FL_DEEP_WSEQ_STEPS) ? uw->prob.length : n_steps;
        dir_w = uw->wave.dir & 3u;
        dir_t = uw->timing.dir & 3u;
        dir_p = uw->pitch.dir & 3u;
        dir_s = uw->shape.dir & 3u;
        dir_g = uw->prob.dir & 3u;
    }

    for (i = 0u; i < frames; ++i) {
        float dur = (v->cur_dur_mul > 0.25f) ? v->cur_dur_mul : 1.0f;
        float step_inc = (rate_hz / dur) / fs;
        uint32_t pi_a = v->lane_pitch.step % len_p;
        uint32_t pi_b = (v->lane_pitch.step + 1u) % len_p;
        float semi_a = (uw != NULL)
            ? (((float)uw->pitch.val[pi_a & 15u] - 24.0f) * pitch_amt)
            : ((float)k_usr_semi[bank][v->lane_pitch.step & 15u] * pitch_amt);
        float semi_b = (uw != NULL)
            ? (((float)uw->pitch.val[pi_b & 15u] - 24.0f) * pitch_amt)
            : ((float)k_usr_semi[bank][pi_b & 15u] * pitch_amt);
        float fa = f0 * powf(2.0f, semi_a / 12.0f);
        float fb = f0 * powf(2.0f, semi_b / 12.0f);
        float dta = fa / fs;
        float dtb = fb / fs;
        float pos = v->step_pos;
        float fade_start = 1.0f - (0.05f + 0.90f * xfade);
        float u = (pos > fade_start) ? ((pos - fade_start) / (1.0f - fade_start)) : 0.0f;
        uint32_t wi_a = v->lane_wave.step % len_w;
        uint32_t wi_b = (v->lane_wave.step + 1u) % len_w;
        uint32_t widx_a = (uw != NULL) ? uw->wave.val[wi_a & 15u] : k_usr_wave[bank][v->lane_wave.step & 15u];
        uint32_t widx_b = (uw != NULL) ? uw->wave.val[wi_b & 15u] : k_usr_wave[bank][wi_b & 15u];
        uint32_t sh_idx = (uw != NULL) ? uw->shape.val[v->lane_shape.step & 15u] : k_usr_shape[bank][v->lane_shape.step & 15u];
        float ga, gb, wa, wb, shape_g, gate_g, s, side, yl, yr;

        if (u < 0.0f) { u = 0.0f; }
        if (u > 1.0f) { u = 1.0f; }
        ga = cosf(u * FL_WSEQ_PI_2);
        gb = sinf(u * FL_WSEQ_PI_2);
        if (dta > 0.44f) { dta = 0.44f; }
        if (dtb > 0.44f) { dtb = 0.44f; }

        wa = wseq_wave(widx_a, v->ph_a, timbre);
        wb = wseq_wave(widx_b, v->ph_b, timbre);
        shape_g = wseq_shape_amp(sh_idx, pos);
        gate_g = v->cur_gate ? 1.0f : 0.12f;

        s = (ga * wa + gb * wb) * shape_g * gate_g;
        side = (gb * wb - ga * wa) * 0.45f * width * shape_g * gate_g;

        v->dc_y = s - v->dc_x + dc_r * v->dc_y;
        v->dc_x = s;
        if (!isfinite(v->dc_y)) { v->dc_y = 0.0f; }

        yl = tanhf(0.75f * (v->dc_y + side));
        yr = tanhf(0.75f * (v->dc_y - side));
        out_l[i] = yl * 0.84f;
        out_r[i] = yr * 0.84f;

        v->ph_a += dta; if (v->ph_a >= 1.0f) { v->ph_a -= floorf(v->ph_a); }
        v->ph_b += dtb; if (v->ph_b >= 1.0f) { v->ph_b -= floorf(v->ph_b); }
        v->step_pos += step_inc;
        if (v->step_pos >= 1.0f) {
            uint8_t prob;
            v->step_pos -= floorf(v->step_pos);
            (void)wseq_advance_lane(&v->lane_wave, len_w, dir_w, &v->rng);
            (void)wseq_advance_lane(&v->lane_time, len_t, dir_t, &v->rng);
            (void)wseq_advance_lane(&v->lane_pitch, len_p, dir_p, &v->rng);
            (void)wseq_advance_lane(&v->lane_shape, len_s, dir_s, &v->rng);
            (void)wseq_advance_lane(&v->lane_prob, len_g, dir_g, &v->rng);
            v->cur_dur_mul = (uw != NULL)
                ? (0.25f * (float)(uw->timing.val[v->lane_time.step & 15u] ? uw->timing.val[v->lane_time.step & 15u] : 4u))
                : k_usr_dur[bank][v->lane_time.step & 15u];
            prob = (uw != NULL)
                ? uw->prob.val[v->lane_prob.step & 15u]
                : k_usr_prob[bank][v->lane_prob.step & 15u];
            v->cur_gate = ((wseq_rng(&v->rng) % 100u) < prob) ? 1u : 0u;
        }
    }
}

const fl_engine_vtable_t fl_vtable_wseq = {
    FL_ENGINE_ABI_VERSION, "wseq", "WSEQ 2.0",
    0u, sizeof(fl_wseq_voice_t),
    NULL, wseq_voice_init, wseq_note_on, wseq_render,
    NULL
};
