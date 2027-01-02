/* SPDX-License-Identifier: Apache-2.0 */
/* Versioned little-endian TLV state encoder/decoder with CRC-32 (Law #7).
 * Zero raw struct memcpy; strict bounds, enum, and isfinite() validation. */

#ifndef FL_V2_TLV_H
#define FL_V2_TLV_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_auto_lane.h"
#include "fl_v2/fl_deep_parity.h"
#include "fl_v2/fl_env.h"
#include "fl_v2/fl_organic_mod.h"
#include "fl_v2/fl_params.h"
#include "fl_v2/fl_smat.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_TLV_MAGIC_BYTES  "FLV2"
#define FL_TLV_HEADER_BYTES 16u
#define FL_TLV_VERSION      1u

#define FL_TLV_TAG_PARAM_F32    0x0001u
#define FL_TLV_TAG_SMAT_SLOT    0x0002u
#define FL_TLV_TAG_MSEG_NODE    0x0003u
#define FL_TLV_TAG_SMAT_SLOT_EX 0x0004u
#define FL_TLV_TAG_SEND_CFG     0x0005u
#define FL_TLV_TAG_ARP_CFG      0x0006u
#define FL_TLV_TAG_SLOPE_CFG    0x0007u
#define FL_TLV_TAG_SMAT_SLEW    0x0008u
#define FL_TLV_TAG_MOTION_LANE  0x0010u
#define FL_TLV_TAG_AUTO_LANE    0x0011u
#define FL_TLV_TAG_PLAY_ARTIC   0x0012u
#define FL_TLV_TAG_FLAV_LOCK    0x0013u
#define FL_TLV_TAG_DEEP_PARITY  0x0018u
#define FL_TLV_TAG_ORGANIC_MOD  0x0019u
#define FL_TLV_TAG_GEN_PRO_ARCH 0x001Au
#define FL_TLV_TAG_SCENE_MATRIX 0x001Bu

typedef enum fl_tlv_status {
    FL_TLV_OK                      = 0,
    FL_TLV_ERR_NULL                = 1,
    FL_TLV_ERR_BUFFER_TOO_SMALL    = 2,
    FL_TLV_ERR_BAD_MAGIC           = 3,
    FL_TLV_ERR_UNSUPPORTED_VERSION = 4,
    FL_TLV_ERR_TRUNCATED           = 5,
    FL_TLV_ERR_BAD_CRC             = 6,
    FL_TLV_ERR_BAD_RECORD_LEN      = 7,
    FL_TLV_ERR_NON_FINITE          = 8,
    FL_TLV_ERR_INVALID_ENUM        = 9,
    FL_TLV_ERR_OUT_OF_RANGE        = 10
} fl_tlv_status_t;

typedef struct fl_tlv_snapshot {
    float          params[FL_PARAM_COUNT];
    fl_smat_t      smat;
    fl_mseg_node_t mseg_nodes[FL_MSEG_MAX_NODES];
    uint32_t       mseg_node_count;
    uint8_t        has_ext;
    uint8_t        arp_enabled;
    uint8_t        arp_mode;
    uint8_t        arp_octaves;
    uint8_t        arp_latch;
    uint8_t        arp_div_idx;
    uint8_t        arp_ratchet;
    uint8_t        arp_euclid_k;
    uint8_t        arp_euclid_n;
    float          arp_bpm;
    float          arp_gate_pct;
    float          arp_swing;
    float          send_lvl[3];
    uint8_t        slope_mode;
    float          slope_rate_hz;
    float          slope_shape;
    float          slope_curve;
    float          slope_smooth;
    float          slope_shift;
    uint8_t        has_motion;
    uint8_t        motion_enabled[2];
    uint8_t        motion_length[2];
    float          motion_div_beats[2];
    float          motion_smooth[2];
    float          motion_steps[2][16];
    uint8_t        has_auto_lane;
    uint8_t        auto_enabled;
    uint8_t        auto_target_param_id;
    float          auto_rate_bars;
    float          auto_points[FL_AUTO_LANE_POINTS];
    uint8_t        has_play_artic;
    uint8_t        pa_bytes[12];
    float          pa_strike_pos;
    uint8_t        flav_lock_count;
    uint8_t        flav_lock_notes[16];
    float          flav_lock_vals[16][5]; /* cutoff_oct, detune_ct, macro0, pan, gain_db */
    uint8_t        has_deep_parity;
    uint8_t        has_organic_mod;
    uint8_t        rsv_v28[2];
    fl_deep_parity_state_t deep_parity;
    float          organic_tide_rates[FL_TIDE_COUNT];
} fl_tlv_snapshot_t;

/** Schema-validated serializer/parser `fl_tlv_crc32`. [Control thread] */
uint32_t        fl_tlv_crc32(const uint8_t *data, size_t len);
size_t          fl_tlv_encode_snapshot(const fl_tlv_snapshot_t *snap, uint8_t *buf, size_t capacity);
fl_tlv_status_t fl_tlv_decode_snapshot(const uint8_t *buf, size_t len, fl_tlv_snapshot_t *out_snap);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_TLV_H */
