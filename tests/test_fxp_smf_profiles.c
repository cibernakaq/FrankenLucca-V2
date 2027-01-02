/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit test for Core-First FXP parser, SMF codec, MIDI Controller Profiles + JOIN, and C Bench. */

#include "fl_v2/fl_bench.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_fxp.h"
#include "fl_v2/fl_midi_profiles.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_smf.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr)                                                                  \
    do {                                                                             \
        if (!(expr)) {                                                               \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);         \
            exit(1);                                                                 \
        }                                                                            \
    } while (0)

static void put_be32_t(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24u); p[1] = (uint8_t)((v >> 16u) & 0xFFu);
    p[2] = (uint8_t)((v >> 8u) & 0xFFu); p[3] = (uint8_t)(v & 0xFFu);
}

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(48000.0, 0x12345678u);
    fl_seq_t *seq2 = fl_seq_create(48000.0, 0x87654321u);
    CHECK(core != NULL && seq != NULL && seq2 != NULL);

    /* 1. FXP synthetic FxCk test */
    {
        uint8_t fxp[56 + 10 * 4];
        char name[32];
        float v = 0.625f;
        uint32_t bits = 0u, i;
        memset(fxp, 0, sizeof(fxp));
        memcpy(fxp, "CcnK", 4u);
        memcpy(fxp + 8u, "FxCk", 4u);
        put_be32_t(fxp + 12u, 1u);
        memcpy(fxp + 16u, "FLV2", 4u);
        put_be32_t(fxp + 24u, 10u);
        memcpy(fxp + 28u, "TestFXPPatch", 12u);
        memcpy(&bits, &v, 4u);
        for (i = 0u; i < 10u; ++i) { put_be32_t(fxp + 56u + i * 4u, bits); }
        CHECK(fl_core_load_fxp_buffer(core, fxp, sizeof(fxp), name, sizeof(name)) == 1);
        CHECK(strcmp(name, "TestFXPPatch") == 0);
        CHECK(fabsf(fl_core_get_param(core, FL_PARAM_MACRO_0) - 0.625f) < 0.01f);
    }

    /* 2. SMF export -> parse -> extract round-trip */
    {
        uint8_t smf[1024];
        fl_smf_note_t notes[64];
        fl_smf_info_t info;
        fl_seq_step_t st;
        size_t bytes;
        memset(&st, 0, sizeof(st));
        st.active = 1u; st.note = 64u; st.velocity = 110u; st.gate_pct = 75u; st.probability = 1.0f;
        CHECK(fl_seq_set_step(seq, 0u, 0u, &st));
        st.note = 67u;
        CHECK(fl_seq_set_step(seq, 0u, 4u, &st));
        bytes = fl_smf_export_track(seq, 0u, smf, sizeof(smf));
        CHECK(bytes > 24u);
        CHECK(fl_smf_parse_notes(smf, bytes, notes, 64u, &info) == 1);
        CHECK(info.note_count == 2u);
        CHECK(fl_smf_extract_to_seq(seq2, 0u, notes, info.note_count, info.ppq, 0u, 0u) == 2u);
    }

    /* 3. MIDI Controller Profiles auto-detect & JOIN soft pickup */
    {
        fl_midi_profile_state_t ps;
        CHECK(fl_midi_profile_detect("Novation Launchkey MK4 49") == FL_MPROF_LAUNCHKY);
        CHECK(fl_midi_profile_detect("Arturia MiniLab 3") == FL_MPROF_MINILAB);
        fl_midi_profile_init(&ps, FL_MPROF_LAUNCHKY, 1);
        fl_core_set_param(core, FL_PARAM_MACRO_0, 0.5f);
        CHECK(fl_midi_profile_apply_cc(&ps, core, 21u, 10u) == 1);
        CHECK(fabsf(fl_core_get_param(core, FL_PARAM_MACRO_0) - 0.5f) < 0.01f);
        CHECK(fl_midi_profile_apply_cc(&ps, core, 21u, 64u) == 1);
        CHECK(fl_midi_profile_apply_cc(&ps, core, 21u, 120u) == 1);
        CHECK(fl_core_get_param(core, FL_PARAM_MACRO_0) > 0.9f);
    }

    /* 4. Deterministic Core stress benchmark */
    {
        fl_bench_result_t br;
        fl_core_run_stress_bench(0u, 48000.0, &br);
        CHECK(br.voices_tested == 16u && br.blocks_rendered == 32u);
        CHECK(isfinite(br.p50_us) && isfinite(br.p99_us) && isfinite(br.rt_margin_pct));
    }

    fl_seq_destroy(seq2);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    printf("PASS test_fxp_smf_profiles\n");
    return 0;
}
