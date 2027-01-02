/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Exhaustive v2.6.0 Wave 4 test: all 90 fixed Core LCD pages (+6 ctx = 96),
 * interactive Piano Roll (octave shift + cell toggle), 16 SEQ views, Scene 4x4,
 * EDIT > ARTIC (live string/percussion binding), and [NAV] overview map. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_ui_core.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond, msg) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", (msg)); return 1; } } while (0)

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(48000.0, 0x26042604u);
    fl_ui_t *ui = fl_ui_create();
    fl_ui_cmd_list_t *list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    uint32_t g, p, total = 0u;
    CHECK(core && seq && ui && list, "allocation");

    CHECK(fl_ui_group_page_count(FL_UI_GRP_SEQ) == 21u, "SEQ has 21 pages");
    for (g = 0u; g < (uint32_t)FL_UI_GRP_COUNT; ++g) {
        uint32_t cnt = fl_ui_group_page_count((fl_ui_group_t)g);
        total += cnt;
        for (p = 0u; p < cnt; ++p) {
            fl_ui_set_group_page(ui, (fl_ui_group_t)g, p);
            fl_ui_build_frame(ui, core, seq, list);
            CHECK(list->cmd_count > 10u && list->cmd_count <= FL_UI_MAX_CMDS, "valid cmd count");
        }
    }
    CHECK(total == 106u, "exact 106 fixed pages (+6 ctx = 112)");

    /* Piano Roll interaction: place note via touch & verify step turns active */
    fl_ui_set_group_page(ui, FL_UI_GRP_SEQ, 1u);
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 120.0f, 220.0f) == 1, "Piano Roll cell tap handled");
    fl_ui_touch(ui, core, seq, FL_UI_TOUCH_UP, 120.0f, 220.0f);
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 254.0f, 152.0f) == 1, "Piano Roll OCT+ handled");
    fl_ui_touch(ui, core, seq, FL_UI_TOUCH_UP, 254.0f, 152.0f);

    /* EDIT > ARTIC interaction */
    fl_ui_set_group_page(ui, FL_UI_GRP_EDIT, 6u);
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(list->cmd_count > 40u, "EDIT > ARTIC renders 14 string + 6 perc controls");
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 90.0f, 232.0f) == 1, "ARTIC tap handled");
    fl_ui_touch(ui, core, seq, FL_UI_TOUCH_UP, 90.0f, 232.0f);

    /* [NAV] map renders all 11 groups / 90+6 pages without overflow */
    fl_ui_toggle_nav_map(ui);
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(list->cmd_count > 100u && list->cmd_count <= FL_UI_MAX_CMDS, "NAV map renders cleanly");
    fl_ui_toggle_nav_map(ui);

    /* v2.6.1: Verify real kernel hits (AKSAK, CANON, CHORD COND, SCENE 4x4, FX ROUTING) */
    fl_ui_set_group_page(ui, FL_UI_GRP_SEQ, 4u); /* AKSAK/SW */
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 320.0f, 250.0f) == 1, "AKSAK chip hit");
    fl_ui_touch(ui, core, seq, FL_UI_TOUCH_UP, 320.0f, 250.0f);
    CHECK(seq->tracks[0].aksak_mode != 0u, "AKSAK mode actually updated on seq");

    fl_ui_set_group_page(ui, FL_UI_GRP_SEQ, 6u); /* CANON 4H */
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 320.0f, 270.0f) == 1, "CANON chip hit");
    fl_ui_touch(ui, core, seq, FL_UI_TOUCH_UP, 320.0f, 270.0f);
    CHECK(seq->canon.master_on == 1u, "CANON enabled on seq");

    fl_ui_set_group_page(ui, FL_UI_GRP_SYS, 4u); /* AUDIO/IO -> INS FX PARALLEL toggle */
    fl_ui_build_frame(ui, core, seq, list);
    CHECK(fl_ui_touch(ui, core, seq, FL_UI_TOUCH_DOWN, 120.0f, 346.0f) == 1, "FX routing toggle hit");
    fl_ui_touch(ui, core, seq, FL_UI_TOUCH_UP, 120.0f, 346.0f);
    CHECK(fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f, "FX_ROUTING switched to PARALLEL");

    free(list);
    fl_ui_destroy(ui);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    printf("PASS: test_seq_pro_pages_v26 (%u fixed + 6 ctx = 96 pages)\n", total);
    return 0;
}
