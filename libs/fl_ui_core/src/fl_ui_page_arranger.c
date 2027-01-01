/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room PG 6 WORK/FORM Macro Arranger view for libs/fl_ui_core (960x600).
 * Zero mutable globals, zero heap allocations per frame. */

#include "fl_ui_internal.h"

#include <stdio.h>
#include <string.h>

static uint32_t fl_arr_speac_color(const fl_ui_colors_t *c, uint32_t speac)
{
    switch (speac) {
    case FL_ARR_SPEAC_STMT: return c->accent2;
    case FL_ARR_SPEAC_EXT:  return c->text_dim;
    case FL_ARR_SPEAC_ANT:  return c->warn;
    case FL_ARR_SPEAC_CLMX: return c->danger;
    case FL_ARR_SPEAC_CONS: return c->accent;
    default:                return c->border;
    }
}

void fl_ui_render_arranger(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_forms[7] = {
        "AB", "ABA", "AABA", "ABAC", "ROND", "SONA", "PROG"
    };
    fl_macro_arranger_t *arr = ui->arr;
    fl_arr_telemetry_t tel;
    uint32_t i, sec_cnt = 0u, tot_bars = 0u;
    int playing = 0;
    char buf[96];
    (void)core;
    (void)seq;

    memset(&tel, 0, sizeof(tel));
    if (arr != NULL) {
        fl_macro_arranger_get_telemetry(arr, &tel);
        sec_cnt = fl_macro_arranger_section_count(arr);
        tot_bars = fl_macro_arranger_total_bars(arr);
        playing = (tel.playing != 0u);
    }

    /* Row 1: PAT/WORK/LIVE sub-view switch + 7 Form preset chips + PLAY + TO 1024 */
    fl_ui_emit_rect(l, 12.0f, 140.0f, 40.0f, 34.0f, 5.0f, c->card);
    fl_ui_emit_text(l, 32.0f, 151.0f, 9.0f, FL_UI_ALIGN_CENTER, c->text, "PAT");
    fl_ui_add_hit(ui, 12.0f, 140.0f, 40.0f, 34.0f, FL_HIT_SEQ_SUBVIEW, 0u, 0u);

    fl_ui_emit_rect(l, 55.0f, 140.0f, 44.0f, 34.0f, 5.0f, c->accent);
    fl_ui_emit_text(l, 77.0f, 151.0f, 9.0f, FL_UI_ALIGN_CENTER, c->bg, "WORK");
    fl_ui_add_hit(ui, 55.0f, 140.0f, 44.0f, 34.0f, FL_HIT_SEQ_SUBVIEW, 1u, 0u);

    fl_ui_emit_rect(l, 102.0f, 140.0f, 36.0f, 34.0f, 5.0f, c->card);
    fl_ui_emit_text(l, 120.0f, 151.0f, 9.0f, FL_UI_ALIGN_CENTER, c->text, "LIVE");
    fl_ui_add_hit(ui, 102.0f, 140.0f, 36.0f, 34.0f, FL_HIT_SEQ_SUBVIEW, 2u, 0u);

    for (i = 0u; i < 7u; ++i) {
        float fx = 140.0f + (float)i * 78.0f;
        int act = (ui->arr_form_idx == i);
        fl_ui_emit_rect(l, fx, 142.0f, 72.0f, 30.0f, 5.0f, act ? c->accent2 : c->card);
        fl_ui_emit_outline(l, fx, 142.0f, 72.0f, 30.0f, 5.0f, 1.0f, c->border);
        fl_ui_emit_text(l, fx + 36.0f, 152.0f, 9.5f, FL_UI_ALIGN_CENTER,
                        act ? c->bg : c->text, k_forms[i]);
        fl_ui_add_hit(ui, fx, 142.0f, 72.0f, 30.0f, FL_HIT_ARR_FORM, (uint16_t)i, 0u);
    }

    fl_ui_emit_rect(l, 694.0f, 140.0f, 128.0f, 34.0f, 6.0f, playing ? c->warn : c->accent);
    fl_ui_emit_text(l, 758.0f, 151.0f, 10.5f, FL_UI_ALIGN_CENTER, c->bg,
                    playing ? "STOP WORK" : "PLAY WORK");
    fl_ui_add_hit(ui, 694.0f, 140.0f, 128.0f, 34.0f, FL_HIT_ARR_PLAY, 0u, 0u);

    fl_ui_emit_rect(l, 830.0f, 140.0f, 118.0f, 34.0f, 6.0f, c->accent2);
    fl_ui_emit_text(l, 889.0f, 151.0f, 10.5f, FL_UI_ALIGN_CENTER, c->bg, "TO 1024");
    fl_ui_add_hit(ui, 830.0f, 140.0f, 118.0f, 34.0f, FL_HIT_ARR_TO1024, 0u, 0u);

    /* Row 2: Section timeline strip (y=186..288) */
    fl_ui_emit_rect(l, 12.0f, 186.0f, 936.0f, 102.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 186.0f, 936.0f, 102.0f, 8.0f, 1.0f, c->border);
    if (arr == NULL || sec_cnt == 0u || tot_bars == 0u) {
        fl_ui_emit_text(l, 480.0f, 228.0f, 13.0f, FL_UI_ALIGN_CENTER, c->text_dim,
                        "MACRO ARRANGER DETACHED — CALL fl_ui_attach_arranger()");
    } else {
        float x_cur = 20.0f;
        float avail_w = 920.0f;
        for (i = 0u; i < sec_cnt && i < FL_ARR_MAX_SECTIONS; ++i) {
            fl_arr_section_t sec;
            float sw, gap = 4.0f;
            int active_sec = (playing && tel.section_idx == i);
            uint32_t scol;
            if (!fl_macro_arranger_get_section(arr, i, &sec)) { continue; }
            sw = avail_w * ((float)sec.bars / (float)tot_bars);
            if (sw < 34.0f) { sw = 34.0f; }
            if (x_cur + sw > 942.0f) { sw = 942.0f - x_cur; }
            if (sw < 16.0f) { break; }
            scol = fl_arr_speac_color(c, (uint32_t)sec.speac);
            fl_ui_emit_rect(l, x_cur, 196.0f, sw - gap, 82.0f, 6.0f,
                            active_sec ? c->card_alt : c->panel);
            fl_ui_emit_outline(l, x_cur, 196.0f, sw - gap, 82.0f, 6.0f,
                               active_sec ? 2.0f : 1.0f, active_sec ? c->warn : scol);
            fl_ui_emit_rect(l, x_cur + 4.0f, 200.0f, sw - gap - 8.0f, 6.0f, 2.0f, scol);
            fl_ui_emit_text(l, x_cur + 8.0f, 214.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text, sec.name);
            (void)snprintf(buf, sizeof(buf), "%s %ub",
                           fl_arr_speac_name(sec.speac), (unsigned)sec.bars);
            fl_ui_emit_text(l, x_cur + 8.0f, 236.0f, 9.0f, FL_UI_ALIGN_LEFT, scol, buf);
            (void)snprintf(buf, sizeof(buf), "%u/%u %.0f",
                           (unsigned)sec.time_num, (unsigned)sec.time_den, (double)sec.bpm);
            fl_ui_emit_text(l, x_cur + 8.0f, 256.0f, 9.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
            fl_ui_add_hit(ui, x_cur, 196.0f, sw - gap, 82.0f, FL_HIT_ARR_SEC, (uint16_t)i, 0u);
            x_cur += sw;
        }
    }

    /* Row 3: Global tension curve canvas (y=300..448) */
    fl_ui_emit_rect(l, 12.0f, 300.0f, 936.0f, 148.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 300.0f, 936.0f, 148.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 24.0f, 308.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent,
                    "TENSION ARC (SPEAC / HURON ITPRA)");
    fl_ui_emit_line(l, 24.0f, 374.0f, 936.0f, 374.0f, 1.0f, c->grid);
    fl_ui_emit_line(l, 24.0f, 434.0f, 936.0f, 434.0f, 1.0f, c->grid);

    if (arr != NULL && sec_cnt > 0u && tot_bars > 0u) {
        float px[128], py[128];
        uint32_t np = 0u, bar_acc = 0u;
        for (i = 0u; i < sec_cnt && np < 120u; ++i) {
            fl_arr_section_t sec;
            uint32_t k, steps = 8u;
            if (!fl_macro_arranger_get_section(arr, i, &sec)) { continue; }
            for (k = 0u; k < steps && np < 128u; ++k) {
                float u = (float)k / (float)steps;
                float g = ((float)bar_acc + u * (float)sec.bars) / (float)tot_bars;
                float t = fl_ui_clampf(fl_arr_eval_tension(&sec, u), 0.0f, 1.0f);
                px[np] = 24.0f + g * 912.0f;
                py[np] = 434.0f - t * 104.0f;
                np++;
            }
            bar_acc += sec.bars;
            if (i + 1u < sec_cnt) {
                float dx = 24.0f + ((float)bar_acc / (float)tot_bars) * 912.0f;
                fl_ui_emit_line(l, dx, 326.0f, dx, 436.0f, 1.0f, c->border);
            }
        }
        if (np >= 2u) {
            fl_ui_emit_poly(l, px, py, np, 2.2f, c->accent2);
        }
        if (playing) {
            float gp = fl_ui_clampf((float)tel.total_bar / (float)tot_bars, 0.0f, 1.0f);
            float cx = 24.0f + gp * 912.0f;
            fl_ui_emit_line(l, cx, 322.0f, cx, 438.0f, 2.0f, c->warn);
        }
    }

    /* Row 4: Telemetry card (y=460..542) */
    fl_ui_emit_rect(l, 12.0f, 460.0f, 936.0f, 82.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 460.0f, 936.0f, 82.0f, 8.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf),
                   "BAR %u / %u   |   SEC %u / %u   |   METER %u/%u   |   BPM %.1f",
                   (unsigned)(tel.total_bar + 1u), (unsigned)(tot_bars > 0u ? tot_bars : 1u),
                   (unsigned)(tel.section_idx + 1u), (unsigned)(sec_cnt > 0u ? sec_cnt : 1u),
                   (unsigned)(tel.time_num > 0u ? tel.time_num : 4u),
                   (unsigned)(tel.time_den > 0u ? tel.time_den : 4u),
                   (double)(tel.current_bpm > 1.0f ? tel.current_bpm : 120.0f));
    fl_ui_emit_text(l, 28.0f, 476.0f, 13.0f, FL_UI_ALIGN_LEFT, c->text, buf);

    (void)snprintf(buf, sizeof(buf), "SPEAC: %s   |   TENSION: %d%%   |   FILL: %s",
                   fl_arr_speac_name((fl_arr_speac_t)tel.speac),
                   (int)(tel.current_tension * 100.0f + 0.5f),
                   tel.auto_fill_active ? "ACTIVE" : "IDLE");
    fl_ui_emit_text(l, 28.0f, 508.0f, 12.0f, FL_UI_ALIGN_LEFT,
                    tel.auto_fill_active ? c->warn : c->accent2, buf);
}
