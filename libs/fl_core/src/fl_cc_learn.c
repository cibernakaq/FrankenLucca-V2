/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* FLC1 little-endian MIDI CC Learn TLV codec with IEEE 802.3 CRC-32. */

#include "fl_v2/fl_cc_learn.h"

#include <math.h>
#include <string.h>

#define FLC_HEADER_BYTES 12u
#define FLC_RECORD_BYTES 12u

static uint32_t flc_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int b;
    for (i = 0u; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static void wr_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void wr_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static uint16_t rd_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u));
}

static uint32_t rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

void fl_cc_learn_clear(fl_cc_learn_table_t *tbl)
{
    if (tbl != NULL) {
        memset(tbl, 0, sizeof(*tbl));
    }
}

int fl_cc_learn_bind(fl_cc_learn_table_t *tbl, uint8_t channel, uint8_t cc_number,
                     uint16_t param_id, float min_val, float max_val)
{
    uint32_t i;
    if (tbl == NULL || cc_number > 127u || (channel > 15u && channel != 0xFFu) ||
        !isfinite(min_val) || !isfinite(max_val)) {
        return 0;
    }
    for (i = 0u; i < tbl->count; ++i) {
        if (tbl->items[i].channel == channel && tbl->items[i].cc_number == cc_number) {
            tbl->items[i].param_id = param_id;
            tbl->items[i].min_val = min_val;
            tbl->items[i].max_val = max_val;
            return 1;
        }
    }
    if (tbl->count >= FL_CC_LEARN_MAX) {
        return 0;
    }
    tbl->items[tbl->count].channel = channel;
    tbl->items[tbl->count].cc_number = cc_number;
    tbl->items[tbl->count].param_id = param_id;
    tbl->items[tbl->count].min_val = min_val;
    tbl->items[tbl->count].max_val = max_val;
    tbl->count++;
    return 1;
}

int fl_cc_learn_resolve(const fl_cc_learn_table_t *tbl, uint8_t channel, uint8_t cc_number,
                        uint8_t cc_value, uint16_t *out_param_id, float *out_val)
{
    uint32_t i;
    if (tbl == NULL || cc_number > 127u || cc_value > 127u) {
        return 0;
    }
    for (i = 0u; i < tbl->count; ++i) {
        const fl_cc_binding_t *b = &tbl->items[i];
        if (b->cc_number == cc_number && (b->channel == 0xFFu || b->channel == channel)) {
            float t = (float)cc_value * (1.0f / 127.0f);
            if (out_param_id != NULL) { *out_param_id = b->param_id; }
            if (out_val != NULL) { *out_val = b->min_val + t * (b->max_val - b->min_val); }
            return 1;
        }
    }
    return 0;
}

size_t fl_cc_learn_save_tlv(const fl_cc_learn_table_t *tbl, uint8_t *buf, size_t cap)
{
    size_t total;
    uint32_t i, crc;
    if (tbl == NULL || buf == NULL || tbl->count > FL_CC_LEARN_MAX) {
        return 0u;
    }
    total = FLC_HEADER_BYTES + (size_t)tbl->count * FLC_RECORD_BYTES;
    if (cap < total) {
        return 0u;
    }
    memcpy(buf, FL_CC_LEARN_MAGIC, 4u);
    wr_u16(buf + 4u, (uint16_t)FL_CC_LEARN_VERSION);
    wr_u16(buf + 6u, (uint16_t)tbl->count);
    wr_u32(buf + 8u, 0u);
    for (i = 0u; i < tbl->count; ++i) {
        uint8_t *r = buf + FLC_HEADER_BYTES + (size_t)i * FLC_RECORD_BYTES;
        uint32_t min_bits = 0u, max_bits = 0u;
        memcpy(&min_bits, &tbl->items[i].min_val, 4u);
        memcpy(&max_bits, &tbl->items[i].max_val, 4u);
        r[0] = tbl->items[i].channel;
        r[1] = tbl->items[i].cc_number;
        wr_u16(r + 2u, tbl->items[i].param_id);
        wr_u32(r + 4u, min_bits);
        wr_u32(r + 8u, max_bits);
    }
    crc = flc_crc32(buf + FLC_HEADER_BYTES, (size_t)tbl->count * FLC_RECORD_BYTES);
    wr_u32(buf + 8u, crc);
    return total;
}

fl_cc_tlv_status_t fl_cc_learn_load_tlv(fl_cc_learn_table_t *tbl, const uint8_t *buf, size_t len)
{
    uint16_t ver, cnt;
    uint32_t expected_crc, actual_crc, i;
    size_t payload_len;
    fl_cc_learn_table_t tmp;

    if (tbl == NULL || buf == NULL) { return FL_CC_TLV_ERR_NULL; }
    if (len < FLC_HEADER_BYTES) { return FL_CC_TLV_ERR_SIZE; }
    if (memcmp(buf, FL_CC_LEARN_MAGIC, 4u) != 0) { return FL_CC_TLV_ERR_MAGIC; }
    ver = rd_u16(buf + 4u);
    if (ver != FL_CC_LEARN_VERSION) { return FL_CC_TLV_ERR_VERSION; }
    cnt = rd_u16(buf + 6u);
    if (cnt > FL_CC_LEARN_MAX) { return FL_CC_TLV_ERR_RANGE; }
    payload_len = (size_t)cnt * FLC_RECORD_BYTES;
    if (len != FLC_HEADER_BYTES + payload_len) { return FL_CC_TLV_ERR_SIZE; }
    expected_crc = rd_u32(buf + 8u);
    actual_crc = flc_crc32(buf + FLC_HEADER_BYTES, payload_len);
    if (actual_crc != expected_crc) { return FL_CC_TLV_ERR_CRC; }

    fl_cc_learn_clear(&tmp);
    for (i = 0u; i < (uint32_t)cnt; ++i) {
        const uint8_t *r = buf + FLC_HEADER_BYTES + (size_t)i * FLC_RECORD_BYTES;
        uint32_t min_bits = rd_u32(r + 4u);
        uint32_t max_bits = rd_u32(r + 8u);
        float min_v = 0.0f, max_v = 0.0f;
        memcpy(&min_v, &min_bits, 4u);
        memcpy(&max_v, &max_bits, 4u);
        if (!fl_cc_learn_bind(&tmp, r[0], r[1], rd_u16(r + 2u), min_v, max_v)) {
            return FL_CC_TLV_ERR_RANGE;
        }
    }
    *tbl = tmp;
    return FL_CC_TLV_OK;
}
