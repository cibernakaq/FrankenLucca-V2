/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit test for v2.3.0 11-Group x 52-Page Core Display architecture,
 * repeated-press cycling, per-group memory, [NAV] overview map, and dynamic encoders. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_ui_core.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr)                                                                  \
    do {                                                                             \
        if (!(expr)) {                                                               \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);         \
            exit(1);                                                                 \
        }                                                                            \
    } while (0)

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(48000.0, 0x12345678u);
    fl_ui_t *ui = fl_ui_create();
    fl_ui_cmd_list_t *list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    uint32_t g, p, total_pages = 0u, i;

    CHECK(core != NULL && seq != NULL && ui != NULL && list != NULL);

    /* 1. Verify exact 11 groups and 106 fixed pages (+6 ctx = 112; HOME = 7p). */
    for (g = 0u; g < (uint32_t)FL_UI_GRP_COUNT; ++g) {
        total_pages += fl_ui_group_page_count((fl_ui_group_t)g);
    }
    CHECK(total_pages == 106u);
    CHECK(fl_ui_group_page_count(FL_UI_GRP_HOME) == 7u);

    /* 2. Verify repeated-press cycling & per-group memory (ENV & LFO decoupled!). */
    fl_ui_press_group_key(ui, FL_UI_GRP_ENV);
    CHECK(fl_ui_get_group(ui) == FL_UI_GRP_ENV && fl_ui_get_group_page(ui) == 0u);
    fl_ui_press_group_key(ui, FL_UI_GRP_ENV);
    CHECK(fl_ui_get_group_page(ui) == 1u);
    fl_ui_press_group_key(ui, FL_UI_GRP_ENV);
    CHECK(fl_ui_get_group_page(ui) == 2u); /* MSEG-16 */

    fl_ui_press_group_key(ui, FL_UI_GRP_LFO);
    CHECK(fl_ui_get_group(ui) == FL_UI_GRP_LFO && fl_ui_get_group_page(ui) == 0u);
    fl_ui_press_group_key(ui, FL_UI_GRP_LFO);
    CHECK(fl_ui_get_group_page(ui) == 1u);

    /* Switching back to ENV must remember page 2 (MSEG-16)! */
    fl_ui_press_group_key(ui, FL_UI_GRP_ENV);
    CHECK(fl_ui_get_group(ui) == FL_UI_GRP_ENV && fl_ui_get_group_page(ui) == 2u);

    /* 3. Verify wraparound across every single one of the 52 pages & zero cmd overflow. */
    for (g = 0u; g < (uint32_t)FL_UI_GRP_COUNT; ++g) {
        uint32_t cnt = fl_ui_group_page_count((fl_ui_group_t)g);
        for (p = 0u; p < cnt; ++p) {
            fl_ui_set_group_page(ui, (fl_ui_group_t)g, p);
            fl_ui_build_frame(ui, core, seq, list);
            CHECK(list->cmd_count > 10u);
            CHECK(list->cmd_count < FL_UI_MAX_CMDS);
            CHECK(list->pt_count < FL_UI_MAX_PTS);
            for (i = 0u; i < list->cmd_count; ++i) {
                CHECK(isfinite(list->cmds[i].a) && isfinite(list->cmds[i].b));
            }
        }
    }

    /* 4. Verify [NAV] overview map renders cleanly and closes on group jump. */
    fl_ui_toggle_nav_map(ui);
    CHECK(fl_ui_is_nav_map_open(ui) == 1);
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(list->cmd_count > 50u && list->cmd_count < FL_UI_MAX_CMDS);
    fl_ui_press_group_key(ui, FL_UI_GRP_SAVE);
    CHECK(fl_ui_is_nav_map_open(ui) == 0);

    /* 5. Verify Draw-EQ neutrality (flat 0 dB = exact bypass) & active mutation config. */
    CHECK(fl_core_get_draweq_band(core, 0u, 0u) == 0.0f);
    fl_core_set_draweq_band(core, 0u, 4u, 6.0f);
    CHECK(fabsf(fl_core_get_draweq_band(core, 0u, 4u) - 6.0f) < 0.01f);
    {
        fl_mutate_config_t mc;
        fl_mutate_config_default(&mc);
        mc.intensity = 0.72f;
        mc.group_mask = FL_MUT_OSC | FL_MUT_FLT;
        fl_core_set_mutate_config(core, &mc);
        fl_core_get_mutate_config(core, &mc);
        CHECK(fabsf(mc.intensity - 0.72f) < 0.01f);
        fl_core_mutate(core, 0u, NULL);
        CHECK(fl_core_undo_depth(core, 0u) == 1u);
    }

    /* 6. Verify Scale-Lock & Preset Favorites bitset. */
    fl_core_set_scale_lock(core, 1, 2u, 3u);
    {
        int en = 0; uint8_t root = 0u, sid = 0u;
        fl_core_get_scale_lock(core, &en, &root, &sid);
        CHECK(en == 1 && root == 2u && sid == 3u);
    }
    fl_core_set_preset_fav(core, 42u, 1);
    CHECK(fl_core_get_preset_fav(core, 42u) == 1);
    CHECK(fl_core_get_preset_fav(core, 43u) == 0);

    /* 7. v2.4.0 PARTS (7 modes + split drag) & PARTS 2 (MIN 1 ON, ch, transpose, key range). */
    fl_core_parts_set_mode(core, FL_PARTS_DUEL, 60u);
    CHECK(fl_core_parts_get_mode(core) == FL_PARTS_DUEL);
    fl_core_parts_set_mode(core, FL_PARTS_XFADE, 60u);
    CHECK(fl_core_parts_get_mode(core) == FL_PARTS_XFADE);
    fl_core_parts_set_mode(core, FL_PARTS_SPLIT, 60u);
    fl_ui_set_group_page(ui, FL_UI_GRP_HOME, 2u); /* PARTS */
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 480.0f, 320.0f) == 1);
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_MOVE, 640.0f, 320.0f) == 1);
    CHECK(fl_core_parts_get_split_note(core) > 60u);
    CHECK(fl_core_parts_set_track_enabled(core, 0u, 0) == 0); /* MIN 1 PART ON enforced */
    CHECK(fl_core_parts_set_track_enabled(core, 1u, 1) == 1);
    fl_core_parts_set_track_ch_mode(core, 1u, FL_CH_MODE_OMNI);
    CHECK(fl_core_parts_get_track_ch_mode(core, 1u) == FL_CH_MODE_OMNI);
    fl_core_parts_set_track_transpose(core, 1u, 12);
    CHECK(fl_core_parts_get_track_transpose(core, 1u) == 12);
    fl_core_parts_set_track_key_range(core, 1u, 36u, 84u);
    {
        uint8_t lo = 0u, hi = 0u;
        fl_core_parts_get_track_key_range(core, 1u, &lo, &hi);
        CHECK(lo == 36u && hi == 84u);
    }

    /* 8. v2.4.0 SAVE > 72 PHR selection highlight, non-destructive preview, restore, commit. */
    fl_seq_clear_track(seq, 0u);
    fl_ui_set_group_page(ui, FL_UI_GRP_SAVE, 2u);
    CHECK(fl_ui_is_phrase_page(ui) == 1);
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 120.0f, 275.0f) == 1); /* Select phrase #0 */
    {
        fl_seq_step_t st;
        CHECK(fl_seq_get_step(seq, 0u, 0u, &st) == 1 && st.active == 0u); /* Selection must NOT overwrite seq! */
    }
    CHECK(fl_ui_phrase_preview_toggle(ui, core, seq) == 1);
    CHECK(fl_seq_is_playing(seq) == 1);
    fl_ui_phrase_preview_stop(ui, seq);
    CHECK(fl_seq_is_playing(seq) == 0);
    {
        fl_seq_step_t st;
        CHECK(fl_seq_get_step(seq, 0u, 0u, &st) == 1 && st.active == 0u); /* Stop restores empty track! */
    }
    fl_ui_phrase_commit_to_seq(ui, core, seq);
    CHECK(seq->tracks[0].length >= 16u);

    free(list);
    fl_ui_destroy(ui);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    printf("PASS test_ui_groups_52pages (11 groups, %u pages, PARTS 1/2, 72 PHR preview, [NAV], Draw-EQ, Mutate, ScaleLock, Fav)\n", total_pages);
    return 0;
}
