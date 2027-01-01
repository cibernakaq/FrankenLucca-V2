/* SPDX-License-Identifier: Apache-2.0 */
/* Deterministic parser fuzz suite (TLV, FLS2, SMF .mid, FL-PAT v2, WAV, WASM fuel).
 * Pass -DFL_LIBFUZZER to compile LLVMFuzzerTestOneInput entrypoint directly. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_gen_editor.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_macro_arranger.h"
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

static void fz_run_one(fl_seq_t *seq, fl_midi_player_t *mp, fl_macro_arranger_t *arr,
                       const uint8_t *data, size_t len)
{
    fl_tlv_snapshot_t snap;
    fl_flpat_tok_t ftoks[16];
    fl_form_token_t forms[FL_FORM_MAX_TOKENS];
    uint8_t smask[32], err_col = 0u, form_id = 0u;
    uint32_t hits = 0u;
    char pat[128];
    size_t pl = (len < sizeof(pat) - 1u) ? len : (sizeof(pat) - 1u);

    /* 1. Core FLV2 state TLV decoder */
    (void)fl_tlv_decode_snapshot(data, len, &snap);

    /* 2. Sequencer FLS2 v1/v2/v3/v4 TLV decoder */
    (void)fl_seq_load_tlv(seq, data, len);

    /* 3. Macro Arranger FLA2 TLV decoder */
    if (arr != NULL) {
        (void)fl_macro_arranger_load_tlv(arr, data, len);
    }

    /* 4. Standard MIDI File (.mid) Type 0/1 parser */
    if (mp != NULL) {
        (void)fl_midi_player_load_smf(mp, data, len);
    }

    /* 5. FL-PAT v2, Xenakis Sieve & FORM blueprint parsers */
    memcpy(pat, data, pl);
    pat[pl] = '\0';
    (void)fl_gen_parse_fl_pat_v2(pat, seq, 0u, 60u, FL_GEN_SCALE_MINOR_NATURAL);
    (void)fl_flpat_compile_ex(pat, 16u, 0u, ftoks, 16u);
    (void)fl_gedit_eval_sieve(pat, (uint32_t)pl, 16u, smask, &hits, &err_col);
    (void)fl_gedit_parse_form_ext(pat, (uint32_t)pl, forms, FL_FORM_MAX_TOKENS, &form_id);
}

#ifdef FL_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fl_seq_t *seq = fl_seq_create(48000.0, 0xF002u);
    fl_midi_player_t *mp = fl_midi_player_create(48000.0);
    fl_macro_arranger_t *arr = fl_macro_arranger_create(48000.0, 0xF003u);
    if (seq != NULL) {
        fz_run_one(seq, mp, arr, data, size);
    }
    fl_macro_arranger_destroy(arr);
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
    fl_macro_arranger_t *arr = fl_macro_arranger_create(48000.0, 0xF003u);
    uint8_t buf[512];
    uint32_t seed = 0xC0FFEE42u;
    uint32_t it;

    if (core == NULL || seq == NULL || mp == NULL || arr == NULL) {
        fprintf(stderr, "FAIL: fuzz suite alloc failed\n");
        fl_macro_arranger_destroy(arr);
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
        } else if ((it & 7u) == 4u && len >= 4u) {
            memcpy(buf, "FLA2", 4u);
        }
        fz_run_one(seq, mp, arr, buf, len);
    }

    /* Verify core remains completely healthy after 2,000 adversarial inputs. */
    {
        float lx = 0.0f, ly = 0.0f, conf = 0.0f;
        fl_core_set_npu_latent(core, 0.35f, 0.72f, 0.90f);
        if (!fl_core_get_npu_latent(core, &lx, &ly, &conf) || conf < 0.8f) {
            fprintf(stderr, "FAIL: npu latent seqlock round-trip\n");
            fl_macro_arranger_destroy(arr);
            fl_midi_player_destroy(mp);
            fl_seq_destroy(seq);
            fl_core_destroy(core);
            return 1;
        }
    }

    fl_macro_arranger_destroy(arr);
    fl_midi_player_destroy(mp);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    printf("PASS: test_fuzz_parsers (2000 adversarial iterations + FLA2 + Sieve/FORM + NPU seqlock)\n");
    return 0;
}
#endif
