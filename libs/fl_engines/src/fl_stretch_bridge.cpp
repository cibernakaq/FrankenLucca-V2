/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (uses signalsmith-stretch & signalsmith-linear MIT) */
/* Isolated C++17 SignalsmithStretch time-stretch & pitch-shift bridge.
 * All STFT/FFT vector allocations happen strictly inside fl_stretch_create().
 * fl_stretch_process_f32() performs zero heap allocations and guards non-finite outputs. */

#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "fl_stretch_bridge.h"

#include <signalsmith-stretch/signalsmith-stretch.h>

#include <algorithm>
#include <cmath>
#include <new>

namespace {

constexpr long kDeterministicSeed = 0x573E7C11L;
constexpr float kTau = 6.28318530717958647692f;

inline float clampFinite(float x, float lo, float hi) noexcept
{
    if (!std::isfinite(x)) {
        return 0.0f;
    }
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

inline float sanitizeSr(float sr) noexcept
{
    if (!std::isfinite(sr) || sr < 8000.0f) {
        return 48000.0f;
    }
    return (sr > 384000.0f) ? 384000.0f : sr;
}

} // namespace

struct fl_stretch {
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    int   channels;
    float sample_rate;

    explicit fl_stretch(int ch, float sr, int cheaper)
        : stretch(kDeterministicSeed)
        , channels((ch >= 2) ? 2 : 1)
        , sample_rate(sanitizeSr(sr))
    {
        if (cheaper != 0) {
            stretch.presetCheaper(channels, sample_rate, true);
        } else {
            stretch.presetDefault(channels, sample_rate, false);
        }
    }
};

extern "C" fl_stretch_t *fl_stretch_create(int channels, float sample_rate, int cheaper)
{
    fl_stretch_t *s = new (std::nothrow) fl_stretch_t(channels, sample_rate, cheaper);
    return s;
}

extern "C" void fl_stretch_destroy(fl_stretch_t *s)
{
    delete s;
}

extern "C" void fl_stretch_reset(fl_stretch_t *s)
{
    if (s == nullptr) {
        return;
    }
    s->stretch.reset();
}

extern "C" void fl_stretch_set_transpose_semitones(fl_stretch_t *s, float semitones, float tonality_limit)
{
    if (s == nullptr || !std::isfinite(semitones)) {
        return;
    }
    const float st = std::clamp(semitones, -36.0f, 36.0f);
    const float tl = (std::isfinite(tonality_limit) && tonality_limit > 0.0f)
        ? std::clamp(tonality_limit, 0.001f, 0.49f)
        : 0.0f;
    s->stretch.setTransposeSemitones(st, tl);
}

extern "C" void fl_stretch_set_formant_semitones(fl_stretch_t *s, float semitones, int compensate_pitch)
{
    if (s == nullptr || !std::isfinite(semitones)) {
        return;
    }
    const float st = std::clamp(semitones, -24.0f, 24.0f);
    s->stretch.setFormantSemitones(st, compensate_pitch != 0);
}

extern "C" int fl_stretch_input_latency(const fl_stretch_t *s)
{
    return (s != nullptr) ? s->stretch.inputLatency() : 0;
}

extern "C" int fl_stretch_output_latency(const fl_stretch_t *s)
{
    return (s != nullptr) ? s->stretch.outputLatency() : 0;
}

extern "C" void fl_stretch_seek_f32(fl_stretch_t *s, const float *in_l, const float *in_r,
                                    int in_frames, double playback_rate)
{
    if (s == nullptr || in_l == nullptr || in_frames <= 0) {
        return;
    }
    const double rate = (std::isfinite(playback_rate) && playback_rate > 0.01)
        ? playback_rate
        : 1.0;
    if (s->channels >= 2) {
        const float *ins[2] = { in_l, (in_r != nullptr) ? in_r : in_l };
        s->stretch.seek(ins, in_frames, rate);
    } else {
        const float *ins[1] = { in_l };
        s->stretch.seek(ins, in_frames, rate);
    }
}

extern "C" void fl_stretch_process_f32(fl_stretch_t *s,
                                       const float *in_l, const float *in_r, int in_frames,
                                       float *out_l, float *out_r, int out_frames)
{
    if (s == nullptr || in_l == nullptr || out_l == nullptr || out_frames <= 0) {
        return;
    }
    const int safeIn = (in_frames > 0) ? in_frames : 0;

    if (s->channels >= 2 && out_r != nullptr) {
        const float *ins[2] = { in_l, (in_r != nullptr) ? in_r : in_l };
        float *outs[2] = { out_l, out_r };
        s->stretch.process(ins, safeIn, outs, out_frames);
        for (int i = 0; i < out_frames; ++i) {
            out_l[i] = clampFinite(out_l[i], -4.0f, 4.0f);
            out_r[i] = clampFinite(out_r[i], -4.0f, 4.0f);
        }
    } else {
        const float *ins[1] = { in_l };
        float *outs[1] = { out_l };
        s->stretch.process(ins, safeIn, outs, out_frames);
        for (int i = 0; i < out_frames; ++i) {
            const float v = clampFinite(out_l[i], -4.0f, 4.0f);
            out_l[i] = v;
            if (out_r != nullptr) {
                out_r[i] = v;
            }
        }
    }
}

extern "C" float fl_stretch_hann_win(float phase01)
{
    const float p = clampFinite(phase01, 0.0f, 1.0f);
    return 0.5f * (1.0f - std::cos(kTau * p));
}

extern "C" float fl_stretch_pitch_ratio(float semitones)
{
    const float st = clampFinite(semitones, -36.0f, 36.0f);
    return std::pow(2.0f, st / 12.0f);
}
