/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit tests for Wave W3: 16-node MSEG + BPM sync, advanced LFO,
 * quad-phase fl_slope_gen, SMAT asymmetric slew + new sources/dests,
 * and clean-room 8-mode fl_arp + FLA3 v1 TLV codec. */

#include "fl_v2/fl_arp.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_env.h"
#include "fl_v2/fl_lfo.h"
#include "fl_v2/fl_slope_gen.h"
#include "fl_v2/fl_smat.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int check(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        return 0;
    }
    return 1;
}

static int test_mseg_16_and_bpm_sync(void)
{
    fl_env_mseg_t mseg;
    uint32_t i;
    double sum = 0.0;
    float mx = 0.0f;

    fl_env_mseg_init(&mseg, 48000.0);
    fl_env_mseg_set_count(&mseg, 16u);
    for (i = 0u; i < 16u; ++i) {
        fl_mseg_node_t n;
        n.time_s = 0.1f;
        n.level = (i & 1u) ? 0.25f : 0.95f;
        n.curve = (i & 2u) ? 0.8f : -0.5f;
        n.flags = FL_MSEG_FLAG_NONE;
        fl_env_mseg_set_node(&mseg, i, &n);
    }
    if (!check(mseg.node_count == 16u, "MSEG 16 nodes")) { return 0; }

    fl_env_mseg_set_bpm_sync(&mseg, 120.0, 4.0); /* 4 beats @ 120 BPM = 2.0 s */
    for (i = 0u; i < 16u; ++i) {
        sum += (double)mseg.nodes[i].time_s;
    }
    if (!check(fabs(sum - 2.0) < 1.0e-3, "MSEG BPM sync total duration = 2.0s")) { return 0; }

    fl_env_mseg_gate_on(&mseg);
    for (i = 0u; i < 96000u; ++i) {
        float y = fl_env_mseg_next(&mseg);
        if (!check(isfinite(y) && y >= 0.0f && y <= 1.0f, "MSEG sample bounds")) { return 0; }
        if (y > mx) { mx = y; }
    }
    return check(mx > 0.9f, "MSEG reaches peak");
}

static int test_lfo_advanced(void)
{
    fl_lfo_t lfo;
    uint32_t i;
    int saw_zero_delay = 1;
    float first_after = 0.0f;

    fl_lfo_init(&lfo, 48000.0, 0xCAFEBABEu);
    fl_lfo_set_shape(&lfo, FL_LFO_SINE);
    fl_lfo_set_rate(&lfo, 20.0);
    fl_lfo_set_advanced(&lfo, 10.0f, 20.0f, 0.25f, 1u, 0.0f);
    fl_lfo_reset(&lfo);

    /* First 10 ms (480 samples) must be exactly 0. */
    for (i = 0u; i < 480u; ++i) {
        float y = fl_lfo_next(&lfo);
        if (fabsf(y) > 1.0e-6f) { saw_zero_delay = 0; }
    }
    if (!check(saw_zero_delay, "LFO delay silence")) { return 0; }

    /* One-shot with fade completes and returns 0. */
    first_after = fl_lfo_next(&lfo);
    if (!check(isfinite(first_after) && fabsf(first_after) < 0.05f, "LFO fade starts near 0")) { return 0; }
    for (i = 0u; i < 4000u; ++i) {
        (void)fl_lfo_next(&lfo);
    }
    if (!check(lfo.done == 1u && fl_lfo_next(&lfo) == 0.0f, "LFO one-shot stops cleanly")) { return 0; }

    /* Slewed S&H stays finite and smooth across wrap boundary. */
    fl_lfo_init(&lfo, 48000.0, 0x11223344u);
    fl_lfo_set_shape(&lfo, FL_LFO_SH);
    fl_lfo_set_rate(&lfo, 50.0);
    fl_lfo_set_advanced(&lfo, 0.0f, 0.0f, 0.0f, 0u, 8.0f);
    {
        float prev = fl_lfo_next(&lfo);
        float max_jump = 0.0f;
        for (i = 0u; i < 4800u; ++i) {
            float y = fl_lfo_next(&lfo);
            float d = fabsf(y - prev);
            if (d > max_jump) { max_jump = d; }
            prev = y;
            if (!check(isfinite(y) && y >= -1.0f && y <= 1.0f, "LFO S&H bounds")) { return 0; }
        }
        if (!check(max_jump < 0.05f, "LFO S&H slew limits step jumps")) { return 0; }
    }
    return 1;
}

static int test_slope_gen_modes_and_quad(void)
{
    fl_slope_gen_t sg;
    float out4[FL_SLOPE_GEN_OUTS];
    uint32_t i, k;
    float diff_sum = 0.0f;

    /* Looping quad-phase LFO */
    fl_slope_gen_init(&sg, 48000.0);
    fl_slope_gen_set_mode(&sg, FL_SLOPE_MODE_LOOPING_LFO);
    fl_slope_gen_set_params(&sg, 2.0f, 0.5f, 0.3f, 0.1f, 1.0f);
    for (i = 0u; i < 12000u; ++i) {
        fl_slope_gen_process(&sg, out4);
        for (k = 0u; k < FL_SLOPE_GEN_OUTS; ++k) {
            if (!check(isfinite(out4[k]) && out4[k] >= 0.0f && out4[k] <= 1.0f, "slope bounds")) { return 0; }
        }
        diff_sum += fabsf(out4[0] - out4[1]) + fabsf(out4[1] - out4[2]);
    }
    if (!check(diff_sum > 100.0f, "slope quad outputs staggered")) { return 0; }

    /* AD one-shot terminates cleanly */
    fl_slope_gen_set_mode(&sg, FL_SLOPE_MODE_AD_ONESHOT);
    fl_slope_gen_set_params(&sg, 10.0f, 0.25f, -0.5f, 0.0f, 0.0f);
    fl_slope_gen_gate_on(&sg);
    for (i = 0u; i < 10000u; ++i) {
        fl_slope_gen_process(&sg, out4);
    }
    if (!check(sg.active == 0u && out4[0] == 0.0f, "slope AD one-shot finishes")) { return 0; }

    /* AR sustain holds peak while gated and releases after gate_off */
    fl_slope_gen_set_mode(&sg, FL_SLOPE_MODE_AR_SUSTAIN);
    fl_slope_gen_set_params(&sg, 20.0f, 0.5f, 0.0f, 0.0f, 0.0f);
    fl_slope_gen_gate_on(&sg);
    for (i = 0u; i < 4000u; ++i) {
        fl_slope_gen_process(&sg, out4);
    }
    if (!check(sg.holding_peak == 1u && out4[0] > 0.95f, "slope AR holds peak")) { return 0; }
    fl_slope_gen_gate_off(&sg);
    for (i = 0u; i < 4000u; ++i) {
        fl_slope_gen_process(&sg, out4);
    }
    return check(sg.active == 0u && out4[0] == 0.0f, "slope AR releases cleanly");
}

static int test_smat_slew_and_new_enums(void)
{
    fl_smat_t sm;
    float srcs[FL_MOD_SRC_COUNT];
    float dsts_ref[FL_MOD_DST_COUNT];
    float dsts_rt[FL_MOD_DST_COUNT];
    uint32_t i;
    float rise_val, fall_val;

    fl_smat_init(&sm);
    memset(srcs, 0, sizeof(srcs));
    srcs[FL_MOD_SRC_SLOPE_GEN] = 1.0f;
    srcs[FL_MOD_SRC_NPU_X] = 0.5f;
    srcs[FL_MOD_SRC_NPU_Y] = -0.25f;

    if (!check(fl_smat_set_slot(&sm, 0u, FL_MOD_SRC_SLOPE_GEN, FL_MOD_DST_SEND1, FL_MOD_SRC_NONE, 1.0f),
               "smat SLOPE->SEND1")) { return 0; }
    if (!check(fl_smat_set_slot(&sm, 1u, FL_MOD_SRC_NPU_X, FL_MOD_DST_MACRO_7, FL_MOD_SRC_NONE, 1.0f),
               "smat NPU_X->MACRO_7")) { return 0; }
    if (!check(fl_smat_set_slot(&sm, 2u, FL_MOD_SRC_NPU_Y, FL_MOD_DST_SEND2, FL_MOD_SRC_NONE, 1.0f),
               "smat NPU_Y->SEND2")) { return 0; }

    /* Zero slew matches fl_smat_eval bit-for-bit. */
    fl_smat_eval(&sm, srcs, dsts_ref);
    fl_smat_eval_rt(&sm, srcs, dsts_rt, 1.0 / 48000.0);
    if (!check(fabsf(dsts_ref[FL_MOD_DST_SEND1] - dsts_rt[FL_MOD_DST_SEND1]) < 1.0e-6f &&
               fabsf(dsts_ref[FL_MOD_DST_MACRO_7] - 0.5f) < 1.0e-6f &&
               fabsf(dsts_ref[FL_MOD_DST_SEND2] - (-0.25f)) < 1.0e-6f,
               "smat zero-slew parity & new enums")) { return 0; }

    /* Asymmetric slew: fast rise (2 ms), slow fall (80 ms). */
    fl_smat_init(&sm);
    (void)fl_smat_set_slot(&sm, 0u, FL_MOD_SRC_SLOPE_GEN, FL_MOD_DST_FILTER_CUTOFF, FL_MOD_SRC_NONE, 1.0f);
    (void)fl_smat_set_slot_slew(&sm, 0u, 2.0f, 80.0f);
    srcs[FL_MOD_SRC_SLOPE_GEN] = 1.0f;
    for (i = 0u; i < 480u; ++i) { /* 10 ms rise */
        fl_smat_eval_rt(&sm, srcs, dsts_rt, 1.0 / 48000.0);
    }
    rise_val = dsts_rt[FL_MOD_DST_FILTER_CUTOFF];
    if (!check(rise_val > 0.95f, "smat fast rise reaches >0.95")) { return 0; }

    srcs[FL_MOD_SRC_SLOPE_GEN] = 0.0f;
    for (i = 0u; i < 480u; ++i) { /* 10 ms fall */
        fl_smat_eval_rt(&sm, srcs, dsts_rt, 1.0 / 48000.0);
    }
    fall_val = dsts_rt[FL_MOD_DST_FILTER_CUTOFF];
    return check(fall_val > 0.70f && fall_val < rise_val, "smat slow fall lags cleanly");
}

static int test_arp_modes_and_tlv(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_arp_t arp, arp_dst;
    fl_arp_config_t acfg;
    uint8_t tlv[256];
    size_t sz;
    uint32_t m;
    uint32_t i;
    float buf_l[256], buf_r[256];

    if (!check(core != NULL, "core create")) { return 0; }
    fl_arp_init(&arp, 48000.0, 0xABCD1234u);

    for (m = 0u; m < (uint32_t)FL_ARP_MODE_COUNT; ++m) {
        memset(&acfg, 0, sizeof(acfg));
        acfg.enabled = 1u;
        acfg.mode = (uint8_t)m;
        acfg.octaves = 2u;
        acfg.latch = (m == FL_ARP_MODE_UP) ? 1u : 0u;
        acfg.div_idx = 4u; /* 1/16 */
        acfg.ratchet = (m == FL_ARP_MODE_DOWN) ? 3u : 1u;
        acfg.euclid_k = 5u;
        acfg.euclid_n = 8u;
        acfg.bpm = 140.0f;
        acfg.gate_pct = 50.0f;
        acfg.swing = 0.2f;

        fl_arp_set_config(&arp, &acfg);
        fl_arp_clear_notes(&arp, core, 0u);
        arp.triggers_fired = 0u;
        fl_arp_note_on(&arp, 60u, 100u);
        fl_arp_note_on(&arp, 64u, 96u);
        fl_arp_note_on(&arp, 67u, 92u);
        for (i = 0u; i < 64u; ++i) {
            fl_arp_process_block(&arp, core, 0u, 256u);
            fl_core_process(core, buf_l, buf_r, 256u);
        }
        if (!check(arp.triggers_fired > 0u, "arp mode fires triggers")) {
            fl_core_destroy(core);
            return 0;
        }
    }

    /* Latch check: note_off keeps held notes active. */
    acfg.latch = 1u;
    acfg.mode = FL_ARP_MODE_UP;
    fl_arp_set_config(&arp, &acfg);
    fl_arp_clear_notes(&arp, core, 0u);
    fl_arp_note_on(&arp, 60u, 100u);
    fl_arp_note_on(&arp, 67u, 100u);
    fl_arp_note_off(&arp, 60u);
    fl_arp_note_off(&arp, 67u);
    if (!check(arp.held_count == 2u, "arp latch retains notes")) {
        fl_core_destroy(core);
        return 0;
    }

    /* FLA3 TLV save/load round-trip + CRC rejection. */
    sz = fl_arp_save_tlv(&arp, tlv, sizeof(tlv));
    if (!check(sz > FL_ARP_TLV_HEADER && sz <= sizeof(tlv), "arp FLA3 size")) {
        fl_core_destroy(core);
        return 0;
    }
    fl_arp_init(&arp_dst, 48000.0, 0x1u);
    if (!check(fl_arp_load_tlv(&arp_dst, tlv, sz) == FL_ARP_TLV_OK, "arp FLA3 load OK")) {
        fl_core_destroy(core);
        return 0;
    }
    if (!check(arp_dst.held_count == 2u && arp_dst.cfg.octaves == 2u &&
               arp_dst.cfg.latch == 1u && fabsf(arp_dst.cfg.bpm - 140.0f) < 1.0e-4f,
               "arp FLA3 fields round-trip")) {
        fl_core_destroy(core);
        return 0;
    }
    tlv[sz - 1u] ^= 0x5Au;
    if (!check(fl_arp_load_tlv(&arp_dst, tlv, sz) == FL_ARP_TLV_ERR_CRC, "arp FLA3 rejects bad CRC")) {
        fl_core_destroy(core);
        return 0;
    }

    fl_arp_clear_notes(&arp, core, 0u);
    fl_core_destroy(core);
    return 1;
}

int main(void)
{
    if (!test_mseg_16_and_bpm_sync()) { return 1; }
    if (!test_lfo_advanced()) { return 1; }
    if (!test_slope_gen_modes_and_quad()) { return 1; }
    if (!test_smat_slew_and_new_enums()) { return 1; }
    if (!test_arp_modes_and_tlv()) { return 1; }
    printf("PASS: test_mod_arp_w3 (MSEG16+BPM, LFO adv, SlopeGen quad, SMAT slew, ARP 8-mode+FLA3)\n");
    return 0;
}
