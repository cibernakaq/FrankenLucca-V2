/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (uses signalsmith-dsp MIT) */
/* Isolated C++17 dual-tap Hann granular pitch shifter + signalsmith Hadamard
 * orthogonal stereo diffusion. Zero heap allocations, multi-instance safe. */

#include "fl_v2/fl_fx.h"
#include <signalsmith-dsp/mix.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace {

inline float readLin(const float *buf, uint32_t mask, uint32_t wp, float delay)
{
    const float maxD = static_cast<float>(mask - 1u);
    delay = std::clamp(delay, 0.0f, maxD);
    float idx = static_cast<float>(wp) - delay;
    while (idx < 0.0f) {
        idx += static_cast<float>(mask + 1u);
    }
    const uint32_t i0 = static_cast<uint32_t>(idx) & mask;
    const uint32_t i1 = (i0 + 1u) & mask;
    const float frac = idx - std::floor(idx);
    return buf[i0] + frac * (buf[i1] - buf[i0]);
}

} // namespace

extern "C" void fl_pitch_str_process_f32(fl_pitch_str_st_t *st, float *io_l, float *io_r,
                                         uint32_t frames, float fs,
                                         float pitch01, float grain01, float diff01, float wet_mix)
{
    if (st == nullptr || io_l == nullptr || io_r == nullptr || frames == 0u) {
        return;
    }
    constexpr uint32_t kMask = FL_PSTR_BUF - 1u;
    constexpr float kTau = 6.28318530717958647692f;
    const float sr = (std::isfinite(fs) && fs >= 8000.0f) ? fs : 48000.0f;
    const float semitones = (pitch01 - 0.5f) * 24.0f;
    const float ratio = std::pow(2.0f, semitones / 12.0f);
    const float winSamp = std::clamp((0.020f + grain01 * 0.055f) * sr, 128.0f, static_cast<float>(FL_PSTR_BUF - 256u));
    const float phInc = (1.0f - ratio) / winSamp;
    const float dry = 1.0f - wet_mix;

    for (uint32_t i = 0u; i < frames; ++i) {
        const float xl = std::isfinite(io_l[i]) ? io_l[i] : 0.0f;
        const float xr = std::isfinite(io_r[i]) ? io_r[i] : 0.0f;
        st->buf[0][st->wp] = xl;
        st->buf[1][st->wp] = xr;

        float ph0 = st->ph;
        float ph1 = ph0 + 0.5f;
        if (ph1 >= 1.0f) { ph1 -= 1.0f; }

        const float d0 = 32.0f + ph0 * winSamp;
        const float d1 = 32.0f + ph1 * winSamp;
        const float w0 = 0.5f * (1.0f - std::cos(ph0 * kTau));
        const float w1 = 0.5f * (1.0f - std::cos(ph1 * kTau));

        float yl = readLin(st->buf[0], kMask, st->wp, d0) * w0 +
                   readLin(st->buf[0], kMask, st->wp, d1) * w1;
        float yr = readLin(st->buf[1], kMask, st->wp, d0) * w0 +
                   readLin(st->buf[1], kMask, st->wp, d1) * w1;

        if (diff01 > 0.001f) {
            std::array<float, 2> pair = { yl, yr };
            signalsmith::mix::Hadamard<float, 2>::inPlace(pair);
            yl = yl * (1.0f - diff01) + pair[0] * diff01;
            yr = yr * (1.0f - diff01) + pair[1] * diff01;
        }

        st->wp = (st->wp + 1u) & kMask;
        st->ph += phInc;
        while (st->ph >= 1.0f) { st->ph -= 1.0f; }
        while (st->ph < 0.0f) { st->ph += 1.0f; }

        io_l[i] = dry * xl + wet_mix * std::clamp(yl, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * std::clamp(yr, -2.0f, 2.0f);
    }
}
