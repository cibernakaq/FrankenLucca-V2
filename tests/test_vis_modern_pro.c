/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.10.0 Flagship Visual Suite unit test:
 *  - Option A default (MODERN PRO + FL_UI_VIS_HYBRID)
 *  - All 8 HOME visualizer modes & CLASSIC 5-mode clamping
 *  - All 79 engines on EDIT canvas (no NaN / cmd overflow)
 *  - All 62 FX on INS detail canvas (no NaN / cmd overflow)
 *  - MASTER BUS scrolling LUFS/GR history
 *  - Real DSP fl_core_get_mod_vis_telemetry() movement during note playback */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_ui_core.h"

#define UI_SR 48000.0

static int g_checks = 0;
#define CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 1; } \
} while (0)

static int list_ok(const fl_ui_cmd_list_t *l, uint32_t ctx_id)
{
    uint32_t i;
    if (l == NULL || l->cmd_count == 0u || l->cmd_count > FL_UI_MAX_CMDS) {
        fprintf(stderr, "list_ok fail (ctx=%u): count=%u (max=%u)\n",
                ctx_id, l ? l->cmd_count : 0u, (unsigned)FL_UI_MAX_CMDS);
        return 0;
    }
    for (i = 0u; i < l->cmd_count; ++i) {
        const fl_ui_cmd_t *c = &l->cmds[i];
        if (!isfinite(c->a) || !isfinite(c->b) || !isfinite(c->c) ||
            !isfinite(c->d) || !isfinite(c->e) || !isfinite(c->f)) {
            fprintf(stderr, "list_ok fail (ctx=%u): idx=%u type=%u a..f=%g %g %g %g %g %g\n",
                    ctx_id, i, (unsigned)c->type,
                    (double)c->a, (double)c->b, (double)c->c,
                    (double)c->d, (double)c->e, (double)c->f);
            return 0;
        }
    }
    return 1;
}

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(UI_SR, 256u);
    fl_core_t *core;
    fl_seq_t *seq;
    fl_ui_t *ui;
    fl_ui_cmd_list_t *list;
    float out_l[256], out_r[256];
    uint32_t i, e, fx;
    fl_mod_vis_telemetry_t mv0, mv1;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    seq = fl_seq_create(UI_SR, 0x2100u);
    ui = fl_ui_create();
    list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    CHECK(core && seq && ui && list, "allocate core/seq/ui/list");

    /* 1. Version sync & Option A defaults */
    CHECK(strcmp(fl_core_version_string(), "3.0.1") == 0, "fl_core_version_string == 3.0.1");
    CHECK(fl_ui_get_vis_style(ui) == FL_UI_VIS_STYLE_MODERN, "default vis_style == MODERN");
    CHECK(fl_ui_get_vis_mode(ui) == FL_UI_VIS_HYBRID, "default vis_mode == HYBRID (Option A)");

    /* 2. Generate real audio so scope/FFT/DSP modulation telemetry are live */
    fl_core_note_on_ch(core, 0u, 60u, 112u);
    fl_core_get_mod_vis_telemetry(core, 0u, &mv0);
    for (i = 0u; i < 8u; ++i) {
        fl_core_process(core, out_l, out_r, 256u);
    }
    fl_core_get_mod_vis_telemetry(core, 0u, &mv1);
    CHECK(mv1.active == 1u, "mod_vis active during note playback");
    CHECK(mv1.env_amp_lvl > 0.01f, "mod_vis real env_amp_lvl > 0.01");
    CHECK(mv1.lfo1_phase != mv0.lfo1_phase || mv1.slope_phase != mv0.slope_phase,
          "mod_vis real LFO/slope phase advances");

    /* 3. All 8 HOME visualizer modes in MODERN PRO (pushing sonogram history) */
    fl_ui_set_group_page(ui, FL_UI_GRP_HOME, 0u);
    for (i = 0u; i < (uint32_t)FL_UI_VIS_COUNT; ++i) {
        fl_ui_set_vis_mode(ui, (fl_ui_vis_mode_t)i);
        fl_ui_build_frame(ui, core, seq, list);
        CHECK(list_ok(list, i), "HOME MODERN mode valid cmd list");
    }
    /* Sonogram stress: 25 consecutive frames stay safely under FL_UI_MAX_CMDS */
    fl_ui_set_vis_mode(ui, FL_UI_VIS_SONOGRAM);
    for (i = 0u; i < 25u; ++i) {
        fl_ui_build_frame(ui, core, seq, list);
        CHECK(list_ok(list, i) && list->cmd_count < FL_UI_MAX_CMDS, "SONOGRAM under cmd cap");
    }

    /* 4. CLASSIC clamping */
    fl_ui_set_vis_style(ui, FL_UI_VIS_STYLE_CLASSIC);
    CHECK(fl_ui_get_vis_mode(ui) == FL_UI_VIS_RADIAL, "CLASSIC clamps mode >= 5 to RADIAL");
    fl_ui_set_vis_mode(ui, FL_UI_VIS_HYBRID);
    CHECK(fl_ui_get_vis_mode(ui) == FL_UI_VIS_RADIAL, "CLASSIC ignores HYBRID set");
    fl_ui_set_vis_style(ui, FL_UI_VIS_STYLE_MODERN);

    /* 5. All 79 engines on EDIT canvas */
    fl_ui_set_group_page(ui, FL_UI_GRP_EDIT, 0u);
    for (e = 0u; e < fl_core_engine_count(core); ++e) {
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)e);
        fl_core_process(core, out_l, out_r, 64u);
        fl_ui_build_frame(ui, core, seq, list);
        CHECK(list_ok(list, e), "EDIT engine canvas valid for all 79 engines");
    }

    /* 6. All 62 FX on FX INS 1 detail canvas */
    fl_ui_set_group_page(ui, FL_UI_GRP_FX, 6u);
    for (fx = 0u; fx < (uint32_t)FL_FX_TYPE_COUNT; ++fx) {
        fl_core_set_param(core, FL_PARAM_FX_TYPE, (float)fx);
        fl_core_process(core, out_l, out_r, 64u);
        fl_ui_build_frame(ui, core, seq, list);
        CHECK(list_ok(list, fx), "FX INS 1 visualizer valid for all 62 FX");
    }

    /* 7. MASTER BUS scrolling LUFS/GR, HOME MIXER peak hold, ENV/LFO DSP live, [NAV] 2-row SEQ */
    fl_ui_set_group_page(ui, FL_UI_GRP_FX, 5u);
    for (i = 0u; i < 6u; ++i) { fl_ui_build_frame(ui, core, seq, list); CHECK(list_ok(list, i), "MASTER valid"); }
    fl_ui_set_group_page(ui, FL_UI_GRP_HOME, 1u);
    fl_ui_build_frame(ui, core, seq, list); CHECK(list_ok(list, 0u), "MIXER valid");
    fl_ui_set_group_page(ui, FL_UI_GRP_ENV, 2u);
    fl_ui_build_frame(ui, core, seq, list); CHECK(list_ok(list, 0u), "MSEG DSP live valid");
    fl_ui_set_group_page(ui, FL_UI_GRP_LFO, 0u);
    fl_ui_build_frame(ui, core, seq, list); CHECK(list_ok(list, 0u), "LFO 1-2 DSP live valid");
    fl_ui_toggle_nav_map(ui);
    fl_ui_build_frame(ui, core, seq, list); CHECK(list_ok(list, 0u), "[NAV] 2-row SEQ valid");

    printf("OK [test_vis_modern_pro]: %d checks passed\n", g_checks);
    free(list); fl_ui_destroy(ui); fl_seq_destroy(seq); fl_core_destroy(core);
    return 0;
}
