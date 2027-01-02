/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Selective 2x Polyphase IIR Halfband Oversampler for ZDF/TPT nonlinear filters.
 * Implements a 17th-order bireciprocal equiripple halfband filter as 4+4 cascaded
 * first-order Regalia-Mitra allpass sections in z^-2 (>125 dB float32 stopband
 * attenuation above 0.58*fs, <1e-7 dB passband ripple below 0.42*fs).
 * Zero globals, zero heap allocation, FTZ/DAZ safe, SIMD-accelerated stereo path.
 * Equations & peer-reviewed citations recorded in docs/ACADEMIC_REFERENCES.md. */

#ifndef FL_V2_ZDF_OVERSAMPLE_H
#define FL_V2_ZDF_OVERSAMPLE_H

#include "fl_v2/fl_zdf_filter.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_ZDF_OS2X_STAGES 4u

typedef struct fl_zdf_os2x_ch {
    float up_a0_x[FL_ZDF_OS2X_STAGES];
    float up_a0_y[FL_ZDF_OS2X_STAGES];
    float up_a1_x[FL_ZDF_OS2X_STAGES];
    float up_a1_y[FL_ZDF_OS2X_STAGES];
    float dn_a0_x[FL_ZDF_OS2X_STAGES];
    float dn_a0_y[FL_ZDF_OS2X_STAGES];
    float dn_a1_x[FL_ZDF_OS2X_STAGES];
    float dn_a1_y[FL_ZDF_OS2X_STAGES];
    float dn_prev_odd;
} fl_zdf_os2x_ch_t;

typedef struct fl_zdf_os2x {
    double           sample_rate;
    uint8_t          enabled;
    uint8_t          rsv[7];
    fl_zdf_os2x_ch_t ch[2];
    /* Packed 4-lane stereo SIMD state: lane 0=L/A0, 1=L/A1, 2=R/A0, 3=R/A1. */
    float            up_x4[FL_ZDF_OS2X_STAGES][4];
    float            up_y4[FL_ZDF_OS2X_STAGES][4];
    float            dn_x4[FL_ZDF_OS2X_STAGES][4];
    float            dn_y4[FL_ZDF_OS2X_STAGES][4];
    float            dn_prev_odd_r;
} fl_zdf_os2x_t;

/** Initialize selective 2x polyphase halfband oversampler at `sample_rate`. [Control thread] */
void  fl_zdf_os2x_init(fl_zdf_os2x_t *os, double sample_rate, int enabled);
/** Clear all allpass delay states without altering sample rate or enable flag. [RT-safe] */
void  fl_zdf_os2x_reset(fl_zdf_os2x_t *os);
/** Enable or bypass 2x oversampling (auto-bypassed when sample_rate >= 88.2 kHz). [RT-safe] */
void  fl_zdf_os2x_set_enabled(fl_zdf_os2x_t *os, int enabled);
/** Query whether 2x oversampling is actively engaged at the current sample rate. [RT-safe] */
int   fl_zdf_os2x_is_active(const fl_zdf_os2x_t *os);

/** Upsample one mono sample into an even/odd 2x sample pair (0 dB DC gain). [RT-safe] */
void  fl_zdf_os2x_up_sample(fl_zdf_os2x_ch_t *ch, float x,
                            float *out_even, float *out_odd);
/** Downsample an even/odd 2x sample pair back to 1x rate. [RT-safe] */
float fl_zdf_os2x_down_sample(fl_zdf_os2x_ch_t *ch, float in_even, float in_odd);

/** Process mono (`buf_r == NULL`) or stereo block through ZDF filter(s) with
 * selective 2x polyphase IIR halfband oversampling (zero heap, FTZ/DAZ). [RT-safe] */
void  fl_zdf_os2x_process_block(fl_zdf_os2x_t *os,
                                fl_zdf_filter_t *flt_l,
                                fl_zdf_filter_t *flt_r,
                                float *buf_l, float *buf_r,
                                uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ZDF_OVERSAMPLE_H */
