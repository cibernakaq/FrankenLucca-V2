/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave G4 QA: FLZ1 lossless state/pack compression roundtrip, ratio & tamper tests. */

#include "fl_v2/fl_compress.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t raw[4096], cmp[4608], dec[4096];
    size_t i, cmp_len, dec_len = 0u;

    /* Representative TLV-like payload with repeating blocks & zero runs. */
    for (i = 0u; i < sizeof(raw); ++i) {
        if ((i % 64u) < 40u) { raw[i] = 0u; }
        else { raw[i] = (uint8_t)((i % 16u) * 13u + 5u); }
    }

    cmp_len = fl_compress_flz1(raw, sizeof(raw), cmp, sizeof(cmp));
    if (cmp_len == 0u || cmp_len >= sizeof(raw) / 2u) {
        fprintf(stderr, "FAIL: FLZ1 compression failed or poor ratio (cmp=%zu raw=%zu)\n",
                cmp_len, sizeof(raw));
        return 1;
    }
    if (fl_decompress_flz1(cmp, cmp_len, dec, sizeof(dec), &dec_len) != FL_CMP_OK ||
        dec_len != sizeof(raw) || memcmp(raw, dec, sizeof(raw)) != 0) {
        fprintf(stderr, "FAIL: FLZ1 roundtrip mismatch\n");
        return 1;
    }

    /* Tamper check: CRC header reject, stream corrupt reject & bounds reject. */
    cmp[12] ^= 0x33u;
    if (fl_decompress_flz1(cmp, cmp_len, dec, sizeof(dec), &dec_len) != FL_CMP_ERR_CRC) {
        fprintf(stderr, "FAIL: FLZ1 CRC tamper not rejected\n");
        return 1;
    }
    cmp[12] ^= 0x33u;
    cmp[cmp_len - 1u] ^= 0x33u;
    {
        fl_compress_status_t st = fl_decompress_flz1(cmp, cmp_len, dec, sizeof(dec), &dec_len);
        if (st != FL_CMP_ERR_CRC && st != FL_CMP_ERR_CORRUPT) {
            fprintf(stderr, "FAIL: FLZ1 stream tamper not rejected (st=%d)\n", (int)st);
            return 1;
        }
    }
    if (fl_decompress_flz1(cmp, 4u, dec, sizeof(dec), &dec_len) != FL_CMP_ERR_SIZE) {
        return 1;
    }
    cmp[0] = 'X';
    if (fl_decompress_flz1(cmp, cmp_len, dec, sizeof(dec), &dec_len) != FL_CMP_ERR_MAGIC) {
        return 1;
    }

    printf("PASS: test_compress_flz1 (%zu -> %zu bytes, ratio=%.1f%%, roundtrip+tamper OK)\n",
           sizeof(raw), cmp_len, 100.0 * (double)cmp_len / (double)sizeof(raw));
    return 0;
}
