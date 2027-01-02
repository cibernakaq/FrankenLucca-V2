/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (uses RTNeural BSD-3-Clause, pure STL backend) */
/* Isolated C++17 RTNeural 1->8->1 tanh MLP analog preamp bridge.
 * Pure STL backend (zero Eigen/XSIMD dependencies on MSVC & Android NDK arm64-v8a).
 * Zero mutable process globals; zero heap allocations inside process/set_profile/load_weights. */

#ifndef RTNEURAL_USE_STL
#define RTNEURAL_USE_STL 1
#endif
#ifndef RTNEURAL_DEFAULT_ALIGNMENT
#define RTNEURAL_DEFAULT_ALIGNMENT 16
#endif
#ifndef RTNEURAL_NO_DEBUG
#define RTNEURAL_NO_DEBUG 1
#endif

#include "fl_fx_rtneural_bridge.h"

#include <RTNeural/RTNeural.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

namespace {

using PreampModel = RTNeural::ModelT<
    float, 1, 1,
    RTNeural::DenseT<float, 1, 8>,
    RTNeural::TanhActivationT<float, 8>,
    RTNeural::DenseT<float, 8, 1>
>;

struct PreampProfile {
    float w1[8];
    float b1[8];
    float w2[8];
    float b2;
    float pre_gain;
    float out_gain;
    float dry_mix;
    float asym;
    float hyst_fb;
    float lp_hz;
};

/* 4 deterministic analog preamp weight profiles (1->8->1 tanh MLP). */
constexpr PreampProfile kProfiles[FL_RTNEURAL_PROFILE_COUNT] = {
    /* 0: Warm Triode — smooth asymmetric even-harmonic tube curve */
    {
        { 1.35f, -1.10f, 0.85f,  1.65f, -0.72f, 1.95f, -1.50f, 0.58f },
        { 0.16f, -0.07f, 0.09f,  0.24f, -0.14f, 0.12f, -0.05f, 0.06f },
        { 0.22f, -0.16f, 0.13f,  0.24f, -0.12f, 0.20f, -0.16f, 0.11f },
        -0.025f,
        0.55f, 0.78f, 0.20f, 0.16f, 0.10f, 11500.0f
    },
    /* 1: British Crunch — punchy mid-focused push, crisp odd+even blend */
    {
        { 2.10f, -1.85f, 1.45f,  2.35f, -1.30f, 2.55f, -2.05f, 1.15f },
        { 0.08f, -0.11f, 0.04f,  0.14f, -0.09f, 0.06f, -0.12f, 0.03f },
        { 0.24f, -0.20f, 0.18f,  0.22f, -0.15f, 0.24f, -0.20f, 0.14f },
        0.010f,
        0.85f, 0.72f, 0.12f, 0.09f, 0.06f, 9200.0f
    },
    /* 2: Tape Sat — symmetric magnetic compression & smooth HF rolloff */
    {
        { 1.05f, -1.05f, 1.28f, -1.28f, 0.82f, -0.82f, 1.52f, -1.52f },
        { 0.02f, -0.02f, 0.03f, -0.03f, 0.01f, -0.01f, 0.04f, -0.04f },
        { 0.19f, -0.19f, 0.20f, -0.20f, 0.14f, -0.14f, 0.18f, -0.18f },
        0.000f,
        0.50f, 0.82f, 0.16f, 0.03f, 0.18f, 7600.0f
    },
    /* 3: Modern HiGain — high-gain tight saturation with rich upper harmonics */
    {
        { 3.10f, -2.75f, 2.25f,  3.45f, -2.10f, 3.60f, -3.05f, 1.85f },
        { 0.12f, -0.06f, 0.18f, -0.15f,  0.07f, 0.20f, -0.11f, 0.05f },
        { 0.28f, -0.25f, 0.20f,  0.26f, -0.18f, 0.29f, -0.24f, 0.16f },
        -0.015f,
        1.25f, 0.68f, 0.05f, 0.12f, 0.04f, 8400.0f
    }
};

inline float flushDenorm(float x) noexcept
{
    return (std::isfinite(x) && std::fabs(x) >= 1e-18f) ? x : 0.0f;
}

inline float clampSafe(float x, float lo, float hi) noexcept
{
    if (!std::isfinite(x)) {
        return 0.0f;
    }
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

/* Zero-allocation weight setter using DenseT::setWeights(T**). */
void applyWeightsNoAlloc(PreampModel &model,
                         const float w1[8], const float b1[8],
                         const float w2[8], float b2) noexcept
{
    float l1Rows[8][1];
    float *l1Ptrs[8];
    for (int i = 0; i < 8; ++i) {
        l1Rows[i][0] = w1[i];
        l1Ptrs[i] = l1Rows[i];
    }
    auto &d1 = model.get<0>();
    d1.setWeights(l1Ptrs);
    d1.setBias(b1);

    float l2Row[8];
    for (int i = 0; i < 8; ++i) {
        l2Row[i] = w2[i];
    }
    float *l2Ptrs[1] = { l2Row };
    auto &d2 = model.get<2>();
    d2.setWeights(l2Ptrs);
    const float b2Arr[1] = { b2 };
    d2.setBias(b2Arr);
}

void applyProfileNoAlloc(PreampModel &model, const PreampProfile &p) noexcept
{
    applyWeightsNoAlloc(model, p.w1, p.b1, p.w2, p.b2);
}

inline float processSample(PreampModel &model, float &hState, float &lpState,
                           float rawIn, float preGain, float biasOff, float dcOff,
                           float hystFb, float lpCoeff,
                           float outGain, float dryMix, float wetMix) noexcept
{
    const float raw = clampSafe(rawIn, -4.0f, 4.0f);
    const float x = clampSafe(raw * preGain + biasOff + hystFb * hState, -6.0f, 6.0f);
    const float nn = model.forward(&x);
    const float yNonlin = clampSafe(std::tanh(nn) * outGain - dcOff + raw * dryMix, -1.5f, 1.5f);
    lpState = flushDenorm(lpState + (yNonlin - lpState) * lpCoeff);
    hState = flushDenorm(hState + (yNonlin - hState) * 0.25f);
    const float dry = 1.0f - wetMix;
    return clampSafe(dry * raw + wetMix * lpState, -1.5f, 1.5f);
}

} // namespace

struct fl_rtneural {
    PreampModel model_l;
    PreampModel model_r;
    float       h_state[2];
    float       lp_state[2];
    float       out_gain;
    float       dry_mix;
    float       pre_gain;
    float       asym;
    float       hyst_fb;
    float       lp_hz;
    uint32_t    profile_idx;
};

extern "C" fl_rtneural_t *fl_rtneural_create(void)
{
    fl_rtneural_t *m = new (std::nothrow) fl_rtneural_t();
    if (m == nullptr) {
        return nullptr;
    }
    m->h_state[0] = 0.0f;
    m->h_state[1] = 0.0f;
    m->lp_state[0] = 0.0f;
    m->lp_state[1] = 0.0f;
    m->profile_idx = 0u;
    fl_rtneural_set_profile(m, 0u);
    return m;
}

extern "C" void fl_rtneural_destroy(fl_rtneural_t *m)
{
    delete m;
}

extern "C" void fl_rtneural_reset(fl_rtneural_t *m)
{
    if (m == nullptr) {
        return;
    }
    m->model_l.reset();
    m->model_r.reset();
    m->h_state[0] = 0.0f;
    m->h_state[1] = 0.0f;
    m->lp_state[0] = 0.0f;
    m->lp_state[1] = 0.0f;
}

extern "C" void fl_rtneural_set_profile(fl_rtneural_t *m, uint32_t profile_idx)
{
    if (m == nullptr) {
        return;
    }
    const uint32_t idx = profile_idx % FL_RTNEURAL_PROFILE_COUNT;
    const PreampProfile &p = kProfiles[idx];
    applyProfileNoAlloc(m->model_l, p);
    applyProfileNoAlloc(m->model_r, p);
    m->profile_idx = idx;
    m->pre_gain = p.pre_gain;
    m->out_gain = p.out_gain;
    m->dry_mix = p.dry_mix;
    m->asym = p.asym;
    m->hyst_fb = p.hyst_fb;
    m->lp_hz = p.lp_hz;
}

extern "C" int fl_rtneural_load_weights(fl_rtneural_t *m, const float *weights, size_t count)
{
    if (m == nullptr || weights == nullptr || count != FL_RTNEURAL_WEIGHT_COUNT) {
        return 0;
    }
    float sanitized[FL_RTNEURAL_WEIGHT_COUNT];
    for (size_t i = 0u; i < FL_RTNEURAL_WEIGHT_COUNT; ++i) {
        if (!std::isfinite(weights[i])) {
            return 0;
        }
        sanitized[i] = std::clamp(weights[i], -16.0f, 16.0f);
    }
    const float *w1 = &sanitized[0];
    const float *b1 = &sanitized[8];
    const float *w2 = &sanitized[16];
    const float b2 = sanitized[24];
    applyWeightsNoAlloc(m->model_l, w1, b1, w2, b2);
    applyWeightsNoAlloc(m->model_r, w1, b1, w2, b2);
    return 1;
}

extern "C" void fl_rtneural_process_block(fl_rtneural_t *m, float *l, float *r,
                                          uint32_t frames, float drive, float mix)
{
    if (m == nullptr || l == nullptr || r == nullptr || frames == 0u) {
        return;
    }
    const float drv = clampSafe(drive, 0.0f, 1.0f);
    const float wet = clampSafe(mix, 0.0f, 1.0f);
    const float preGain = m->pre_gain * (0.70f + drv * 2.80f);
    const float biasOff = m->asym * drv;
    const float lpCoeff = 0.72f;

    const float xDc = clampSafe(biasOff, -6.0f, 6.0f);
    const float dcOff = std::tanh(m->model_l.forward(&xDc)) * m->out_gain;

    for (uint32_t i = 0u; i < frames; ++i) {
        l[i] = processSample(m->model_l, m->h_state[0], m->lp_state[0], l[i],
                             preGain, biasOff, dcOff, m->hyst_fb, lpCoeff,
                             m->out_gain, m->dry_mix, wet);
        r[i] = processSample(m->model_r, m->h_state[1], m->lp_state[1], r[i],
                             preGain, biasOff, dcOff, m->hyst_fb, lpCoeff,
                             m->out_gain, m->dry_mix, wet);
    }
}

extern "C" void fl_rtneural_process_slab_f32(float h[2][8], float lp[2],
                                             float *l, float *r, uint32_t frames,
                                             float fs, uint32_t profile_idx,
                                             float drive01, float bias01, float mix01)
{
    if (h == nullptr || lp == nullptr || l == nullptr || r == nullptr || frames == 0u) {
        return;
    }
    const uint32_t idx = profile_idx % FL_RTNEURAL_PROFILE_COUNT;
    const PreampProfile &p = kProfiles[idx];

    /* Stack-local ModelT instances: zero heap alloc, zero mutable globals, memset-safe. */
    PreampModel modelL;
    PreampModel modelR;
    applyProfileNoAlloc(modelL, p);
    applyProfileNoAlloc(modelR, p);

    const float sr = (std::isfinite(fs) && fs >= 8000.0f) ? fs : 48000.0f;
    const float drv = clampSafe(drive01, 0.0f, 1.0f);
    const float bias = clampSafe(bias01, 0.0f, 1.0f);
    const float wet = clampSafe(mix01, 0.0f, 1.0f);
    const float preGain = p.pre_gain * (0.70f + drv * 2.80f);
    const float biasOff = (bias - 0.5f) * 0.55f + p.asym * drv;
    const float lpFc = std::min(p.lp_hz, sr * 0.42f);
    const float lpCoeff = std::clamp(1.0f - std::exp(-6.28318530717958647692f * lpFc / sr), 0.05f, 1.0f);

    float hl = flushDenorm(h[0][0]);
    float hr = flushDenorm(h[1][0]);
    float lpl = flushDenorm(lp[0]);
    float lpr = flushDenorm(lp[1]);

    const float xDc = clampSafe(biasOff, -6.0f, 6.0f);
    const float dcOff = std::tanh(modelL.forward(&xDc)) * p.out_gain;

    for (uint32_t i = 0u; i < frames; ++i) {
        l[i] = processSample(modelL, hl, lpl, l[i],
                             preGain, biasOff, dcOff, p.hyst_fb, lpCoeff,
                             p.out_gain, p.dry_mix, wet);
        r[i] = processSample(modelR, hr, lpr, r[i],
                             preGain, biasOff, dcOff, p.hyst_fb, lpCoeff,
                             p.out_gain, p.dry_mix, wet);
    }

    h[0][0] = hl;
    h[1][0] = hr;
    lp[0] = lpl;
    lp[1] = lpr;
}
