/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (wraps vendored MIT Mutable Instruments rings) */
/* Engine 64: MI-RINGS — Modal, Sympathetic String & FM resonator adapter. */

#include "fl_v2/fl_engines.h"

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include "rings/dsp/fm_voice.h"
#include "rings/dsp/resonator.h"
#include "rings/dsp/string.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr uint32_t kRingsChunk = 24u;
constexpr float kTau = 6.28318530717958647692f;

struct FlMiRingsVoice {
    rings::Resonator resonator;
    rings::String    string_dsp;
    rings::FMVoice   fm_voice;
    float            exc_env;
    float            bow_ph;
    float            dc_lx, dc_ly, dc_rx, dc_ry;
    uint32_t         rng;
};

inline float c01(float v, float fb) {
    if (!std::isfinite(v)) return fb;
    return std::clamp(v, 0.0f, 1.0f);
}

inline uint32_t xrng(uint32_t &s) {
    uint32_t x = s ? s : 0x52494E47u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    s = x; return x;
}

void rings_voice_init(void *state, const void *, double) {
    auto *v = static_cast<FlMiRingsVoice *>(state);
    std::memset(static_cast<void*>(v), 0, sizeof(*v));
    v->resonator.Init();
    v->string_dsp.Init(false);
    v->fm_voice.Init();
}

void rings_note_on(void *state, const void *, const fl_engine_render_ctx_t *, uint32_t seed) {
    auto *v = static_cast<FlMiRingsVoice *>(state);
    v->resonator.Init();
    v->string_dsp.Init(false);
    v->fm_voice.Init();
    v->exc_env = 1.0f;
    v->bow_ph = 0.0f;
    v->dc_lx = v->dc_ly = v->dc_rx = v->dc_ry = 0.0f;
    v->rng = seed ? seed : 0x52494E47u;
}

void rings_render(void *state, const void *, const fl_engine_render_ctx_t *ctx,
                  float *out_l, float *out_r, uint32_t frames) {
    auto *v = static_cast<FlMiRingsVoice *>(state);
    const float fs = static_cast<float>((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    const float f0 = (std::isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    const uint32_t model = static_cast<uint32_t>(c01(ctx->macro[0], 0.0f) * 2.99f);
    const float structure = c01(ctx->macro[1], 0.42f);
    const float bright = c01(ctx->macro[2], 0.65f);
    const float damping = c01(ctx->macro[3], 0.72f);
    const float position = c01(ctx->macro[4], 0.35f);
    const float sustain = c01(ctx->macro[5], 0.45f);
    const float f_norm = std::clamp(f0 / fs, 0.0005f, 0.25f);
    const float exc_dec = std::exp(-1.0f / (fs * 0.015f));
    const float dc_r = std::exp(-kTau * 45.0f / fs);

    float in_buf[kRingsChunk];
    float o_buf[kRingsChunk];
    float a_buf[kRingsChunk];

    uint32_t pos = 0u;
    while (pos < frames) {
        const uint32_t n = std::min(kRingsChunk, frames - pos);
        for (uint32_t i = 0u; i < n; ++i) {
            const float nz = (static_cast<float>(xrng(v->rng) >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
            const float bow = std::sin(v->bow_ph * kTau) * (0.045f + 0.08f * sustain);
            in_buf[i] = nz * v->exc_env * 0.85f + bow;
            v->exc_env *= exc_dec;
            v->bow_ph += f_norm;
            if (v->bow_ph >= 1.0f) v->bow_ph -= 1.0f;
        }

        /* rings::String::Process() accumulates (+=) into out/aux; zero every chunk. */
        std::memset(o_buf, 0, n * sizeof(float));
        std::memset(a_buf, 0, n * sizeof(float));

        if (model == 0u) {
            v->resonator.set_frequency(f_norm);
            v->resonator.set_structure(structure);
            v->resonator.set_brightness(bright);
            v->resonator.set_damping(damping);
            v->resonator.set_position(position);
            v->resonator.Process(in_buf, o_buf, a_buf, n);
        } else if (model == 1u) {
            v->string_dsp.set_frequency(f_norm);
            v->string_dsp.set_brightness(bright);
            v->string_dsp.set_damping(damping);
            v->string_dsp.set_position(position);
            v->string_dsp.set_dispersion(structure * 0.7f);
            v->string_dsp.Process(in_buf, o_buf, a_buf, n);
        } else {
            v->fm_voice.set_frequency(f_norm);
            v->fm_voice.set_ratio(0.25f + structure * 0.75f);
            v->fm_voice.set_brightness(bright);
            v->fm_voice.set_damping(damping);
            v->fm_voice.set_position(position);
            v->fm_voice.set_feedback_amount(0.15f + sustain * 0.55f);
            v->fm_voice.Process(in_buf, o_buf, a_buf, n);
        }

        for (uint32_t i = 0u; i < n; ++i) {
            const float raw_l = std::tanh((std::isfinite(o_buf[i]) ? o_buf[i] : 0.0f) * 1.35f);
            const float raw_r = std::tanh((std::isfinite(a_buf[i]) ? a_buf[i] : 0.0f) * 1.35f);
            const float dl = raw_l - v->dc_lx + dc_r * v->dc_ly;
            const float dr = raw_r - v->dc_rx + dc_r * v->dc_ry;
            v->dc_lx = raw_l; v->dc_ly = dl;
            v->dc_rx = raw_r; v->dc_ry = dr;
            out_l[pos + i] = std::clamp(dl, -1.0f, 1.0f);
            out_r[pos + i] = std::clamp(dr, -1.0f, 1.0f);
        }
        pos += n;
    }
}

} // namespace

extern "C" {

const fl_engine_vtable_t fl_vtable_mi_rings = {
    FL_ENGINE_ABI_VERSION, "mi_rings", "MI-RINGS",
    0u, sizeof(FlMiRingsVoice),
    nullptr, rings_voice_init, rings_note_on, rings_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_mi_rings_vtable(void) { return &fl_vtable_mi_rings; }

} // extern "C"
