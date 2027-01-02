/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.3.0 Group 9 (SAVE: 6p) — Presets, Find, 72 Phrases, Projects, Core MUTATE page, Waypnts. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_meta_preset.h"
#include "fl_v2/fl_presets.h"
#include "fl_v2/fl_seq_phrases.h"

#include <stdio.h>

static const char *const k_mut_grp[8] = {
    "OSC", "FLT", "ENV", "MOD", "FX", "ARP", "DEEP", "SPACE"
};
static const char *const k_mut_grd[3] = {
    "KEEP PLAYABLE", "LOCK PITCH", "LOCK FX"
};

static void render_save_find(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_tags[8] = { "ALL", "BASS", "LEAD", "PAD", "KEYS", "PLUCK", "DRUM", "FAV" };
    uint32_t i, shown = 0u;
    fl_ui_draw_card(c, l, "PRESET FIND & FAVORITES", "FILTER BY ROLE TAG");
    for (i = 0u; i < 8u; ++i) {
        float x = 32.0f + (float)i * 112.0f;
        int act = (ui->prst_tag == i);
        fl_ui_emit_rect(l, x, 218.0f, 104.0f, 32.0f, 5.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_text(l, x + 52.0f, 228.0f, 9.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_tags[i]);
        fl_ui_add_hit(ui, x, 218.0f, 104.0f, 32.0f, FL_HIT_PRST_TAG, (uint16_t)i, 0u);
    }
    for (i = 0u; i < fl_preset_count() && shown < 14u; ++i) {
        const fl_preset_t *pr = fl_preset_get(i);
        if (pr == NULL) { continue; }
        if (ui->prst_tag == 7u && !fl_core_get_preset_fav(core, i)) { continue; }
        {
            uint32_t col = shown & 1u, row = shown >> 1u;
            float x = 32.0f + (float)col * 456.0f;
            float y = 264.0f + (float)row * 38.0f;
            int act = (i == ui->active_preset_id);
            int fav = fl_core_get_preset_fav(core, i);
            fl_ui_emit_rect(l, x, y, 404.0f, 32.0f, 5.0f, act ? c->accent : c->bg);
            fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 10.5f, FL_UI_ALIGN_LEFT,
                            act ? c->bg : c->text, pr->name ? pr->name : "Init");
            fl_ui_add_hit(ui, x, y, 404.0f, 32.0f, FL_HIT_PRST_ITEM, (uint16_t)i, 0u);
            fl_ui_emit_rect(l, x + 408.0f, y, 36.0f, 32.0f, 5.0f, fav ? c->warn : c->card_alt);
            fl_ui_emit_text(l, x + 426.0f, y + 10.0f, 11.0f, FL_UI_ALIGN_CENTER, fav ? c->bg : c->text_dim, "*");
            fl_ui_add_hit(ui, x + 408.0f, y, 36.0f, 32.0f, FL_HIT_PRST_FAV, (uint16_t)i, 0u);
            shown++;
        }
    }
}

static void render_save_phrases(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t g, p;
    char buf[48];
    fl_ui_draw_card(c, l, "72 PATTERN PHRASES (8 GENRES x 9)", "ENGINE-AGNOSTIC (NEVER ALTERS SOUND)");
    for (g = 0u; g < 8u; ++g) {
        float x = 32.0f + (float)g * 112.0f;
        int act = (ui->phrase_genre == g);
        fl_ui_emit_rect(l, x, 218.0f, 104.0f, 32.0f, 5.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_text(l, x + 52.0f, 228.0f, 8.8f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text,
                        fl_seq_phrase_genre_name(g));
        fl_ui_add_hit(ui, x, 218.0f, 104.0f, 32.0f, FL_HIT_PHRASE_SEL, 100u, (uint16_t)g);
    }
    for (p = 0u; p < 9u; ++p) {
        uint32_t idx = (uint32_t)ui->phrase_genre * 9u + p;
        const char *pn = fl_seq_phrase_name(idx);
        uint32_t col = p % 3u, row = p / 3u;
        float x = 32.0f + (float)col * 304.0f;
        float y = 266.0f + (float)row * 82.0f;
        fl_ui_emit_rect(l, x, y, 288.0f, 68.0f, 7.0f, c->bg);
        fl_ui_emit_outline(l, x, y, 288.0f, 68.0f, 7.0f, 1.0f, c->border);
        (void)snprintf(buf, sizeof(buf), "#%02u %s", idx + 1u, pn ? pn : "PHRASE");
        fl_ui_emit_text(l, x + 16.0f, y + 18.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent2, buf);
        (void)snprintf(buf, sizeof(buf), "%u steps · %s",
                       (unsigned)fl_seq_phrase_length(idx),
                       fl_seq_phrase_is_poly(idx) ? "POLY" : "MONO");
        fl_ui_emit_text(l, x + 16.0f, y + 40.0f, 9.5f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
        fl_ui_add_hit(ui, x, y, 288.0f, 68.0f, FL_HIT_PHRASE_SEL, (uint16_t)idx, 0u);
    }
}

static void render_save_projects(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t i, cnt = fl_meta_preset_factory_count();
    if (cnt > 8u) { cnt = 8u; }
    fl_ui_draw_card(c, l, "PROJECTS & META-PRESETS (.FLM2 / .FLZ1)", "8-TRACK FULL SNAPSHOTS");
    for (i = 0u; i < cnt; ++i) {
        const fl_meta_preset_info_t *mp = fl_meta_preset_factory_info(i);
        uint32_t col = i & 1u, row = i >> 1u;
        float x = 32.0f + (float)col * 456.0f;
        float y = 232.0f + (float)row * 68.0f;
        fl_ui_emit_rect(l, x, y, 440.0f, 54.0f, 7.0f, c->bg);
        fl_ui_emit_outline(l, x, y, 440.0f, 54.0f, 7.0f, 1.0f, c->accent);
        fl_ui_emit_text(l, x + 18.0f, y + 18.0f, 12.5f, FL_UI_ALIGN_LEFT, c->text,
                        (mp && mp->name[0]) ? mp->name : "Meta Kit");
        fl_ui_add_hit(ui, x, y, 440.0f, 54.0f, FL_HIT_META_LOAD, (uint16_t)i, 0u);
    }
}

static void render_save_mutate(fl_ui_t *ui, const fl_core_t *core,
                               const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i;
    fl_mutate_config_t mc;
    char buf[64];
    fl_core_get_mutate_config(core, &mc);
    (void)snprintf(buf, sizeof(buf), "TRACK T%u  ·  UNDO %u/4  ·  CMP %s",
                   at + 1u, fl_core_undo_depth(core, at), fl_core_compare_is_b(core, at) ? "B" : "A");
    fl_ui_draw_card(c, l, "SMART MUTATE CONFIGURATOR (CORE)", buf);

    fl_ui_emit_text(l, 32.0f, 214.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent, "TARGET GROUPS (TAP TO TOGGLE)");
    for (i = 0u; i < 8u; ++i) {
        float x = 32.0f + (float)i * 112.0f;
        int on = (mc.group_mask & (1u << i)) != 0u;
        fl_ui_emit_rect(l, x, 232.0f, 104.0f, 40.0f, 6.0f, on ? c->accent : c->bg);
        fl_ui_emit_outline(l, x, 232.0f, 104.0f, 40.0f, 6.0f, 1.0f, on ? c->accent : c->border);
        fl_ui_emit_text(l, x + 52.0f, 246.0f, 11.0f, FL_UI_ALIGN_CENTER, on ? c->bg : c->text, k_mut_grp[i]);
        fl_ui_add_hit(ui, x, 232.0f, 104.0f, 40.0f, FL_HIT_MUT_GRP, (uint16_t)i, 0u);
    }

    (void)snprintf(buf, sizeof(buf), "INTENSITY: %d%%", (int)(mc.intensity * 100.0f + 0.5f));
    fl_ui_emit_text(l, 32.0f, 294.0f, 11.0f, FL_UI_ALIGN_LEFT, c->warn, buf);
    fl_ui_emit_rect(l, 32.0f, 316.0f, 896.0f, 30.0f, 6.0f, c->bg);
    fl_ui_emit_rect(l, 32.0f, 316.0f, 896.0f * fl_ui_clampf(mc.intensity, 0.05f, 1.0f), 30.0f, 6.0f, c->warn);
    fl_ui_add_hit(ui, 32.0f, 314.0f, 896.0f, 34.0f, FL_HIT_MUT_INT, 0u, 0u);

    fl_ui_emit_text(l, 32.0f, 366.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, "GUARDRAILS");
    for (i = 0u; i < 3u; ++i) {
        float x = 32.0f + (float)i * 304.0f;
        int on = (mc.guardrails & (1u << i)) != 0u;
        fl_ui_emit_rect(l, x, 386.0f, 288.0f, 40.0f, 6.0f, on ? c->accent2 : c->bg);
        fl_ui_emit_outline(l, x, 386.0f, 288.0f, 40.0f, 6.0f, 1.0f, on ? c->accent2 : c->border);
        fl_ui_emit_text(l, x + 144.0f, 400.0f, 11.0f, FL_UI_ALIGN_CENTER, on ? c->bg : c->text, k_mut_grd[i]);
        fl_ui_add_hit(ui, x, 386.0f, 288.0f, 40.0f, FL_HIT_MUT_GUARD, (uint16_t)i, 0u);
    }

    fl_ui_emit_rect(l, 32.0f, 452.0f, 340.0f, 58.0f, 8.0f, c->accent);
    fl_ui_emit_text(l, 202.0f, 473.0f, 15.0f, FL_UI_ALIGN_CENTER, c->bg, "MUTATE NOW");
    fl_ui_add_hit(ui, 32.0f, 452.0f, 340.0f, 58.0f, FL_HIT_MUT_ACT, 0u, 0u);
    fl_ui_emit_rect(l, 388.0f, 452.0f, 174.0f, 58.0f, 8.0f, c->card_alt);
    fl_ui_emit_text(l, 475.0f, 473.0f, 13.0f, FL_UI_ALIGN_CENTER, c->accent2, "UNDO");
    fl_ui_add_hit(ui, 388.0f, 452.0f, 174.0f, 58.0f, FL_HIT_MUT_ACT, 1u, 0u);
    fl_ui_emit_rect(l, 576.0f, 452.0f, 174.0f, 58.0f, 8.0f, c->card_alt);
    fl_ui_emit_text(l, 663.0f, 473.0f, 13.0f, FL_UI_ALIGN_CENTER, c->warn, "CMP A/B");
    fl_ui_add_hit(ui, 576.0f, 452.0f, 174.0f, 58.0f, FL_HIT_MUT_ACT, 2u, 0u);
    fl_ui_emit_rect(l, 764.0f, 452.0f, 164.0f, 58.0f, 8.0f, c->danger);
    fl_ui_emit_text(l, 846.0f, 473.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg, "RST BASE");
    fl_ui_add_hit(ui, 764.0f, 452.0f, 164.0f, 58.0f, FL_HIT_MUT_ACT, 3u, 0u);
}

static void render_save_waypnts(fl_ui_t *ui, const fl_core_t *core,
                                const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_cn[4] = { "CAP A", "CAP B", "CAP C", "CAP D" };
    float wx = 0.0f, wy = 0.0f;
    float ox = 320.0f, oy = 216.0f, sz = 290.0f;
    uint32_t i;
    char buf[48];
    fl_core_waypnts_get_xy(core, &wx, &wy);
    fl_ui_draw_card(c, l, "WAYPNTS 4-CORNER MORPH DIAMOND", "CAPTURE CORNERS & DRAG XY");
    fl_ui_emit_rect(l, ox, oy, sz, sz, 10.0f, c->bg);
    fl_ui_emit_outline(l, ox, oy, sz, sz, 10.0f, 1.5f, c->accent);
    fl_ui_emit_circle(l, ox + wx * sz, oy + wy * sz, 12.0f, c->warn);
    fl_ui_add_hit(ui, ox, oy, sz, sz, FL_HIT_WP_XY, 0u, 0u);
    for (i = 0u; i < 4u; ++i) {
        float y = 224.0f + (float)i * 68.0f;
        fl_ui_emit_rect(l, 36.0f, y, 220.0f, 54.0f, 6.0f, c->card_alt);
        fl_ui_emit_outline(l, 36.0f, y, 220.0f, 54.0f, 6.0f, 1.0f, c->accent2);
        fl_ui_emit_text(l, 146.0f, y + 20.0f, 12.5f, FL_UI_ALIGN_CENTER, c->text, k_cn[i]);
        fl_ui_add_hit(ui, 36.0f, y, 220.0f, 54.0f, FL_HIT_WP_CORNER, (uint16_t)i, 0u);
    }
    (void)snprintf(buf, sizeof(buf), "X %d%%   Y %d%%", (int)(wx * 100.0f + 0.5f), (int)(wy * 100.0f + 0.5f));
    fl_ui_emit_text(l, 656.0f, 256.0f, 18.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}

void fl_ui_grp_save_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_SAVE];
    if (sub == 1u) { render_save_find(ui, core, c, l); }
    else if (sub == 2u) { render_save_phrases(ui, c, l); }
    else if (sub == 3u) { render_save_projects(ui, c, l); }
    else if (sub == 4u) { render_save_mutate(ui, core, c, l); }
    else if (sub == 5u) { render_save_waypnts(ui, core, c, l); }
    else { fl_ui_render_presets(ui, core, seq, c, l); }
}

int fl_ui_grp_save_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                       const fl_ui_hit_t *h, float x, float y)
{
    uint32_t at = fl_core_get_active_track(core);
    switch ((fl_ui_hit_kind_t)h->kind) {
    case FL_HIT_PRST_TAG:
        ui->prst_tag = (uint8_t)(h->arg0 & 7u);
        return 1;
    case FL_HIT_PRST_FAV:
        fl_core_set_preset_fav(core, h->arg0, !fl_core_get_preset_fav(core, h->arg0));
        return 1;
    case FL_HIT_PHRASE_SEL:
        if (h->arg0 == 100u) { ui->phrase_genre = (uint8_t)(h->arg1 & 7u); return 1; }
        if (seq != NULL) { (void)fl_seq_load_phrase(seq, at % FL_SEQ_MAX_TRACKS, h->arg0); }
        return 1;
    case FL_HIT_META_LOAD:
        (void)fl_meta_preset_apply_factory(core, seq, h->arg0);
        return 1;
    case FL_HIT_MUT_GRP: {
        fl_mutate_config_t mc;
        fl_core_get_mutate_config(core, &mc);
        mc.group_mask ^= (1u << (h->arg0 & 7u));
        fl_core_set_mutate_config(core, &mc);
        return 1;
    }
    case FL_HIT_MUT_GUARD: {
        fl_mutate_config_t mc;
        fl_core_get_mutate_config(core, &mc);
        mc.guardrails ^= (1u << (h->arg0 & 3u));
        fl_core_set_mutate_config(core, &mc);
        return 1;
    }
    case FL_HIT_MUT_INT: {
        fl_mutate_config_t mc;
        fl_core_get_mutate_config(core, &mc);
        mc.intensity = fl_ui_clampf((x - h->x) / h->w, 0.05f, 1.0f);
        fl_core_set_mutate_config(core, &mc);
        return 1;
    }
    case FL_HIT_MUT_ACT:
        if (h->arg0 == 0u) { fl_core_mutate(core, at, NULL); }
        else if (h->arg0 == 1u) { (void)fl_core_undo_mutate(core, at); }
        else if (h->arg0 == 2u) { (void)fl_core_compare_toggle_ab(core, at); }
        else { (void)fl_core_track_reset(core, at); }
        return 1;
    case FL_HIT_WP_CORNER:
        fl_core_waypnts_capture(core, at, h->arg0 & 3u);
        return 1;
    case FL_HIT_WP_XY:
        fl_core_waypnts_set_xy(core, at, (x - h->x) / h->w, (y - h->y) / h->h);
        return 1;
    default:
        break;
    }
    return 0;
}
