/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Lossless bounds-checked FLZ1 (LZSS + RLE) state/pack compressor.
 * Magic "FLZ1", uncompressed length, IEEE 802.3 CRC-32, zero globals, zero heap. */

#ifndef FL_V2_COMPRESS_H
#define FL_V2_COMPRESS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_COMPRESS_MAGIC       "FLZ1"
#define FL_COMPRESS_LZFSE_MAGIC "FLLZ"
#define FL_COMPRESS_VERSION     1u
#define FL_COMPRESS_HEADER      16u

typedef enum fl_compress_status {
    FL_CMP_OK          = 0,
    FL_CMP_ERR_NULL    = -1,
    FL_CMP_ERR_SIZE    = -2,
    FL_CMP_ERR_MAGIC   = -3,
    FL_CMP_ERR_VERSION = -4,
    FL_CMP_ERR_CRC     = -5,
    FL_CMP_ERR_CORRUPT = -6
} fl_compress_status_t;

/* Compress src[0..src_len) into dst[0..dst_cap). Returns compressed size, or 0 on error. */
size_t fl_compress_flz1(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap);

/* Decompress src[0..src_len) into dst[0..dst_cap). Sets *out_len on success. */
fl_compress_status_t fl_decompress_flz1(const uint8_t *src, size_t src_len,
                                        uint8_t *dst, size_t dst_cap, size_t *out_len);

/* Compress src[0..src_len) using Apple LZFSE (BSD-3-Clause) with 16-byte FLLZ header + CRC-32.
 * Control-thread only (allocates/frees scratch workspace). Returns compressed size, or 0 on error. */
size_t fl_compress_lzfse(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap);

/* Decompress FLLZ/LZFSE src[0..src_len) into dst[0..dst_cap). Sets *out_len on success.
 * Control-thread only (allocates/frees scratch workspace). */
fl_compress_status_t fl_decompress_lzfse(const uint8_t *src, size_t src_len,
                                         uint8_t *dst, size_t dst_cap, size_t *out_len);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_COMPRESS_H */
