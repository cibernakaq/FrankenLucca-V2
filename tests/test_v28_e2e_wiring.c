/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.8.0 End-to-End Integration Test:
 *  - fl_deep_parity TLV 0x0018 roundtrip + live WSEQ/SLICE/DRAWBAR/SUBHARM DSP wiring
 *  - fl_organic_mod (TIDE1..3 RK4 + SWARM 8) TLV 0x0019 roundtrip + SMAT cutoff mod
 *  - fl_architect (15 styles, SWAP/CMT/UNDO) + fl_gen_pro (54 algos) TLV 0x001A
 *  - fl_scene_matrix (8x8 persistent bar-quantized launch) TLV 0x001B
 *  - fl_core_eval_synth_dsl (live compile + node count + syntax error path)
 *  - RTNeural NN-PREAMP DC=0 & signalsmith-stretch engine finite non-silent output */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_deep_parity.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_gen_pro.h"
#include "fl_v2/fl_organic_mod.h"
#include "fl_v2/fl_scene_matrix.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_smat.h"
#include "fl_v2/fl_tlv.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr, msg) do {                                                \
    if (!(expr)) {                                                           \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg));      \
        return 1;                                                            \
    }                                                                        \
} while (0)

static float block_rms(const float *l, const float *r, uint32_t n)
{
    double acc = 0.0;
    uint32_t i;
    for (i = 0u; i < n; ++i) {
        acc += (double)l[i] * l[i] + (double)r[i] * r[i];
    }
    return (float)sqrt(acc / (double)(2u * n));
}

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core;
    fl_core_t *core2;
    fl_seq_t *seq = fl_seq_create(48000.0, 0x28002800u);
    fl_seq_t *seq2 = fl_seq_create(48000.0, 0x11111111u);
    float bl[256], br[256];
    uint8_t buf[131072];
    size_t nbytes;
    uint32_t i;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    core2 = fl_core_create(&cfg);
    CHECK(core && core2 && seq && seq2, "alloc instances");

    /* 1. fl_deep_parity getters/setters + TLV 0x0018 roundtrip */
    CHECK(fl_core_set_wseq_meta(core, 0u, 2u, 1u, 3u) == 0, "set wseq meta");
    CHECK(fl_core_set_wseq_lane_step(core, 0u, 2u, 0u, 5u, 11u) == 0, "set wseq lane step");
    CHECK(fl_core_set_slice_pro(core, 0u, 12u, 1u, 1u) == 0, "set slice pro");
    CHECK(fl_core_set_labyrinth_cfg(core, 0u, 0xBEEFu, 0xCAFEu, 8u, 12u, 1u, 1u, 0.42f) == 0, "set labyrinth cfg");

    /* 2. fl_organic_mod (TIDE1..3 + SWARM) rates + SMAT live routing + TLV 0x0019 */
    CHECK(fl_core_set_organic_mod_rates(core, 0u, 0.35f, 0.55f, 0.85f) == 0, "set organic rates");
    CHECK(fl_core_set_smat_slot_ex(core, 0u, 0u, FL_MOD_SRC_TIDE1, FL_MOD_DST_FILTER_CUTOFF,
                                   FL_MOD_SRC_NONE, 0.5f, FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 0) == 1,
          "SMAT route TIDE1 -> CUTOFF");
    CHECK(fl_core_set_smat_slot_ex(core, 0u, 1u, FL_MOD_SRC_SWARM, FL_MOD_DST_PAN,
                                   FL_MOD_SRC_NONE, 0.4f, FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 0) == 1,
          "SMAT route SWARM -> PAN");

    fl_core_set_param(core, FL_PARAM_ENGINE_ID, 69.0f); /* WSEQ */
    fl_core_note_on(core, 60u, 108u);
    for (i = 0u; i < 16u; ++i) {
        fl_core_process(core, bl, br, 256u);
    }
    CHECK(block_rms(bl, br, 256u) > 1e-4f, "WSEQ with deep_parity produces audio");
    {
        fl_organic_mod_t om;
        CHECK(fl_core_get_organic_mod(core, 0u, &om) == 0, "get organic mod telemetry");
        CHECK(isfinite(om.tide_out[0]) && isfinite(om.swarm_out[0]), "organic mod outputs finite");
        CHECK(fabsf(om.tide[0].rate - 0.35f) < 1e-3f, "organic tide rate persisted");
    }

    /* Core TLV save/load roundtrip (0x0018 & 0x0019) */
    nbytes = fl_core_save_state(core, buf, sizeof(buf));
    CHECK(nbytes > 32u, "fl_core_save_state non-empty");
    CHECK(fl_core_load_state(core2, buf, nbytes) == FL_TLV_OK, "fl_core_load_state OK");
    {
        fl_deep_parity_state_t dp;
        fl_organic_mod_t om2;
        CHECK(fl_core_get_deep_parity(core2, 0u, &dp) == 0, "get dp after load");
        CHECK(dp.wseq_active_slot == 2u && dp.wseq[2].wave.val[5] == 11u, "wseq lane roundtrip");
        CHECK(dp.slice.active_slices == 12u && dp.slice.time_lock == 1u, "slice roundtrip");
        CHECK(fl_core_get_organic_mod(core2, 0u, &om2) == 0, "get organic mod after load");
        CHECK(fabsf(om2.tide[0].rate - 0.35f) < 1e-3f, "organic rate TLV 0x0019 roundtrip");
    }

    /* 3. fl_core_eval_synth_dsl (valid + error rejection) */
    {
        char err[128] = { 0 };
        char last[256] = { 0 };
        uint32_t nodes = 0u;
        int rc = fl_core_eval_synth_dsl(core, 0u, "SAW 1.0\nFOLD 0.5\nLPF 0.35 0.4\nOUT\n", err, sizeof(err));
        CHECK(rc == 0, "valid SYNTH-DSL compiles");
        CHECK(fl_core_get_synth_dsl_status(core, 0u, &nodes, last, sizeof(last)) == 0 && nodes >= 3u,
              "SYNTH-DSL status node count >= 3");
        rc = fl_core_eval_synth_dsl(core, 0u, "BAD_OPCODE 999\n", err, sizeof(err));
        CHECK(rc != 0 && err[0] != '\0', "invalid SYNTH-DSL returns error message");
    }

    /* 4. fl_seq_architect + fl_seq_gen_pro (all 54 algos) + fl_seq_scene_matrix (8x8) + TLV 0x001A/B */
    CHECK(fl_seq_architect_generate(seq, 3u, 1u, 16u, 0x1234u) == 0, "architect generate");
    CHECK(fl_seq_architect_swap(seq) == 0, "architect swap");
    CHECK(fl_seq_architect_swap(seq) == 0, "architect swap back");
    CHECK(fl_seq_architect_commit(seq, 0u, 4u) == 0, "architect commit");
    CHECK(fl_seq_architect_undo(seq, 0u) == 0, "architect undo");
    {
        uint32_t a;
        for (a = 0u; a < FL_GEN_PRO_TOTAL; ++a) {
            CHECK(fl_seq_gen_pro_set(seq, 0u, a, 1u, 0.2f) == 0, "gen_pro_set valid algo 0..53");
        }
        CHECK(fl_seq_gen_pro_set(seq, 0u, 99u, 0u, 0.0f) != 0, "gen_pro_set rejects out-of-range");
    }
    CHECK(fl_seq_scene_matrix_set_clip(seq, 2u, 5u, 1u, 0u, 4u, 0u, 0x5555u) == 0, "scene 8x8 set clip");
    CHECK(fl_seq_scene_matrix_launch_cell(seq, 2u, 5u) == 0, "scene 8x8 launch cell");

    nbytes = fl_seq_save_tlv(seq, buf, sizeof(buf));
    CHECK(nbytes > 64u, "fl_seq_save_tlv v5 non-empty");
    CHECK(fl_seq_load_tlv(seq2, buf, nbytes) == FL_TLV_OK, "fl_seq_load_tlv v5 OK");
    {
        fl_scene_matrix_t sm;
        fl_architect_t ar;
        CHECK(fl_seq_scene_matrix_get(seq2, &sm) == 0, "get scene matrix after load");
        CHECK(sm.clips[2][5].populated == 1u && sm.clips[2][5].bars == 4u, "scene 8x8 TLV 0x001B roundtrip");
        CHECK(fl_seq_architect_get_state(seq2, &ar) == 0 && ar.style_id == 3u, "architect TLV 0x001A roundtrip");
    }

    /* 5. STRETCH-RESYN (#77) & RTNeural NN-PREAMP silence DC == 0 */
    {
        fl_nn_preamp_st_t nn;
        float zl[256], zr[256];
        double dc = 0.0;
        memset(&nn, 0, sizeof(nn));
        memset(zl, 0, sizeof(zl));
        memset(zr, 0, sizeof(zr));
        fl_nn_preamp_process_f32(&nn, zl, zr, 256u, 48000.0f, 0.1f, 0.5f, 0.65f, 1.0f);
        for (i = 0u; i < 256u; ++i) {
            CHECK(isfinite(zl[i]) && isfinite(zr[i]), "RTNeural finite on silence");
            dc += (double)zl[i];
        }
        CHECK(fabs(dc / 256.0) < 1e-4, "RTNeural DC offset on silence < 1e-4");
    }
    fl_core_set_param(core, FL_PARAM_ENGINE_ID, 77.0f); /* STRETCH-RESYN */
    fl_core_note_on(core, 64u, 110u);
    for (i = 0u; i < 12u; ++i) {
        fl_core_process(core, bl, br, 256u);
    }
    CHECK(block_rms(bl, br, 256u) > 1e-4f, "STRETCH-RESYN produces finite non-silent audio");

    fl_seq_destroy(seq2);
    fl_seq_destroy(seq);
    fl_core_destroy(core2);
    fl_core_destroy(core);
    printf("PASS: test_v28_e2e_wiring (deep_parity, organic_mod, DSL, architect, gen54, scene8x8, RTNeural DC=0, stretch)\n");
    return 0;
}
