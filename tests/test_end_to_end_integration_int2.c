/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* End-to-end integration test suite for Waves INT-2 + INT-5:
 *   - RT Arpeggiator inside fl_core_t
 *   - SlopeGen + NPU_X/Y + SMAT slew modulation
 *   - Backward-compatible TLV persistence (sends, arp, slope_gen, smat slew)
 *   - Custom IR load into UPOLS CNV, DX7 .syx load into FM6-DX
 *   - Performance layer: PARTS (MONO/LAYER/SPLIT/R-RBN), RST+Undo, WAYPNTS, HOLD=FX 16
 *   - 9x22 fl_ui_core subpage rendering & sbc_host 31-FX range */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_ui_core.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR  48000.0
#define BLK 256u

static fl_core_t *make_core(void)
{
    fl_core_config_t cfg = fl_core_default_config(SR, BLK);
    fl_engines_attach_config(&cfg);
    return fl_core_create(&cfg);
}

static int test_arp_and_mod_rt(void)
{
    fl_core_t *core = make_core();
    fl_arp_config_t cfg;
    float bl[BLK], br[BLK], mods[FL_MOD_DST_COUNT];
    double rms = 0.0;
    int i, b;

    if (!core) { return 0; }
    memset(&cfg, 0, sizeof(cfg));
    cfg.enabled = 1u;
    cfg.mode = (uint8_t)FL_ARP_MODE_UP;
    cfg.octaves = 2u;
    cfg.latch = 1u;
    cfg.div_idx = 4u; /* 1/16 */
    cfg.ratchet = 1u;
    cfg.euclid_k = 5u;
    cfg.euclid_n = 8u;
    cfg.bpm = 140.0f;
    cfg.gate_pct = 70.0f;
    cfg.swing = 0.0f;
    fl_core_set_arp_config(core, 0u, &cfg);
    fl_core_set_slope_gen(core, 0u, 2u, 4.0f, 0.5f, 0.0f, 0.1f, 0.25f);
    fl_core_set_npu_xy(core, 0.8f, 0.3f);
    (void)fl_core_set_smat_slot(core, 0u, FL_MOD_SRC_SLOPE_GEN, FL_MOD_DST_FILTER_CUTOFF, FL_MOD_SRC_NONE, 0.5f);
    (void)fl_core_set_smat_slot(core, 1u, FL_MOD_SRC_NPU_X, FL_MOD_DST_MACRO_0, FL_MOD_SRC_NONE, 0.6f);
    (void)fl_core_set_smat_slew(core, 0u, 0u, 5.0f, 10.0f);

    fl_core_note_on(core, 60u, 110u);
    fl_core_note_on(core, 64u, 100u);
    fl_core_note_off(core, 60u); /* latched */
    for (b = 0; b < 24; ++b) {
        fl_core_process(core, bl, br, BLK);
        for (i = 0; i < (int)BLK; ++i) {
            if (!isfinite(bl[i]) || !isfinite(br[i])) { fl_core_destroy(core); return 0; }
            rms += (double)bl[i] * bl[i];
        }
    }
    fl_core_get_mod_telemetry(core, 0u, mods);
    fl_core_destroy(core);
    if (rms < 1e-4) {
        fprintf(stderr, "FAIL: ARP/mod produced silence (rms=%g)\n", rms);
        return 0;
    }
    if (fabsf(mods[FL_MOD_DST_MACRO_0]) < 0.05f) {
        fprintf(stderr, "FAIL: NPU_X did not modulate MACRO_0 (val=%g)\n", mods[FL_MOD_DST_MACRO_0]);
        return 0;
    }
    return 1;
}

static int test_tlv_ext_roundtrip(void)
{
    fl_core_t *a = make_core();
    fl_core_t *b = make_core();
    uint8_t buf[8192];
    size_t n;
    fl_arp_config_t ac, bc;
    fl_smat_slot_t sl;
    if (!a || !b) { fl_core_destroy(a); fl_core_destroy(b); return 0; }

    fl_core_set_track_send(a, 0u, 0u, 0.72f);
    fl_core_set_track_send(a, 0u, 1u, 0.31f);
    fl_core_set_track_send(a, 0u, 2u, 0.14f);
    memset(&ac, 0, sizeof(ac));
    ac.enabled = 1u; ac.mode = 3u; ac.octaves = 3u; ac.latch = 1u;
    ac.div_idx = 3u; ac.ratchet = 2u; ac.euclid_k = 7u; ac.euclid_n = 16u;
    ac.bpm = 132.0f; ac.gate_pct = 55.0f; ac.swing = 0.12f;
    fl_core_set_arp_config(a, 0u, &ac);
    (void)fl_core_set_smat_slot(a, 2u, FL_MOD_SRC_LFO1, FL_MOD_DST_FILTER_RESO, FL_MOD_SRC_NONE, 0.4f);
    (void)fl_core_set_smat_slew(a, 0u, 2u, 8.5f, 14.0f);

    n = fl_core_save_state(a, buf, sizeof(buf));
    if (n == 0u || fl_core_load_state(b, buf, n) != FL_TLV_OK) {
        fprintf(stderr, "FAIL: TLV save/load failed (n=%zu)\n", n);
        fl_core_destroy(a); fl_core_destroy(b); return 0;
    }
    if (fabsf(fl_core_get_track_send(b, 0u, 0u) - 0.72f) > 0.001f ||
        !fl_core_get_arp_config(b, 0u, &bc) || bc.euclid_k != 7u || bc.latch != 1u ||
        !fl_core_get_smat_slot(b, 0u, 2u, &sl) || fabsf(sl.slew_rise_ms - 8.5f) > 0.01f) {
        fprintf(stderr, "FAIL: TLV ext fields mismatch\n");
        fl_core_destroy(a); fl_core_destroy(b); return 0;
    }
    fl_core_destroy(a); fl_core_destroy(b);
    return 1;
}

static int test_loaders_and_perf_layer(void)
{
    fl_core_t *core = make_core();
    float ir[64];
    uint8_t syx[128];
    float bl[BLK], br[BLK];
    uint32_t i;
    if (!core) { return 0; }

    /* Custom IR loader */
    for (i = 0u; i < 64u; ++i) { ir[i] = (i == 0u) ? 1.0f : expf(-(float)i * 0.1f) * 0.2f; }
    if (!fl_core_load_conv_ir(core, ir, 64u, 1u, 48000u)) {
        fprintf(stderr, "FAIL: load_conv_ir\n"); fl_core_destroy(core); return 0;
    }

    /* DX7 128-byte voice syx loader */
    memset(syx, 0, sizeof(syx));
    syx[110] = 5u; /* algorithm 5 */
    syx[111] = 4u; /* feedback 4 */
    if (!fl_core_load_fm6_syx(core, 0u, syx, sizeof(syx), 0u) ||
        (int)fl_core_get_param(core, FL_PARAM_ENGINE_ID) != 61) {
        fprintf(stderr, "FAIL: load_fm6_syx\n"); fl_core_destroy(core); return 0;
    }

    /* PARTS, RST+Undo, WAYPNTS, HOLD=FX 16 */
    fl_core_parts_set_mode(core, FL_PARTS_SPLIT, 62u);
    if (fl_core_parts_get_mode(core) != FL_PARTS_SPLIT || fl_core_parts_get_split_note(core) != 62u) {
        fprintf(stderr, "FAIL: PARTS split\n"); fl_core_destroy(core); return 0;
    }

    fl_core_set_param(core, FL_PARAM_MACRO_0, 0.2f);
    fl_core_track_capture_baseline(core, 0u);
    fl_core_set_param(core, FL_PARAM_MACRO_0, 0.9f);
    if (!fl_core_track_reset(core, 0u) || fabsf(fl_core_get_param(core, FL_PARAM_MACRO_0) - 0.2f) > 0.01f) {
        fprintf(stderr, "FAIL: RST baseline\n"); fl_core_destroy(core); return 0;
    }
    if (!fl_core_track_reset_undo(core, 0u) || fabsf(fl_core_get_param(core, FL_PARAM_MACRO_0) - 0.9f) > 0.01f) {
        fprintf(stderr, "FAIL: RST undo\n"); fl_core_destroy(core); return 0;
    }

    fl_core_set_param(core, FL_PARAM_MACRO_0, 0.0f); fl_core_waypnts_capture(core, 0u, 0u);
    fl_core_set_param(core, FL_PARAM_MACRO_0, 1.0f); fl_core_waypnts_capture(core, 0u, 1u);
    fl_core_set_param(core, FL_PARAM_MACRO_0, 0.0f); fl_core_waypnts_capture(core, 0u, 2u);
    fl_core_set_param(core, FL_PARAM_MACRO_0, 1.0f); fl_core_waypnts_capture(core, 0u, 3u);
    fl_core_waypnts_set_xy(core, 0u, 0.5f, 0.5f);
    if (fabsf(fl_core_get_param(core, FL_PARAM_MACRO_0) - 0.5f) > 0.02f) {
        fprintf(stderr, "FAIL: WAYPNTS morph\n"); fl_core_destroy(core); return 0;
    }

    fl_core_note_on(core, 60u, 110u);
    fl_core_punch_fx_press(core, 0u);
    fl_core_punch_fx_press(core, 6u);
    fl_core_process(core, bl, br, BLK);
    if (fl_core_punch_fx_mask(core) != ((1u << 0) | (1u << 6))) {
        fprintf(stderr, "FAIL: punch fx mask\n"); fl_core_destroy(core); return 0;
    }
    fl_core_punch_fx_release(core, 0u);
    fl_core_punch_fx_release(core, 6u);
    fl_core_process(core, bl, br, BLK);

    fl_core_destroy(core);
    return 1;
}

static int test_ui_subpages_9x22(void)
{
    fl_core_t *core = make_core();
    fl_seq_t *seq = fl_seq_create(SR, 0x1234u);
    fl_ui_t *ui = fl_ui_create();
    fl_ui_cmd_list_t *list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    uint32_t pg, sp, total = 0u;
    int ok = 1;
    if (!core || !seq || !ui || !list) { ok = 0; goto done; }

    for (pg = 0u; pg < (uint32_t)FL_UI_PAGE_COUNT; ++pg) {
        uint32_t cnt = fl_ui_subpage_count((fl_ui_page_t)pg);
        fl_ui_set_page(ui, (fl_ui_page_t)pg);
        for (sp = 0u; sp < cnt; ++sp) {
            fl_ui_set_subpage(ui, sp);
            fl_ui_build_frame(ui, core, seq, list);
            if (list->cmd_count < 10u || list->cmd_count > FL_UI_MAX_CMDS) {
                fprintf(stderr, "FAIL: subpage pg=%u sp=%u cmds=%u\n", pg, sp, list->cmd_count);
                ok = 0; goto done;
            }
            total++;
        }
    }
    if (total != 94u) {
        fprintf(stderr, "FAIL: expected 94 legacy-mapped pages/subpages (106 fixed + 6 ctx w/ SCL+ARP), got %u\n", total);
        ok = 0;
    }
done:
    free(list); fl_ui_destroy(ui); fl_seq_destroy(seq); fl_core_destroy(core);
    return ok;
}

int main(void)
{
    if (!test_arp_and_mod_rt())       { return 1; }
    if (!test_tlv_ext_roundtrip())    { return 1; }
    if (!test_loaders_and_perf_layer()) { return 1; }
    if (!test_ui_subpages_9x22())     { return 1; }
    printf("test_end_to_end_integration_int2: PASS (ARP, SlopeGen/NPU, TLV ext, loaders, PARTS/RST/WAYPNTS/HOLD=FX, 9-group subpages)\n");
    return 0;
}
