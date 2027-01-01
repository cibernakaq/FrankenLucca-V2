/* SPDX-License-Identifier: Apache-2.0 */
/* Deterministic parser robustness fuzzer for DX7 .syx, SoundFont .sf2/.sfz, SMF .mid, and .wasm. */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_midi_player.h"
#include "fl_v2/fl_sf2_sfz.h"
#include "fl_v2/fl_wasm.h"

static uint64_t rng_next(uint64_t *s)
{
    uint64_t x = *s;
    x ^= x >> 12u;
    x ^= x << 25u;
    x ^= x >> 27u;
    *s = x;
    return x * 2685821657736338717ULL;
}

static void fill_rand(uint64_t *s, uint8_t *buf, size_t n)
{
    size_t i;
    for (i = 0u; i < n; ++i) {
        buf[i] = (uint8_t)(rng_next(s) & 0xFFu);
    }
}

static int fuzz_syx(uint64_t *s)
{
    uint8_t buf[4128];
    fl_fm6_patch_t patch;
    uint32_t i;
    const size_t lens[] = { 0u, 1u, 127u, 128u, 155u, 4104u, 4128u };
    for (i = 0u; i < 400u; ++i) {
        size_t len = lens[i % 7u];
        fill_rand(s, buf, len);
        if (len >= 155u && (i & 1u) == 0u) {
            buf[0] = 0xF0u;
            buf[1] = 0x43u;
            buf[len - 1u] = 0xF7u;
        }
        memset(&patch, 0, sizeof(patch));
        if (fl_fm6_parse_syx(buf, len, &patch)) {
            uint32_t op;
            if (patch.algorithm > 31u || patch.feedback > 7u) {
                return 1;
            }
            for (op = 0u; op < 6u; ++op) {
                if (!isfinite(patch.op_level[op]) || !isfinite(patch.op_ratio[op]) ||
                    !isfinite(patch.op_decay[op])) {
                    return 2;
                }
            }
        }
    }
    return 0;
}

static int fuzz_sf2_sfz(uint64_t *s)
{
    uint8_t buf[512];
    char sfz[256];
    fl_sample_bank_t bank;
    fl_sfz_region_t regions[8];
    uint32_t i, count = 0u;
    for (i = 0u; i < 300u; ++i) {
        size_t len = (size_t)(rng_next(s) % sizeof(buf));
        fill_rand(s, buf, len);
        if (len >= 12u && (i % 3u) == 0u) {
            memcpy(buf, "RIFF", 4u);
            memcpy(buf + 8u, "sfbk", 4u);
        }
        memset(&bank, 0, sizeof(bank));
        if (fl_sf2_load_memory(buf, len, &bank) == FL_SF_OK) {
            fl_sample_bank_free(&bank);
        } else {
            fl_sample_bank_free(&bank);
        }
    }
    for (i = 0u; i < 300u; ++i) {
        size_t len = (size_t)(rng_next(s) % (sizeof(sfz) - 1u));
        size_t j;
        for (j = 0u; j < len; ++j) {
            sfz[j] = (char)(32u + (rng_next(s) % 95u));
        }
        if (len > 24u && (i & 1u) == 0u) {
            memcpy(sfz, "<region> lokey=999 hikey", 24u);
        }
        sfz[len] = '\0';
        count = 0u;
        (void)fl_sfz_parse_text(sfz, len, regions, 8u, &count);
        if (count > 8u) {
            return 3;
        }
    }
    return 0;
}

static int fuzz_mid(uint64_t *s)
{
    uint8_t buf[512];
    fl_midi_player_t *mp = fl_midi_player_create(48000.0);
    uint32_t i;
    if (mp == NULL) {
        return 4;
    }
    for (i = 0u; i < 400u; ++i) {
        size_t len = (size_t)(rng_next(s) % sizeof(buf));
        fill_rand(s, buf, len);
        if (len >= 14u && (i % 2u) == 0u) {
            memcpy(buf, "MThd", 4u);
            buf[4] = 0u; buf[5] = 0u; buf[6] = 0u; buf[7] = 6u;
        }
        (void)fl_midi_player_load_smf(mp, buf, len);
    }
    fl_midi_player_destroy(mp);
    return 0;
}

static int fuzz_wasm(uint64_t *s)
{
    uint8_t buf[256];
    fl_wasm_config_t cfg = fl_wasm_default_config(48000.0, 128u);
    fl_wasm_dsp_t *w = fl_wasm_create(&cfg);
    uint32_t i;
    if (w == NULL) {
        return 5;
    }
    for (i = 0u; i < 200u; ++i) {
        size_t len = (size_t)(rng_next(s) % sizeof(buf));
        fill_rand(s, buf, len);
        if (len >= 8u && (i % 2u) == 0u) {
            buf[0] = 0x00u; buf[1] = 0x61u; buf[2] = 0x73u; buf[3] = 0x6Du;
            buf[4] = 0x01u; buf[5] = 0x00u; buf[6] = 0x00u; buf[7] = 0x00u;
        }
        if (fl_wasm_load(w, buf, len) == FL_WASM_OK) {
            fl_wasm_unload(w);
        }
    }
    fl_wasm_destroy(w);
    return 0;
}

int main(void)
{
    uint64_t seed = 0xD1B54A32D192ED03ULL;
    int rc;
    if ((rc = fuzz_syx(&seed)) != 0) { fprintf(stderr, "FAIL fuzz_syx (%d)\n", rc); return 1; }
    if ((rc = fuzz_sf2_sfz(&seed)) != 0) { fprintf(stderr, "FAIL fuzz_sf2_sfz (%d)\n", rc); return 1; }
    if ((rc = fuzz_mid(&seed)) != 0) { fprintf(stderr, "FAIL fuzz_mid (%d)\n", rc); return 1; }
    if ((rc = fuzz_wasm(&seed)) != 0) { fprintf(stderr, "FAIL fuzz_wasm (%d)\n", rc); return 1; }
    printf("PASS test_fuzz_formats: 1600 malformed inputs (.syx/.sf2/.sfz/.mid/.wasm) handled cleanly\n");
    return 0;
}
