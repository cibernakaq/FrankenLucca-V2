/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Lossless bounds-checked FLZ1 (byte-token RLE + LZSS) state/pack codec.
 * Format:
 *   Header (16 B LE): magic "FLZ1", u16 version(1), u16 flags(0), u32 raw_len, u32 crc32.
 *   Stream tokens:
 *     0x00..0x7F : literal run of (tok + 1) raw bytes (1..128)
 *     0x80..0xBF : RLE run of ((tok & 0x3F) + 3) copies of next 1 byte (3..66)
 *     0xC0..0xFF : back-ref match of ((tok & 0x3F) + 3) bytes at u16 offset (1..65535) */

#include "fl_v2/fl_compress.h"
#include "lzfse.h"

#include <stdlib.h>
#include <string.h>

#define FL_COMPRESS_MAX_RAW_LEN 0x10000000u

static uint32_t flz_crc32(const uint8_t *data, size_t len)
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

static void flz_wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void flz_wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static uint16_t flz_rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u));
}

static uint32_t flz_rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

size_t fl_compress_flz1(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap)
{
    size_t i = 0u, op = FL_COMPRESS_HEADER;
    if (src == NULL || dst == NULL || dst_cap < FL_COMPRESS_HEADER || src_len > 0x10000000u) {
        return 0u;
    }

    while (i < src_len) {
        /* Check RLE run first (up to 66 bytes). */
        size_t rle = 1u;
        while (i + rle < src_len && rle < 66u && src[i + rle] == src[i]) {
            rle++;
        }
        if (rle >= 3u) {
            if (op + 2u > dst_cap) { return 0u; }
            dst[op++] = (uint8_t)(0x80u | (uint8_t)(rle - 3u));
            dst[op++] = src[i];
            i += rle;
            continue;
        }

        /* Check bounded LZSS back-reference (window 4096 bytes, max len 66). */
        {
            size_t best_len = 0u, best_off = 0u;
            size_t win_start = (i > 4096u) ? (i - 4096u) : 0u;
            size_t cand;
            if (i + 3u <= src_len) {
                for (cand = i; cand > win_start; ) {
                    size_t off, mlen = 0u;
                    --cand;
                    if (src[cand] != src[i] || src[cand + 1u] != src[i + 1u] || src[cand + 2u] != src[i + 2u]) {
                        continue;
                    }
                    off = i - cand;
                    if (off == 0u || off > 65535u) { continue; }
                    while (i + mlen < src_len && mlen < 66u && src[cand + mlen] == src[i + mlen]) {
                        mlen++;
                    }
                    if (mlen > best_len) {
                        best_len = mlen;
                        best_off = off;
                        if (best_len >= 66u) { break; }
                    }
                }
            }
            if (best_len >= 4u) {
                if (op + 3u > dst_cap) { return 0u; }
                dst[op++] = (uint8_t)(0xC0u | (uint8_t)(best_len - 3u));
                flz_wr16(dst + op, (uint16_t)best_off);
                op += 2u;
                i += best_len;
                continue;
            }
        }

        /* Otherwise emit literal run (1..128 bytes). */
        {
            size_t lit_start = i;
            size_t lit_len = 0u;
            while (i + lit_len < src_len && lit_len < 128u) {
                if (lit_len > 0u && i + lit_len + 3u <= src_len &&
                    src[i + lit_len] == src[i + lit_len + 1u] &&
                    src[i + lit_len] == src[i + lit_len + 2u]) {
                    break;
                }
                lit_len++;
            }
            if (op + 1u + lit_len > dst_cap) { return 0u; }
            dst[op++] = (uint8_t)(lit_len - 1u);
            memcpy(dst + op, src + lit_start, lit_len);
            op += lit_len;
            i += lit_len;
        }
    }

    memcpy(dst, FL_COMPRESS_MAGIC, 4u);
    flz_wr16(dst + 4u, (uint16_t)FL_COMPRESS_VERSION);
    flz_wr16(dst + 6u, 0u);
    flz_wr32(dst + 8u, (uint32_t)src_len);
    flz_wr32(dst + 12u, flz_crc32(src, src_len));
    return op;
}

fl_compress_status_t fl_decompress_flz1(const uint8_t *src, size_t src_len,
                                        uint8_t *dst, size_t dst_cap, size_t *out_len)
{
    uint16_t ver;
    uint32_t raw_len, expected_crc;
    size_t ip = FL_COMPRESS_HEADER, op = 0u;

    if (src == NULL || dst == NULL) { return FL_CMP_ERR_NULL; }
    if (src_len < FL_COMPRESS_HEADER) { return FL_CMP_ERR_SIZE; }
    if (memcmp(src, FL_COMPRESS_MAGIC, 4u) != 0) { return FL_CMP_ERR_MAGIC; }
    ver = flz_rd16(src + 4u);
    if (ver != FL_COMPRESS_VERSION) { return FL_CMP_ERR_VERSION; }
    raw_len = flz_rd32(src + 8u);
    expected_crc = flz_rd32(src + 12u);
    if ((size_t)raw_len > dst_cap) { return FL_CMP_ERR_SIZE; }

    while (ip < src_len) {
        uint8_t tok = src[ip++];
        if (tok < 0x80u) {
            size_t len = (size_t)tok + 1u;
            if (ip + len > src_len || op + len > (size_t)raw_len) { return FL_CMP_ERR_CORRUPT; }
            memcpy(dst + op, src + ip, len);
            ip += len;
            op += len;
        } else if (tok < 0xC0u) {
            size_t len = (size_t)(tok & 0x3Fu) + 3u;
            uint8_t val;
            if (ip >= src_len || op + len > (size_t)raw_len) { return FL_CMP_ERR_CORRUPT; }
            val = src[ip++];
            memset(dst + op, val, len);
            op += len;
        } else {
            size_t len = (size_t)(tok & 0x3Fu) + 3u;
            size_t off, k;
            if (ip + 2u > src_len) { return FL_CMP_ERR_CORRUPT; }
            off = (size_t)flz_rd16(src + ip);
            ip += 2u;
            if (off == 0u || off > op || op + len > (size_t)raw_len) { return FL_CMP_ERR_CORRUPT; }
            for (k = 0u; k < len; ++k) {
                dst[op + k] = dst[op - off + k];
            }
            op += len;
        }
    }

    if (op != (size_t)raw_len) { return FL_CMP_ERR_CORRUPT; }
    if (flz_crc32(dst, op) != expected_crc) { return FL_CMP_ERR_CRC; }
    if (out_len != NULL) { *out_len = op; }
    return FL_CMP_OK;
}

/* Header (16 B LE): magic "FLLZ", u16 version(1), u16 flags(0), u32 raw_len, u32 crc32. */
size_t fl_compress_lzfse(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap)
{
    size_t payload_cap, cmp_len = 0u;
    uint32_t crc = 0u;

    if (dst == NULL || dst_cap < FL_COMPRESS_HEADER || src_len > FL_COMPRESS_MAX_RAW_LEN) {
        return 0u;
    }
    if (src == NULL && src_len > 0u) {
        return 0u;
    }

    payload_cap = dst_cap - FL_COMPRESS_HEADER;
    if (src_len > 0u) {
        size_t scratch_sz;
        void *scratch;
        if (payload_cap == 0u) {
            return 0u;
        }
        scratch_sz = lzfse_encode_scratch_size();
        if (scratch_sz == SIZE_MAX) {
            return 0u;
        }
        scratch = malloc(scratch_sz + 1u);
        if (scratch == NULL) {
            return 0u;
        }
        cmp_len = lzfse_encode_buffer(dst + FL_COMPRESS_HEADER, payload_cap,
                                      src, src_len, scratch);
        free(scratch);
        if (cmp_len == 0u || cmp_len > payload_cap) {
            return 0u;
        }
        crc = flz_crc32(src, src_len);
    }

    memcpy(dst, FL_COMPRESS_LZFSE_MAGIC, 4u);
    flz_wr16(dst + 4u, (uint16_t)FL_COMPRESS_VERSION);
    flz_wr16(dst + 6u, 0u);
    flz_wr32(dst + 8u, (uint32_t)src_len);
    flz_wr32(dst + 12u, crc);
    return FL_COMPRESS_HEADER + cmp_len;
}

fl_compress_status_t fl_decompress_lzfse(const uint8_t *src, size_t src_len,
                                         uint8_t *dst, size_t dst_cap, size_t *out_len)
{
    uint16_t ver, flags;
    uint32_t raw_len, expected_crc;
    size_t payload_len, decoded, scratch_sz;
    void *scratch;

    if (src == NULL || dst == NULL) { return FL_CMP_ERR_NULL; }
    if (src_len < FL_COMPRESS_HEADER) { return FL_CMP_ERR_SIZE; }
    if (memcmp(src, FL_COMPRESS_LZFSE_MAGIC, 4u) != 0) { return FL_CMP_ERR_MAGIC; }
    ver = flz_rd16(src + 4u);
    flags = flz_rd16(src + 6u);
    if (ver != FL_COMPRESS_VERSION || flags != 0u) { return FL_CMP_ERR_VERSION; }
    raw_len = flz_rd32(src + 8u);
    expected_crc = flz_rd32(src + 12u);
    if (raw_len > FL_COMPRESS_MAX_RAW_LEN || (size_t)raw_len > dst_cap) {
        return FL_CMP_ERR_SIZE;
    }

    payload_len = src_len - FL_COMPRESS_HEADER;
    if (raw_len == 0u) {
        if (payload_len != 0u) { return FL_CMP_ERR_CORRUPT; }
        if (expected_crc != 0u) { return FL_CMP_ERR_CRC; }
        if (out_len != NULL) { *out_len = 0u; }
        return FL_CMP_OK;
    }
    if (payload_len == 0u) { return FL_CMP_ERR_CORRUPT; }

    scratch_sz = lzfse_decode_scratch_size();
    if (scratch_sz == SIZE_MAX) { return FL_CMP_ERR_SIZE; }
    scratch = malloc(scratch_sz + 1u);
    if (scratch == NULL) { return FL_CMP_ERR_SIZE; }
    decoded = lzfse_decode_buffer(dst, (size_t)raw_len,
                                  src + FL_COMPRESS_HEADER, payload_len, scratch);
    free(scratch);

    if (decoded != (size_t)raw_len) { return FL_CMP_ERR_CORRUPT; }
    if (flz_crc32(dst, (size_t)raw_len) != expected_crc) { return FL_CMP_ERR_CRC; }
    if (out_len != NULL) { *out_len = decoded; }
    return FL_CMP_OK;
}
