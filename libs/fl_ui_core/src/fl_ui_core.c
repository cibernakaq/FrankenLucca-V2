/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room portable 16:10 (960x600) Core Display engine — chrome, palettes & input. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const k_tab_labels[FL_UI_PAGE_COUNT] = {
    "HOME", "EDIT", "FLT", "ENV", "MOD", "FX", "SEQ", "PRST", "SYS"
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
    if (c == NULL) { return; }
    c->a = x; c->b = y; c->c = w; c->d = h; c->e = r;
}

void fl_ui_emit_outline(fl_ui_cmd_list_t *l, float x, float y, float w, float h, float r, float sw, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_RECT_OUTLINE, col);
    if (c == NULL) { return; }
    c->a = x; c->b = y; c->c = w; c->d = h; c->e = r; c->f = sw;
}

void fl_ui_emit_line(fl_ui_cmd_list_t *l, float x0, float y0, float x1, float y1, float sw, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_LINE, col);
    if (c == NULL) { return; }
    c->a = x0; c->b = y0; c->c = x1; c->d = y1; c->f = sw;
}

void fl_ui_emit_arc(fl_ui_cmd_list_t *l, float cx, float cy, float r,
                    float start_deg, float sweep_deg, float sw, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_ARC, col);
    if (c == NULL) { return; }
    c->a = cx; c->b = cy; c->c = r; c->d = start_deg; c->e = sweep_deg; c->f = sw;
}

void fl_ui_emit_circle(fl_ui_cmd_list_t *l, float cx, float cy, float r, uint32_t col)
{
    fl_ui_cmd_t *c = fl_ui_push_cmd(l, FL_UI_CMD_CIRCLE, col);
    if (c == NULL) { return; }
    c->a = cx; c->b = cy; c->c = r;
}

void fl_ui_emit_poly(fl_ui_cmd_list_t *l, const float *px, const float *py,
                     uint32_t count, float sw, uint32_t col)
{
    fl_ui_cmd_t *c;
    uint32_t i;
    if (l == NULL || px == NULL || py == NULL || count < 2u) { return; }
    if (l->pt_count + count > FL_UI_MAX_PTS) { return; }
    c = fl_ui_push_cmd(l, FL_UI_CMD_POLYLINE, col);
    if (c == NULL) { return; }
    c->aux_offset = l->pt_count;
    c->aux_len = (uint16_t)count;
    c->f = sw;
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
    c->align = (uint8_t)align;
    c->a = x; c->b = y; c->c = font_px;
    c->aux_offset = l->str_used;
    c->aux_len = (uint16_t)len;
    memcpy(l->str_pool + l->str_used, str, len);
    l->str_pool[l->str_used + len] = '\0';
    l->str_used += len + 1u;
}

float fl_ui_zdf_mag_approx(float freq_hz, float cutoff_hz, float reso_01, int mode)
{
    float fc = (cutoff_hz < 20.0f) ? 20.0f : cutoff_hz;
    float r = freq_hz / fc;
    float r2 = r * r;
    float q = 0.707f + reso_01 * 5.0f;
    float denom = sqrtf((1.0f - r2) * (1.0f - r2) + (r / q) * (r / q));
    float mag;
    if (denom < 0.05f) { denom = 0.05f; }
    if (mode == 2 || mode == 7) {
        mag = r2 / denom; /* HP */
    } else if (mode == 1) {
        mag = (r / q) / denom; /* BP */
    } else if (mode == 3) {
        mag = fabsf(1.0f - r2) / denom; /* Notch */
    } else if (mode == 4 || mode == 5) {
        mag = 1.0f / (denom * denom); /* 4-pole ladder/diode */
    } else {
        mag = 1.0f / denom; /* LP */
    }
    return fl_ui_clampf(mag, 0.001f, 4.0f);
}

fl_ui_t *fl_ui_create(void)
{
    fl_ui_t *ui = (fl_ui_t *)calloc(1u, sizeof(*ui));
    if (ui != NULL) {
        ui->active_page = FL_UI_PAGE_HOME;
        ui->palette = FL_UI_PAL_DAYLIGHT;
        ui->vis_mode = FL_UI_VIS_RADIAL;
    }
    return ui;
}

void fl_ui_destroy(fl_ui_t *ui) { free(ui); }

void fl_ui_set_page(fl_ui_t *ui, fl_ui_page_t page)
{
    if (ui != NULL && (int)page >= 0 && page < FL_UI_PAGE_COUNT) { ui->active_page = page; }
}
fl_ui_page_t fl_ui_get_page(const fl_ui_t *ui) { return ui ? ui->active_page : FL_UI_PAGE_HOME; }

void fl_ui_set_palette(fl_ui_t *ui, fl_ui_palette_t pal)
{
    if (ui != NULL && (int)pal >= 0 && pal < FL_UI_PAL_COUNT) { ui->palette = pal; }
}
fl_ui_palette_t fl_ui_get_palette(const fl_ui_t *ui) { return ui ? ui->palette : FL_UI_PAL_FREAK; }

void fl_ui_attach_arranger(fl_ui_t *ui, fl_macro_arranger_t *arr)
{
    if (ui != NULL) { ui->arr = arr; }
}

void fl_ui_attach_live_gen(fl_ui_t *ui, fl_live_gen_t *lg)
{
    if (ui != NULL) { ui->lg = lg; }
}

void fl_ui_set_vis_mode(fl_ui_t *ui, fl_ui_vis_mode_t mode)
{
    if (ui != NULL && (int)mode >= 0 && mode < FL_UI_VIS_COUNT) { ui->vis_mode = mode; }
}
fl_ui_vis_mode_t fl_ui_get_vis_mode(const fl_ui_t *ui) { return ui ? ui->vis_mode : FL_UI_VIS_RADIAL; }

void fl_ui_set_show_nav_tabs(fl_ui_t *ui, int show)
{
    if (ui != NULL) { ui->show_nav_tabs = show ? 1u : 0u; }
}
int fl_ui_get_show_nav_tabs(const fl_ui_t *ui) { return ui ? (int)ui->show_nav_tabs : 0; }

uint32_t fl_ui_subpage_count(fl_ui_page_t page)
{
    static const uint8_t k_cnt[FL_UI_PAGE_COUNT] = { 3u, 3u, 2u, 3u, 2u, 3u, 3u, 2u, 2u };
    if ((int)page < 0 || page >= FL_UI_PAGE_COUNT) { return 1u; }
    return k_cnt[page];
}

void fl_ui_set_subpage(fl_ui_t *ui, uint32_t sub)
{
    uint32_t cnt;
    if (ui == NULL) { return; }
    cnt = fl_ui_subpage_count(ui->active_page);
    ui->subpage[ui->active_page] = (uint8_t)(sub % (cnt > 0u ? cnt : 1u));
}

uint32_t fl_ui_get_subpage(const fl_ui_t *ui)
{
    if (ui == NULL) { return 0u; }
    return (uint32_t)ui->subpage[ui->active_page];
}

void fl_ui_step_page(fl_ui_t *ui, int32_t delta)
{
    uint32_t cnt;
    int32_t next;
    if (ui == NULL || delta == 0) { return; }
    cnt = fl_ui_subpage_count(ui->active_page);
    next = (int32_t)ui->subpage[ui->active_page] + delta;
    if (next >= 0 && next < (int32_t)cnt) {
        ui->subpage[ui->active_page] = (uint8_t)next;
    } else if (delta > 0) {
        ui->active_page = (fl_ui_page_t)(((uint32_t)ui->active_page + 1u) % (uint32_t)FL_UI_PAGE_COUNT);
        ui->subpage[ui->active_page] = 0u;
    } else {
        ui->active_page = (fl_ui_page_t)(((uint32_t)ui->active_page + (uint32_t)FL_UI_PAGE_COUNT - 1u) % (uint32_t)FL_UI_PAGE_COUNT);
        ui->subpage[ui->active_page] = (uint8_t)(fl_ui_subpage_count(ui->active_page) - 1u);
    }
}

static fl_param_id_t fl_ui_knob_param(const fl_ui_t *ui, uint32_t idx)
{
    if (ui->active_page == FL_UI_PAGE_FLT) {
        static const fl_param_id_t k_flt[8] = {
            FL_PARAM_FILTER_CUTOFF, FL_PARAM_FILTER_RESO, FL_PARAM_FILTER_DRIVE, FL_PARAM_FILTER_MORPH,
            FL_PARAM_FILTER2_CUTOFF, FL_PARAM_FILTER2_RESO, FL_PARAM_FILTER2_DRIVE, FL_PARAM_FILTER_ROUTING
        };
        return k_flt[idx & 7u];
    }
    if (ui->active_page == FL_UI_PAGE_ENV) {
        static const fl_param_id_t k_env[8] = {
            FL_PARAM_ENV_DELAY_MS, FL_PARAM_ENV_ATTACK_MS, FL_PARAM_ENV_DECAY_MS, FL_PARAM_ENV_SUSTAIN,
            FL_PARAM_ENV_RELEASE_MS, FL_PARAM_PORTAMENTO_MS, FL_PARAM_LFO1_RATE_HZ, FL_PARAM_LFO2_RATE_HZ
        };
        return k_env[idx & 7u];
    }
    if (ui->active_page == FL_UI_PAGE_FX) {
        fl_param_id_t base = (ui->fx_slot_sel == 1u) ? FL_PARAM_FX2_TYPE :
                             ((ui->fx_slot_sel == 2u) ? FL_PARAM_FX3_TYPE : FL_PARAM_FX_TYPE);
        switch (idx & 7u) {
        case 0u: return base;
        case 1u: return (fl_param_id_t)((uint32_t)base + 1u);
        case 2u: return (fl_param_id_t)((uint32_t)base + 2u);
        case 3u: return (fl_param_id_t)((uint32_t)base + 3u);
        case 4u: return (fl_param_id_t)((uint32_t)base + 4u);
        case 5u: return FL_PARAM_PRESET_FX_MODE;
        case 6u: return FL_PARAM_MASTER_LIMITER;
        default: return FL_PARAM_MASTER_GAIN;
        }
    }
    return (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + (idx & 7u));
}

static void fl_ui_format_param_val(fl_param_id_t pid, float val, float norm, char *out, size_t cap)
{
    if (pid == FL_PARAM_FILTER_CUTOFF || pid == FL_PARAM_FILTER2_CUTOFF) {
        if (val >= 1000.0f) {
            (void)snprintf(out, cap, "%.1fkHz", (double)(val * 0.001f));
        } else {
            (void)snprintf(out, cap, "%.0fHz", (double)val);
        }
    } else if (pid == FL_PARAM_ENV_DELAY_MS || pid == FL_PARAM_ENV_ATTACK_MS ||
               pid == FL_PARAM_ENV_DECAY_MS || pid == FL_PARAM_ENV_RELEASE_MS ||
               pid == FL_PARAM_PORTAMENTO_MS) {
        (void)snprintf(out, cap, "%.0fms", (double)val);
    } else if (pid == FL_PARAM_LFO1_RATE_HZ || pid == FL_PARAM_LFO2_RATE_HZ) {
        (void)snprintf(out, cap, "%.2fHz", (double)val);
    } else {
        (void)snprintf(out, cap, "%d%%", (int)(norm * 100.0f + 0.5f));
    }
}

static void fl_ui_draw_top_bar(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                               const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_loudness_telemetry_t loud;
    fl_fx_telemetry_t fx;
    uint32_t at = fl_core_get_active_track(core);
    float bpm = (seq != NULL) ? fl_seq_get_bpm(seq) : fl_core_get_param(core, FL_PARAM_BPM);
    char buf[48];
    uint32_t p;

    fl_core_get_loudness_telemetry(core, &loud);
    fl_core_get_fx_telemetry(core, &fx);
    fl_ui_emit_rect(l, 0.0f, 0.0f, (float)FL_UI_WIDTH, 36.0f, 0.0f, c->panel);
    fl_ui_emit_line(l, 0.0f, 36.0f, (float)FL_UI_WIDTH, 36.0f, 1.5f, c->border);

    /* Active Track badge */
    fl_ui_emit_rect(l, 10.0f, 5.0f, 36.0f, 26.0f, 5.0f, c->accent);
    (void)snprintf(buf, sizeof(buf), "T%u", at + 1u);
    fl_ui_emit_text(l, 28.0f, 10.0f, 12.5f, FL_UI_ALIGN_CENTER, c->bg, buf);

    if (ui->show_nav_tabs != 0u) {
        /* Optional 9 Clickable Workstation Tabs (OFF by default on Studio Pro & SBC) */
        for (p = 0u; p < (uint32_t)FL_UI_PAGE_COUNT; ++p) {
            float tx = 54.0f + (float)p * 62.0f;
            int act = ((uint32_t)ui->active_page == p);
            fl_ui_emit_rect(l, tx, 5.0f, 58.0f, 26.0f, 4.0f, act ? c->accent : c->card);
            if (!act) { fl_ui_emit_outline(l, tx, 5.0f, 58.0f, 26.0f, 4.0f, 1.0f, c->border); }
            fl_ui_emit_text(l, tx + 29.0f, 11.0f, 11.0f, FL_UI_ALIGN_CENTER,
                            act ? c->bg : c->text, k_tab_labels[p]);
            fl_ui_add_hit(ui, tx, 2.0f, 58.0f, 32.0f, FL_HIT_TAB, (uint16_t)p, 0u);
        }
    } else {
        /* Rich default hardware telemetry header (zero redundant nav buttons) */
        fl_track_telemetry_t tt;
        fl_tuning_table_t tun;
        int playing = (seq != NULL && fl_seq_is_playing(seq));
        float swg = (seq != NULL) ? fl_seq_get_swing(seq) : 0.0f;
        uint32_t sub = (uint32_t)ui->subpage[ui->active_page];
        uint32_t sub_cnt = fl_ui_subpage_count(ui->active_page);
        float vu_l, vu_r;

        fl_core_get_track_telemetry(core, at, &tt);
        fl_core_get_tuning_table(core, &tun);

        /* Source & Transport Pill */
        fl_ui_emit_rect(l, 52.0f, 6.0f, 92.0f, 24.0f, 4.0f, playing ? c->accent : c->card);
        fl_ui_emit_text(l, 98.0f, 11.0f, 10.0f, FL_UI_ALIGN_CENTER,
                        playing ? c->bg : c->text, playing ? "RUN SEQ" : "STEP SEQ");

        /* Breadcrumb: GROUP · sub/total */
        (void)snprintf(buf, sizeof(buf), "%s · %u/%u", k_tab_labels[ui->active_page], sub + 1u, sub_cnt);
        fl_ui_emit_rect(l, 152.0f, 6.0f, 98.0f, 24.0f, 4.0f, c->card_alt);
        fl_ui_emit_outline(l, 152.0f, 6.0f, 98.0f, 24.0f, 4.0f, 1.0f, c->border);
        fl_ui_emit_text(l, 201.0f, 11.0f, 10.5f, FL_UI_ALIGN_CENTER, c->accent2, buf);

        /* Tuning & Swing readout */
        (void)snprintf(buf, sizeof(buf), "%.7s · SWG %d%%",
                       tun.name[0] ? tun.name : "12-TET", (int)(swg * 100.0f + 0.5f));
        fl_ui_emit_text(l, 262.0f, 11.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text, buf);

        /* Signal-Chain Active Badges */
        {
            int zdf_on = fl_core_get_param(core, FL_PARAM_FILTER_ENABLED) >= 0.5f;
            int lim_on = fl_core_get_param(core, FL_PARAM_MASTER_LIMITER) >= 0.5f;
            fl_ui_emit_rect(l, 424.0f, 7.0f, 38.0f, 22.0f, 4.0f, zdf_on ? c->accent2 : c->grid);
            fl_ui_emit_text(l, 443.0f, 11.5f, 9.0f, FL_UI_ALIGN_CENTER, zdf_on ? c->bg : c->text_dim, "ZDF");
            fl_ui_emit_rect(l, 466.0f, 7.0f, 38.0f, 22.0f, 4.0f, lim_on ? c->warn : c->grid);
            fl_ui_emit_text(l, 485.0f, 11.5f, 9.0f, FL_UI_ALIGN_CENTER, lim_on ? c->bg : c->text_dim, "LIM");
        }

        /* Real Stereo Mini-VU Bar */
        vu_l = fl_ui_clampf(tt.peak_l, 0.0f, 1.0f);
        vu_r = fl_ui_clampf(tt.peak_r, 0.0f, 1.0f);
        fl_ui_emit_rect(l, 514.0f, 9.0f, 78.0f, 7.0f, 2.0f, c->grid);
        fl_ui_emit_rect(l, 514.0f, 9.0f, 78.0f * vu_l, 7.0f, 2.0f, c->accent);
        fl_ui_emit_rect(l, 514.0f, 20.0f, 78.0f, 7.0f, 2.0f, c->grid);
        fl_ui_emit_rect(l, 514.0f, 20.0f, 78.0f * vu_r, 7.0f, 2.0f, c->accent2);
    }

    /* Bold Right Telemetry: BPM, Voices, Slot A/B, LUFS, TP */
    (void)snprintf(buf, sizeof(buf), "%.0fBPM %u/32v [%s]", (double)bpm,
                   fl_core_active_voices(core),
                   fl_core_compare_is_b(core, at) ? "B" : "A");
    fl_ui_emit_text(l, 760.0f, 11.0f, 10.5f, FL_UI_ALIGN_RIGHT, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "%.1f LUFS  TP %.1f",
                   (double)loud.momentary_lufs, (double)loud.true_peak_db);
    fl_ui_emit_text(l, 948.0f, 11.0f, 10.5f, FL_UI_ALIGN_RIGHT,
                    fx.limiter_gr_db < -0.5f ? c->danger : c->accent2, buf);
}

static void fl_ui_draw_param_strip(fl_ui_t *ui, const fl_core_t *core,
                                   const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    uint32_t eid = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f,
                                           (float)(fl_core_engine_count(core) > 0u ? fl_core_engine_count(core) - 1u : 56u));
    float mods[FL_MOD_DST_COUNT];
    uint32_t i;

    /* Open OLED telemetry panel matching V1 industrial layout */
    fl_ui_emit_rect(l, 12.0f, 40.0f, 650.0f, 90.0f, 6.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 40.0f, 650.0f, 90.0f, 6.0f, 1.0f, c->border);
    fl_ui_emit_line(l, 18.0f, 85.0f, 656.0f, 85.0f, 1.0f, c->grid);

    fl_core_get_mod_telemetry(core, at, mods);
    for (i = 0u; i < 8u; ++i) {
        fl_param_id_t pid = fl_ui_knob_param(ui, i);
        const fl_param_desc_t *d = fl_param_get_desc(pid);
        float val = fl_core_get_param(core, pid);
        float norm = fl_param_to_normalized(pid, val);
        float mod_off = 0.0f;
        uint32_t col = (i < 4u) ? c->accent : c->accent2;
        float x = 20.0f + (float)(i & 3u) * 160.0f;
        float y = (i < 4u) ? 43.0f : 87.0f;
        const char *lbl = (d != NULL) ? d->name : "CTRL";
        char vbuf[24];

        if (ui->active_page != FL_UI_PAGE_FLT && ui->active_page != FL_UI_PAGE_ENV &&
            ui->active_page != FL_UI_PAGE_FX) {
            lbl = fl_engine_macro_name(eid, i);
            if (i < 4u) { mod_off = mods[FL_MOD_DST_MACRO_0 + i] * 0.5f; }
        } else if (ui->active_page == FL_UI_PAGE_FLT && i == 0u) {
            mod_off = mods[FL_MOD_DST_FILTER_CUTOFF];
        } else if (ui->active_page == FL_UI_PAGE_FLT && i == 1u) {
            mod_off = mods[FL_MOD_DST_FILTER_RESO];
        }

        /* Small rotary glyph + bold uppercase label + large bold readout */
        fl_ui_emit_circle(l, x + 7.0f, y + 7.0f, 5.0f, c->grid);
        fl_ui_emit_arc(l, x + 7.0f, y + 7.0f, 5.0f, 135.0f, 270.0f * norm, 1.8f, col);
        fl_ui_emit_text(l, x + 16.0f, y + 1.0f, 9.5f, FL_UI_ALIGN_LEFT, c->text_dim, lbl);
        fl_ui_format_param_val(pid, val, norm, vbuf, sizeof(vbuf));
        fl_ui_emit_text(l, x + 4.0f, y + 13.0f, 14.5f, FL_UI_ALIGN_LEFT, c->text, vbuf);
        if (fabsf(mod_off) > 0.01f) {
            fl_ui_emit_circle(l, x + 146.0f, y + 8.0f, 3.5f, c->accent2);
        }
        /* Crisp bottom progress indicator */
        fl_ui_emit_rect(l, x + 4.0f, y + 34.0f, 144.0f, 3.0f, 1.5f, c->grid);
        fl_ui_emit_rect(l, x + 4.0f, y + 34.0f, 144.0f * norm, 3.0f, 1.5f, col);
        fl_ui_add_hit(ui, x, y, 156.0f, 40.0f, FL_HIT_KNOB_CARD, (uint16_t)i, 0u);
    }

    /* Right 4-column summary readout tiles (LVL / REL / FX / PAGE) matching V1 */
    {
        float lvl = fl_core_get_param(core, FL_PARAM_MASTER_GAIN);
        float rel = fl_core_get_param(core, FL_PARAM_ENV_RELEASE_MS);
        float fxm = fl_core_get_param(core, FL_PARAM_FX_MIX);
        const char *sum_lbl[4] = { "LVL", "REL", "FX MIX", "MODE" };
        char sum_val[4][16];
        uint32_t k;
        (void)snprintf(sum_val[0], sizeof(sum_val[0]), "%d%%", (int)(lvl * 100.0f + 0.5f));
        (void)snprintf(sum_val[1], sizeof(sum_val[1]), "%.0f", (double)rel);
        (void)snprintf(sum_val[2], sizeof(sum_val[2]), "%d%%", (int)(fxm * 100.0f + 0.5f));
        (void)snprintf(sum_val[3], sizeof(sum_val[3]), "%s", k_tab_labels[ui->active_page]);

        fl_ui_emit_rect(l, 672.0f, 40.0f, 276.0f, 90.0f, 6.0f, c->card);
        fl_ui_emit_outline(l, 672.0f, 40.0f, 276.0f, 90.0f, 6.0f, 1.0f, c->border);
        for (k = 0u; k < 4u; ++k) {
            float sx = 680.0f + (float)k * 66.0f;
            if (k == 3u) {
                fl_ui_emit_rect(l, sx - 2.0f, 45.0f, 66.0f, 56.0f, 5.0f, c->card_alt);
                fl_ui_emit_outline(l, sx - 2.0f, 45.0f, 66.0f, 56.0f, 5.0f, 1.0f, c->accent2);
            } else {
                fl_ui_emit_line(l, sx + 62.0f, 48.0f, sx + 62.0f, 99.0f, 1.0f, c->grid);
            }
            fl_ui_emit_text(l, sx + 30.0f, 49.0f, 9.0f, FL_UI_ALIGN_CENTER,
                            (k == 3u) ? c->accent2 : c->text_dim, sum_lbl[k]);
            fl_ui_emit_text(l, sx + 30.0f, 70.0f, (k == 3u) ? 12.5f : 15.0f,
                            FL_UI_ALIGN_CENTER, (k == 3u) ? c->accent : c->text, sum_val[k]);
        }
    }
}

static void fl_ui_draw_footer_bar(fl_ui_t *ui, const fl_core_t *core,
                                  const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    float emax = (float)(fl_core_engine_count(core) > 0u ? fl_core_engine_count(core) - 1u : 56u);
    uint32_t eid = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f, emax);
    const char *ename = fl_core_engine_name(core, eid);
    const uint32_t active_pid = fl_core_get_track_preset_id(core, at);
    const fl_preset_t *pr = fl_preset_get(active_pid);
    const char *pname = (pr && pr->name) ? pr->name : "INIT";
    char buf[88];
    uint32_t p;

    ui->active_preset_id = active_pid;

    fl_ui_emit_rect(l, 0.0f, 554.0f, (float)FL_UI_WIDTH, 46.0f, 0.0f, c->panel);
    fl_ui_emit_line(l, 0.0f, 554.0f, (float)FL_UI_WIDTH, 554.0f, 1.5f, c->border);

    /* 9-segment pagination bar */
    for (p = 0u; p < (uint32_t)FL_UI_PAGE_COUNT; ++p) {
        int act = ((uint32_t)ui->active_page == p);
        float px = 14.0f + (float)p * 104.0f;
        fl_ui_emit_rect(l, px, 560.0f, 96.0f, 5.5f, 2.5f, act ? c->accent : c->grid);
    }

    fl_ui_emit_rect(l, 14.0f, 571.0f, 34.0f, 22.0f, 4.0f, c->accent);
    (void)snprintf(buf, sizeof(buf), "T%u", at + 1u);
    fl_ui_emit_text(l, 31.0f, 575.0f, 11.5f, FL_UI_ALIGN_CENTER, c->bg, buf);

    (void)snprintf(buf, sizeof(buf), "%s  ·  %s", ename ? ename : "ENGINE", pname);
    fl_ui_emit_text(l, 58.0f, 573.0f, 14.0f, FL_UI_ALIGN_LEFT, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "PG %u/%u  ·  %s",
                   (uint32_t)ui->active_page + 1u, (uint32_t)FL_UI_PAGE_COUNT,
                   k_tab_labels[ui->active_page]);
    fl_ui_emit_text(l, 944.0f, 574.0f, 12.5f, FL_UI_ALIGN_RIGHT, c->accent, buf);
}

void fl_ui_build_frame(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       fl_ui_cmd_list_t *out_list)
{
    const fl_ui_colors_t *c;
    if (ui == NULL || core == NULL || out_list == NULL) { return; }
    out_list->cmd_count = 0u;
    out_list->pt_count = 0u;
    out_list->str_used = 0u;
    ui->hit_count = 0u;

    c = fl_ui_get_colors(ui->palette);
    fl_ui_emit_rect(out_list, 0.0f, 0.0f, (float)FL_UI_WIDTH, (float)FL_UI_HEIGHT, 0.0f, c->bg);
    fl_ui_draw_top_bar(ui, core, seq, c, out_list);
    fl_ui_draw_param_strip(ui, core, c, out_list);
    fl_ui_draw_subpage_pills(ui, c, out_list);

    if (!fl_ui_render_ext_subpage(ui, core, seq, c, out_list)) {
        switch (ui->active_page) {
        case FL_UI_PAGE_HOME:    fl_ui_render_home(ui, core, seq, c, out_list); break;
        case FL_UI_PAGE_EDIT:    fl_ui_render_edit(ui, core, seq, c, out_list); break;
        case FL_UI_PAGE_FLT:     fl_ui_render_flt(ui, core, seq, c, out_list); break;
        case FL_UI_PAGE_ENV:     fl_ui_render_env(ui, core, seq, c, out_list); break;
        case FL_UI_PAGE_MOD:     fl_ui_render_mod(ui, core, seq, c, out_list); break;
        case FL_UI_PAGE_FX:      fl_ui_render_fx(ui, core, seq, c, out_list); break;
        case FL_UI_PAGE_SEQ:     fl_ui_render_seq(ui, core, seq, c, out_list); break;
        case FL_UI_PAGE_PRESETS: fl_ui_render_presets(ui, core, seq, c, out_list); break;
        case FL_UI_PAGE_SYS:     fl_ui_render_sys(ui, core, seq, c, out_list); break;
        default:                 fl_ui_render_home(ui, core, seq, c, out_list); break;
        }
    }

    fl_ui_draw_footer_bar(ui, core, c, out_list);
}

int fl_ui_touch(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                fl_ui_touch_kind_t kind, float x, float y)
{
    uint32_t i;
    if (ui == NULL || core == NULL) { return 0; }
    if (kind == FL_UI_TOUCH_UP) {
        ui->active_drag_kind = FL_HIT_NONE;
        return 0;
    }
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
            fl_param_id_t pid = fl_ui_knob_param(ui, ui->active_drag_arg0);
            float delta = (ui->drag_start_y - y) / 140.0f;
            float n = fl_ui_clampf(ui->drag_start_val + delta, 0.0f, 1.0f);
            fl_core_set_param(core, pid, fl_param_from_normalized(pid, n));
            return 1;
        }
        return 0;
    }
    /* Strict Core-First touch discipline: discrete buttons fire ONLY on TOUCH_DOWN. */
    if (kind != FL_UI_TOUCH_DOWN) {
        return 0;
    }

    for (i = 0u; i < ui->hit_count; ++i) {
        const fl_ui_hit_t *h = &ui->hits[i];
        if (x < h->x || x > h->x + h->w || y < h->y || y > h->y + h->h) { continue; }
        switch ((fl_ui_hit_kind_t)h->kind) {
        case FL_HIT_TAB:
            fl_ui_set_page(ui, (fl_ui_page_t)h->arg0);
            return 1;
        case FL_HIT_TRACK:
            fl_core_set_track_enabled(core, h->arg0, 1);
            fl_core_set_active_track(core, h->arg0);
            return 1;
        case FL_HIT_VIS_CYCLE:
            ui->vis_mode = (fl_ui_vis_mode_t)(((uint32_t)ui->vis_mode + 1u) % FL_UI_VIS_COUNT);
            ui->active_drag_kind = FL_HIT_VIS_CYCLE; /* Swallow subsequent MOVE until UP */
            return 1;
        case FL_HIT_BODE_XY: {
            float nx = fl_ui_clampf((x - h->x) / h->w, 0.0f, 1.0f);
            float ny = fl_ui_clampf(1.0f - (y - h->y) / h->h, 0.0f, 1.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 1.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, 20.0f * powf(1000.0f, nx));
            fl_core_set_param(core, FL_PARAM_FILTER_RESO, ny);
            ui->active_drag_kind = FL_HIT_BODE_XY;
            return 1;
        }
        case FL_HIT_FLT_TOGGLE: {
            fl_param_id_t pid = (h->arg0 == 0u) ? FL_PARAM_FILTER_ENABLED : FL_PARAM_FILTER2_ENABLED;
            fl_core_set_param(core, pid, fl_core_get_param(core, pid) >= 0.5f ? 0.0f : 1.0f);
            return 1;
        }
        case FL_HIT_FLT_ROUTE:
            fl_core_set_param(core, FL_PARAM_FILTER_ROUTING, (float)h->arg0);
            return 1;
        case FL_HIT_MOD_PAGE:
            ui->smat_page = (uint8_t)(h->arg0 % 5u);
            return 1;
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
        case FL_HIT_FX_SLOT:
            ui->fx_slot_sel = (uint8_t)(h->arg0 % 3u);
            return 1;
        case FL_HIT_FX_MODE:
            fl_core_set_param(core, FL_PARAM_PRESET_FX_MODE, (float)(h->arg0 % 3u));
            return 1;
        case FL_HIT_LIM_TOGGLE:
            fl_core_set_param(core, FL_PARAM_MASTER_LIMITER,
                              fl_core_get_param(core, FL_PARAM_MASTER_LIMITER) >= 0.5f ? 0.0f : 1.0f);
            return 1;
        case FL_HIT_SEQ_STEP:
            if (seq != NULL) {
                fl_seq_step_t st;
                uint32_t sidx = (uint32_t)ui->seq_page * 16u + h->arg0;
                if (fl_seq_get_step(seq, 0u, sidx, &st)) {
                    st.active = st.active ? 0u : 1u;
                    if (st.note == 0u) { st.note = 60u; st.velocity = 110u; st.gate_pct = 70u; st.probability = 1.0f; }
                    (void)fl_seq_set_step(seq, 0u, sidx, &st);
                }
            }
            return 1;
        case FL_HIT_SEQ_PLAY:
            if (seq != NULL) { fl_seq_set_playing(seq, fl_seq_is_playing(seq) ? 0 : 1, core); }
            return 1;
        case FL_HIT_GEN_ALGO:
            ui->gen_algo = (uint8_t)(h->arg0 % (uint32_t)FL_GEN_ALGO_COUNT);
            return 1;
        case FL_HIT_GEN_RUN:
            if (seq != NULL) {
                fl_gen_config_t gcfg;
                fl_gen_config_default(&gcfg, (fl_gen_algo_t)ui->gen_algo);
                (void)fl_gen_generate_track(seq, fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS, &gcfg);
            }
            return 1;
        case FL_HIT_PRST_FAMILY:
            ui->prst_family = (uint8_t)(h->arg0 % 9u);
            ui->prst_scroll = 0u;
            return 1;
        case FL_HIT_PRST_ITEM:
            ui->active_preset_id = h->arg0;
            (void)fl_preset_apply(core, h->arg0);
            return 1;
        case FL_HIT_MUTATE:
            fl_core_mutate(core, fl_core_get_active_track(core), NULL);
            return 1;
        case FL_HIT_COMPARE_AB:
            (void)fl_core_compare_toggle_ab(core, fl_core_get_active_track(core));
            return 1;
        case FL_HIT_SYS_PAL:
            fl_ui_set_palette(ui, (fl_ui_palette_t)h->arg0);
            return 1;
        case FL_HIT_SYS_TUNING:
            ui->tuning_preset = (uint8_t)(h->arg0 % 7u);
            (void)fl_core_set_tuning_preset(core, (fl_tuning_preset_t)ui->tuning_preset, 69u, 440.0f);
            return 1;
        case FL_HIT_SYS_FOLLOW:
            ui->route_follow = ui->route_follow ? 0u : 1u;
            fl_core_set_route_follow(core, ui->route_follow);
            return 1;
        case FL_HIT_SYS_NAVTABS:
            ui->show_nav_tabs = ui->show_nav_tabs ? 0u : 1u;
            return 1;
        case FL_HIT_SUBPAGE:
            fl_ui_set_subpage(ui, h->arg0);
            return 1;
        case FL_HIT_SEQ_SUBVIEW:
            ui->seq_subview = (uint8_t)(h->arg0 % 3u);
            return 1;
        case FL_HIT_ARP_CTL:
        case FL_HIT_ARP_MODE:
        case FL_HIT_ARP_CHORD:
            return fl_ui_arp_handle_hit(core, h);
        case FL_HIT_LG_SCENE:
        case FL_HIT_LG_CTL:
            return fl_ui_livegen_handle_hit(ui, core, seq, h);
        case FL_HIT_SEND_STEP: {
            float lvl = fl_ui_clampf((x - h->x) / h->w, 0.0f, 1.0f);
            fl_core_set_track_send(core, fl_core_get_active_track(core), h->arg0, lvl);
            return 1;
        }
        case FL_HIT_ARR_FORM:
            ui->arr_form_idx = (uint8_t)(h->arg0 % 7u);
            if (ui->arr != NULL) {
                float bpm = (seq != NULL) ? fl_seq_get_bpm(seq) : fl_core_get_param(core, FL_PARAM_BPM);
                (void)fl_macro_arranger_load_form_preset(
                    ui->arr, (fl_arr_form_preset_t)ui->arr_form_idx, bpm, 0u, FL_GEN_SCALE_MINOR_NATURAL, 0x464C5632u);
                (void)fl_macro_arranger_compose(ui->arr);
            }
            return 1;
        case FL_HIT_ARR_PLAY:
            if (ui->arr != NULL) {
                fl_macro_arranger_set_playing(ui->arr, fl_macro_arranger_is_playing(ui->arr) ? 0 : 1, core);
            }
            return 1;
        case FL_HIT_ARR_TO1024:
            if (ui->arr != NULL && seq != NULL) {
                (void)fl_macro_arranger_render_to_seq(ui->arr, seq);
            }
            return 1;
        case FL_HIT_ARR_SEC:
            if (ui->arr != NULL) {
                (void)fl_macro_arranger_jump_section(ui->arr, h->arg0, core);
            }
            return 1;
        case FL_HIT_KNOB_CARD: {
            fl_param_id_t pid = fl_ui_knob_param(ui, h->arg0);
            ui->active_drag_kind = FL_HIT_KNOB_CARD;
            ui->active_drag_arg0 = h->arg0;
            ui->drag_start_y = y;
            ui->drag_start_val = fl_param_to_normalized(pid, fl_core_get_param(core, pid));
            return 1;
        }
        default: break;
        }
    }
    return 0;
}

void fl_ui_encoder(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                   uint32_t enc_idx, int32_t detents, int fine_mode)
{
    float fine = fine_mode ? 0.2f : 1.0f;
    if (ui == NULL || core == NULL || detents == 0) { return; }
    if (enc_idx < 8u && ui->active_page == FL_UI_PAGE_SEQ) {
        if (ui->subpage[FL_UI_PAGE_SEQ] == 1u) {
            if (fl_ui_arp_handle_encoder(core, enc_idx, detents, fine_mode)) { return; }
        } else if (ui->subpage[FL_UI_PAGE_SEQ] == 0u && ui->seq_subview == 2u) {
            if (fl_ui_livegen_handle_encoder(ui, core, seq, enc_idx, detents, fine_mode)) { return; }
        }
    }
    if (enc_idx < 8u) {
        fl_param_id_t pid = fl_ui_knob_param(ui, enc_idx);
        float n = fl_param_to_normalized(pid, fl_core_get_param(core, pid));
        n = fl_ui_clampf(n + (float)detents * 0.04f * fine, 0.0f, 1.0f);
        fl_core_set_param(core, pid, fl_param_from_normalized(pid, n));
    } else if (enc_idx < 12u) {
        uint32_t q = enc_idx - 8u;
        if (q == 0u) {
            fl_core_set_param(core, FL_PARAM_MASTER_GAIN,
                fl_ui_clampf(fl_core_get_param(core, FL_PARAM_MASTER_GAIN) + (float)detents * 0.04f * fine, 0.0f, 1.0f));
        } else if (q == 1u) {
            float bpm = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_BPM) + (float)detents * (fine_mode ? 0.5f : 2.0f), 40.0f, 240.0f);
            fl_core_set_param(core, FL_PARAM_BPM, bpm);
            if (seq != NULL) { fl_seq_set_bpm(seq, bpm); }
        } else if (q == 2u) {
            float cut = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF) * powf(2.0f, (float)detents * 0.25f * fine), 20.0f, 20000.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 1.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, cut);
        } else {
            fl_core_set_param(core, FL_PARAM_FILTER_RESO,
                fl_ui_clampf(fl_core_get_param(core, FL_PARAM_FILTER_RESO) + (float)detents * 0.05f * fine, 0.0f, 1.0f));
        }
    }
}
