/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (wraps vendored MIT Mutable Instruments braids) */
/* Engine 63: MI-BRAIDS — Macro oscillator adapter over third_party/mi/braids. */

#include "fl_v2/fl_engines.h"

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include "braids/macro_oscillator.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr uint32_t kBraidsChunk = 24u;
constexpr float kTau = 6.28318530717958647692f;

constexpr braids::MacroOscillatorShape kBraidsShapes[24] = {
    braids::MACRO_OSC_SHAPE_CSAW,
    braids::MACRO_OSC_SHAPE_MORPH,
    braids::MACRO_OSC_SHAPE_SAW_SQUARE,
    braids::MACRO_OSC_SHAPE_SINE_TRIANGLE,
    braids::MACRO_OSC_SHAPE_BUZZ,
    braids::MACRO_OSC_SHAPE_SQUARE_SUB,
    braids::MACRO_OSC_SHAPE_SAW_SUB,
    braids::MACRO_OSC_SHAPE_SQUARE_SYNC,
    braids::MACRO_OSC_SHAPE_SAW_SYNC,
    braids::MACRO_OSC_SHAPE_TRIPLE_SAW,
    braids::MACRO_OSC_SHAPE_TRIPLE_SQUARE,
    braids::MACRO_OSC_SHAPE_TRIPLE_TRIANGLE,
    braids::MACRO_OSC_SHAPE_TRIPLE_SINE,
    braids::MACRO_OSC_SHAPE_TRIPLE_RING_MOD,
    braids::MACRO_OSC_SHAPE_SAW_SWARM,
    braids::MACRO_OSC_SHAPE_SAW_COMB,
    braids::MACRO_OSC_SHAPE_TOY,
    braids::MACRO_OSC_SHAPE_DIGITAL_FILTER_LP,
    braids::MACRO_OSC_SHAPE_DIGITAL_FILTER_PK,
    braids::MACRO_OSC_SHAPE_FM,
    braids::MACRO_OSC_SHAPE_FEEDBACK_FM,
    braids::MACRO_OSC_SHAPE_PLUCKED,
    braids::MACRO_OSC_SHAPE_BOWED,
    braids::MACRO_OSC_SHAPE_WAVETABLES
};

struct FlMiBraidsVoice {
    braids::MacroOscillator osc;
    float dc_x;
    float dc_y;
    float pan_ph;
};

inline float c01(float v, float fb) {
    if (!std::isfinite(v)) return fb;
    return std::clamp(v, 0.0f, 1.0f);
}

void braids_voice_init(void *state, const void *, double) {
    auto *v = static_cast<FlMiBraidsVoice *>(state);
    std::memset(static_cast<void*>(v), 0, sizeof(*v));
    v->osc.Init();
}

void braids_note_on(void *state, const void *, const fl_engine_render_ctx_t *ctx, uint32_t) {
    auto *v = static_cast<FlMiBraidsVoice *>(state);
    v->osc.Init();
    v->dc_x = 0.0f;
    v->dc_y = 0.0f;
    v->pan_ph = 0.0f;
    const uint32_t idx = static_cast<uint32_t>(c01(ctx->macro[0], 0.0f) * 23.99f);
    v->osc.set_shape(kBraidsShapes[idx]);
    v->osc.Strike();
}

void braids_render(void *state, const void *, const fl_engine_render_ctx_t *ctx,
                   float *out_l, float *out_r, uint32_t frames) {
    auto *v = static_cast<FlMiBraidsVoice *>(state);
    const double sr = (ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0;
    const float f0 = (std::isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    const uint32_t shape_idx = static_cast<uint32_t>(c01(ctx->macro[0], 0.0f) * 23.99f);
    const int16_t p1 = static_cast<int16_t>(c01(ctx->macro[1], 0.5f) * 32767.0f);
    const int16_t p2 = static_cast<int16_t>(c01(ctx->macro[2], 0.5f) * 32767.0f);
    const float width = c01(ctx->macro[7], 0.35f);
    const float midi_f = 69.0f + 12.0f * std::log2(f0 / 440.0f);
    const float sr_comp = 12.0f * static_cast<float>(std::log2(96000.0 / sr));
    const int32_t pitch = std::clamp(static_cast<int32_t>((midi_f + sr_comp) * 128.0f), 0, 16383);
    const float dc_r = std::exp(-kTau * 45.0f / static_cast<float>(sr));

    v->osc.set_shape(kBraidsShapes[shape_idx]);
    v->osc.set_pitch(static_cast<int16_t>(pitch));
    v->osc.set_parameters(p1, p2);

    uint8_t sync[kBraidsChunk];
    int16_t buf[kBraidsChunk];
    std::memset(sync, 0, sizeof(sync));

    uint32_t pos = 0u;
    while (pos < frames) {
        const uint32_t n = std::min(kBraidsChunk, frames - pos);
        v->osc.Render(sync, buf, n);
        for (uint32_t i = 0u; i < n; ++i) {
            const float x = std::tanh(static_cast<float>(buf[i]) * (1.15f / 32768.0f));
            const float y = x - v->dc_x + dc_r * v->dc_y;
            v->dc_x = x;
            v->dc_y = y;
            const float pan_s = std::sin(v->pan_ph * kTau) * 0.18f * width;
            v->pan_ph += 1.4f / static_cast<float>(sr);
            if (v->pan_ph >= 1.0f) v->pan_ph -= 1.0f;
            const float lim = std::clamp(std::isfinite(y) ? y : 0.0f, -1.0f, 1.0f);
            out_l[pos + i] = lim * (1.0f - pan_s);
            out_r[pos + i] = lim * (1.0f + pan_s);
        }
        pos += n;
    }
}

} // namespace

extern "C" {

const fl_engine_vtable_t fl_vtable_mi_braids = {
    FL_ENGINE_ABI_VERSION, "mi_braids", "MI-BRAIDS",
    0u, sizeof(FlMiBraidsVoice),
    nullptr, braids_voice_init, braids_note_on, braids_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_mi_braids_vtable(void) { return &fl_vtable_mi_braids; }

} // extern "C"
