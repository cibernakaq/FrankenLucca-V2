/* SPDX-License-Identifier: Apache-2.0 */
/* FLM2 Meta-Preset bundle (FLV2 core state + optional FLS2 seq pattern + CRC-32). */

#ifndef FL_V2_META_PRESET_H
#define FL_V2_META_PRESET_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_presets.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_tlv.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_META_MAGIC_BYTES  "FLM2"
#define FL_META_VERSION      1u
#define FL_META_NAME_LEN     32u
#define FL_META_FLAG_HAS_SEQ (1u << 0)
#define FL_META_FACTORY_COUNT 16u

typedef struct fl_meta_preset_info {
    char     name[FL_META_NAME_LEN];
    uint8_t  category; /* fl_preset_category_t */
    uint8_t  flags;    /* FL_META_FLAG_* */
    uint16_t preset_id;
    uint32_t seed;
} fl_meta_preset_info_t;

/* Save/load versioned FLM2 bundle containing FLV2 core TLV + optional FLS2 seq TLV. */
size_t fl_meta_preset_save(const fl_core_t *core, const fl_seq_t *seq,
                           const fl_meta_preset_info_t *info,
                           uint8_t *buf, size_t capacity);

/** Schema-validated serializer/parser `fl_meta_preset_load`. [Control thread] */
fl_tlv_status_t fl_meta_preset_load(fl_core_t *core, fl_seq_t *seq,
                                    const uint8_t *buf, size_t len,
                                    fl_meta_preset_info_t *out_info);

/* 16 curated factory Meta-Presets pairing sound engines with GEN LAB + 17 trig conds. */
uint32_t fl_meta_preset_factory_count(void);
const fl_meta_preset_info_t *fl_meta_preset_factory_info(uint32_t index);
int fl_meta_preset_apply_factory(fl_core_t *core, fl_seq_t *seq, uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_META_PRESET_H */
