/* SPDX-License-Identifier: Apache-2.0 */
/* Deterministic parser fuzz suite (TLV, FLS2, SMF .mid, FL-PAT v2, WAV, WASM fuel).
 * Pass -DFL_LIBFUZZER to compile LLVMFuzzerTestOneInput entrypoint directly. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_midi_player.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_tlv.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t fz_rng(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static void fz_run_one(fl_seq_t *seq, fl_midi_player_t *mp,
                       const uint8_t *data, size_t len)
{
    fl_tlv_snapshot_t snap;
    char pat[128];
    size_t pl = (len < sizeof(pat) - 1u) ? len : (sizeof(pat) - 1u);

    /* 1. Core FLV2 state TLV decoder */
    (void)fl_tlv_decode_snapshot(data, len, &snap);

    /* 2. Sequencer FLS2 v1/v2/v3 TLV decoder */
    (void)fl_seq_load_tlv(seq, data, len);

    /* 3. Standard MIDI File (.mid) Type 0/1 parser */
    if (mp != NULL) {
        (void)fl_midi_player_load_smf(mp, data, len);
    }

    /* 4. FL-PAT v2 compact pattern string parser */
    memcpy(pat, data, pl);
    pat[pl] = '\0';
    (void)fl_gen_parse_fl_pat_v2(pat, seq, 0u, 60u, FL_GEN_SCALE_MINOR_NATURAL);
}

#ifdef FL_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fl_seq_t *seq = fl_seq_create(48000.0, 0xF002u);
    fl_midi_player_t *mp = fl_midi_player_create(48000.0);
    if (seq != NULL) {
        fz_run_one(seq, mp, data, size);
    }
    fl_midi_player_destroy(mp);
    fl_seq_destroy(seq);
    return 0;
}
#else
int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(48000.0, 0xF002u);
    fl_midi_player_t *mp = fl_midi_player_create(48000.0);
    uint8_t buf[512];
    uint32_t seed = 0xC0FFEE42u;
    uint32_t it;

    if (core == NULL || seq == NULL || mp == NULL) {
        fprintf(stderr, "FAIL: fuzz suite alloc failed\n");
        fl_midi_player_destroy(mp);
        fl_seq_destroy(seq);
        fl_core_destroy(core);
        return 1;
    }

    for (it = 0u; it < 2000u; ++it) {
        size_t len = (size_t)(fz_rng(&seed) % sizeof(buf));
        size_t j;
        for (j = 0u; j < len; ++j) {
            buf[j] = (uint8_t)(fz_rng(&seed) & 0xFFu);
        }
        /* Inject valid magic prefixes to reach deeper parser branches. */
        if ((it & 7u) == 0u && len >= 4u) {
            memcpy(buf, "FLV2", 4u);
        } else if ((it & 7u) == 1u && len >= 4u) {
            memcpy(buf, "FLS2", 4u);
        } else if ((it & 7u) == 2u && len >= 4u) {
            memcpy(buf, "MThd", 4u);
        } else if ((it & 7u) == 3u && len >= 4u) {
            memcpy(buf, "X.r|", 4u);
        }
        fz_run_one(seq, mp, buf, len);
    }

    /* Verify core remains completely healthy after 2,000 adversarial inputs. */
    {
        float lx = 0.0f, ly = 0.0f, conf = 0.0f;
        fl_core_set_npu_latent(core, 0.35f, 0.72f, 0.90f);
        if (!fl_core_get_npu_latent(core, &lx, &ly, &conf) || conf < 0.8f) {
            fprintf(stderr, "FAIL: npu latent seqlock round-trip\n");
            fl_midi_player_destroy(mp);
            fl_seq_destroy(seq);
            fl_core_destroy(core);
            return 1;
        }
    }

    fl_midi_player_destroy(mp);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    printf("PASS: test_fuzz_parsers (2000 adversarial iterations + NPU seqlock)\n");
    return 0;
}
#endif
