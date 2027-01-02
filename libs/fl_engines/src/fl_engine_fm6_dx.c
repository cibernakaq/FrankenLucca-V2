/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 61: FM6-DX — Clean-room 6-operator 32-algorithm FM synthesizer
 * with DX7 128/155/4104-byte .syx voice parser. Zero globals, zero heap. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <string.h>

#define FL_FM6_OPS 6u
#define FL_FM6_TAU 6.28318530717958647692f

/* Classic 32 6-op FM algorithms: carrier bitmask (bit 0 = OP1 .. bit 5 = OP6)
 * and modulator->carrier edges (op_in[op] = bitmask of ops modulating op). */
typedef struct fl_fm6_alg {
    uint8_t carrier_mask;
    uint8_t fb_op;        /* 0..5 operator with self-feedback */
    uint8_t mod_in[6];    /* mod_in[dst] bitmask of src operators (src > dst for acyclic order) */
} fl_fm6_alg_t;

static const fl_fm6_alg_t k_fm6_algs[32] = {
    { 0x05, 5, { 0x02, 0x00, 0x08, 0x10, 0x20, 0x00 } }, /*  1 */
    { 0x05, 1, { 0x02, 0x00, 0x08, 0x10, 0x20, 0x00 } }, /*  2 */
    { 0x09, 5, { 0x02, 0x04, 0x00, 0x10, 0x20, 0x00 } }, /*  3 */
    { 0x09, 5, { 0x02, 0x04, 0x00, 0x10, 0x20, 0x00 } }, /*  4 */
    { 0x15, 5, { 0x02, 0x00, 0x08, 0x00, 0x20, 0x00 } }, /*  5 */
    { 0x15, 5, { 0x02, 0x00, 0x08, 0x00, 0x20, 0x00 } }, /*  6 */
    { 0x05, 5, { 0x02, 0x00, 0x18, 0x00, 0x20, 0x00 } }, /*  7 */
    { 0x05, 3, { 0x02, 0x00, 0x18, 0x00, 0x20, 0x00 } }, /*  8 */
    { 0x05, 1, { 0x02, 0x00, 0x18, 0x00, 0x20, 0x00 } }, /*  9 */
    { 0x09, 2, { 0x02, 0x04, 0x00, 0x30, 0x00, 0x00 } }, /* 10 */
    { 0x09, 5, { 0x02, 0x04, 0x00, 0x30, 0x00, 0x00 } }, /* 11 */
    { 0x05, 1, { 0x02, 0x00, 0x38, 0x00, 0x00, 0x00 } }, /* 12 */
    { 0x05, 5, { 0x02, 0x00, 0x38, 0x00, 0x00, 0x00 } }, /* 13 */
    { 0x05, 5, { 0x02, 0x00, 0x08, 0x30, 0x00, 0x00 } }, /* 14 */
    { 0x05, 1, { 0x02, 0x00, 0x08, 0x30, 0x00, 0x00 } }, /* 15 */
    { 0x01, 5, { 0x2A, 0x04, 0x00, 0x10, 0x00, 0x00 } }, /* 16 */
    { 0x01, 1, { 0x2A, 0x04, 0x00, 0x10, 0x00, 0x00 } }, /* 17 */
    { 0x01, 2, { 0x0E, 0x00, 0x00, 0x10, 0x20, 0x00 } }, /* 18 */
    { 0x19, 5, { 0x02, 0x04, 0x00, 0x20, 0x20, 0x00 } }, /* 19 */
    { 0x0D, 2, { 0x04, 0x04, 0x00, 0x30, 0x00, 0x00 } }, /* 20 */
    { 0x1B, 2, { 0x04, 0x04, 0x00, 0x20, 0x20, 0x00 } }, /* 21 */
    { 0x19, 5, { 0x02, 0x00, 0x20, 0x20, 0x20, 0x00 } }, /* 22 */
    { 0x15, 5, { 0x02, 0x00, 0x08, 0x00, 0x20, 0x00 } }, /* 23 */
    { 0x1D, 5, { 0x00, 0x00, 0x20, 0x20, 0x20, 0x00 } }, /* 24 */
    { 0x1F, 5, { 0x00, 0x00, 0x00, 0x20, 0x20, 0x00 } }, /* 25 */
    { 0x0D, 5, { 0x00, 0x00, 0x08, 0x30, 0x00, 0x00 } }, /* 26 */
    { 0x0D, 2, { 0x00, 0x00, 0x08, 0x30, 0x00, 0x00 } }, /* 27 */
    { 0x15, 4, { 0x02, 0x00, 0x08, 0x10, 0x00, 0x00 } }, /* 28 */
    { 0x1D, 5, { 0x00, 0x00, 0x08, 0x00, 0x20, 0x00 } }, /* 29 */
    { 0x1D, 5, { 0x00, 0x00, 0x08, 0x10, 0x00, 0x00 } }, /* 30 */
    { 0x1F, 5, { 0x00, 0x00, 0x00, 0x00, 0x20, 0x00 } }, /* 31 */
    { 0x3F, 5, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } }  /* 32 */
};

int fl_fm6_parse_syx(const uint8_t *data, size_t len, fl_fm6_patch_t *out_patch)
{
    uint32_t op;
    if (data == NULL || out_patch == NULL) { return 0; }
    memset(out_patch, 0, sizeof(*out_patch));

    /* Case 1: Full 32-voice DX7 bank SysEx (4104 bytes) -> select voice 0. */
    if (len >= 4104u && data[0] == 0xF0u && data[1] == 0x43u && data[3] == 0x09u && data[4103] == 0xF7u) {
        return fl_fm6_parse_syx(data + 6u, 128u, out_patch);
    }
    /* Case 2: Single packed bank voice (128 bytes). */
    if (len == 128u) {
        for (op = 0u; op < 6u; ++op) {
            const uint8_t *p = data + (5u - op) * 17u;
            uint8_t coarse = (uint8_t)((p[15] >> 1u) & 0x1Fu);
            uint8_t fine = (uint8_t)(p[16] & 0x7Fu);
            out_patch->op_level[op] = (float)(p[14] & 0x7Fu) * (1.0f / 99.0f);
            out_patch->op_ratio[op] = (coarse == 0u ? 0.5f : (float)coarse) * (1.0f + (float)fine * 0.01f);
            out_patch->op_decay[op] = 0.05f + (float)(99u - (p[2] > 99u ? 99u : p[2])) * 0.025f;
        }
        out_patch->algorithm = (uint8_t)(data[110] & 0x1Fu);
        out_patch->feedback = (uint8_t)(data[111] & 0x07u);
        out_patch->transpose = (int8_t)((int32_t)(data[117] & 0x7Fu) - 24);
        memcpy(out_patch->name, data + 118u, 10u);
        out_patch->name[10] = '\0';
        return 1;
    }
    /* Case 3: Single unpacked voice (155 bytes). */
    if (len == 155u) {
        for (op = 0u; op < 6u; ++op) {
            const uint8_t *p = data + (5u - op) * 21u;
            uint8_t coarse = (uint8_t)(p[18] & 0x1Fu);
            uint8_t fine = (uint8_t)(p[19] & 0x7Fu);
            out_patch->op_level[op] = (float)(p[16] & 0x7Fu) * (1.0f / 99.0f);
            out_patch->op_ratio[op] = (coarse == 0u ? 0.5f : (float)coarse) * (1.0f + (float)fine * 0.01f);
            out_patch->op_decay[op] = 0.05f + (float)(99u - (p[2] > 99u ? 99u : p[2])) * 0.025f;
        }
        out_patch->algorithm = (uint8_t)(data[134] & 0x1Fu);
        out_patch->feedback = (uint8_t)(data[135] & 0x07u);
        out_patch->transpose = (int8_t)((int32_t)(data[144] & 0x7Fu) - 24);
        memcpy(out_patch->name, data + 145u, 10u);
        out_patch->name[10] = '\0';
        return 1;
    }
    return 0;
}

typedef struct fl_fm6_voice {
    float ph[FL_FM6_OPS];
    float env[FL_FM6_OPS];
    float fb_prev;
    float lfo_ph;
    float dc_l, dc_r, dc_xl, dc_xr;
} fl_fm6_voice_t;

static float fm6_c01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static void fm6_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_fm6_voice_t));
}

static void fm6_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_fm6_voice_t *v = (fl_fm6_voice_t *)state;
    uint32_t op;
    (void)shared; (void)ctx; (void)seed;
    memset(v, 0, sizeof(*v));
    for (op = 0u; op < FL_FM6_OPS; ++op) { v->env[op] = 1.0f; }
}

static void fm6_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_fm6_voice_t *v = (fl_fm6_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    uint32_t alg_idx = (uint32_t)(fm6_c01(ctx->macro[0], 0.0f) * 31.99f);
    const fl_fm6_alg_t *alg = &k_fm6_algs[alg_idx];
    const fl_fm6_alg_t *alg_b = &k_fm6_algs[(alg_idx + 1u) & 31u];
    float alg_morph = 0.0f;
    float ratio_spread = 0.5f + fm6_c01(ctx->macro[1], 0.5f) * 3.5f;
    float mod_idx = 0.15f + fm6_c01(ctx->macro[2], 0.45f) * 3.8f;
    float fb_amt = fm6_c01(ctx->macro[3], 0.25f) * 1.45f;
    float decay_m = fm6_c01(ctx->macro[4], 0.65f);
    float detune = fm6_c01(ctx->macro[5], 0.2f) * 0.015f;
    float lfo_amt = fm6_c01(ctx->macro[6], 0.0f) * 0.03f;
    float width = fm6_c01(ctx->macro[7], 0.45f);
    float dc_r = expf(-FL_FM6_TAU * 20.0f / fs);
    float ratios[FL_FM6_OPS];
    float dec[FL_FM6_OPS];
    uint32_t i, op, src;
    (void)shared;
    if (ctx->track_params != NULL && ctx->track_param_count > (uint32_t)FL_PARAM_FM_ALG_MORPH) {
        alg_morph = fm6_c01(ctx->track_params[FL_PARAM_FM_ALG_MORPH], 0.0f);
    }

    ratios[0] = 1.0f;
    ratios[1] = floorf(1.0f + ratio_spread * 0.5f);
    ratios[2] = 1.0f + detune;
    ratios[3] = floorf(1.0f + ratio_spread * 1.0f);
    ratios[4] = 1.0f - detune * 0.8f;
    ratios[5] = floorf(2.0f + ratio_spread * 1.5f);

    for (op = 0u; op < FL_FM6_OPS; ++op) {
        float car_a = (alg->carrier_mask & (1u << op)) ? 1.0f : 0.0f;
        float car_b = (alg_b->carrier_mask & (1u << op)) ? 1.0f : 0.0f;
        float is_car = car_a * (1.0f - alg_morph) + car_b * alg_morph;
        float t_s = (is_car > 0.5f) ? (1.2f + decay_m * 4.0f) : (0.18f + decay_m * 2.2f);
        dec[op] = expf(-1.0f / (fs * t_s));
    }

    for (i = 0u; i < frames; ++i) {
        float op_out[FL_FM6_OPS];
        float lfo = sinf(v->lfo_ph * FL_FM6_TAU) * lfo_amt;
        float sum_l = 0.0f, sum_r = 0.0f;
        float n_car = 0.0f;

        for (op = FL_FM6_OPS; op-- > 0u; ) {
            float mod = 0.0f;
            float inc = flm_clampf((f0 * ratios[op] * (1.0f + lfo)) / fs, 0.0001f, 0.42f);
            float y, cg;
            if (op == alg->fb_op) {
                mod += v->fb_prev * fb_amt * (1.0f - alg_morph);
            }
            if (op == alg_b->fb_op && alg_morph > 0.001f) {
                mod += v->fb_prev * fb_amt * alg_morph;
            }
            for (src = op + 1u; src < FL_FM6_OPS; ++src) {
                float wa = ((alg->mod_in[op] & (1u << src)) != 0u) ? 1.0f : 0.0f;
                float wb = ((alg_b->mod_in[op] & (1u << src)) != 0u) ? 1.0f : 0.0f;
                float w = wa * (1.0f - alg_morph) + wb * alg_morph;
                if (w > 0.001f) {
                    mod += op_out[src] * mod_idx * w;
                }
            }
            y = sinf((v->ph[op] * FL_FM6_TAU) + mod) * (0.2f + 0.8f * v->env[op]);
            if (op == alg->fb_op || (op == alg_b->fb_op && alg_morph > 0.001f)) {
                v->fb_prev = 0.5f * (v->fb_prev + y);
            }
            op_out[op] = y;
            v->ph[op] += inc;
            if (v->ph[op] >= 1.0f) { v->ph[op] -= floorf(v->ph[op]); }
            v->env[op] *= dec[op];

            cg = (((alg->carrier_mask & (1u << op)) != 0u) ? (1.0f - alg_morph) : 0.0f) +
                 (((alg_b->carrier_mask & (1u << op)) != 0u) ? alg_morph : 0.0f);
            if (cg > 0.001f) {
                float p = ((op & 1u) == 0u) ? (0.5f - 0.35f * width) : (0.5f + 0.35f * width);
                sum_l += y * cg * (1.0f - p);
                sum_r += y * cg * p;
                n_car += cg;
            }
        }
        if (n_car > 0.01f) {
            float inv = 1.15f / n_car;
            sum_l *= inv; sum_r *= inv;
        }
        {
            float dl = sum_l - v->dc_xl + dc_r * v->dc_l;
            float dr = sum_r - v->dc_xr + dc_r * v->dc_r;
            v->dc_xl = sum_l; v->dc_l = dl;
            v->dc_xr = sum_r; v->dc_r = dr;
            out_l[i] = tanhf(dl);
            out_r[i] = tanhf(dr);
        }
        v->lfo_ph += 4.2f / fs;
        if (v->lfo_ph >= 1.0f) { v->lfo_ph -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_fm6_dx = {
    FL_ENGINE_ABI_VERSION, "fm6_dx", "FM6-DX",
    0u, sizeof(fl_fm6_voice_t),
    NULL, fm6_voice_init, fm6_note_on, fm6_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_fm6_dx_vtable(void) { return &fl_vtable_fm6_dx; }
