/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Clean-room UserDSP procedural header parity test (fl_dsp_common.h math & safety). */

#include "../examples/user_dsp/fl_dsp_common.h"

#include <cmath>
#include <cstdio>

int main()
{
    uint32_t rng = 0xCAFEBABEu;
    float s = fl_sin(FL_PI * 0.5f);
    float c = fl_cos(0.0f);
    float f = fl_midi_to_hz(69.0f);
    float n = fl_noise(&rng);
    float t = fl_tanh(2.5f);

    if (!std::isfinite(s) || std::fabs(s - 1.0f) > 0.05f ||
        !std::isfinite(c) || std::fabs(c - 1.0f) > 0.05f ||
        !std::isfinite(f) || std::fabs(f - 440.0f) > 4.0f ||
        !std::isfinite(n) || n < -1.01f || n > 1.01f ||
        !std::isfinite(t) || t <= 0.9f || t > 1.01f) {
        std::fprintf(stderr, "FAIL: test_userdsp_3abi math parity s=%.3f c=%.3f f=%.2f t=%.3f\n", s, c, f, t);
        return 1;
    }
    std::printf("PASS: test_userdsp_3abi (fl_dsp_common.h zero-libm math & bounds)\n");
    return 0;
}
