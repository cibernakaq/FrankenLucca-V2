/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Modular FX enum & shared DSP parameter/state definitions split from fl_fx.h (<= 800 LOC). */
#ifndef FL_V2_FX_TYPES_H
#define FL_V2_FX_TYPES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_fx_type {
    FL_FX_BYPASS        = 0,
    FL_FX_DISPR         = 1,
    FL_FX_DYNEQ         = 2,
    FL_FX_TUBE_RACK     = 3,
    FL_FX_FEM_3D        = 4,
    FL_FX_SPFRZ         = 5,
    FL_FX_HTUNE         = 6,
    FL_FX_AMBI_VBAP     = 7,
    FL_FX_FDN8_REVERB   = 8,
    FL_FX_BBD_MOD       = 9,
    FL_FX_TAPE_DELAY    = 10,
    FL_FX_OTT3B         = 11,
    FL_FX_UPOLS_CONV    = 12,
    FL_FX_EQ4B          = 13,
    FL_FX_BUS_COMP      = 14,
    FL_FX_BITCRUSH      = 15,
    FL_FX_RING_HILB     = 16,
    FL_FX_TRANSIENT     = 17,
    FL_FX_ROTARY        = 18,
    FL_FX_MS_WIDTH      = 19,
    FL_FX_PHASER_ST     = 20,
    FL_FX_FLANGER_TZ    = 21,
    FL_FX_CHORUS_DIM    = 22,
    FL_FX_PINGPONG      = 23,
    FL_FX_SHIMMER       = 24,
    FL_FX_HOUSEHOLDER   = 25,
    FL_FX_VOCODER       = 26,
    FL_FX_WDF_DIODE     = 27,
    FL_FX_NN_PREAMP     = 28,
    FL_FX_PITCH_STR     = 29,
    FL_FX_GRAN_CLOUD    = 30,
    FL_FX_OVERDRIVE     = 31,
    FL_FX_FUZZ          = 32,
    FL_FX_WAVEFOLDER    = 33,
    FL_FX_AMP_CAB       = 34,
    FL_FX_EXCITER       = 35,
    FL_FX_SUB_BASS      = 36,
    FL_FX_ADAA_CLIP     = 37,
    FL_FX_TAPE_PLUS     = 38,
    FL_FX_AUTO_WAH      = 39,
    FL_FX_FORMANT       = 40,
    FL_FX_COMB          = 41,
    FL_FX_AUTOPAN_TREM  = 42,
    FL_FX_VIBRATO       = 43,
    FL_FX_STEP_GATE     = 44,
    FL_FX_FREQ_SHIFT    = 45,
    FL_FX_LOFI_VINYL    = 46,
    FL_FX_DE_ESSER      = 47,
    FL_FX_NOISE_GATE    = 48,
    FL_FX_MB_SAT        = 49,
    FL_FX_PAR_COMP      = 50,
    FL_FX_TRANSIENT_PRO = 51,
    FL_FX_STEREO_IMG    = 52,
    FL_FX_SPRING_REV    = 53,
    FL_FX_PLATE_DATT    = 54,
    FL_FX_REV_DELAY     = 55,
    FL_FX_JUNO_CHORUS   = 56,
    FL_FX_SPACE_ECHO    = 57,
    FL_FX_DUB_DELAY     = 58,
    FL_FX_914FB         = 59,
    FL_FX_MB_SPLT       = 60,
    FL_FX_MICRO_LOOP    = 61,
    FL_FX_TYPE_COUNT
} fl_fx_type_t;

/* Constants shared across FX DSP modules */
#define FL_DISPR_MAX_STAGES 32u
#define FL_DYNEQ_BANDS      8u
#define FL_FEM_MODES        16u
#define FL_FEM_CAVITIES     6u
#define FL_SPFRZ_BANDS      16u
#define FL_HT_BUF_LEN       1024u
#define FL_HT_BUF_MASK      (FL_HT_BUF_LEN - 1u)
#define FL_HT_WIN           256u
#define FL_LUFS_RING_N      30u
#define FL_LUFS_HIST_BINS   1000u
#define FL_FDN8_MAX_DLY     1536u
#define FL_BBD_MAX_DLY      2048u
#define FL_TDLY_MAX_SAMP    16384u
#define FL_CONV_IR_TAPS     256u
#define FL_VOC_BANDS        24u
#define FL_PP_MAX_SAMP      16384u
#define FL_ROT_MAX_SAMP     512u
#define FL_HAAS_MAX_SAMP    256u
#define FL_FLG_MAX_SAMP     1024u
#define FL_CHD_MAX_SAMP     2048u
#define FL_SHIM_MAX_DLY     1536u
#define FL_SHIM_PT_BUF      1024u
#define FL_HH_STAGES        4u
#define FL_HH_LINES         4u
#define FL_HH_MAX_DLY       512u
#define FL_PSTR_BUF         4096u
#define FL_GCLOUD_BUF       8192u
#define FL_GCLOUD_GRAINS    8u
#define FL_MLOOP_BUF_LEN    16384u

enum {
    FL_TUBE_OFF        = 0u,
    FL_TUBE_12AX7_WARM = 1u,
    FL_TUBE_EL34_PENT  = 2u,
    FL_TUBE_6L6_GRID   = 3u,
    FL_TUBE_STARVED    = 4u,
    FL_TUBE_CASCODE    = 5u,
    FL_TUBE_N
};

enum {
    FL_HR_MACRO_ABYSS    = 0u,
    FL_HR_MACRO_WARP     = 1u,
    FL_HR_MACRO_FRACTURE = 2u,
    FL_HR_MACRO_SPYRAL   = 3u,
    FL_HR_MACRO_N
};

enum {
    FL_CAV_VIOLIN      = 0u,
    FL_CAV_DREADNOUGHT = 1u,
    FL_CAV_BELL        = 2u,
    FL_CAV_ORGAN_PIPE  = 3u,
    FL_CAV_CONCERT     = 4u,
    FL_CAV_MARIMBA     = 5u
};

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_FX_TYPES_H */
