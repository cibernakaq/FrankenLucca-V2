/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room portable 16:10 (960x600) Core Display engine — v2.8.0 11 Groups x 106 Fixed (+6 ctx = 112) Pages. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const k_grp_names[FL_UI_GRP_COUNT] = {
    "HOME", "EDIT", "FLT", "ENV", "LFO", "FX", "SCL", "ARP", "SEQ", "SAVE", "SYS"
};

static const uint8_t k_grp_counts[FL_UI_GRP_COUNT] = {
    7u, 14u, 6u, 7u, 10u, 11u, 6u, 6u, 21u, 8u, 10u /* Sum = 106 fixed (+6 ctx = 112) */
};

static const char *const k_grp_titles[FL_UI_GRP_COUNT][24] = {
    { "HOME", "MIXER", "PARTS", "PARTS 2", "CLOCK", "MACROS", "PERF" },
    { "OSC", "ENG DEEP", "DUAL A/B", "VOICE", "DNA", "UNISON", "ARTIC", "ENG CTX", "PITCH", "NOIS/SUB",
      "WSEQ 4L", "SLICE 32", "LABYRNTH", "B3/SUBH" },
    { "ZDF 1", "TWIN 2", "FLT FM", "DRAW-EQ", "DRV/SAT", "KEYTRK" },
    { "AMP ENV", "ENV 3", "MSEG-16", "SLOPE", "MOD ENV", "ENV ROUT", "VEC ENV" },
    { "LFO 1-2", "CHAOS", "MOTION", "SMAT 40", "MONITOR", "LFO 3", "SMAT VIA", "CORDS 32",
      "TIDE 1-3", "SWARM 8" },
    { "INS 1-3", "SENDS", "VOCODER", "HOLD FX", "DISPR", "MASTER", "INS 1", "INS 2", "INS 3", "914/MBS",
      "RTNEURAL" },
    { "SCALES", "TUNING", "CHORD", "HARMONY", "FLAV LCK", "KEY/VEL" },
    { "MAIN 30", "EUCLID", "CHORD", "ARP>SEQ", "STRUM/HM", "ENTROPY" },
    { "STEP 16", "PIANOROL", "DETAIL", "PAT/LEN", "AKSAK/SW", "MOD/SPIC", "CANON 4H", "CHORD CN",
      "GENLAB 1", "GENLAB 2", "GEN EDIT", "LIVEGEN", "WORK/FRM", "SCENE8x8", "UTIL/CAP", "MIDI/AUT",
      "GENLAB 3", "GENLAB 4", "ARCHITCT", "LABY SEQ", "GEN LIVE" },
    { "PRESETS", "FIND", "72 PHR", "PROJECT", "MUTATE", "WAYPNTS", "SNAP Q14", "EXPORT" },
    { "DISPLAY", "MIDI", "CC LRN", "ASSETS", "AUDIO/IO", "CTRL ALL", "DIAG",
      "SYNTHDSL", "AUDIO/WT", "BENCH QC" }
};

/* Legacy 9-page to 11-group mapping */
static const fl_ui_group_t k_legacy_to_grp[FL_UI_PAGE_COUNT] = {
    FL_UI_GRP_HOME, FL_UI_GRP_EDIT, FL_UI_GRP_FLT, FL_UI_GRP_ENV, FL_UI_GRP_LFO,
    FL_UI_GRP_FX, FL_UI_GRP_SEQ, FL_UI_GRP_SAVE, FL_UI_GRP_SYS
};

float fl_ui_clampf(float v, float lo, float hi)
{
    if (!isfinite(v)) { return lo; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

void fl_ui_add_hit(fl_ui_t *ui, float x, float y, float w, float h,
                   fl_ui_hit_kind_t kind, uint16_t arg0, uint16_t arg1)
{
    if (ui == NULL || ui->hit_count >= FL_UI_MAX_HITS) { return; }
    ui->hits[ui->hit_count].x = x;
    ui->hits[ui->hit_count].y = y;
    ui->hits[ui->hit_count].w = w;
    ui->hits[ui->hit_count].h = h;
    ui->hits[ui->hit_count].kind = (uint16_t)kind;
    ui->hits[ui->hit_count].arg0 = arg0;
    ui->hits[ui->hit_count].arg1 = arg1;
    ui->hits[ui->hit_count].rsv = 0u;
    ui->hit_count++;
}

static float ui_fin(float v) { return isfinite(v) ? v : 0.0f; }

static fl_ui_cmd_t *fl_ui_push_cmd(fl_ui_cmd_list_t *l, fl_ui_cmd_type_t type, uint32_t color)
{
    fl_ui_cmd_t *c;
    if (l == NULL || l->cmd_count >= FL_UI_MAX_CMDS) { return NULL; }
    c = &l->cmds[l->cmd_count++];
    memset(c, 0, sizeof(*c));
    c->type = (uint8_t)type;
    c->color = color;
    return c;
}

void fl_ui_emit_rect(fl_ui_cmd_list_t *l, float x, float y, float w, float h, float r, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_RECT, col);
    if (c != NULL) { c->a = ui_fin(x); c->b = ui_fin(y); c->c = ui_fin(w); c->d = ui_fin(h); c->e = ui_fin(r); }
}
void fl_ui_emit_outline(fl_ui_cmd_list_t *l, float x, float y, float w, float h, float r, float sw, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_RECT_OUTLINE, col);
    if (c != NULL) { c->a = ui_fin(x); c->b = ui_fin(y); c->c = ui_fin(w); c->d = ui_fin(h); c->e = ui_fin(r); c->f = ui_fin(sw); }
}
void fl_ui_emit_line(fl_ui_cmd_list_t *l, float x0, float y0, float x1, float y1, float sw, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_LINE, col);
    if (c != NULL) { c->a = ui_fin(x0); c->b = ui_fin(y0); c->c = ui_fin(x1); c->d = ui_fin(y1); c->f = ui_fin(sw); }
}
void fl_ui_emit_arc(fl_ui_cmd_list_t *l, float cx, float cy, float r,
                    float start_deg, float sweep_deg, float sw, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_ARC, col);
    if (c != NULL) { c->a = ui_fin(cx); c->b = ui_fin(cy); c->c = ui_fin(r); c->d = ui_fin(start_deg); c->e = ui_fin(sweep_deg); c->f = ui_fin(sw); }
}
void fl_ui_emit_circle(fl_ui_cmd_list_t *l, float cx, float cy, float r, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_CIRCLE, col);
    if (c != NULL) { c->a = ui_fin(cx); c->b = ui_fin(cy); c->c = ui_fin(r); }
}
void fl_ui_emit_poly(fl_ui_cmd_list_t *l, const float *px, const float *py,
                     uint32_t count, float sw, uint32_t col)
{
    fl_ui_cmd_t *c;
    uint32_t i;
    if (l == NULL || px == NULL || py == NULL || count < 2u || l->pt_count + count > FL_UI_MAX_PTS) { return; }
    c = fl_ui_push_cmd(l, FL_UI_CMD_POLYLINE, col);
    if (c == NULL) { return; }
    c->aux_offset = l->pt_count; c->aux_len = (uint16_t)count; c->f = ui_fin(sw);
    for (i = 0u; i < count; ++i) {
        l->pts_x[l->pt_count + i] = isfinite(px[i]) ? px[i] : 0.0f;
        l->pts_y[l->pt_count + i] = isfinite(py[i]) ? py[i] : 0.0f;
    }
    l->pt_count += count;
}
void fl_ui_emit_text(fl_ui_cmd_list_t *l, float x, float y, float font_px,
                     fl_ui_align_t align, uint32_t col, const char *str)
{
    fl_ui_cmd_t *c;
    uint32_t len;
    if (l == NULL || str == NULL) { return; }
    len = (uint32_t)strlen(str);
    if (len == 0u || l->str_used + len + 1u > FL_UI_STR_POOL_CAP) { return; }
    c = fl_ui_push_cmd(l, FL_UI_CMD_TEXT, col);
    if (c == NULL) { return; }
    c->align = (uint8_t)align; c->a = ui_fin(x); c->b = ui_fin(y); c->c = ui_fin(font_px);
    c->aux_offset = l->str_used; c->aux_len = (uint16_t)len;
    memcpy(l->str_pool + l->str_used, str, len);
    l->str_pool[l->str_used + len] = '\0';
    l->str_used += len + 1u;
}

void fl_ui_draw_card(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                     const char *title, const char *badge)
{
    fl_ui_emit_rect(l, 12.0f, 140.0f, 936.0f, 404.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 140.0f, 936.0f, 404.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 32.0f, 158.0f, 12.5f, FL_UI_ALIGN_LEFT, c->accent, title);
    if (badge != NULL) {
        fl_ui_emit_text(l, 928.0f, 160.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->text_dim, badge);
    }
    fl_ui_emit_line(l, 32.0f, 188.0f, 928.0f, 188.0f, 1.0f, c->grid);
}

float fl_ui_zdf_mag_approx(float freq_hz, float cutoff_hz, float reso_01, int mode)
{
    float fc = (cutoff_hz < 20.0f) ? 20.0f : cutoff_hz;
    float r = freq_hz / fc, r2 = r * r;
    float q = 0.707f + reso_01 * 5.0f;
    float denom = sqrtf((1.0f - r2) * (1.0f - r2) + (r / q) * (r / q));
    float mag;
    if (denom < 0.05f) { denom = 0.05f; }
    if (mode == 2 || mode == 7) { mag = r2 / denom; }
    else if (mode == 1) { mag = (r / q) / denom; }
    else if (mode == 3) { mag = fabsf(1.0f - r2) / denom; }
    else if (mode == 4 || mode == 5) { mag = 1.0f / (denom * denom); }
    else { mag = 1.0f / denom; }
    return fl_ui_clampf(mag, 0.001f, 4.0f);
}

fl_ui_t *fl_ui_create(void)
{
    fl_ui_t *ui = (fl_ui_t *)calloc(1u, sizeof(*ui));
    if (ui != NULL) {
        ui->active_group = FL_UI_GRP_HOME;
        ui->palette = FL_UI_PAL_DUSK_SLATE;
        ui->vis_mode = FL_UI_VIS_HYBRID;
        ui->vis_style = FL_UI_VIS_STYLE_MODERN;
        ui->pr_base_note = 48u;
        ui->selected_phrase = -1;
        ui->v28_arch_bars = 16u;
        ui->v28_arch_speac = 1u;
        ui->v28_arch_seed = 0x2800A5A5u;
        ui->v28_lab_bits = 8u;
        ui->v28_lab_reg_a = 0xA593u;
        ui->v28_lab_reg_b = 0x3C6Fu;
        ui->v28_lab_corrupt = 0.15f;
        ui->v28_gen_chaos = 0.30f;
        ui->v28_tide_rates[0] = 0.25f;
        ui->v28_tide_rates[1] = 0.41f;
        ui->v28_tide_rates[2] = 0.67f;
        ui->midi_lib_tempo_scale = 1.0f;
        ui->midi_lib_loop_a = 0.0f;
        ui->midi_lib_loop_b = 1.0f;
        {
            uint32_t k;
            for (k = 0u; k < 16u; ++k) { ui->midi_gm_vol[k] = 100u; }
            for (k = 0u; k < 8u; ++k) { ui->midi_cc_active[k] = 1u; }
        }
    }
    return ui;
}
void fl_ui_destroy(fl_ui_t *ui)
{
    if (ui != NULL) {
        free(ui->phrase_backup_trk);
        free(ui);
    }
}

/* ------------------------ v2.3.0 11-Group x 52-Page Navigation API ------- */
uint32_t fl_ui_group_page_count(fl_ui_group_t grp)
{
    return ((int)grp >= 0 && grp < FL_UI_GRP_COUNT) ? (uint32_t)k_grp_counts[grp] : 1u;
}
const char *fl_ui_group_name(fl_ui_group_t grp)
{
    return ((int)grp >= 0 && grp < FL_UI_GRP_COUNT) ? k_grp_names[grp] : "HOME";
}
const char *fl_ui_page_title(fl_ui_group_t grp, uint32_t sub)
{
    if ((int)grp < 0 || grp >= FL_UI_GRP_COUNT) { return "HOME"; }
    return (sub < k_grp_counts[grp]) ? k_grp_titles[grp][sub] : k_grp_titles[grp][0];
}
void fl_ui_press_group_key(fl_ui_t *ui, fl_ui_group_t grp)
{
    if (ui == NULL || (int)grp < 0 || grp >= FL_UI_GRP_COUNT) { return; }
    ui->nav_map_open = 0u;
    if (ui->active_group == grp) {
        uint32_t cnt = (uint32_t)k_grp_counts[grp];
        ui->subpage[grp] = (uint8_t)((ui->subpage[grp] + 1u) % cnt);
    } else {
        ui->active_group = grp;
    }
}
void fl_ui_set_group_page(fl_ui_t *ui, fl_ui_group_t grp, uint32_t sub)
{
    uint32_t cnt;
    if (ui == NULL || (int)grp < 0 || grp >= FL_UI_GRP_COUNT) { return; }
    cnt = (uint32_t)k_grp_counts[grp];
    ui->active_group = grp;
    ui->subpage[grp] = (uint8_t)(sub % (cnt > 0u ? cnt : 1u));
    ui->nav_map_open = 0u;
}
fl_ui_group_t fl_ui_get_group(const fl_ui_t *ui) { return ui ? ui->active_group : FL_UI_GRP_HOME; }
uint32_t fl_ui_get_group_page(const fl_ui_t *ui) { return ui ? (uint32_t)ui->subpage[ui->active_group] : 0u; }
void fl_ui_toggle_nav_map(fl_ui_t *ui) { if (ui != NULL) { ui->nav_map_open = ui->nav_map_open ? 0u : 1u; } }
int fl_ui_is_nav_map_open(const fl_ui_t *ui) { return ui ? (int)ui->nav_map_open : 0; }

/* Backward-compat wrappers */
void fl_ui_set_page(fl_ui_t *ui, fl_ui_page_t page)
{
    if (ui != NULL && (int)page >= 0 && page < FL_UI_PAGE_COUNT) {
        ui->active_group = k_legacy_to_grp[page];
        ui->nav_map_open = 0u;
    }
}
fl_ui_page_t fl_ui_get_page(const fl_ui_t *ui)
{
    uint32_t p;
    if (ui == NULL) { return FL_UI_PAGE_HOME; }
    for (p = 0u; p < (uint32_t)FL_UI_PAGE_COUNT; ++p) {
        if (k_legacy_to_grp[p] == ui->active_group) { return (fl_ui_page_t)p; }
    }
    return (ui->active_group == FL_UI_GRP_ARP) ? FL_UI_PAGE_SEQ : FL_UI_PAGE_SYS;
}
uint32_t fl_ui_subpage_count(fl_ui_page_t page)
{
    return ((int)page >= 0 && page < FL_UI_PAGE_COUNT) ? fl_ui_group_page_count(k_legacy_to_grp[page]) : 1u;
}
void fl_ui_set_subpage(fl_ui_t *ui, uint32_t sub)
{
    if (ui != NULL) { fl_ui_set_group_page(ui, ui->active_group, sub); }
}
uint32_t fl_ui_get_subpage(const fl_ui_t *ui) { return fl_ui_get_group_page(ui); }

void fl_ui_step_page(fl_ui_t *ui, int32_t delta)
{
    uint32_t cnt;
    int32_t next;
    if (ui == NULL || delta == 0) { return; }
    ui->nav_map_open = 0u;
    cnt = fl_ui_group_page_count(ui->active_group);
    next = (int32_t)ui->subpage[ui->active_group] + delta;
    if (next >= 0 && next < (int32_t)cnt) {
        ui->subpage[ui->active_group] = (uint8_t)next;
    } else if (delta > 0) {
        ui->active_group = (fl_ui_group_t)(((uint32_t)ui->active_group + 1u) % (uint32_t)FL_UI_GRP_COUNT);
        ui->subpage[ui->active_group] = 0u;
    } else {
        ui->active_group = (fl_ui_group_t)(((uint32_t)ui->active_group + (uint32_t)FL_UI_GRP_COUNT - 1u) % (uint32_t)FL_UI_GRP_COUNT);
        ui->subpage[ui->active_group] = (uint8_t)(fl_ui_group_page_count(ui->active_group) - 1u);
    }
}

void fl_ui_set_palette(fl_ui_t *ui, fl_ui_palette_t pal)
{
    if (ui != NULL && (int)pal >= 0 && pal < FL_UI_PAL_COUNT) { ui->palette = pal; }
}
fl_ui_palette_t fl_ui_get_palette(const fl_ui_t *ui) { return ui ? ui->palette : FL_UI_PAL_DUSK_SLATE; }
void fl_ui_attach_arranger(fl_ui_t *ui, fl_macro_arranger_t *arr) { if (ui != NULL) { ui->arr = arr; } }
void fl_ui_attach_live_gen(fl_ui_t *ui, fl_live_gen_t *lg) { if (ui != NULL) { ui->lg = lg; } }
void fl_ui_set_vis_mode(fl_ui_t *ui, fl_ui_vis_mode_t mode)
{
    if (ui != NULL && (int)mode >= 0 && mode < FL_UI_VIS_COUNT) {
        ui->vis_mode = (ui->vis_style == FL_UI_VIS_STYLE_CLASSIC && (uint32_t)mode >= 5u)
            ? FL_UI_VIS_RADIAL : mode;
    }
}
fl_ui_vis_mode_t fl_ui_get_vis_mode(const fl_ui_t *ui) { return ui ? ui->vis_mode : FL_UI_VIS_HYBRID; }
void fl_ui_set_vis_style(fl_ui_t *ui, fl_ui_vis_style_t style)
{
    if (ui != NULL && (int)style >= 0 && style < FL_UI_VIS_STYLE_COUNT) {
        ui->vis_style = style;
        if (style == FL_UI_VIS_STYLE_CLASSIC && (uint32_t)ui->vis_mode >= 5u) {
            ui->vis_mode = FL_UI_VIS_RADIAL;
        }
    }
}
fl_ui_vis_style_t fl_ui_get_vis_style(const fl_ui_t *ui) { return ui ? ui->vis_style : FL_UI_VIS_STYLE_MODERN; }
void fl_ui_set_show_nav_tabs(fl_ui_t *ui, int show) { if (ui != NULL) { ui->show_nav_tabs = show ? 1u : 0u; } }
int fl_ui_get_show_nav_tabs(const fl_ui_t *ui) { return ui ? (int)ui->show_nav_tabs : 0; }

/* ----------------------------- Chrome Rendering -------------------------- */
static void draw_top_bar(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                         const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_loudness_telemetry_t loud;
    fl_fx_telemetry_t fx;
    fl_track_telemetry_t tt;
    fl_tuning_table_t tun;
    uint32_t at = fl_core_get_active_track(core);
    float bpm = (seq != NULL) ? fl_seq_get_bpm(seq) : fl_core_get_param(core, FL_PARAM_BPM);
    int playing = (seq != NULL && fl_seq_is_playing(seq));
    uint32_t sub = ui->subpage[ui->active_group];
    uint32_t sub_cnt = fl_ui_group_page_count(ui->active_group);
    char buf[48];

    fl_core_get_loudness_telemetry(core, &loud);
    fl_core_get_fx_telemetry(core, &fx);
    fl_core_get_track_telemetry(core, at, &tt);
    fl_core_get_tuning_table(core, &tun);

    fl_ui_emit_rect(l, 0.0f, 0.0f, (float)FL_UI_WIDTH, 36.0f, 0.0f, c->panel);
    fl_ui_emit_line(l, 0.0f, 36.0f, (float)FL_UI_WIDTH, 36.0f, 1.5f, c->border);

    fl_ui_emit_rect(l, 10.0f, 5.0f, 36.0f, 26.0f, 5.0f, c->accent);
    (void)snprintf(buf, sizeof(buf), "T%u", at + 1u);
    fl_ui_emit_text(l, 28.0f, 10.0f, 12.5f, FL_UI_ALIGN_CENTER, c->bg, buf);

    /* Source Pill */
    fl_ui_emit_rect(l, 52.0f, 6.0f, 84.0f, 24.0f, 4.0f, playing ? c->accent : c->card);
    fl_ui_emit_text(l, 94.0f, 11.0f, 9.5f, FL_UI_ALIGN_CENTER, playing ? c->bg : c->text,
                    playing ? "RUN SEQ" : "STEP SEQ");

    /* Clickable Breadcrumb Pill -> opens [NAV] 11x52 Signal-Flow Overview Map */
    (void)snprintf(buf, sizeof(buf), "%s · %u/%u [NAV]",
                   fl_ui_group_name(ui->active_group), sub + 1u, sub_cnt);
    fl_ui_emit_rect(l, 144.0f, 6.0f, 146.0f, 24.0f, 4.0f, ui->nav_map_open ? c->accent : c->card_alt);
    fl_ui_emit_outline(l, 144.0f, 6.0f, 146.0f, 24.0f, 4.0f, 1.0f, c->accent2);
    fl_ui_emit_text(l, 217.0f, 11.0f, 9.8f, FL_UI_ALIGN_CENTER,
                    ui->nav_map_open ? c->bg : c->accent2, buf);
    fl_ui_add_hit(ui, 142.0f, 2.0f, 150.0f, 32.0f, FL_HIT_NAV_TOGGLE, 0u, 0u);

    /* Active Tuning & ZDF/LIM badges */
    (void)snprintf(buf, sizeof(buf), "%.7s", tun.name[0] ? tun.name : "12-TET");
    fl_ui_emit_text(l, 304.0f, 11.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text, buf);
    {
        int zdf_on = fl_core_get_param(core, FL_PARAM_FILTER_ENABLED) >= 0.5f;
        int lim_on = fl_core_get_param(core, FL_PARAM_MASTER_LIMITER) >= 0.5f;
        fl_ui_emit_rect(l, 396.0f, 7.0f, 38.0f, 22.0f, 4.0f, zdf_on ? c->accent2 : c->grid);
        fl_ui_emit_text(l, 415.0f, 11.5f, 9.0f, FL_UI_ALIGN_CENTER, zdf_on ? c->bg : c->text_dim, "ZDF");
        fl_ui_emit_rect(l, 438.0f, 7.0f, 38.0f, 22.0f, 4.0f, lim_on ? c->warn : c->grid);
        fl_ui_emit_text(l, 457.0f, 11.5f, 9.0f, FL_UI_ALIGN_CENTER, lim_on ? c->bg : c->text_dim, "LIM");
    }
    /* Mini stereo VU */
    fl_ui_emit_rect(l, 490.0f, 9.0f, 76.0f, 7.0f, 2.0f, c->grid);
    fl_ui_emit_rect(l, 490.0f, 9.0f, 76.0f * fl_ui_clampf(tt.peak_l, 0.0f, 1.0f), 7.0f, 2.0f, c->accent);
    fl_ui_emit_rect(l, 490.0f, 20.0f, 76.0f, 7.0f, 2.0f, c->grid);
    fl_ui_emit_rect(l, 490.0f, 20.0f, 76.0f * fl_ui_clampf(tt.peak_r, 0.0f, 1.0f), 7.0f, 2.0f, c->accent2);

    (void)snprintf(buf, sizeof(buf), "%.0fBPM %u/32v [%s]", (double)bpm,
                   fl_core_active_voices(core), fl_core_compare_is_b(core, at) ? "B" : "A");
    fl_ui_emit_text(l, 760.0f, 11.0f, 10.5f, FL_UI_ALIGN_RIGHT, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "%.1f LUFS  TP %.1f",
                   (double)loud.momentary_lufs, (double)loud.true_peak_db);
    fl_ui_emit_text(l, 948.0f, 11.0f, 10.5f, FL_UI_ALIGN_RIGHT,
                    fx.limiter_gr_db < -0.5f ? c->danger : c->accent2, buf);
}

static void draw_param_strip(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t i, cnt, cur;
    fl_ui_emit_rect(l, 12.0f, 40.0f, 650.0f, 90.0f, 6.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 40.0f, 650.0f, 90.0f, 6.0f, 1.0f, c->border);
    fl_ui_emit_line(l, 18.0f, 85.0f, 656.0f, 85.0f, 1.0f, c->grid);

    for (i = 0u; i < 8u; ++i) {
        char lbl[24], vbuf[24];
        float norm = 0.0f, mod_off = 0.0f;
        uint32_t col = (i < 4u) ? c->accent : c->accent2;
        float x = 20.0f + (float)(i & 3u) * 160.0f;
        float y = (i < 4u) ? 43.0f : 87.0f;
        fl_ui_get_knob_info(ui, core, i, lbl, sizeof(lbl), vbuf, sizeof(vbuf), &norm, &mod_off);
        fl_ui_emit_circle(l, x + 7.0f, y + 7.0f, 5.0f, c->grid);
        fl_ui_emit_arc(l, x + 7.0f, y + 7.0f, 5.0f, 135.0f, 270.0f * norm, 1.8f, col);
        fl_ui_emit_text(l, x + 16.0f, y + 1.0f, 9.2f, FL_UI_ALIGN_LEFT, c->text_dim, lbl);
        fl_ui_emit_text(l, x + 4.0f, y + 13.0f, 14.0f, FL_UI_ALIGN_LEFT, c->text, vbuf);
        if (fabsf(mod_off) > 0.01f) { fl_ui_emit_circle(l, x + 146.0f, y + 8.0f, 3.5f, c->accent2); }
        fl_ui_emit_rect(l, x + 4.0f, y + 34.0f, 144.0f, 3.0f, 1.5f, c->grid);
        fl_ui_emit_rect(l, x + 4.0f, y + 34.0f, 144.0f * norm, 3.0f, 1.5f, col);
        fl_ui_add_hit(ui, x, y, 156.0f, 40.0f, FL_HIT_KNOB_CARD, (uint16_t)i, 0u);
    }

    /* Right panel: Summary tiles + dynamic subpage pill row (supports 3..6 pages cleanly!) */
    fl_ui_emit_rect(l, 672.0f, 40.0f, 276.0f, 90.0f, 6.0f, c->card);
    fl_ui_emit_outline(l, 672.0f, 40.0f, 276.0f, 90.0f, 6.0f, 1.0f, c->border);
    {
        float lvl = fl_core_get_param(core, FL_PARAM_MASTER_GAIN);
        float rel = fl_core_get_param(core, FL_PARAM_ENV_RELEASE_MS);
        float fxm = fl_core_get_param(core, FL_PARAM_FX_MIX);
        const char *sum_lbl[4] = { "LVL", "REL", "FX MIX", "GROUP" };
        char sum_val[4][16];
        uint32_t k;
        (void)snprintf(sum_val[0], 16, "%d%%", (int)(lvl * 100.0f + 0.5f));
        (void)snprintf(sum_val[1], 16, "%.0f", (double)rel);
        (void)snprintf(sum_val[2], 16, "%d%%", (int)(fxm * 100.0f + 0.5f));
        (void)snprintf(sum_val[3], 16, "%s", fl_ui_group_name(ui->active_group));
        for (k = 0u; k < 4u; ++k) {
            float sx = 680.0f + (float)k * 66.0f;
            fl_ui_emit_text(l, sx + 30.0f, 46.0f, 8.5f, FL_UI_ALIGN_CENTER,
                            (k == 3u) ? c->accent2 : c->text_dim, sum_lbl[k]);
            fl_ui_emit_text(l, sx + 30.0f, 61.0f, (k == 3u) ? 12.0f : 13.5f,
                            FL_UI_ALIGN_CENTER, (k == 3u) ? c->accent : c->text, sum_val[k]);
        }
    }
    cnt = fl_ui_group_page_count(ui->active_group);
    cur = ui->subpage[ui->active_group];
    {
        uint32_t win = (cnt < 6u) ? cnt : 6u;
        uint32_t start = 0u;
        if (cnt > 6u && cur >= 3u) {
            start = cur - 2u;
            if (start + win > cnt) { start = cnt - win; }
        }
        for (i = 0u; i < win; ++i) {
            uint32_t p = start + i;
            uint32_t cols = (win <= 3u) ? win : 3u;
            uint32_t r = (win <= 3u) ? 0u : (i / 3u);
            uint32_t cc = (win <= 3u) ? i : (i % 3u);
            float pw = (264.0f - (float)(cols - 1u) * 4.0f) / (float)cols;
            float ph = (win <= 3u) ? 36.0f : 20.0f;
            float px = 678.0f + (float)cc * (pw + 4.0f);
            float py = (win <= 3u) ? 86.0f : (82.0f + (float)r * 22.0f);
            int act = (p == cur);
            fl_ui_emit_rect(l, px, py, pw, ph, 4.0f, act ? c->accent : c->card_alt);
            if (!act) { fl_ui_emit_outline(l, px, py, pw, ph, 4.0f, 0.8f, c->border); }
            fl_ui_emit_text(l, px + pw * 0.5f, py + (win <= 3u ? 13.0f : 5.5f),
                            (win <= 3u) ? 9.0f : 7.6f, FL_UI_ALIGN_CENTER,
                            act ? c->bg : c->text_dim, fl_ui_page_title(ui->active_group, p));
            fl_ui_add_hit(ui, px, py, pw, ph, FL_HIT_SUBPAGE, (uint16_t)p, 0u);
        }
    }
}

static void draw_footer_bar(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    uint32_t ecnt = fl_core_engine_count(core);
    uint32_t eid = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f,
                                           (float)(ecnt > 0u ? ecnt - 1u : 0u));
    const char *ename = fl_core_engine_name(core, eid);
    uint32_t active_pid = fl_core_get_track_preset_id(core, at);
    const fl_preset_t *pr = fl_preset_get(active_pid);
    uint32_t g, cur_g = (uint32_t)ui->active_group;
    char buf[96];

    ui->active_preset_id = active_pid;
    fl_ui_emit_rect(l, 0.0f, 554.0f, (float)FL_UI_WIDTH, 46.0f, 0.0f, c->panel);
    fl_ui_emit_line(l, 0.0f, 554.0f, (float)FL_UI_WIDTH, 554.0f, 1.5f, c->border);

    /* 11-segment group pagination bar */
    for (g = 0u; g < (uint32_t)FL_UI_GRP_COUNT; ++g) {
        float px = 14.0f + (float)g * 85.0f;
        fl_ui_emit_rect(l, px, 560.0f, 79.0f, 5.5f, 2.5f, (g == cur_g) ? c->accent : c->grid);
    }
    fl_ui_emit_rect(l, 14.0f, 571.0f, 34.0f, 22.0f, 4.0f, fl_ui_track_color(ui->palette, at));
    (void)snprintf(buf, sizeof(buf), "T%u", at + 1u);
    fl_ui_emit_text(l, 31.0f, 575.0f, 11.5f, FL_UI_ALIGN_CENTER, c->bg, buf);

    (void)snprintf(buf, sizeof(buf), "%s  ·  %s", ename ? ename : "ENGINE", (pr && pr->name) ? pr->name : "INIT");
    fl_ui_emit_text(l, 58.0f, 573.0f, 13.5f, FL_UI_ALIGN_LEFT, c->text, buf);

    (void)snprintf(buf, sizeof(buf), "%s > %s  (%u/%u)",
                   fl_ui_group_name(ui->active_group),
                   fl_ui_page_title(ui->active_group, ui->subpage[ui->active_group]),
                   ui->subpage[ui->active_group] + 1u,
                   fl_ui_group_page_count(ui->active_group));
    fl_ui_emit_text(l, 944.0f, 574.0f, 12.0f, FL_UI_ALIGN_RIGHT, c->accent, buf);
}

void fl_ui_build_frame(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       fl_ui_cmd_list_t *out_list)
{
    const fl_ui_colors_t *c;
    if (ui == NULL || core == NULL || out_list == NULL) { return; }
    out_list->cmd_count = 0u; out_list->pt_count = 0u; out_list->str_used = 0u; ui->hit_count = 0u;
    c = fl_ui_get_colors(ui->palette);
    fl_ui_emit_rect(out_list, 0.0f, 0.0f, (float)FL_UI_WIDTH, (float)FL_UI_HEIGHT, 0.0f, c->bg);
    draw_top_bar(ui, core, seq, c, out_list);
    draw_param_strip(ui, core, c, out_list);

    if (ui->nav_map_open != 0u) {
        fl_ui_v28_render_nav_map(ui, core, c, out_list);
    } else if (!fl_ui_midi_try_render(ui, core, seq, c, out_list) &&
               !fl_ui_v28_try_render(ui, core, seq, c, out_list)) {
        switch (ui->active_group) {
        case FL_UI_GRP_HOME: fl_ui_grp_home_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_EDIT: fl_ui_grp_edit_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_FLT:  fl_ui_grp_flt_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_ENV:  fl_ui_grp_env_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_LFO:  fl_ui_grp_lfo_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_FX:   fl_ui_grp_fx_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_SCL:  fl_ui_grp_scl_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_ARP:  fl_ui_grp_arp_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_SEQ:  fl_ui_grp_seq_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_SAVE: fl_ui_grp_save_render(ui, core, seq, c, out_list); break;
        case FL_UI_GRP_SYS:  fl_ui_grp_sys_render(ui, core, seq, c, out_list); break;
        default:             fl_ui_grp_home_render(ui, core, seq, c, out_list); break;
        }
    }
    if (ui->nav_map_open == 0u && ui->active_group == FL_UI_GRP_FLT && ui->subpage[FL_UI_GRP_FLT] == 3u) {
        fl_ui_emit_rect(out_list, 504.0f, 218.0f, 128.0f, 28.0f, 5.0f,
                        ui->eq_enc_bank ? c->accent2 : c->accent);
        fl_ui_emit_text(out_list, 568.0f, 227.0f, 9.2f, FL_UI_ALIGN_CENTER, c->bg,
                        ui->eq_enc_bank ? "ENC: B9-16" : "ENC: B1-8");
        fl_ui_add_hit(ui, 504.0f, 218.0f, 128.0f, 28.0f, FL_HIT_DRAWEQ_BANK, 0u, 0u);
    }
    draw_footer_bar(ui, core, c, out_list);
}

int fl_ui_touch(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                fl_ui_touch_kind_t kind, float x, float y)
{
    uint32_t i;
    if (ui == NULL || core == NULL) { return 0; }
    if (kind == FL_UI_TOUCH_UP) { ui->active_drag_kind = FL_HIT_NONE; return 0; }
    if (kind == FL_UI_TOUCH_MOVE && ui->active_drag_kind != FL_HIT_NONE) {
        if (ui->active_drag_kind == FL_HIT_BODE_XY) {
            float nx = fl_ui_clampf((x - 12.0f) / 608.0f, 0.0f, 1.0f);
            float ny = fl_ui_clampf(1.0f - (y - 180.0f) / 368.0f, 0.0f, 1.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 1.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, 20.0f * powf(1000.0f, nx));
            fl_core_set_param(core, FL_PARAM_FILTER_RESO, ny);
            return 1;
        }
        if (ui->active_drag_kind == FL_HIT_KNOB_CARD) {
            float n = fl_ui_clampf(ui->drag_start_val + (ui->drag_start_y - y) / 140.0f, 0.0f, 1.0f);
            fl_ui_knob_drag(ui, core, ui->active_drag_arg0, n);
            return 1;
        }
        if (ui->active_drag_kind == FL_HIT_DRAWEQ_BAND) {
            float norm = fl_ui_clampf(1.0f - (y - 258.0f) / 240.0f, 0.0f, 1.0f);
            fl_core_set_draweq_band(core, fl_core_get_active_track(core), ui->active_drag_arg0, norm * 24.0f - 12.0f);
            return 1;
        }
        if (ui->active_drag_kind == FL_HIT_PARTS_SPLIT) {
            float t = fl_ui_clampf((x - 96.0f) / 768.0f, 0.0f, 1.0f);
            uint8_t sp = (uint8_t)(24.0f + t * 72.0f + 0.5f); /* C1 (24) .. C7 (96) */
            fl_core_parts_set_mode(core, FL_PARTS_SPLIT, sp);
            return 1;
        }
        return 0;
    }
    if (kind != FL_UI_TOUCH_DOWN) { return 0; }
    fl_ui_phrase_restore_if_needed(ui, seq);

    for (i = ui->hit_count; i > 0u; --i) {
        const fl_ui_hit_t *h = &ui->hits[i - 1u];
        if (x < h->x || x > h->x + h->w || y < h->y || y > h->y + h->h) { continue; }
        switch ((fl_ui_hit_kind_t)h->kind) {
        case FL_HIT_NAV_TOGGLE: fl_ui_toggle_nav_map(ui); return 1;
        case FL_HIT_NAV_JUMP:   fl_ui_set_group_page(ui, (fl_ui_group_t)h->arg0, h->arg1); return 1;
        case FL_HIT_SUBPAGE:    fl_ui_set_group_page(ui, ui->active_group, h->arg0); return 1;
        case FL_HIT_TAB:        fl_ui_press_group_key(ui, (fl_ui_group_t)h->arg0); return 1;
        case FL_HIT_TRACK:
            fl_core_set_track_enabled(core, h->arg0, 1);
            fl_core_set_active_track(core, h->arg0);
            return 1;
        case FL_HIT_VIS_CYCLE:
            if (ui->vis_style == FL_UI_VIS_STYLE_CLASSIC) {
                ui->vis_mode = (fl_ui_vis_mode_t)(((uint32_t)ui->vis_mode + 1u) % 5u);
            } else {
                static const uint8_t k_mod_order[FL_UI_VIS_COUNT] = {
                    FL_UI_VIS_HYBRID, FL_UI_VIS_SONOGRAM, FL_UI_VIS_RADIAL, FL_UI_VIS_HARMONICS,
                    FL_UI_VIS_WATERFALL, FL_UI_VIS_SCOPE, FL_UI_VIS_SPECTRUM, FL_UI_VIS_XY
                };
                uint32_t k, next_k = 0u;
                for (k = 0u; k < (uint32_t)FL_UI_VIS_COUNT; ++k) {
                    if (k_mod_order[k] == (uint8_t)ui->vis_mode) { next_k = (k + 1u) % (uint32_t)FL_UI_VIS_COUNT; break; }
                }
                ui->vis_mode = (fl_ui_vis_mode_t)k_mod_order[next_k];
            }
            ui->active_drag_kind = FL_HIT_VIS_CYCLE;
            return 1;
        case FL_HIT_BODE_XY:
            fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 1.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, 20.0f * powf(1000.0f, fl_ui_clampf((x - h->x) / h->w, 0.0f, 1.0f)));
            fl_core_set_param(core, FL_PARAM_FILTER_RESO, fl_ui_clampf(1.0f - (y - h->y) / h->h, 0.0f, 1.0f));
            ui->active_drag_kind = FL_HIT_BODE_XY;
            return 1;
        case FL_HIT_FLT_TOGGLE: {
            fl_param_id_t pid = (h->arg0 == 0u) ? FL_PARAM_FILTER_ENABLED : FL_PARAM_FILTER2_ENABLED;
            fl_core_set_param(core, pid, fl_core_get_param(core, pid) >= 0.5f ? 0.0f : 1.0f);
            return 1;
        }
        case FL_HIT_FLT_ROUTE:  fl_core_set_param(core, FL_PARAM_FILTER_ROUTING, (float)h->arg0); return 1;
        case FL_HIT_MOD_PAGE:   ui->smat_page = (uint8_t)(h->arg0 % 5u); return 1;
        case FL_HIT_MOD_BYPASS: {
            fl_smat_slot_t sl;
            uint32_t at = fl_core_get_active_track(core);
            if (fl_core_get_smat_slot(core, at, h->arg0, &sl)) {
                (void)fl_core_set_smat_slot_ex(core, at, h->arg0, (fl_mod_src_t)sl.src,
                    (fl_mod_dst_t)sl.dst, (fl_mod_src_t)sl.via_src, sl.amount,
                    (fl_mod_curve_t)sl.curve, (fl_mod_polarity_t)sl.polarity, sl.bypass ? 0 : 1);
            }
            return 1;
        }
        case FL_HIT_FX_SLOT:    ui->fx_slot_sel = (uint8_t)(h->arg0 % 3u); return 1;
        case FL_HIT_FX_MODE:    fl_core_set_param(core, FL_PARAM_PRESET_FX_MODE, (float)(h->arg0 % 3u)); return 1;
        case FL_HIT_LIM_TOGGLE:
            fl_core_set_param(core, FL_PARAM_MASTER_LIMITER, fl_core_get_param(core, FL_PARAM_MASTER_LIMITER) >= 0.5f ? 0.0f : 1.0f);
            return 1;
        case FL_HIT_SEQ_STEP:
            if (seq != NULL) {
                fl_seq_step_t st;
                uint32_t sidx = (uint32_t)ui->seq_page * 16u + h->arg0;
                uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
                if (fl_seq_get_step(seq, at, sidx, &st)) {
                    st.active = st.active ? 0u : 1u;
                    if (st.note == 0u) { st.note = 60u; st.velocity = 110u; st.gate_pct = 70u; st.probability = 1.0f; }
                    (void)fl_seq_set_step(seq, at, sidx, &st);
                }
            }
            return 1;
        case FL_HIT_SEQ_PLAY:   if (seq != NULL) { fl_seq_set_playing(seq, fl_seq_is_playing(seq) ? 0 : 1, core); } return 1;
        case FL_HIT_GEN_ALGO:   ui->gen_algo = (uint8_t)(h->arg0 % (uint32_t)FL_GEN_ALGO_COUNT); return 1;
        case FL_HIT_GEN_RUN:
            if (seq != NULL) {
                fl_gen_config_t gcfg;
                fl_gen_config_default(&gcfg, (fl_gen_algo_t)ui->gen_algo);
                (void)fl_gen_generate_track(seq, fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS, &gcfg);
            }
            return 1;
        case FL_HIT_PRST_FAMILY: ui->prst_family = (uint8_t)(h->arg0 % 9u); ui->prst_scroll = 0u; return 1;
        case FL_HIT_PRST_ITEM:   ui->active_preset_id = h->arg0; (void)fl_preset_apply(core, h->arg0); return 1;
        case FL_HIT_MUTATE:      fl_core_mutate(core, fl_core_get_active_track(core), NULL); return 1;
        case FL_HIT_COMPARE_AB:  (void)fl_core_compare_toggle_ab(core, fl_core_get_active_track(core)); return 1;
        case FL_HIT_SYS_PAL:     fl_ui_set_palette(ui, (fl_ui_palette_t)h->arg0); return 1;
        case FL_HIT_SYS_TUNING:
            ui->tuning_preset = (uint8_t)(h->arg0 % 7u);
            (void)fl_core_set_tuning_preset(core, (fl_tuning_preset_t)ui->tuning_preset, 69u, 440.0f);
            return 1;
        case FL_HIT_SYS_FOLLOW:
            ui->route_follow = ui->route_follow ? 0u : 1u;
            fl_core_set_route_follow(core, ui->route_follow);
            return 1;
        case FL_HIT_SYS_NAVTABS: ui->show_nav_tabs = ui->show_nav_tabs ? 0u : 1u; return 1;
        case FL_HIT_SYS_VIS_STYLE:
            if (ui->vis_style == FL_UI_VIS_STYLE_MODERN) {
                ui->vis_style = FL_UI_VIS_STYLE_CLASSIC;
                if ((uint32_t)ui->vis_mode >= 5u) { ui->vis_mode = FL_UI_VIS_RADIAL; }
            } else {
                ui->vis_style = FL_UI_VIS_STYLE_MODERN;
                if (ui->vis_mode == FL_UI_VIS_RADIAL) { ui->vis_mode = FL_UI_VIS_HYBRID; }
            }
            return 1;
        case FL_HIT_ARP_CTL:
        case FL_HIT_ARP_MODE:
        case FL_HIT_ARP_CHORD:   return fl_ui_arp_handle_hit(core, h);
        case FL_HIT_LG_SCENE:
        case FL_HIT_LG_CTL:      return fl_ui_livegen_handle_hit(ui, core, seq, h);
        case FL_HIT_SEND_STEP:
            fl_core_set_track_send(core, fl_core_get_active_track(core), h->arg0, fl_ui_clampf((x - h->x) / h->w, 0.0f, 1.0f));
            return 1;
        case FL_HIT_ARR_FORM:
            ui->arr_form_idx = (uint8_t)(h->arg0 % 7u);
            if (ui->arr != NULL) {
                float bpm = (seq != NULL) ? fl_seq_get_bpm(seq) : fl_core_get_param(core, FL_PARAM_BPM);
                (void)fl_macro_arranger_load_form_preset(ui->arr, (fl_arr_form_preset_t)ui->arr_form_idx, bpm, 0u, FL_GEN_SCALE_MINOR_NATURAL, 0x464C5632u);
                (void)fl_macro_arranger_compose(ui->arr);
            }
            return 1;
        case FL_HIT_ARR_PLAY:
            if (ui->arr != NULL) { fl_macro_arranger_set_playing(ui->arr, fl_macro_arranger_is_playing(ui->arr) ? 0 : 1, core); }
            return 1;
        case FL_HIT_ARR_TO1024:
            if (ui->arr != NULL && seq != NULL) { (void)fl_macro_arranger_render_to_seq(ui->arr, seq); }
            return 1;
        case FL_HIT_ARR_SEC:
            if (ui->arr != NULL) { (void)fl_macro_arranger_jump_section(ui->arr, h->arg0, core); }
            return 1;
        case FL_HIT_KNOB_CARD: {
            char l0[24], v0[24]; float n0 = 0.0f, m0 = 0.0f;
            fl_ui_get_knob_info(ui, core, h->arg0, l0, sizeof(l0), v0, sizeof(v0), &n0, &m0);
            ui->active_drag_kind = FL_HIT_KNOB_CARD;
            ui->active_drag_arg0 = h->arg0;
            ui->drag_start_y = y;
            ui->drag_start_val = n0;
            return 1;
        }
        case FL_HIT_DRAWEQ_BANK:
            ui->eq_enc_bank = ui->eq_enc_bank ? 0u : 1u;
            return 1;
        default:
            if (fl_ui_midi_hit(ui, core, seq, h, x, y)) { return 1; }
            if (fl_ui_grp_home_edit_hit(ui, core, seq, h, x, y)) { return 1; }
            if (fl_ui_grp_flt_hit(ui, core, h, x, y)) { return 1; }
            if (fl_ui_grp_env_lfo_hit(ui, core, h, x, y)) { return 1; }
            if (fl_ui_grp_fx_hit(ui, core, h, x, y)) { return 1; }
            if (fl_ui_grp_scl_arp_hit(ui, core, seq, h)) { return 1; }
            if (fl_ui_grp_seq_hit(ui, core, seq, h, x, y)) { return 1; }
            if (fl_ui_grp_save_hit(ui, core, seq, h, x, y)) { return 1; }
            if (fl_ui_grp_sys_hit(ui, core, seq, h)) { return 1; }
            if (fl_ui_seq_pianoroll_hit(ui, core, seq, h)) { return 1; }
            if (fl_ui_seq_pro_hit(ui, core, seq, h)) { return 1; }
            if (fl_ui_parity_ext_hit(ui, core, seq, h)) { return 1; }
            if (fl_ui_v28_hit(ui, core, seq, h, x, y)) { return 1; }
            break;
        }
    }
    return 0;
}

void fl_ui_encoder(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                   uint32_t enc_idx, int32_t detents, int fine_mode)
{
    fl_ui_encoder_apply(ui, core, seq, enc_idx, detents, fine_mode);
}

void fl_ui_get_active_knob_info(const fl_ui_t *ui, const fl_core_t *core, uint32_t idx,
                                char *out_lbl, uint32_t lbl_cap,
                                char *out_val, uint32_t val_cap,
                                float *out_norm01, float *out_mod_off)
{
    if (ui == NULL || core == NULL || out_lbl == NULL || out_val == NULL ||
        out_norm01 == NULL || out_mod_off == NULL) {
        return;
    }
    fl_ui_get_knob_info(ui, core, idx, out_lbl, (size_t)lbl_cap,
                        out_val, (size_t)val_cap, out_norm01, out_mod_off);
}

void fl_ui_set_active_knob(fl_ui_t *ui, fl_core_t *core, uint32_t idx, float norm01)
{
    if (ui == NULL || core == NULL) { return; }
    fl_ui_knob_drag(ui, core, idx, norm01);
}
