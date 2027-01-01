/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Schema-validated FLC1 MIDI CC Learn TLV persistence (IEEE 802.3 CRC-32).
 * Zero globals, zero heap allocation, bounds/range checked. */

#ifndef FL_V2_CC_LEARN_H
#define FL_V2_CC_LEARN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_CC_LEARN_MAGIC   "FLC1"
#define FL_CC_LEARN_VERSION 1u
#define FL_CC_LEARN_MAX     64u

typedef struct fl_cc_binding {
    uint8_t  channel;   /* 0..15, or 0xFF = OMNI */
    uint8_t  cc_number; /* 0..127 */
    uint16_t param_id;  /* fl_param_id_t */
    float    min_val;
    float    max_val;
} fl_cc_binding_t;

typedef struct fl_cc_learn_table {
    uint32_t        count;
    fl_cc_binding_t items[FL_CC_LEARN_MAX];
} fl_cc_learn_table_t;

typedef enum fl_cc_tlv_status {
    FL_CC_TLV_OK          = 0,
    FL_CC_TLV_ERR_NULL    = -1,
    FL_CC_TLV_ERR_SIZE    = -2,
    FL_CC_TLV_ERR_MAGIC   = -3,
    FL_CC_TLV_ERR_VERSION = -4,
    FL_CC_TLV_ERR_CRC     = -5,
    FL_CC_TLV_ERR_RANGE   = -6
} fl_cc_tlv_status_t;

/** Core API `fl_cc_learn_clear` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void fl_cc_learn_clear(fl_cc_learn_table_t *tbl);
int  fl_cc_learn_bind(fl_cc_learn_table_t *tbl, uint8_t channel, uint8_t cc_number,
                      uint16_t param_id, float min_val, float max_val);
/** Core API `fl_cc_learn_resolve` (see header contract & docs/ACADEMIC_REFERENCES.md). */
int  fl_cc_learn_resolve(const fl_cc_learn_table_t *tbl, uint8_t channel, uint8_t cc_number,
                         uint8_t cc_value, uint16_t *out_param_id, float *out_val);

/** Schema-validated serializer/parser `fl_cc_learn_save_tlv`. [Control thread] */
size_t             fl_cc_learn_save_tlv(const fl_cc_learn_table_t *tbl, uint8_t *buf, size_t cap);
fl_cc_tlv_status_t fl_cc_learn_load_tlv(fl_cc_learn_table_t *tbl, const uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_CC_LEARN_H */
