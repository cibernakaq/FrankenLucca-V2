/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave W6 QA: CC0 WAV decode + real SF2/SFZ parse + 8-zone ROMPLER-SF audio verification. */

#include "fl_v2/fl_audio_io.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_presets.h"
#include "fl_v2/fl_sf2_sfz.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static uint8_t *load_file_bytes(const char *path, size_t *out_len)
{
    FILE *f = fopen(path, "rb");
    long sz;
    uint8_t *buf;
    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    sz = ftell(f);
    if (sz <= 0 || sz > 16L * 1024L * 1024L) {
        fclose(f);
        return NULL;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    buf = (uint8_t *)malloc((size_t)sz);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    if (fread(buf, 1u, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *out_len = (size_t)sz;
    return buf;
}

static int test_real_cc0_assets(void)
{
    static const char *const k_wav_paths[3] = {
        "assets/samples-cc0/PIANO/03_GPiano_sus_C4_v2_rr1_Player.wav",
        "../assets/samples-cc0/PIANO/03_GPiano_sus_C4_v2_rr1_Player.wav",
        "../../assets/samples-cc0/PIANO/03_GPiano_sus_C4_v2_rr1_Player.wav"
    };
    static const char *const k_sf2_paths[3] = {
        "assets/soundpacks/sf2_cc0/soundfonts/GrandPiano.sf2",
        "../assets/soundpacks/sf2_cc0/soundfonts/GrandPiano.sf2",
        "../../assets/soundpacks/sf2_cc0/soundfonts/GrandPiano.sf2"
    };
    static const char *const k_sfz_paths[3] = {
        "assets/soundpacks/sf2_cc0/samples/GrandPiano.sfz",
        "../assets/soundpacks/sf2_cc0/samples/GrandPiano.sfz",
        "../../assets/soundpacks/sf2_cc0/samples/GrandPiano.sfz"
    };
    uint8_t *raw = NULL;
    size_t len = 0u;
    int k;

    /* 1. Decode real CC0 WAV */
    for (k = 0; k < 3 && raw == NULL; ++k) {
        raw = load_file_bytes(k_wav_paths[k], &len);
    }
    if (raw != NULL) {
        fl_audio_buffer_t ab;
        fl_audio_io_status_t st = fl_audio_decode_memory(raw, len, &ab);
        free(raw);
        if (st != FL_AUDIO_IO_OK || ab.frames == 0u || ab.channels == 0u) {
            fprintf(stderr, "FAIL: CC0 WAV decode status=%d\n", (int)st);
            return 1;
        }
        printf("  CC0 WAV OK: %u frames, %u ch, %u Hz\n", ab.frames, ab.channels, ab.sample_rate);
        fl_audio_buffer_free(&ab);
    } else {
        fprintf(stderr, "FAIL: CC0 WAV asset missing\n");
        return 1;
    }

    /* 2. Parse real CC0 GrandPiano.sf2 */
    raw = NULL;
    len = 0u;
    for (k = 0; k < 3 && raw == NULL; ++k) {
        raw = load_file_bytes(k_sf2_paths[k], &len);
    }
    if (raw != NULL) {
        fl_sample_bank_t bank;
        fl_sf_status_t st = fl_sf2_load_memory(raw, len, &bank);
        free(raw);
        if (st != FL_SF_OK || bank.zone_count == 0u || bank.zones[0].pcm == NULL) {
            fprintf(stderr, "FAIL: GrandPiano.sf2 parse status=%d zones=%u\n",
                    (int)st, bank.zone_count);
            return 1;
        }
        printf("  SF2 OK: bank=\"%s\" zones=%u z0=(%u frames, %u Hz, root=%u, range=%u..%u)\n",
               bank.bank_name, bank.zone_count, bank.zones[0].frames,
               bank.zones[0].sample_rate, bank.zones[0].root_key,
               bank.zones[0].lo_key, bank.zones[0].hi_key);
        fl_sample_bank_free(&bank);
    } else {
        fprintf(stderr, "FAIL: GrandPiano.sf2 asset missing\n");
        return 1;
    }

    /* 3. Parse real CC0 GrandPiano.sfz */
    raw = NULL;
    len = 0u;
    for (k = 0; k < 3 && raw == NULL; ++k) {
        raw = load_file_bytes(k_sfz_paths[k], &len);
    }
    if (raw != NULL) {
        fl_sfz_region_t regs[32];
        uint32_t rcount = 0u;
        fl_sf_status_t st = fl_sfz_parse_text((const char *)raw, len, regs, 32u, &rcount);
        free(raw);
        if (st != FL_SF_OK || rcount == 0u || regs[0].sample_path[0] == '\0') {
            fprintf(stderr, "FAIL: GrandPiano.sfz parse status=%d regions=%u\n",
                    (int)st, rcount);
            return 1;
        }
        printf("  SFZ OK: regions=%u r0=(%s, root=%u, range=%u..%u)\n",
               rcount, regs[0].sample_path, regs[0].root_key,
               regs[0].lo_key, regs[0].hi_key);
    } else {
        fprintf(stderr, "FAIL: GrandPiano.sfz asset missing\n");
        return 1;
    }

    return 0;
}

static int test_rompler_engine_zones(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core;
    uint32_t inst;
    float buf_l[256], buf_r[256];

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) {
        fprintf(stderr, "FAIL: fl_core_create failed\n");
        return 1;
    }
    if (fl_core_engine_count(core) != FL_ENGINE_REGISTRY_COUNT) {
        fprintf(stderr, "FAIL: expected 69 engines, got %u\n", fl_core_engine_count(core));
        fl_core_destroy(core);
        return 1;
    }
    if (fl_preset_count() != FL_PRESET_COUNT) {
        fprintf(stderr, "FAIL: expected %u presets, got %u\n", FL_PRESET_COUNT, fl_preset_count());
        fl_core_destroy(core);
        return 1;
    }

    for (inst = 0u; inst < 8u; ++inst) {
        double sum_sq = 0.0;
        double sum_dc = 0.0;
        double peak = 0.0;
        uint32_t blk, i;
        uint32_t total = 0u;

        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_ROMPLER_SF);
        fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.55f);
        fl_core_set_param(core, FL_PARAM_MACRO_0, ((float)inst + 0.5f) / 8.0f);
        fl_core_set_param(core, FL_PARAM_MACRO_1, 0.72f);
        fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, 4.0f);
        fl_core_set_param(core, FL_PARAM_ENV_SUSTAIN, 0.8f);
        fl_core_set_param(core, FL_PARAM_ENV_RELEASE_MS, 180.0f);
        fl_core_note_on(core, (uint8_t)(48u + inst * 4u), 115u);

        for (blk = 0u; blk < 40u; ++blk) {
            fl_core_process(core, buf_l, buf_r, 256u);
            for (i = 0u; i < 256u; ++i) {
                float s = buf_l[i];
                float sr = buf_r[i];
                if (!isfinite(s) || !isfinite(sr)) {
                    fprintf(stderr, "FAIL: NaN/Inf in ROMPLER-SF inst=%u\n", inst);
                    fl_core_destroy(core);
                    return 1;
                }
                sum_sq += (double)s * (double)s;
                sum_dc += (double)s;
                if (fabs((double)s) > peak) {
                    peak = fabs((double)s);
                }
                total++;
            }
        }
        fl_core_note_off(core, (uint8_t)(48u + inst * 4u));
        {
            double rms = sqrt(sum_sq / (double)total);
            double dc = fabs(sum_dc / (double)total);
            if (rms < 0.01 || dc > 0.02 || peak > 1.05) {
                fprintf(stderr, "FAIL: ROMPLER-SF inst=%u rms=%.4f dc=%.5f peak=%.4f\n",
                        inst, rms, dc, peak);
                fl_core_destroy(core);
                return 1;
            }
            printf("  ROMPLER-SF inst=%u OK: rms=%.4f dc=%.5f peak=%.4f\n",
                   inst, rms, dc, peak);
        }
    }

    fl_core_destroy(core);
    return 0;
}

int main(void)
{
    if (test_real_cc0_assets() != 0) {
        return 1;
    }
    if (test_rompler_engine_zones() != 0) {
        return 1;
    }
    printf("PASS: test_rompler_sf2_sfz_w6 (CC0 WAV + SF2 + SFZ + 8-zone ROMPLER-SF + 69 eng / 1424 presets)\n");
    return 0;
}
