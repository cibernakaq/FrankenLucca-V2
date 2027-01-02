/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Full-canvas [NAV] Signal-Flow Overview Map (11 Groups x 52 Pages). */

#include "fl_ui_internal.h"

#include <stdio.h>

void fl_ui_render_nav_map(fl_ui_t *ui, const fl_core_t *core,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t g, p;
    char hdr[96];
    (void)core;

    /* Solid backdrop covering main stage */
    fl_ui_emit_rect(l, 8.0f, 134.0f, 944.0f, 416.0f, 10.0f, c->panel);
    fl_ui_emit_outline(l, 8.0f, 134.0f, 944.0f, 416.0f, 10.0f, 1.8f, c->accent);
    (void)snprintf(hdr, sizeof(hdr), "SIGNAL-FLOW MAP  [NAV]  ·  11 GROUPS / 90 FIXED + 6 CTX = 96 PAGES");
    fl_ui_emit_text(l, 26.0f, 146.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent, hdr);

    /* Close button */
    fl_ui_emit_rect(l, 848.0f, 142.0f, 88.0f, 26.0f, 5.0f, c->card_alt);
    fl_ui_emit_outline(l, 848.0f, 142.0f, 88.0f, 26.0f, 5.0f, 1.0f, c->accent2);
    fl_ui_emit_text(l, 892.0f, 149.5f, 9.5f, FL_UI_ALIGN_CENTER, c->text, "CLOSE");
    fl_ui_add_hit(ui, 844.0f, 139.0f, 96.0f, 32.0f, FL_HIT_NAV_TOGGLE, 0u, 0u);

    for (g = 0u; g < (uint32_t)FL_UI_GRP_COUNT; ++g) {
        uint32_t cnt = fl_ui_group_page_count((fl_ui_group_t)g);
        float row_y = 176.0f + (float)g * 33.0f;
        int is_cur_grp = ((uint32_t)ui->active_group == g);

        /* Group header chip */
        fl_ui_emit_rect(l, 20.0f, row_y, 92.0f, 27.0f, 4.0f, is_cur_grp ? c->accent : c->card_alt);
        fl_ui_emit_outline(l, 20.0f, row_y, 92.0f, 27.0f, 4.0f, 1.0f,
                           is_cur_grp ? c->accent : c->border);
        fl_ui_emit_text(l, 66.0f, row_y + 8.0f, 9.5f, FL_UI_ALIGN_CENTER,
                        is_cur_grp ? c->bg : c->text, fl_ui_group_name((fl_ui_group_t)g));
        fl_ui_add_hit(ui, 20.0f, row_y, 92.0f, 27.0f, FL_HIT_NAV_JUMP, (uint16_t)g,
                      (uint16_t)ui->subpage[g]);

        /* Subpage jump chips (up to 16 per group, auto-sized to fit 820px width) */
        {
            uint32_t show = (cnt > 16u) ? 16u : cnt;
            float cw = (cnt > 8u) ? (816.0f / (float)show) : (816.0f / (float)(cnt > 0u ? cnt : 1u));
            if (cw > 128.0f) { cw = 128.0f; }
            for (p = 0u; p < show; ++p) {
                float px = 120.0f + (float)p * cw;
                int is_cur = (is_cur_grp && ui->subpage[g] == p);
                fl_ui_emit_rect(l, px, row_y, cw - 3.0f, 27.0f, 4.0f, is_cur ? c->accent2 : c->card);
                fl_ui_emit_outline(l, px, row_y, cw - 3.0f, 27.0f, 4.0f, is_cur ? 1.5f : 0.8f,
                                   is_cur ? c->accent2 : c->border);
                fl_ui_emit_text(l, px + (cw - 3.0f) * 0.5f, row_y + 9.0f,
                                (show > 10u) ? 5.8f : 7.6f, FL_UI_ALIGN_CENTER,
                                is_cur ? c->bg : c->text, fl_ui_page_title((fl_ui_group_t)g, p));
                fl_ui_add_hit(ui, px, row_y, cw - 3.0f, 27.0f, FL_HIT_NAV_JUMP, (uint16_t)g, (uint16_t)p);
            }
        }
    }
}
