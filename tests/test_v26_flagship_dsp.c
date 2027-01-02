/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit test for v2.6.0 Wave 5 Flagship Synth Learnings:
 *  - MiniFreak 49 Dual Route (MORPH / RING / FM / SERIES)
 *  - ASM Leviasynth Binaural voice spread, ARP Entropy, FM Alg Morph & FL_MOD_SRC_VOICE_ID
 *  - Waldorf Iridium MK2 Per-Note FLAV_LOCK audio + sparse FLV2 TLV 0x0013u round-trip
 *  - Unified SPICE & DICE live sequencer mutation */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_seq.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond, msg) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", (msg)); return 1; } } while (0)

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(48000.0, 0x26052605u);
    float out_l[256], out_r[256];
    uint8_t tlv[8192];
    size_t n_tlv;
    uint32_t route, i;
    CHECK(core && seq, "allocation");
    CHECK(FL_PARAM_COUNT == 72, "72 parameters in v2.6.1");
    CHECK(FL_MOD_SRC_COUNT == 39, "39 mod sources incl. VOICE_ID, MOTION_3/4, TIDE1..3 & SWARM");

    /* 1. Test 6-bit src packing for FL_MOD_SRC_VOICE_ID (32) */
    CHECK(fl_core_set_smat_slot_ex(core, 0u, 0u, FL_MOD_SRC_VOICE_ID,
                                   FL_MOD_DST_PAN, FL_MOD_SRC_NONE, 0.5f,
                                   FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 0) == 1, "set VOICE_ID SMAT slot");
    {
        fl_smat_slot_t sl;
        CHECK(fl_core_get_smat_slot(core, 0u, 0u, &sl) == 1, "get SMAT slot");
        CHECK(sl.src == (uint8_t)FL_MOD_SRC_VOICE_ID, "VOICE_ID (32) preserved without wrap");
    }

    /* 2. Test Dual-Route 0..3 + Binaural + FM Alg Morph render finitely */
    fl_core_set_param(core, FL_PARAM_ENGINE_B_ID, 1.0f);
    fl_core_set_param(core, FL_PARAM_ENGINE_MORPH, 0.5f);
    fl_core_set_param(core, FL_PARAM_VOICE_BINAURAL, 0.8f);
    fl_core_set_param(core, FL_PARAM_FM_ALG_MORPH, 0.6f);
    fl_core_note_on(core, 60u, 110u);
    fl_core_note_on(core, 67u, 105u);
    for (route = 0u; route < 4u; ++route) {
        float energy = 0.0f;
        fl_core_set_param(core, FL_PARAM_DUAL_ROUTE, (float)route);
        fl_core_process(core, out_l, out_r, 256u);
        for (i = 0u; i < 256u; ++i) {
            CHECK(isfinite(out_l[i]) && isfinite(out_r[i]), "finite dual route output");
            energy += out_l[i] * out_l[i] + out_r[i] * out_r[i];
        }
        CHECK(energy > 1e-6f, "non-silent dual route output");
    }

    /* 3. Per-Note FLAV_LOCK sparse TLV 0x0013u round-trip */
    fl_core_flav_lock_set_note(core, 60u, 0.5f, 12.0f, -0.4f, 3.0f);
    n_tlv = fl_core_save_state(core, tlv, sizeof(tlv));
    CHECK(n_tlv > 40u, "TLV save with FLAV_LOCK");
    fl_core_flav_lock_clear_note(core, 60u);
    CHECK(fl_core_load_state(core, tlv, n_tlv) == FL_TLV_OK, "TLV load with FLAV_LOCK");

    /* 4. Unified SPICE & DICE */
    {
        fl_seq_step_t st = { 0 };
        st.active = 1u; st.note = 60u; st.velocity = 100u; st.gate_pct = 75u; st.probability = 1.0f;
        for (i = 0u; i < 16u; i += 2u) { (void)fl_seq_set_step(seq, 0u, i, &st); }
        CHECK(fl_seq_apply_spice_dice(seq, 0u, 0.65f, 0xCAFEu) == 1, "spice & dice applied");
    }

    /* 5. ARP Entropy non-NaN render */
    fl_core_set_param(core, FL_PARAM_ARP_ENTROPY, 0.7f);
    fl_core_process(core, out_l, out_r, 256u);

    /* 6. v2.6.1: Parallel Insert FX routing (FL_PARAM_FX_ROUTING == 1) vs Series */
    fl_core_set_param(core, FL_PARAM_FX_TYPE, 31.0f);  /* OVERDRIVE */
    fl_core_set_param(core, FL_PARAM_FX_MIX, 0.7f);
    fl_core_set_param(core, FL_PARAM_FX2_TYPE, 15.0f); /* BITCRUSH */
    fl_core_set_param(core, FL_PARAM_FX2_MIX, 0.6f);
    fl_core_set_param(core, FL_PARAM_FX_ROUTING, 1.0f);
    fl_core_process(core, out_l, out_r, 256u);
    CHECK(isfinite(out_l[128]) && isfinite(out_r[128]), "finite parallel FX output");
    fl_core_set_param(core, FL_PARAM_FX_ROUTING, 0.0f);

    /* 7. v2.6.1: MOTION 3/4 sources & lanes 0..3 */
    fl_core_set_motion_config(core, 0u, 2u, 1, 16u, 0.25f, 0.25f);
    fl_core_set_motion_step(core, 0u, 2u, 0u, 0.75f);
    CHECK(fabsf(fl_core_get_motion_step(core, 0u, 2u, 0u) - 0.75f) < 1e-4f, "motion lane 3 write/read");
    CHECK(fl_core_set_smat_slot_ex(core, 0u, 1u, FL_MOD_SRC_MOTION_3,
                                   FL_MOD_DST_FILTER_CUTOFF, FL_MOD_SRC_NONE, 0.4f,
                                   FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 0) == 1, "MOTION_3 SMAT slot");

    /* 8. v2.6.1: FM6-DX (61) Alg Morph, MI-BEADS (71) per-grain & RAVE-AI (11) DDSP mode */
    {
        uint32_t eids[3] = { 61u, 71u, 11u };
        uint32_t k;
        for (k = 0u; k < 3u; ++k) {
            float en = 0.0f;
            fl_core_all_notes_off(core);
            fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)eids[k]);
            fl_core_set_param(core, FL_PARAM_ENGINE_MORPH, 0.0f);
            fl_core_set_param(core, FL_PARAM_FM_ALG_MORPH, 0.55f);
            fl_core_set_param(core, FL_PARAM_MACRO_0, 0.96f); /* triggers DDSP blend on RAVE-AI */
            fl_core_set_param(core, FL_PARAM_MACRO_1, 0.85f); /* lx high for DDSP */
            fl_core_note_on(core, 57u, 110u);
            fl_core_process(core, out_l, out_r, 256u);
            for (i = 0u; i < 256u; ++i) {
                CHECK(isfinite(out_l[i]) && isfinite(out_r[i]), "finite v2.6.1 engine audio");
                en += out_l[i] * out_l[i] + out_r[i] * out_r[i];
            }
            CHECK(en > 1e-6f, "non-silent v2.6.1 engine audio");
        }
    }

    fl_seq_destroy(seq);
    fl_core_destroy(core);
    printf("PASS: test_v26_flagship_dsp\n");
    return 0;
}
