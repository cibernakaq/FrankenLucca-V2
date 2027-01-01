/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (uses chowdsp_wdf BSD-3-Clause) */
/* Isolated C++17 Wave Digital Filter antiparallel diode clipper bridge.
 * Zero heap allocations, multi-instance safe via caller-owned cap_z[2]. */

#include "fl_v2/fl_fx.h"
#include <chowdsp_wdf/chowdsp_wdf.h>

#include <algorithm>
#include <cmath>

namespace {

inline float processWdfChannel(double &capZ, float x, double fs,
                               double preGain, double capVal, double bias,
                               double isVal, double nDiodes)
{
    using namespace chowdsp::wdft;
    ResistiveVoltageSourceT<double> vin(1000.0);
    CapacitorT<double> c1(capVal, fs);
    WDFParallelT<double, ResistiveVoltageSourceT<double>, CapacitorT<double>> p1(vin, c1);
    DiodePairT<double, decltype(p1), DiodeQuality::Good> dp(p1, isVal, 25.85e-3, nDiodes);

    /* Restore persistent capacitor wave state across RT blocks. */
    c1.incident(capZ);
    const double sIn = std::isfinite(x) ? static_cast<double>(x) : 0.0;
    vin.setVoltage(std::clamp(sIn * preGain + bias, -12.0, 12.0));
    dp.incident(p1.reflected());
    p1.incident(dp.reflected());
    capZ = c1.reflected();
    if (!std::isfinite(capZ) || std::fabs(capZ) < 1e-24) {
        capZ = 0.0;
    }
    const double vOut = voltage<double>(c1);
    return std::isfinite(vOut) ? static_cast<float>(std::clamp(vOut, -2.0, 2.0)) : 0.0f;
}

} // namespace

extern "C" void fl_wdf_diode_process_f32(fl_wdf_diode_st_t *st, float *io_l, float *io_r,
                                         uint32_t frames, float fs,
                                         float drive01, float tone01, float asym01, float wet_mix)
{
    if (st == nullptr || io_l == nullptr || io_r == nullptr || frames == 0u) {
        return;
    }
    const double sr = (std::isfinite(fs) && fs >= 8000.0f) ? static_cast<double>(fs) : 48000.0;
    const double preGain = 0.8 + static_cast<double>(drive01) * 7.5;
    const double capVal = 8.0e-8 * std::pow(0.08, static_cast<double>(tone01));
    const double bias = (static_cast<double>(asym01) - 0.5) * 0.45;
    const double isVal = 2.52e-9;
    const double nDiodes = 1.65;
    const float dry = 1.0f - wet_mix;

    for (uint32_t i = 0u; i < frames; ++i) {
        const float xl = io_l[i];
        const float xr = io_r[i];
        const float yl = processWdfChannel(st->cap_z[0], xl, sr, preGain, capVal, bias, isVal, nDiodes);
        const float yr = processWdfChannel(st->cap_z[1], xr, sr, preGain, capVal, bias, isVal, nDiodes);
        io_l[i] = dry * xl + wet_mix * yl;
        io_r[i] = dry * xr + wet_mix * yr;
    }
}
