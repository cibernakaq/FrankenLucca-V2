/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Optional 2nd-Order Ambisonics (HOA2, 9-ch ACN/SN3D) auxiliary encoder for CLAP hosts.
 * Default stereo main bus remains 100% unchanged when HOA2 aux bus is disabled. */

#include "fl_hoa2_aux.h"

#include <math.h>
#include <stdint.h>

#define FL_HOA2_PI 3.14159265358979323846f

void fl_hoa2_encode_mono_sn3d(float x, float azimuth_rad, float elevation_rad, float out9[9])
{
    float ce = cosf(elevation_rad), se = sinf(elevation_rad);
    float ca = cosf(azimuth_rad), sa = sinf(azimuth_rad);
    float ca2 = cosf(2.0f * azimuth_rad), sa2 = sinf(2.0f * azimuth_rad);
    float ce2 = ce * ce, se2 = se * se;
    const float k_r3_2 = 0.8660254037844386f; /* sqrt(3)/2 */

    /* ACN ordering: W, Y, Z, X, V, T, R, S, U (SN3D normalization) */
    out9[0] = x;                                   /* W (0,0) */
    out9[1] = x * sa * ce;                         /* Y (1,-1) */
    out9[2] = x * se;                              /* Z (1,0) */
    out9[3] = x * ca * ce;                         /* X (1,1) */
    out9[4] = x * k_r3_2 * sa2 * ce2;              /* V (2,-2) */
    out9[5] = x * k_r3_2 * sa * 2.0f * se * ce;    /* T (2,-1) */
    out9[6] = x * 0.5f * (3.0f * se2 - 1.0f);      /* R (2,0) */
    out9[7] = x * k_r3_2 * ca * 2.0f * se * ce;    /* S (2,1) */
    out9[8] = x * k_r3_2 * ca2 * ce2;              /* U (2,2) */
}

void fl_hoa2_encode_stereo_bus(const float *in_l, const float *in_r, uint32_t frames,
                               float spread_deg, float out9[9])
{
    float az = (spread_deg * FL_HOA2_PI) / 180.0f;
    float sl = 0.0f, sr = 0.0f;
    float l9[9], r9[9];
    uint32_t i, c;
    if (in_l == 0 || in_r == 0 || frames == 0u || out9 == 0) { return; }
    for (i = 0u; i < frames; ++i) { sl += in_l[i]; sr += in_r[i]; }
    sl /= (float)frames;
    sr /= (float)frames;
    fl_hoa2_encode_mono_sn3d(sl, az, 0.0f, l9);
    fl_hoa2_encode_mono_sn3d(sr, -az, 0.0f, r9);
    for (c = 0u; c < 9u; ++c) { out9[c] = l9[c] + r9[c]; }
}
