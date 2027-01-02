/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave G4 / v2.9.0 QA: FLZ1 & FLLZ/LZFSE lossless compression roundtrip, ratio & tamper tests. */

#include "fl_v2/fl_compress.h"

#include <stdio.h>
#include <string.h>

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return x;
}

static int test_lzfse(void)
{
    static uint8_t large_raw[16384], large_cmp[17408], large_dec[16384];
    static uint8_t rand_raw[8192], rand_cmp[8704], rand_dec[8192];
    uint8_t small_raw[17], small_cmp[64], small_dec[17];
    uint8_t empty_cmp[32], empty_dec[1];
    size_t i, cmp_len, dec_len = 0u;
    uint32_t rng = 0x13579BDFu;
    fl_compress_status_t st;

    /* 1. Empty buffer roundtrip + tamper checks. */
    cmp_len = fl_compress_lzfse(NULL, 0u, empty_cmp, sizeof(empty_cmp));
    if (cmp_len != FL_COMPRESS_HEADER) {
        fprintf(stderr, "FAIL: LZFSE empty compress returned %zu\n", cmp_len);
        return 1;
    }
    dec_len = 99u;
    if (fl_decompress_lzfse(empty_cmp, cmp_len, empty_dec, 0u, &dec_len) != FL_CMP_OK ||
        dec_len != 0u) {
        fprintf(stderr, "FAIL: LZFSE empty roundtrip failed\n");
        return 1;
    }
    empty_cmp[cmp_len] = 0xAAu;
    if (fl_decompress_lzfse(empty_cmp, cmp_len + 1u, empty_dec, 0u, &dec_len) != FL_CMP_ERR_CORRUPT) {
        fprintf(stderr, "FAIL: LZFSE empty trailing byte not rejected\n");
        return 1;
    }
    empty_cmp[12] ^= 0x01u;
    if (fl_decompress_lzfse(empty_cmp, cmp_len, empty_dec, 0u, &dec_len) != FL_CMP_ERR_CRC) {
        fprintf(stderr, "FAIL: LZFSE empty CRC tamper not rejected\n");
        return 1;
    }

    /* 2. Small buffer (< LZVN threshold -> uncompressed block fallback). */
    for (i = 0u; i < sizeof(small_raw); ++i) {
        small_raw[i] = (uint8_t)(0x41u + (i % 7u));
    }
    cmp_len = fl_compress_lzfse(small_raw, sizeof(small_raw), small_cmp, sizeof(small_cmp));
    if (cmp_len == 0u ||
        fl_decompress_lzfse(small_cmp, cmp_len, small_dec, sizeof(small_dec), &dec_len) != FL_CMP_OK ||
        dec_len != sizeof(small_raw) || memcmp(small_raw, small_dec, sizeof(small_raw)) != 0) {
        fprintf(stderr, "FAIL: LZFSE small roundtrip failed\n");
        return 1;
    }

    /* 3. Large repetitive TLV-like buffer (exercises full LZFSE FSE path). */
    size_t large_cmp_len;
    for (i = 0u; i < sizeof(large_raw); ++i) {
        if ((i % 64u) < 40u) { large_raw[i] = 0u; }
        else { large_raw[i] = (uint8_t)((i % 16u) * 13u + 5u); }
    }
    cmp_len = fl_compress_lzfse(large_raw, sizeof(large_raw), large_cmp, sizeof(large_cmp));
    large_cmp_len = cmp_len;
    if (cmp_len == 0u || cmp_len >= sizeof(large_raw) / 2u) {
        fprintf(stderr, "FAIL: LZFSE large compress failed or poor ratio (cmp=%zu raw=%zu)\n",
                cmp_len, sizeof(large_raw));
        return 1;
    }
    if (fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len) != FL_CMP_OK ||
        dec_len != sizeof(large_raw) || memcmp(large_raw, large_dec, sizeof(large_raw)) != 0) {
        fprintf(stderr, "FAIL: LZFSE large roundtrip mismatch\n");
        return 1;
    }

    /* 4. Reject insufficient dst_cap on compress & decompress. */
    if (fl_compress_lzfse(large_raw, sizeof(large_raw), large_cmp, FL_COMPRESS_HEADER - 1u) != 0u) {
        fprintf(stderr, "FAIL: LZFSE compress accepted undersized dst_cap\n");
        return 1;
    }
    if (fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_raw) - 1u, &dec_len) != FL_CMP_ERR_SIZE) {
        fprintf(stderr, "FAIL: LZFSE decompress accepted undersized dst_cap\n");
        return 1;
    }

    /* 5. Tamper checks: magic, version, flags, length, CRC, truncated, payload bitflip. */
    large_cmp[0] = 'X';
    if (fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len) != FL_CMP_ERR_MAGIC) {
        fprintf(stderr, "FAIL: LZFSE magic tamper not rejected\n");
        return 1;
    }
    large_cmp[0] = 'F';

    large_cmp[4] ^= 0x02u;
    if (fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len) != FL_CMP_ERR_VERSION) {
        fprintf(stderr, "FAIL: LZFSE version tamper not rejected\n");
        return 1;
    }
    large_cmp[4] ^= 0x02u;

    large_cmp[6] ^= 0x01u;
    if (fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len) != FL_CMP_ERR_VERSION) {
        fprintf(stderr, "FAIL: LZFSE flags tamper not rejected\n");
        return 1;
    }
    large_cmp[6] ^= 0x01u;

    /* Length mismatch: claim 1 more byte (> dst_cap) -> FL_CMP_ERR_SIZE. */
    large_cmp[8] ^= 0x01u;
    st = fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len);
    if (st != FL_CMP_ERR_SIZE) {
        fprintf(stderr, "FAIL: LZFSE length+1 tamper not rejected with SIZE (st=%d)\n", (int)st);
        return 1;
    }
    large_cmp[8] ^= 0x01u;

    /* Length mismatch: claim fewer bytes than encoded (16384 -> 16383). */
    {
        uint8_t saved8 = large_cmp[8], saved9 = large_cmp[9];
        large_cmp[8] = 0xFFu;
        large_cmp[9] = 0x3Fu;
        st = fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len);
        large_cmp[8] = saved8;
        large_cmp[9] = saved9;
        if (st != FL_CMP_ERR_CRC && st != FL_CMP_ERR_CORRUPT) {
            fprintf(stderr, "FAIL: LZFSE shorter length tamper not rejected (st=%d)\n", (int)st);
            return 1;
        }
    }

    /* Length overflow beyond dst_cap. */
    large_cmp[11] = 0x7Fu;
    if (fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len) != FL_CMP_ERR_SIZE) {
        fprintf(stderr, "FAIL: LZFSE huge raw_len not rejected\n");
        return 1;
    }
    large_cmp[11] = 0x00u;

    /* CRC tamper. */
    large_cmp[12] ^= 0x5Au;
    if (fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len) != FL_CMP_ERR_CRC) {
        fprintf(stderr, "FAIL: LZFSE CRC tamper not rejected\n");
        return 1;
    }
    large_cmp[12] ^= 0x5Au;

    /* Truncated header and truncated payload. */
    if (fl_decompress_lzfse(large_cmp, 4u, large_dec, sizeof(large_dec), &dec_len) != FL_CMP_ERR_SIZE) {
        fprintf(stderr, "FAIL: LZFSE short header not rejected\n");
        return 1;
    }
    st = fl_decompress_lzfse(large_cmp, FL_COMPRESS_HEADER, large_dec, sizeof(large_dec), &dec_len);
    if (st != FL_CMP_ERR_CORRUPT) {
        fprintf(stderr, "FAIL: LZFSE empty payload not rejected (st=%d)\n", (int)st);
        return 1;
    }
    st = fl_decompress_lzfse(large_cmp, cmp_len - 5u, large_dec, sizeof(large_dec), &dec_len);
    if (st != FL_CMP_ERR_CORRUPT && st != FL_CMP_ERR_CRC) {
        fprintf(stderr, "FAIL: LZFSE truncated payload not rejected (st=%d)\n", (int)st);
        return 1;
    }

    /* Payload bitflip. */
    large_cmp[FL_COMPRESS_HEADER + (cmp_len - FL_COMPRESS_HEADER) / 2u] ^= 0x33u;
    st = fl_decompress_lzfse(large_cmp, cmp_len, large_dec, sizeof(large_dec), &dec_len);
    if (st != FL_CMP_ERR_CORRUPT && st != FL_CMP_ERR_CRC) {
        fprintf(stderr, "FAIL: LZFSE payload tamper not rejected (st=%d)\n", (int)st);
        return 1;
    }

    /* 6. Incompressible random buffer roundtrip (uncompressed block fallback). */
    for (i = 0u; i < sizeof(rand_raw); ++i) {
        rand_raw[i] = (uint8_t)(xorshift32(&rng) & 0xFFu);
    }
    cmp_len = fl_compress_lzfse(rand_raw, sizeof(rand_raw), rand_cmp, sizeof(rand_cmp));
    if (cmp_len == 0u ||
        fl_decompress_lzfse(rand_cmp, cmp_len, rand_dec, sizeof(rand_dec), &dec_len) != FL_CMP_OK ||
        dec_len != sizeof(rand_raw) || memcmp(rand_raw, rand_dec, sizeof(rand_raw)) != 0) {
        fprintf(stderr, "FAIL: LZFSE random roundtrip failed\n");
        return 1;
    }

    printf("PASS: test_compress_lzfse (empty, small, large 16KB->%zu bytes, rand 8KB->%zu bytes, tamper OK)\n",
           large_cmp_len, cmp_len);
    return 0;
}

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
    return test_lzfse();
}
