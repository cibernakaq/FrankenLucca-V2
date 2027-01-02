/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Optional 2nd-Order Ambisonics (HOA2, 9-ch ACN/SN3D) auxiliary encoder header. */

#ifndef FL_CLAP_HOA2_AUX_H
#define FL_CLAP_HOA2_AUX_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void fl_hoa2_encode_mono_sn3d(float x, float azimuth_rad, float elevation_rad, float out9[9]);
void fl_hoa2_encode_stereo_bus(const float *in_l, const float *in_r, uint32_t frames,
                               float spread_deg, float out9[9]);

#ifdef __cplusplus
}
#endif

#endif /* FL_CLAP_HOA2_AUX_H */
