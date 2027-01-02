/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* VITALIS Deep Wavetable Toolkit: Audio->WT (USR1..4), 32-pt Wave Lines, 64-bar Harmonic Editor. */

#ifndef FL_V2_ENG_VITALIS_EXT_H
#define FL_V2_ENG_VITALIS_EXT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_VTL_WT_SIZE      2048u
#define FL_VTL_USR_SLOTS    4u
#define FL_VTL_WAVELINE_PTS 32u
#define FL_VTL_HARMONICS    64u

typedef struct fl_vitalis_ext_bank {
    float usr_wt[FL_VTL_USR_SLOTS][FL_VTL_WT_SIZE];
    float waveline_pts[FL_VTL_WAVELINE_PTS];
    float harmonics[FL_VTL_HARMONICS];
    uint8_t usr_valid[FL_VTL_USR_SLOTS];
} fl_vitalis_ext_bank_t;

void fl_vitalis_ext_init(fl_vitalis_ext_bank_t *bank);
int  fl_vitalis_ext_audio_to_wt(fl_vitalis_ext_bank_t *bank, uint32_t slot,
                                const float *audio, uint32_t len);
int  fl_vitalis_ext_build_waveline(fl_vitalis_ext_bank_t *bank, uint32_t slot,
                                   const float pts32[FL_VTL_WAVELINE_PTS]);
int  fl_vitalis_ext_build_harmonics(fl_vitalis_ext_bank_t *bank, uint32_t slot,
                                    const float amps64[FL_VTL_HARMONICS]);
/** Box-downsample a 2048-pt user wavetable into a DC-free 256-pt render table. [RT-safe] */
void fl_vitalis_ext_downsample_256(const float src[FL_VTL_WT_SIZE], float dst[256]);
/** Morph `dst[0..n)` toward `usr[0..n)` by `mix_01` (finite/clamped). [RT-safe] */
void fl_vitalis_ext_morph_wt(float *dst, const float *usr, uint32_t n, float mix_01);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ENG_VITALIS_EXT_H */
