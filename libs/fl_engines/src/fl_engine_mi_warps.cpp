/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (wraps vendored MIT Mutable Instruments warps) */
/* Engine 65: MI-WARPS — Cross-modulation meta-oscillator (Fold/Ring/XOR/Cmp). */

#include "fl_v2/fl_engines.h"

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include "warps/dsp/modulator.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr uint32_t kWarpsChunk = 24u;
constexpr float kTau = 6.28318530717958647692f;

struct FlMiWarpsVoice {
    warps::Modulator modulator;
    float mod_ph;
    float dc_lx, dc_ly, dc_rx, dc_ry;
};

inline float c01(float v, float fb) {
    if (!std::isfinite(v)) return fb;
    return std::clamp(v, 0.0f, 1.0f);
}

void warps_voice_init(void *state, const void *, double sr) {
    auto *v = static_cast<FlMiWarpsVoice *>(state);
    std::memset(static_cast<void*>(v), 0, sizeof(*v));
    v->modulator.Init(static_cast<float>((sr > 8000.0) ? sr : 48000.0));
}

void warps_note_on(void *state, const void *, const fl_engine_render_ctx_t *ctx, uint32_t) {
    auto *v = static_cast<FlMiWarpsVoice *>(state);
    const float sr = static_cast<float>((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    v->modulator.Init(sr);
    v->mod_ph = 0.0f;
    v->dc_lx = v->dc_ly = v->dc_rx = v->dc_ry = 0.0f;
}

void warps_render(void *state, const void *, const fl_engine_render_ctx_t *ctx,
                  float *out_l, float *out_r, uint32_t frames) {
    auto *v = static_cast<FlMiWarpsVoice *>(state);
    const float sr = static_cast<float>((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    const float f0 = (std::isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    const float midi = 69.0f + 12.0f * std::log2(f0 / 440.0f);
    const float alg = c01(ctx->macro[0], 0.25f) * 0.72f; /* XFade..Cmp (avoid unpatched vocoder silence) */
    const float timbre = c01(ctx->macro[1], 0.55f);
    const float ratio = 0.5f + c01(ctx->macro[2], 0.35f) * 2.5f;
    const int32_t car_shape = 1 + static_cast<int32_t>(c01(ctx->macro[3], 0.3f) * 2.99f); /* 1..3 internal */
    const float drv1 = 0.35f + c01(ctx->macro[4], 0.5f) * 0.65f;
    const float drv2 = 0.35f + c01(ctx->macro[5], 0.5f) * 0.65f;
    const float dc_r = std::exp(-kTau * 45.0f / sr);
    const float mod_inc = std::clamp((f0 * ratio) / sr, 0.0001f, 0.42f);

    warps::Parameters *p = v->modulator.mutable_parameters();
    p->carrier_shape = car_shape;
    p->modulation_algorithm = alg;
    p->modulation_parameter = timbre;
    p->channel_drive[0] = drv1;
    p->channel_drive[1] = drv2;
    p->note = midi;
    v->modulator.set_bypass(false);
    v->modulator.set_easter_egg(false);

    warps::ShortFrame in_f[kWarpsChunk];
    warps::ShortFrame out_f[kWarpsChunk];

    uint32_t pos = 0u;
    while (pos < frames) {
        const uint32_t n = std::min(kWarpsChunk, frames - pos);
        for (uint32_t i = 0u; i < n; ++i) {
            const float m = std::sin(v->mod_ph * kTau) * 0.85f;
            v->mod_ph += mod_inc;
            if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
            const int16_t s = static_cast<int16_t>(std::clamp(m, -1.0f, 1.0f) * 24000.0f);
            in_f[i].l = s;
            in_f[i].r = s;
        }
        v->modulator.Process(in_f, out_f, n);
        for (uint32_t i = 0u; i < n; ++i) {
            const float xl = std::tanh(static_cast<float>(out_f[i].l) * (1.15f / 32768.0f));
            const float xr = std::tanh(static_cast<float>(out_f[i].r) * (1.15f / 32768.0f));
            const float yl = xl - v->dc_lx + dc_r * v->dc_ly;
            const float yr = xr - v->dc_rx + dc_r * v->dc_ry;
            v->dc_lx = xl; v->dc_ly = yl;
            v->dc_rx = xr; v->dc_ry = yr;
            out_l[pos + i] = std::clamp(std::isfinite(yl) ? yl : 0.0f, -1.0f, 1.0f);
            out_r[pos + i] = std::clamp(std::isfinite(yr) ? yr : 0.0f, -1.0f, 1.0f);
        }
        pos += n;
    }
}

} // namespace

extern "C" {

const fl_engine_vtable_t fl_vtable_mi_warps = {
    FL_ENGINE_ABI_VERSION, "mi_warps", "MI-WARPS",
    0u, sizeof(FlMiWarpsVoice),
    nullptr, warps_voice_init, warps_note_on, warps_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_mi_warps_vtable(void) { return &fl_vtable_mi_warps; }

} // extern "C"
