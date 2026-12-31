/* SPDX-License-Identifier: Apache-2.0 */
/* Versioned little-endian TLV state encoder/decoder with CRC-32 (Law #7).
 * Zero raw struct memcpy; strict bounds, enum, and isfinite() validation. */

#ifndef FL_V2_TLV_H
#define FL_V2_TLV_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_env.h"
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
} fl_tlv_snapshot_t;

uint32_t        fl_tlv_crc32(const uint8_t *data, size_t len);
size_t          fl_tlv_encode_snapshot(const fl_tlv_snapshot_t *snap, uint8_t *buf, size_t capacity);
fl_tlv_status_t fl_tlv_decode_snapshot(const uint8_t *buf, size_t len, fl_tlv_snapshot_t *out_snap);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_TLV_H */
