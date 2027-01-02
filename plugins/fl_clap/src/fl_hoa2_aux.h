/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Optional 2nd-Order Ambisonics (HOA2, 9-ch ACN/SN3D) auxiliary encoder and
 * binaural virtual-speaker / HRIR-lite fold-down decoder.
 * Zero mutable globals, zero heap/locks/IO in RT, FTZ/DAZ guarded. */

#ifndef FL_CLAP_HOA2_AUX_H
#define FL_CLAP_HOA2_AUX_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_HOA2_CHANNELS        9u
#define FL_HOA2_VIRTUAL_SPKRS   8u
#define FL_HOA2_MAX_ITD_SAMPLES 256u /* covers up to 384 kHz Woodworth ITD */

typedef struct fl_hoa2_binaural {
    double   sample_rate;
    uint32_t wr_idx;
    uint32_t itd_delay_l[FL_HOA2_VIRTUAL_SPKRS];
    uint32_t itd_delay_r[FL_HOA2_VIRTUAL_SPKRS];
    float    shadow_a_l[FL_HOA2_VIRTUAL_SPKRS];
    float    shadow_a_r[FL_HOA2_VIRTUAL_SPKRS];
    float    ild_gain_l[FL_HOA2_VIRTUAL_SPKRS];
    float    ild_gain_r[FL_HOA2_VIRTUAL_SPKRS];
    float    dec_mat[FL_HOA2_VIRTUAL_SPKRS][FL_HOA2_CHANNELS];
    float    lp_l[FL_HOA2_VIRTUAL_SPKRS];
    float    lp_r[FL_HOA2_VIRTUAL_SPKRS];
    float    ring_l[FL_HOA2_VIRTUAL_SPKRS][FL_HOA2_MAX_ITD_SAMPLES];
    float    ring_r[FL_HOA2_VIRTUAL_SPKRS][FL_HOA2_MAX_ITD_SAMPLES];
} fl_hoa2_binaural_t;

void fl_hoa2_encode_mono_sn3d(float x, float azimuth_rad, float elevation_rad, float out9[9]);
void fl_hoa2_encode_stereo_bus(const float *in_l, const float *in_r, uint32_t frames,
                               float spread_deg, float out9[9]);

/* Sample-accurate 9-channel ACN/SN3D block encoder (stereo -> HOA2). */
void fl_hoa2_encode_stereo_block(const float *in_l, const float *in_r,
                                 float *const out9[FL_HOA2_CHANNELS],
                                 uint32_t frames, float spread_deg);

/* Clean-room 8-virtual-speaker max-rE + Woodworth ITD / head-shadow ILD decoder. */
void fl_hoa2_binaural_init(fl_hoa2_binaural_t *state, double sample_rate);
void fl_hoa2_binaural_reset(fl_hoa2_binaural_t *state);
void fl_hoa2_decode_binaural_block(const float *const in9[FL_HOA2_CHANNELS],
                                   float *out_l, float *out_r,
                                   uint32_t frames, fl_hoa2_binaural_t *state);

#ifdef __cplusplus
}
#endif

#endif /* FL_CLAP_HOA2_AUX_H */
