/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_tlv.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FUZZ_ITERS 10000u

static uint32_t fuzz_rng(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return x;
}

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static void resign_tlv_crc(uint8_t *buf, size_t total_len)
{
    uint32_t payload = (uint32_t)(total_len - FL_TLV_HEADER_BYTES);
    uint32_t crc;
    put_le32(buf + 8u, payload);
    crc = fl_tlv_crc32(buf + FL_TLV_HEADER_BYTES, (size_t)payload);
    put_le32(buf + 12u, crc);
}

#ifdef FL_V2_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fl_tlv_snapshot_t snap;
    (void)fl_tlv_decode_snapshot(data, size, &snap);
    return 0;
}
#else

static int test_roundtrip_and_forward_compat(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *src = fl_core_create(&cfg);
    fl_core_t *dst = fl_core_create(&cfg);
    uint8_t buf[4096];
    uint8_t ext[4096];
    size_t need;
    size_t written;
    fl_tlv_status_t st;
    uint32_t i;

    if (src == NULL || dst == NULL) {
        fl_core_destroy(src);
        fl_core_destroy(dst);
        return 0;
    }

    fl_core_set_param(src, FL_PARAM_MASTER_GAIN, 0.77f);
    fl_core_set_param(src, FL_PARAM_OSC_DETUNE_CENTS, -37.5f);
    fl_core_set_param(src, FL_PARAM_OSC_WAVEFORM, 2.0f);
    fl_core_set_param(src, FL_PARAM_OSC_PULSE_WIDTH, 0.28f);
    fl_core_set_param(src, FL_PARAM_ENV_ATTACK_MS, 25.0f);
    fl_core_set_param(src, FL_PARAM_ENV_SUSTAIN, 0.42f);
    fl_core_set_param(src, FL_PARAM_ENV_RELEASE_MS, 210.0f);
    fl_core_set_param(src, FL_PARAM_PORTAMENTO_MS, 45.0f);
    fl_core_set_param(src, FL_PARAM_LFO1_RATE_HZ, 6.25f);
    fl_core_set_param(src, FL_PARAM_MPE_PITCH_RANGE, 24.0f);
    (void)fl_core_set_smat_slot(src, 0u, FL_MOD_SRC_LFO1, FL_MOD_DST_PITCH_SEMITONES, FL_MOD_SRC_MOD_WHEEL, 0.35f);
    (void)fl_core_set_smat_slot(src, 5u, FL_MOD_SRC_MPE_PRESSURE, FL_MOD_DST_AMP_GAIN, FL_MOD_SRC_NONE, 0.8f);

    need = fl_core_save_state(src, NULL, 0u);
    if (need == 0u || need > sizeof(buf)) {
        fprintf(stderr, "FAIL: unexpected TLV size query (%lu)\n", (unsigned long)need);
        fl_core_destroy(src);
        fl_core_destroy(dst);
        return 0;
    }

    written = fl_core_save_state(src, buf, sizeof(buf));
    if (written != need) {
        fprintf(stderr, "FAIL: TLV written size mismatch (%lu != %lu)\n",
                (unsigned long)written, (unsigned long)need);
        fl_core_destroy(src);
        fl_core_destroy(dst);
        return 0;
    }

    st = fl_core_load_state(dst, buf, written);
    if (st != FL_TLV_OK) {
        fprintf(stderr, "FAIL: TLV round-trip load failed (%d)\n", (int)st);
        fl_core_destroy(src);
        fl_core_destroy(dst);
        return 0;
    }

    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        float a = fl_core_get_param(src, (fl_param_id_t)i);
        float b = fl_core_get_param(dst, (fl_param_id_t)i);
        if (fabsf(a - b) > 1.0e-6f) {
            fprintf(stderr, "FAIL: param %u mismatch after round-trip (%f != %f)\n",
                    i, (double)a, (double)b);
            fl_core_destroy(src);
            fl_core_destroy(dst);
            return 0;
        }
    }

    /* Forward compatibility: append unknown tag 0x7FFF with valid payload & CRC. */
    memcpy(ext, buf, written);
    put_le16(ext + written, 0x7FFFu);
    put_le16(ext + written + 2u, 4u);
    put_le32(ext + written + 4u, 0xDEADBEEFu);
    resign_tlv_crc(ext, written + 8u);
    if (fl_core_load_state(dst, ext, written + 8u) != FL_TLV_OK) {
        fprintf(stderr, "FAIL: unknown TLV tag should be skipped cleanly\n");
        fl_core_destroy(src);
        fl_core_destroy(dst);
        return 0;
    }

    fl_core_destroy(src);
    fl_core_destroy(dst);
    return 1;
}

static int test_error_rejections_and_fuzz(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    uint8_t base[4096];
    uint8_t work[4096];
    size_t base_len;
    fl_tlv_snapshot_t snap;
    uint32_t rng = 0x13579BDFu;
    uint32_t iter;

    if (core == NULL) {
        return 0;
    }

    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.33f);
    base_len = fl_core_save_state(core, base, sizeof(base));
    if (base_len == 0u || base_len > 2048u) {
        fl_core_destroy(core);
        return 0;
    }

    /* 1. Null / tiny buffer / bad magic / bad version / truncated / bad CRC. */
    if (fl_tlv_decode_snapshot(NULL, 32u, &snap) != FL_TLV_ERR_NULL ||
        fl_tlv_decode_snapshot(base, 4u, &snap) != FL_TLV_ERR_BUFFER_TOO_SMALL ||
        fl_tlv_decode_snapshot(base, base_len - 1u, &snap) != FL_TLV_ERR_TRUNCATED) {
        fprintf(stderr, "FAIL: basic TLV header checks failed\n");
        fl_core_destroy(core);
        return 0;
    }

    memcpy(work, base, base_len);
    work[0] = 'X';
    if (fl_tlv_decode_snapshot(work, base_len, &snap) != FL_TLV_ERR_BAD_MAGIC) {
        fprintf(stderr, "FAIL: bad magic not rejected\n");
        fl_core_destroy(core);
        return 0;
    }

    memcpy(work, base, base_len);
    put_le16(work + 4u, 99u);
    if (fl_tlv_decode_snapshot(work, base_len, &snap) != FL_TLV_ERR_UNSUPPORTED_VERSION) {
        fprintf(stderr, "FAIL: unsupported version not rejected\n");
        fl_core_destroy(core);
        return 0;
    }

    memcpy(work, base, base_len);
    work[FL_TLV_HEADER_BYTES + 8u] ^= 0x55u;
    if (fl_tlv_decode_snapshot(work, base_len, &snap) != FL_TLV_ERR_BAD_CRC) {
        fprintf(stderr, "FAIL: corrupted CRC not rejected\n");
        fl_core_destroy(core);
        return 0;
    }

    /* 2. Valid CRC with NaN float payload -> FL_TLV_ERR_NON_FINITE, core untouched. */
    memcpy(work, base, base_len);
    put_le32(work + FL_TLV_HEADER_BYTES + 8u, 0x7FC00000u); /* quiet NaN */
    resign_tlv_crc(work, base_len);
    if (fl_core_load_state(core, work, base_len) != FL_TLV_ERR_NON_FINITE ||
        fabsf(fl_core_get_param(core, FL_PARAM_MASTER_GAIN) - 0.33f) > 1.0e-6f) {
        fprintf(stderr, "FAIL: NaN TLV record not rejected transactionally\n");
        fl_core_destroy(core);
        return 0;
    }

    /* 3. Valid CRC with bad record length -> FL_TLV_ERR_BAD_RECORD_LEN. */
    memcpy(work, base, base_len);
    put_le16(work + FL_TLV_HEADER_BYTES + 2u, 4u);
    resign_tlv_crc(work, base_len);
    if (fl_tlv_decode_snapshot(work, base_len, &snap) != FL_TLV_ERR_BAD_RECORD_LEN) {
        fprintf(stderr, "FAIL: bad record length not rejected\n");
        fl_core_destroy(core);
        return 0;
    }

    /* 4. Valid CRC with invalid SMAT enum -> FL_TLV_ERR_INVALID_ENUM. */
    memcpy(work, base, base_len);
    put_le16(work + base_len, FL_TLV_TAG_SMAT_SLOT);
    put_le16(work + base_len + 2u, 8u);
    work[base_len + 4u] = 0u;
    work[base_len + 5u] = 250u; /* invalid src enum */
    work[base_len + 6u] = 1u;
    work[base_len + 7u] = 0u;
    put_le32(work + base_len + 8u, 0x3F000000u); /* 0.5f */
    resign_tlv_crc(work, base_len + 12u);
    if (fl_tlv_decode_snapshot(work, base_len + 12u, &snap) != FL_TLV_ERR_INVALID_ENUM) {
        fprintf(stderr, "FAIL: invalid SMAT enum not rejected\n");
        fl_core_destroy(core);
        return 0;
    }

    /* 5. Deterministic 10,000-iteration mutation fuzz (ASan/UBSan safe). */
    for (iter = 0u; iter < FUZZ_ITERS; ++iter) {
        uint32_t mode = fuzz_rng(&rng) & 3u;
        size_t len = base_len;
        if (mode == 0u) {
            /* Random single/multi byte flips. */
            uint32_t flips = 1u + (fuzz_rng(&rng) & 7u);
            uint32_t f;
            memcpy(work, base, base_len);
            for (f = 0u; f < flips; ++f) {
                work[fuzz_rng(&rng) % base_len] ^= (uint8_t)(1u + (fuzz_rng(&rng) % 255u));
            }
            if ((fuzz_rng(&rng) & 1u) != 0u && len > FL_TLV_HEADER_BYTES) {
                resign_tlv_crc(work, len);
            }
        } else if (mode == 1u) {
            /* Random truncation. */
            len = fuzz_rng(&rng) % base_len;
            memcpy(work, base, len);
        } else if (mode == 2u) {
            /* Random header + garbage payload with valid CRC. */
            len = FL_TLV_HEADER_BYTES + (fuzz_rng(&rng) % 128u);
            memcpy(work, FL_TLV_MAGIC_BYTES, 4u);
            put_le16(work + 4u, FL_TLV_VERSION);
            put_le16(work + 6u, 0u);
            for (size_t j = FL_TLV_HEADER_BYTES; j < len; ++j) {
                work[j] = (uint8_t)(fuzz_rng(&rng) & 0xFFu);
            }
            resign_tlv_crc(work, len);
        } else {
            /* Completely random bytes. */
            len = fuzz_rng(&rng) % 256u;
            for (size_t j = 0u; j < len; ++j) {
                work[j] = (uint8_t)(fuzz_rng(&rng) & 0xFFu);
            }
        }
        (void)fl_tlv_decode_snapshot(work, len, &snap);
    }

    fl_core_destroy(core);
    return 1;
}

int main(void)
{
    if (!test_roundtrip_and_forward_compat()) {
        return 1;
    }
    if (!test_error_rejections_and_fuzz()) {
        return 1;
    }
    printf("PASS: test_tlv_fuzz (roundtrip + forward-compat + rejections + %u mut-fuzz iters)\n",
           (unsigned)FUZZ_ITERS);
    return 0;
}
#endif /* FL_V2_LIBFUZZER */
