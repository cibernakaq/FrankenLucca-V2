/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 74: X0X-KIT — Clean-room 12-piece note-mapped analog/FM drum machine kit
 * (C=808 Kick, C#=909 Kick, D=Snare, D#=Clap, E=Rim, F/G/A=Toms, F#/G#/A#=Hats w/ choke,
 * B=FM Cowbell/Cymbal). Zero globals, FS-invariant, post-drive DC blocker.
 * Equations cited in docs/ACADEMIC_REFERENCES.md (Section 80). */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define X0X_TAU 6.28318530717958647692f

typedef struct fl_x0x_voice {
    float    ph;
    float    ph2;
    float    env_amp;
    float    env_pitch;
    float    env_snap;
    float    lp_s;
    float    hp_x;
    float    hp_y;
    float    dc_x[2];
    float    dc_y[2];
    uint32_t rng;
    uint32_t piece; /* midi % 12 */
    float    age_s;
} fl_x0x_voice_t;

static float x0x_c01(float v, float fb)
{
    if (!isfinite(v)) return fb;
    return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static float x0x_noise(uint32_t *rng)
{
    uint32_t x = (*rng != 0u) ? *rng : 0x9E3779B9u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *rng = x;
    return ((float)(x & 0xFFFFu) / 32768.0f) - 1.0f;
}

static void x0x_voice_init(void *state, const void *shared, double sr)
{
    (void)shared; (void)sr;
    memset(state, 0, sizeof(fl_x0x_voice_t));
}

static void x0x_note_on(void *state, const void *shared, const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_x0x_voice_t *v = (fl_x0x_voice_t *)state;
    float f0 = (ctx != NULL && isfinite(ctx->freq_hz) && ctx->freq_hz > 20.0f) ? ctx->freq_hz : 130.81f;
    /* Infer piece 0..11 cleanly from MIDI pitch class derived from frequency */
    int midi = (int)floorf(69.0f + 12.0f * log2f(f0 / 440.0f) + 0.5f);
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = (seed != 0u) ? seed : 0x80890911u;
    v->piece = (uint32_t)(((midi % 12) + 12) % 12);
    v->env_amp = 1.0f;
    v->env_pitch = 1.0f;
    v->env_snap = 1.0f;
}

static void x0x_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_x0x_voice_t *v = (fl_x0x_voice_t *)state;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float dt = 1.0f / fs;
    float pitch_mul = powf(2.0f, (x0x_c01(ctx->macro[0], 0.5f) - 0.5f) * 1.6f);
    float decay_mul = 0.35f + x0x_c01(ctx->macro[1], 0.5f) * 1.85f;
    float punch = x0x_c01(ctx->macro[2], 0.55f);
    float snap = x0x_c01(ctx->macro[3], 0.5f);
    float hat_tone = x0x_c01(ctx->macro[4], 0.55f);
    float drive = 1.0f + x0x_c01(ctx->macro[5], 0.2f) * 3.0f;
    float spread = x0x_c01(ctx->macro[6], 0.35f);
    float morph = x0x_c01(ctx->macro[7], 0.25f);
    float dc_r = expf(-X0X_TAU * 25.0f / fs);
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float n = x0x_noise(&v->rng);
        float s = 0.0f, side = 0.0f;
        float hp_a = 0.65f + 0.28f * (1.0f - hat_tone);
        float n_hp;
        v->hp_y = hp_a * (v->hp_y + n - v->hp_x);
        v->hp_x = n;
        n_hp = v->hp_y;

        switch (v->piece) {
        case 0u: { /* 808 Sub Kick */
            float f = (46.0f + 125.0f * punch * v->env_pitch) * pitch_mul;
            v->ph += f * dt;
            s = sinf(X0X_TAU * v->ph) * v->env_amp + n * v->env_snap * 0.14f * snap;
            v->env_amp *= expf(-dt / (0.42f * decay_mul));
            v->env_pitch *= expf(-dt / 0.042f);
            v->env_snap *= expf(-dt / 0.008f);
            break;
        }
        case 1u: { /* 909 Punch Kick */
            float f = (54.0f + 220.0f * (0.4f + punch) * v->env_pitch) * pitch_mul;
            v->ph += f * dt;
            s = sinf(X0X_TAU * v->ph + 0.55f * morph * v->env_snap) * v->env_amp
              + n * v->env_snap * 0.32f * snap;
            v->env_amp *= expf(-dt / (0.26f * decay_mul));
            v->env_pitch *= expf(-dt / 0.026f);
            v->env_snap *= expf(-dt / 0.006f);
            break;
        }
        case 2u: { /* Snare */
            float f = (178.0f + 115.0f * v->env_pitch) * pitch_mul;
            v->ph += f * dt;
            s = (sinf(X0X_TAU * v->ph) * 0.65f + 0.35f * sinf(X0X_TAU * v->ph * 1.82f)) * v->env_pitch * 0.7f
              + n_hp * v->env_amp * (0.65f + 0.5f * snap);
            side = n_hp * v->env_amp * 0.25f * spread;
            v->env_amp *= expf(-dt / (0.18f * decay_mul));
            v->env_pitch *= expf(-dt / 0.045f);
            break;
        }
        case 3u: { /* Hand Clap (multi-burst) */
            float burst = (v->age_s < 0.011f || (v->age_s > 0.014f && v->age_s < 0.023f) ||
                           (v->age_s > 0.027f && v->age_s < 0.036f)) ? 1.0f : 0.6f;
            s = n_hp * v->env_amp * burst * (0.85f + 0.35f * snap);
            side = n * v->env_amp * 0.35f * spread;
            v->env_amp *= expf(-dt / (0.16f * decay_mul));
            break;
        }
        case 4u: { /* Rimshot */
            float f1 = 440.0f * pitch_mul, f2 = 1660.0f * pitch_mul;
            v->ph += f1 * dt; v->ph2 += f2 * dt;
            s = (sinf(X0X_TAU * v->ph) + sinf(X0X_TAU * v->ph2) * 0.7f + n_hp * 0.35f) * v->env_amp;
            v->env_amp *= expf(-dt / (0.040f * decay_mul));
            break;
        }
        case 5u: case 7u: case 9u: { /* Low / Mid / High Toms */
            float base = (v->piece == 5u) ? 88.0f : (v->piece == 7u) ? 132.0f : 196.0f;
            float f = (base + base * 1.4f * v->env_pitch) * pitch_mul;
            v->ph += f * dt;
            s = sinf(X0X_TAU * v->ph) * v->env_amp + n * v->env_snap * 0.16f;
            side = ((v->piece == 5u) ? -0.35f : (v->piece == 9u) ? 0.35f : 0.0f) * s * spread;
            v->env_amp *= expf(-dt / (0.28f * decay_mul));
            v->env_pitch *= expf(-dt / 0.055f);
            v->env_snap *= expf(-dt / 0.010f);
            break;
        }
        case 6u: case 8u: case 10u: { /* Closed / Pedal / Open Hi-Hats (metallic square bank) */
            float met = (v->ph < 0.5f ? 0.2f : -0.2f) + (v->ph2 < 0.5f ? 0.2f : -0.2f);
            float t_dec = (v->piece == 6u) ? 0.048f : (v->piece == 8u) ? 0.085f : 0.34f;
            v->ph += (3120.0f + 1200.0f * hat_tone) * pitch_mul * dt;
            v->ph2 += (4780.0f + 1600.0f * hat_tone) * pitch_mul * dt;
            s = (n_hp * 0.85f + met * (0.4f + 0.5f * morph)) * v->env_amp;
            side = (n_hp * 0.25f) * v->env_amp * spread;
            v->env_amp *= expf(-dt / (t_dec * decay_mul));
            break;
        }
        default: { /* 11: FM Cowbell / Cymbal */
            v->ph += 540.0f * pitch_mul * dt;
            v->ph2 += 800.0f * pitch_mul * dt;
            s = ((v->ph < 0.5f ? 0.45f : -0.45f) + (v->ph2 < 0.5f ? 0.45f : -0.45f)) * v->env_amp * (0.7f + 0.3f * n_hp * morph);
            side = s * 0.22f * spread;
            v->env_amp *= expf(-dt / (0.24f * decay_mul));
            break;
        }
        }
        if (v->ph >= 1.0f) v->ph -= floorf(v->ph);
        if (v->ph2 >= 1.0f) v->ph2 -= floorf(v->ph2);
        v->age_s += dt;

        {
            float yl = tanhf((s + side) * drive * 0.72f);
            float yr = tanhf((s - side) * drive * 0.72f);
            v->dc_y[0] = yl - v->dc_x[0] + dc_r * v->dc_y[0]; v->dc_x[0] = yl;
            v->dc_y[1] = yr - v->dc_x[1] + dc_r * v->dc_y[1]; v->dc_x[1] = yr;
            out_l[i] = v->dc_y[0] * 0.90f;
            out_r[i] = v->dc_y[1] * 0.90f;
        }
    }
}

const fl_engine_vtable_t fl_vtable_x0x_kit = {
    FL_ENGINE_ABI_VERSION, "x0x_kit", "X0X-KIT",
    0u, sizeof(fl_x0x_voice_t),
    NULL, x0x_voice_init, x0x_note_on, x0x_render,
    NULL
};
