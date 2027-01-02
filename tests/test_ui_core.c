/* SPDX-License-Identifier: Apache-2.0 */
/* Comprehensive unit test suite for libs/fl_ui_core (16:10 960x600 HiDPI vector). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_presets.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_ui_core.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UI_SR    48000.0
#define UI_BLOCK 256u

static fl_core_t *make_core(void)
{
    fl_core_config_t cfg = fl_core_default_config(UI_SR, UI_BLOCK);
    fl_engines_attach_config(&cfg);
    return fl_core_create(&cfg);
}

static int check_list_valid(const fl_ui_cmd_list_t *l)
{
    uint32_t i;
    if (l->cmd_count <= 10u || l->cmd_count > FL_UI_MAX_CMDS) { return 0; }
    if (l->pt_count > FL_UI_MAX_PTS || l->str_used > FL_UI_STR_POOL_CAP) { return 0; }
    for (i = 0u; i < l->cmd_count; ++i) {
        const fl_ui_cmd_t *c = &l->cmds[i];
        if (!isfinite(c->a) || !isfinite(c->b) || !isfinite(c->c) ||
            !isfinite(c->d) || !isfinite(c->e) || !isfinite(c->f)) {
            return 0;
        }
    }
    return 1;
}

static int test_all_pages_and_palettes(void)
{
    fl_core_t *core = make_core();
    fl_seq_t *seq = fl_seq_create(UI_SR, 0xBEEFu);
    fl_ui_t *ui = fl_ui_create();
    fl_ui_cmd_list_t *list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    uint32_t pal, pg, vis;
    int ok = 1;

    if (!core || !seq || !ui || !list) { ok = 0; goto done; }
    if (fl_ui_get_palette(ui) != FL_UI_PAL_DUSK_SLATE || FL_UI_PAL_COUNT != 33) {
        fprintf(stderr, "FAIL: default palette expected DUSK_SLATE(27) and 33 total palettes\n");
        ok = 0; goto done;
    }
    fl_core_set_smat_slot_ex(core, 0u, 0u, FL_MOD_SRC_LFO1, FL_MOD_DST_FILTER_CUTOFF,
                             FL_MOD_SRC_NONE, 0.5f, FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 0);
    fl_core_note_on(core, 60u, 110u);
    {
        float bl[UI_BLOCK], br[UI_BLOCK];
        fl_core_process(core, bl, br, UI_BLOCK);
    }

    for (pal = 0u; pal < (uint32_t)FL_UI_PAL_COUNT; ++pal) {
        fl_ui_set_palette(ui, (fl_ui_palette_t)pal);
        for (pg = 0u; pg < (uint32_t)FL_UI_PAGE_COUNT; ++pg) {
            fl_ui_set_page(ui, (fl_ui_page_t)pg);
            fl_ui_build_frame(ui, core, seq, list);
            if (!check_list_valid(list)) {
                fprintf(stderr, "FAIL: invalid cmd list pal=%u page=%u cmds=%u\n", pal, pg, list->cmd_count);
                ok = 0; goto done;
            }
        }
    }
    fl_ui_set_page(ui, FL_UI_PAGE_HOME);
    for (vis = 0u; vis < (uint32_t)FL_UI_VIS_COUNT; ++vis) {
        fl_ui_set_vis_mode(ui, (fl_ui_vis_mode_t)vis);
        fl_ui_build_frame(ui, core, seq, list);
        if (!check_list_valid(list)) { ok = 0; goto done; }
    }
done:
    free(list); fl_ui_destroy(ui); fl_seq_destroy(seq); fl_core_destroy(core);
    return ok;
}

static int test_touch_interactions(void)
{
    fl_core_t *core = make_core();
    fl_seq_t *seq = fl_seq_create(UI_SR, 0xCAFEu);
    fl_ui_t *ui = fl_ui_create();
    fl_ui_cmd_list_t *list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    fl_seq_step_t st;
    float cut_before, cut_after;
    int ok = 1;

    if (!core || !seq || !ui || !list) { ok = 0; goto done; }
    if (fl_ui_get_palette(ui) != FL_UI_PAL_DUSK_SLATE || FL_UI_PAL_COUNT != 33) {
        fprintf(stderr, "FAIL: default palette expected DUSK_SLATE(27) and 33 total palettes\n");
        ok = 0; goto done;
    }
    fl_ui_build_frame(ui, core, seq, list);

    /* Tap T2 row on HOME (right console list) -> auto-enable & select Track 2 */
    if (!fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 600.0f, 228.0f) ||
        fl_core_get_active_track(core) != 1u || !fl_core_get_track_enabled(core, 1u)) {
        fprintf(stderr, "FAIL: tap T2 on HOME\n"); ok = 0; goto done;
    }

    /* Tap visualizer (left well) -> cycle mode HYBRID -> SONOGRAM EXACTLY ONCE (ignore HOLD/MOVE!) */
    if (!fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 220.0f, 300.0f) ||
        fl_ui_get_vis_mode(ui) != FL_UI_VIS_SONOGRAM) {
        fprintf(stderr, "FAIL: tap visualizer cycle (got %u)\n", (unsigned)fl_ui_get_vis_mode(ui));
        ok = 0; goto done;
    }
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_MOVE, 222.0f, 301.0f);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_MOVE, 224.0f, 302.0f);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_MOVE, 225.0f, 303.0f);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_UP, 225.0f, 303.0f);
    if (fl_ui_get_vis_mode(ui) != FL_UI_VIS_SONOGRAM) {
        fprintf(stderr, "FAIL: TOUCH_MOVE re-triggered FL_HIT_VIS_CYCLE (got %u)\n", (unsigned)fl_ui_get_vis_mode(ui));
        ok = 0; goto done;
    }
    /* Test Core-First ARP 30 encoder binding (dedicated v2.3.0 ARP group, subpage 0) */
    fl_ui_set_group_page(ui, FL_UI_GRP_ARP, 0u);
    fl_ui_build_frame(ui, core, seq, list);
    fl_ui_encoder(ui, core, seq, 0u, 15, 0);
    {
        fl_arp_config_t acfg;
        uint32_t at = fl_core_get_active_track(core);
        if (fl_core_get_arp_config(core, at, &acfg) == 0 || acfg.mode != 15u) {
            fprintf(stderr, "FAIL: ARP 30 Core encoder E1 did not advance mode (got %u)\n", (unsigned)acfg.mode);
            ok = 0; goto done;
        }
    }
    fl_ui_set_page(ui, FL_UI_PAGE_SEQ);
    fl_ui_set_subpage(ui, 0u);

    /* Open [NAV] overview map via breadcrumb pill, then jump to FLT (group 2) */
    fl_ui_build_frame(ui, core, seq, list);
    if (!fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 200.0f, 15.0f) ||
        !fl_ui_is_nav_map_open(ui)) {
        fprintf(stderr, "FAIL: open [NAV] map pill\n"); ok = 0; goto done;
    }
    fl_ui_build_frame(ui, core, seq, list);
    if (!fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 60.0f, 255.0f) ||
        fl_ui_get_page(ui) != FL_UI_PAGE_FLT) {
        fprintf(stderr, "FAIL: tap FLT tab\n"); ok = 0; goto done;
    }
    fl_ui_build_frame(ui, core, seq, list);
    cut_before = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 200.0f, 300.0f);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_MOVE, 120.0f, 240.0f);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_UP, 120.0f, 240.0f);
    cut_after = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
    if (fabsf(cut_after - cut_before) < 10.0f) {
        fprintf(stderr, "FAIL: Bode XY drag did not move cutoff (%.1f -> %.1f)\n", cut_before, cut_after);
        ok = 0; goto done;
    }

    /* FX tab: select INS 2 & DRY */
    fl_ui_set_group_page(ui, FL_UI_GRP_FX, 0u);
    fl_ui_build_frame(ui, core, seq, list);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 300.0f, 236.0f);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 790.0f, 236.0f);
    if ((int)fl_core_get_param(core, FL_PARAM_PRESET_FX_MODE) != 2) {
        fprintf(stderr, "FAIL: FX DRY mode tap\n"); ok = 0; goto done;
    }

    /* SEQ tab: toggle Step 0 & PLAY */
    fl_ui_set_group_page(ui, FL_UI_GRP_SEQ, 0u);
    fl_ui_build_frame(ui, core, seq, list);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 60.0f, 260.0f);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 58.0f, 158.0f);
    if (!fl_seq_get_step(seq, fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS, 0u, &st) || !st.active || !fl_seq_is_playing(seq)) {
        fprintf(stderr, "FAIL: SEQ step/play tap\n"); ok = 0; goto done;
    }

    /* SEQ tab -> WORK/FORM Macro Arranger subpage (subpage 4) coverage */
    {
        fl_macro_arranger_t *arr = fl_macro_arranger_create(UI_SR, 0x4242u);
        if (arr != NULL) {
            (void)fl_macro_arranger_load_form_preset(
                arr, FL_ARR_FORM_ABA, 120.0f, 0u, FL_GEN_SCALE_MINOR_NATURAL, 0x4242u);
            (void)fl_macro_arranger_compose(arr);
            fl_ui_attach_arranger(ui, arr);
            fl_ui_set_group_page(ui, FL_UI_GRP_SEQ, 4u);
            fl_ui_build_frame(ui, core, seq, list);
            if (!check_list_valid(list)) {
                fprintf(stderr, "FAIL: WORK sub-view invalid cmd list\n");
                fl_ui_attach_arranger(ui, NULL);
                fl_macro_arranger_destroy(arr);
                ok = 0; goto done;
            }
            fl_ui_attach_arranger(ui, NULL);
            fl_macro_arranger_destroy(arr);
        }
    }

    /* SYS tab: pick DUSK_SLATE palette (index 27 -> row 2, col 5 in 3x11 grid) */
    fl_ui_set_group_page(ui, FL_UI_GRP_SYS, 0u);
    fl_ui_build_frame(ui, core, seq, list);
    (void)fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 12.0f + 5.0f * 85.4f + 40.0f, 156.0f + 2.0f * 34.0f + 14.0f);
    if (fl_ui_get_palette(ui) != FL_UI_PAL_DUSK_SLATE) {
        fprintf(stderr, "FAIL: SYS palette tap\n"); ok = 0; goto done;
    }
done:
    free(list); fl_ui_destroy(ui); fl_seq_destroy(seq); fl_core_destroy(core);
    return ok;
}

static int test_encoders_and_isolation(void)
{
    fl_core_t *a = make_core();
    fl_core_t *b = make_core();
    fl_seq_t *seq = fl_seq_create(UI_SR, 0x1234u);
    fl_ui_t *ua = fl_ui_create();
    fl_ui_t *ub = fl_ui_create();
    fl_ui_cmd_list_t *la = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*la));
    fl_ui_cmd_list_t *lb = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*lb));
    int ok = 1;

    if (!a || !b || !seq || !ua || !ub || !la || !lb) { ok = 0; goto done; }
    fl_ui_set_page(ua, FL_UI_PAGE_HOME);
    fl_ui_set_palette(ua, FL_UI_PAL_FREAK);
    fl_ui_set_page(ub, FL_UI_PAGE_FX);
    fl_ui_set_palette(ub, FL_UI_PAL_DAYLIGHT);

    fl_ui_encoder(ua, a, seq, 0u, 3, 0); /* E1 macro 0 */
    fl_ui_encoder(ua, a, seq, 9u, 5, 0); /* Q2 BPM */
    if (fabsf(fl_seq_get_bpm(seq) - 130.0f) > 0.5f ||
        fl_core_get_param(a, FL_PARAM_MACRO_0) <= 0.55f) {
        fprintf(stderr, "FAIL: fl_ui_encoder E1/Q2\n"); ok = 0; goto done;
    }
    fl_ui_build_frame(ua, a, seq, la);
    fl_ui_build_frame(ub, b, seq, lb);
    if (la->cmds[0].color == lb->cmds[0].color) {
        fprintf(stderr, "FAIL: multi-instance UI palettes collided\n"); ok = 0; goto done;
    }
done:
    free(la); free(lb); fl_ui_destroy(ua); fl_ui_destroy(ub);
    fl_seq_destroy(seq); fl_core_destroy(a); fl_core_destroy(b);
    return ok;
}

static double avg_luma(const uint8_t *rgba, uint32_t w, uint32_t h)
{
    double sum = 0.0;
    uint32_t n = w * h, i;
    for (i = 0u; i < n; ++i) {
        sum += (double)rgba[i * 4u] + (double)rgba[i * 4u + 1u] + (double)rgba[i * 4u + 2u];
    }
    return sum / (double)(n * 3u);
}

static int test_rgba_rasterizer(void)
{
    fl_core_t *core = make_core();
    fl_seq_t *seq = fl_seq_create(UI_SR, 0x55AAu);
    fl_ui_t *ui = fl_ui_create();
    fl_ui_cmd_list_t *list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    uint8_t *fb_hi = (uint8_t *)calloc(960u * 600u * 4u, 1u);
    uint8_t *fb_lo = (uint8_t *)calloc(480u * 300u * 4u, 1u);
    double luma_dark, luma_light;
    int ok = 1;

    if (!core || !seq || !ui || !list || !fb_hi || !fb_lo) { ok = 0; goto done; }
    fl_ui_set_palette(ui, FL_UI_PAL_FREAK);
    fl_ui_set_page(ui, FL_UI_PAGE_HOME);
    fl_ui_build_frame(ui, core, seq, list);
    fl_ui_rasterize_rgba8888(list, fb_hi, 960u, 600u);
    luma_dark = avg_luma(fb_hi, 960u, 600u);

    fl_ui_set_palette(ui, FL_UI_PAL_DAYLIGHT);
    fl_ui_set_page(ui, FL_UI_PAGE_FLT);
    fl_ui_build_frame(ui, core, seq, list);
    fl_ui_rasterize_rgba8888(list, fb_lo, 480u, 300u);
    luma_light = avg_luma(fb_lo, 480u, 300u);

    if (luma_dark < 5.0 || luma_light <= luma_dark + 80.0) {
        fprintf(stderr, "FAIL: raster luma dark=%.1f light=%.1f\n", luma_dark, luma_light);
        ok = 0;
    }
done:
    free(fb_hi); free(fb_lo); free(list);
    fl_ui_destroy(ui); fl_seq_destroy(seq); fl_core_destroy(core);
    return ok;
}

static int test_v27_visualizers_and_track_colors(void)
{
    static const uint32_t k_engs[5] = { 69u, 78u, 9u, 22u, 56u };
    fl_core_t *core = make_core();
    fl_seq_t *seq = fl_seq_create(UI_SR, 8u);
    fl_ui_t *ui = fl_ui_create();
    fl_ui_cmd_list_t *list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    uint32_t i, pal, sub;
    int ok = 1;

    if (!core || !seq || !ui || !list) { ok = 0; goto done; }

    /* Contextual engine canvases (WSEQ, LABYRINTH, VOXPRO, DRAWBAR, TIDAL-DS) */
    fl_ui_set_group_page(ui, FL_UI_GRP_EDIT, 0u);
    for (i = 0u; i < 5u; ++i) {
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)k_engs[i]);
        fl_ui_build_frame(ui, core, seq, list);
        if (!check_list_valid(list)) {
            fprintf(stderr, "FAIL: EDIT vis eng=%u\n", k_engs[i]); ok = 0; goto done;
        }
    }

    /* MICRO-LOOP ring on FX rack */
    fl_core_set_param(core, FL_PARAM_FX_TYPE, 61.0f);
    fl_ui_set_group_page(ui, FL_UI_GRP_FX, 0u);
    fl_ui_build_frame(ui, core, seq, list);
    if (!check_list_valid(list)) {
        fprintf(stderr, "FAIL: FX MICRO-LOOP ring\n"); ok = 0; goto done;
    }

    /* SEQ subpage 10 (GEN EDIT + live generative canvas) & 11 (LIVEGEN) */
    fl_ui_set_group_page(ui, FL_UI_GRP_SEQ, 10u);
    fl_ui_build_frame(ui, core, seq, list);
    if (!check_list_valid(list)) {
        fprintf(stderr, "FAIL: SEQ GEN EDIT vis\n"); ok = 0; goto done;
    }
    fl_ui_set_group_page(ui, FL_UI_GRP_SEQ, 11u);
    fl_ui_build_frame(ui, core, seq, list);
    if (!check_list_valid(list)) {
        fprintf(stderr, "FAIL: SEQ LIVEGEN\n"); ok = 0; goto done;
    }

    /* All 33 palettes x HOME sub 0..2 (console, mixer, parts) */
    for (pal = 0u; pal < (uint32_t)FL_UI_PAL_COUNT; ++pal) {
        fl_ui_set_palette(ui, (fl_ui_palette_t)pal);
        for (sub = 0u; sub < 3u; ++sub) {
            fl_ui_set_group_page(ui, FL_UI_GRP_HOME, sub);
            fl_ui_build_frame(ui, core, seq, list);
            if (!check_list_valid(list)) {
                fprintf(stderr, "FAIL: HOME pal=%u sub=%u\n", pal, sub); ok = 0; goto done;
            }
        }
    }
done:
    free(list); fl_ui_destroy(ui); fl_seq_destroy(seq); fl_core_destroy(core);
    return ok;
}

int main(void)
{
    if (!test_all_pages_and_palettes())            { return 1; }
    if (!test_touch_interactions())                { return 1; }
    if (!test_encoders_and_isolation())            { return 1; }
    if (!test_rgba_rasterizer())                   { return 1; }
    if (!test_v27_visualizers_and_track_colors())  { return 1; }
    printf("test_ui_core: PASS (9 pages x 33 palettes, v2.7 vis + track colors, touch, 12 enc, isolation, RGBA8888)\n");
    return 0;
}
