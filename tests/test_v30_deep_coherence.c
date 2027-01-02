/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v3.0.0 Deep Coherence verification test: GM Bus, UMP 1.1, Poly AT, LZFSE state,
 * 2x halfband oversampling, acyclic engine bridges, and Core UI MIDI pages. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_ump.h"
#include "fl_v2/fl_zdf_oversample.h"
#include "fl_v2/fl_ui_core.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int check_cond(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        return 0;
    }
    return 1;
}

static float calc_rms(const float *l, const float *r, uint32_t n)
{
    double sum = 0.0;
    uint32_t i;
    for (i = 0u; i < n; ++i) {
        sum += (double)l[i] * l[i] + (double)r[i] * r[i];
    }
    return (float)sqrt(sum / (double)(2u * n));
}

int main(void)
{
    int ok = 1;
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core;
    float out_l[256], out_r[256];
    float rms_on, rms_off;
    uint32_t ump[2];
    uint8_t *comp = NULL;
    size_t comp_len = 0u;
    float wt[256];
    uint32_t i;
    fl_zdf_os2x_t os;
    fl_zdf_filter_t flt_l, flt_r;
    fl_ui_t *ui;
    fl_ui_cmd_list_t *list;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    ok &= check_cond(core != NULL, "fl_core_create");
    if (!ok) { return 1; }

    /* 1. Version & sample rate */
    ok &= check_cond(strcmp(fl_core_version_string(), "3.0.1") == 0, "version == 3.0.1");
    ok &= check_cond(fabs(fl_core_get_sample_rate(core) - 48000.0) < 0.1, "sample_rate == 48000");

    /* 2. Embedded 16-ch GM Bus audio path */
    fl_core_gm_bus_set_enabled(core, 1);
    fl_core_gm_bus_set_master_gain(core, 0.8f);
    fl_core_gm_bus_set_ch_vol(core, 0u, 110u);
    fl_core_gm_bus_note_on(core, 0u, 60u, 110u);
    fl_core_process(core, out_l, out_r, 256u);
    rms_on = calc_rms(out_l, out_r, 256u);
    ok &= check_cond(isfinite(rms_on) && rms_on > 1e-4f, "gm_bus produces audio");

    fl_core_gm_bus_set_ch_mute(core, 0u, 1);
    fl_core_process(core, out_l, out_r, 256u);
    rms_off = calc_rms(out_l, out_r, 256u);
    ok &= check_cond(rms_off < 1e-5f, "gm_bus mute silences channel");
    fl_core_gm_bus_set_ch_mute(core, 0u, 0);
    fl_core_gm_bus_all_sound_off(core);
    fl_core_gm_bus_set_enabled(core, 0);

    /* 3. Per-note Poly AT independence */
    fl_core_poly_pressure(core, 0u, 60u, 0.9f);
    fl_core_poly_pressure(core, 0u, 64u, 0.4f);
    ok &= check_cond(fabsf(fl_core_get_poly_pressure(core, 0u, 60u) - 0.9f) < 1e-3f, "poly_at 60");
    ok &= check_cond(fabsf(fl_core_get_poly_pressure(core, 0u, 64u) - 0.4f) < 1e-3f, "poly_at 64");
    fl_core_note_off_ch(core, 0u, 60u, 0u);
    fl_core_process(core, out_l, out_r, 64u);
    ok &= check_cond(fl_core_get_poly_pressure(core, 0u, 60u) < 1e-3f, "poly_at 60 cleared on off");
    ok &= check_cond(fabsf(fl_core_get_poly_pressure(core, 0u, 64u) - 0.4f) < 1e-3f, "poly_at 64 preserved");

    /* 4. MIDI 2.0 UMP 1.1 RX */
    fl_ump_encode_m2_note_on(0u, 0u, 67u, 52000u, 0u, 0u, ump);
    ok &= check_cond(fl_core_rx_ump(core, ump, 2u) == 2, "ump m2 note on");
    fl_ump_encode_m2_poly_at(0u, 0u, 67u, 0x80000000u, ump);
    ok &= check_cond(fl_core_rx_ump(core, ump, 2u) == 2, "ump m2 poly at");
    ok &= check_cond(fabsf(fl_core_get_poly_pressure(core, 0u, 67u) - 0.5f) < 0.01f, "ump poly at value");
    fl_ump_encode_m2_note_off(0u, 0u, 67u, 0u, 0u, 0u, ump);
    ok &= check_cond(fl_core_rx_ump(core, ump, 2u) == 2, "ump m2 note off");
    fl_core_all_notes_off(core);

    /* 5. LZFSE ("FLLZ") compressed state roundtrip */
    fl_core_set_track_param(core, 0u, FL_PARAM_FILTER_CUTOFF, 1234.0f);
    comp = (uint8_t *)malloc(262144u);
    ok &= check_cond(comp != NULL, "alloc comp");
    if (comp != NULL) {
        comp_len = fl_core_save_state_compressed(core, comp, 262144u);
        ok &= check_cond(comp_len > 16u && memcmp(comp, "FLLZ", 4u) == 0, "FLLZ header");
        fl_core_set_track_param(core, 0u, FL_PARAM_FILTER_CUTOFF, 8000.0f);
        ok &= check_cond(fl_core_load_state_compressed(core, comp, comp_len) == 0, "FLLZ load");
        ok &= check_cond(fabsf(fl_core_get_track_param(core, 0u, FL_PARAM_FILTER_CUTOFF) - 1234.0f) < 2.0f,
                         "FLLZ restored cutoff");
        free(comp);
    }

    /* 6. Acyclic engine bridges (Labyrinth + Vitalis user WT) */
    fl_engines_sync_labyrinth(core, 0xA5A5u, 0x5A5Au, 12u, 10u, 1u, 0u, 0.25f);
    for (i = 0u; i < 256u; ++i) {
        wt[i] = sinf(6.2831853f * (float)i / 256.0f);
    }
    ok &= check_cond(fl_engines_vitalis_set_user_wt(core, 0u, wt, 256u) == 1, "vitalis user wt");

    /* 7. 2x polyphase IIR halfband oversampler sanity */
    fl_zdf_os2x_init(&os, 48000.0, 1);
    fl_zdf_init(&flt_l, 96000.0, FL_ZDF_LADDER_4P);
    fl_zdf_init(&flt_r, 96000.0, FL_ZDF_LADDER_4P);
    fl_zdf_set_params(&flt_l, 1500.0f, 0.35f, 1.5f, 0.0f);
    fl_zdf_set_params(&flt_r, 1500.0f, 0.35f, 1.5f, 0.0f);
    for (i = 0u; i < 256u; ++i) {
        out_l[i] = (i == 0u) ? 1.0f : 0.0f;
        out_r[i] = (i == 0u) ? 1.0f : 0.0f;
    }
    fl_zdf_os2x_process_block(&os, &flt_l, &flt_r, out_l, out_r, 256u);
    ok &= check_cond(isfinite(out_l[0]) && isfinite(out_l[15]), "os2x finite output");

    /* 8. Core UI MIDI pages render cleanly (zero cmd overflow) */
    ui = fl_ui_create();
    list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    ok &= check_cond(ui != NULL && list != NULL, "fl_ui_create + cmd_list");
    if (ui != NULL && list != NULL) {
        fl_ui_set_group_page(ui, FL_UI_GRP_SYS, 1u); /* SYS>MIDI */
        fl_ui_build_frame(ui, core, NULL, list);
        ok &= check_cond(list->cmd_count > 0u, "render SYS>MIDI");
        fl_ui_set_group_page(ui, FL_UI_GRP_SYS, 2u); /* SYS>CC LRN */
        fl_ui_build_frame(ui, core, NULL, list);
        ok &= check_cond(list->cmd_count > 0u, "render SYS>CC LRN");
        fl_ui_set_group_page(ui, FL_UI_GRP_SYS, 5u); /* SYS>CTRL ALL */
        fl_ui_build_frame(ui, core, NULL, list);
        ok &= check_cond(list->cmd_count > 0u, "render SYS>CTRL ALL");
    }
    free(list);
    if (ui != NULL) { fl_ui_destroy(ui); }

    fl_core_destroy(core);
    printf("test_v30_deep_coherence: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
