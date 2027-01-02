/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 7 animated mode-aware ARP visualizers driven by real-time fl_arp_vis_telemetry_t
 * (zero globals, zero RT locks, safe at 30-60 fps). */

#include "fl_ui_internal.h"

#include <math.h>
#include <stdio.h>

static void draw_euclid_anim(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                             const fl_arp_config_t *cfg, const fl_arp_vis_telemetry_t *tel,
                             float cx, float cy, float rad)
{
    uint32_t n = (cfg->euclid_n > 0u && cfg->euclid_n <= 32u) ? cfg->euclid_n : 16u;
    uint32_t k = (cfg->euclid_k <= n) ? cfg->euclid_k : n;
    uint32_t head = tel->euclid_step % n;
    uint32_t i;
    char buf[32];

    fl_ui_emit_outline(l, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, rad, 1.5f, c->grid);
    /* Rotating comet arm */
    {
        float hang = -1.5707963f + 6.2831853f * ((float)head / (float)n);
        fl_ui_emit_line(l, cx, cy, cx + cosf(hang) * rad, cy + sinf(hang) * rad, 2.2f, c->warn);
    }
    for (i = 0u; i < n; ++i) {
        float ang = -1.5707963f + 6.2831853f * ((float)i / (float)n);
        float px = cx + cosf(ang) * rad;
        float py = cy + sinf(ang) * rad;
        int hit = (((i + 1u) * k) / n) > ((i * k) / n);
        int cur = (i == head);
        float nr = cur ? 10.0f : (hit ? 7.2f : 3.5f);
        uint32_t col = cur ? c->warn : (hit ? c->accent : c->grid);
        fl_ui_emit_circle(l, px, py, nr, col);
    }
    (void)snprintf(buf, sizeof(buf), "E(%u,%u)", k, n);
    fl_ui_emit_text(l, cx, cy - 10.0f, 18.0f, FL_UI_ALIGN_CENTER, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "STEP %u/%u", head + 1u, n);
    fl_ui_emit_text(l, cx, cy + 16.0f, 9.0f, FL_UI_ALIGN_CENTER, c->accent2, buf);
}

static void draw_staircase_anim(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                const fl_arp_config_t *cfg, const fl_arp_vis_telemetry_t *tel,
                                float cx, float cy, float rad)
{
    uint32_t bars = 8u, i;
    uint32_t head = tel->step_counter % bars;
    int down = (cfg->mode == FL_ARP_MODE_DOWN || cfg->mode == FL_ARP_MODE_DOWN_UP || cfg->mode == FL_ARP_MODE_DOWN_UP_INC);
    int ud = (cfg->mode == FL_ARP_MODE_UP_DOWN || cfg->mode == FL_ARP_MODE_DOWN_UP || cfg->mode == FL_ARP_MODE_BOUNCE);
    float x0 = cx - rad * 0.9f, w = rad * 1.8f, y_bot = cy + rad * 0.72f, max_h = rad * 1.35f;
    float bw = w / (float)bars;

    for (i = 0u; i < bars; ++i) {
        float t = ud ? (1.0f - fabsf(((float)i / (float)(bars - 1u)) * 2.0f - 1.0f))
                     : ((float)i / (float)(bars - 1u));
        if (down) { t = 1.0f - t; }
        float by = y_bot - (0.15f + 0.85f * t) * max_h;
        int cur = (i == head);
        fl_ui_emit_rect(l, x0 + (float)i * bw + 2.0f, by, bw - 4.0f,
                        cur ? 18.0f : 11.0f, 3.0f, cur ? c->warn : c->accent);
        if (i + 1u < bars) {
            float nt = ud ? (1.0f - fabsf(((float)(i + 1u) / (float)(bars - 1u)) * 2.0f - 1.0f))
                          : ((float)(i + 1u) / (float)(bars - 1u));
            if (down) { nt = 1.0f - nt; }
            float ny = y_bot - (0.15f + 0.85f * nt) * max_h;
            fl_ui_emit_line(l, x0 + (float)i * bw + bw * 0.5f, by + 5.0f,
                            x0 + (float)(i + 1u) * bw + bw * 0.5f, ny + 5.0f, 1.4f, c->grid);
        }
    }
    fl_ui_emit_text(l, cx, cy - rad * 0.86f, 9.5f, FL_UI_ALIGN_CENTER, c->accent2,
                    fl_arp_mode_name(cfg->mode));
}

static void draw_converge_anim(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                               const fl_arp_config_t *cfg, const fl_arp_vis_telemetry_t *tel,
                               float cx, float cy, float rad)
{
    uint32_t pair = (tel->step_counter % 4u);
    float span = rad * 0.86f;
    float p = (float)pair / 3.0f;
    int diverge = (cfg->mode == FL_ARP_MODE_DIVERGE);
    float offset = diverge ? (0.15f + 0.85f * p) * span : (1.0f - 0.80f * p) * span;
    uint32_t i;

    for (i = 0u; i < 8u; ++i) {
        float lx = cx - span + ((float)i / 7.0f) * (2.0f * span);
        fl_ui_emit_circle(l, lx, cy, 4.0f, c->grid);
    }
    fl_ui_emit_line(l, cx - offset, cy - 28.0f, cx - offset, cy + 28.0f, 2.5f, c->accent);
    fl_ui_emit_line(l, cx + offset, cy - 28.0f, cx + offset, cy + 28.0f, 2.5f, c->accent2);
    fl_ui_emit_circle(l, cx - offset, cy, 8.5f, c->warn);
    fl_ui_emit_circle(l, cx + offset, cy, 8.5f, c->warn);
    fl_ui_emit_text(l, cx, cy - rad * 0.72f, 9.5f, FL_UI_ALIGN_CENTER, c->accent2,
                    fl_arp_mode_name(cfg->mode));
}

static void draw_random_walk_anim(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                  const fl_arp_config_t *cfg, const fl_arp_vis_telemetry_t *tel,
                                  float cx, float cy, float rad)
{
    float px[24], py[24];
    uint32_t i;
    if (ui != NULL && tel->triggers_fired != ui->arp_last_trig) {
        ui->arp_last_trig = tel->triggers_fired;
        ui->arp_walk[ui->arp_walk_head % 32u] = tel->last_note ? tel->last_note : 60u;
        ui->arp_walk_head = (uint8_t)((ui->arp_walk_head + 1u) % 32u);
    }
    fl_ui_emit_rect(l, cx - rad * 0.92f, cy - rad * 0.65f, rad * 1.84f, rad * 1.3f, 6.0f, c->bg);
    for (i = 0u; i < 24u; ++i) {
        uint32_t idx = (ui != NULL) ? (((uint32_t)ui->arp_walk_head + 8u + i) % 32u) : 0u;
        float nv = (ui != NULL && ui->arp_walk[idx] > 0u)
            ? fl_ui_clampf(((float)ui->arp_walk[idx] - 36.0f) / 48.0f, 0.0f, 1.0f)
            : 0.5f;
        px[i] = cx - rad * 0.84f + ((float)i / 23.0f) * (rad * 1.68f);
        py[i] = cy + rad * 0.52f - nv * (rad * 1.04f);
    }
    fl_ui_emit_poly(l, px, py, 24u, 2.2f, c->accent2);
    fl_ui_emit_circle(l, px[23], py[23], 6.0f, c->warn);
    fl_ui_emit_text(l, cx, cy - rad * 0.80f, 9.5f, FL_UI_ALIGN_CENTER, c->accent,
                    fl_arp_mode_name(cfg->mode));
}

static void draw_polyrhythm_rings(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                  const fl_arp_config_t *cfg, const fl_arp_vis_telemetry_t *tel,
                                  float cx, float cy, float rad)
{
    uint32_t n_out = (cfg->mode == FL_ARP_MODE_POLY_5_4) ? 5u : 3u;
    uint32_t n_in  = (cfg->mode == FL_ARP_MODE_POLY_5_4) ? 4u : 2u;
    uint32_t h_out = tel->step_counter % n_out;
    uint32_t h_in  = tel->step_counter % n_in;
    float r_in = rad * 0.60f;
    uint32_t i;

    fl_ui_emit_outline(l, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, rad, 1.4f, c->grid);
    fl_ui_emit_outline(l, cx - r_in, cy - r_in, r_in * 2.0f, r_in * 2.0f, r_in, 1.4f, c->grid);
    for (i = 0u; i < n_out; ++i) {
        float a = -1.5707963f + 6.2831853f * ((float)i / (float)n_out);
        fl_ui_emit_circle(l, cx + cosf(a) * rad, cy + sinf(a) * rad,
                          (i == h_out) ? 10.0f : 6.0f, (i == h_out) ? c->warn : c->accent);
    }
    for (i = 0u; i < n_in; ++i) {
        float a = -1.5707963f + 6.2831853f * ((float)i / (float)n_in);
        fl_ui_emit_circle(l, cx + cosf(a) * r_in, cy + sinf(a) * r_in,
                          (i == h_in) ? 9.5f : 5.5f, (i == h_in) ? c->warn : c->accent2);
    }
    fl_ui_emit_text(l, cx, cy - 6.0f, 15.0f, FL_UI_ALIGN_CENTER, c->text,
                    (cfg->mode == FL_ARP_MODE_POLY_5_4) ? "5 : 4" : "3 : 2");
}

static void draw_strum_harp_anim(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                 const fl_arp_config_t *cfg, const fl_arp_vis_telemetry_t *tel,
                                 float cx, float cy, float rad)
{
    uint32_t strings = 6u, i;
    uint32_t active = tel->step_counter % strings;
    if (cfg->mode == FL_ARP_MODE_STRUM_DOWN) { active = (strings - 1u) - active; }
    for (i = 0u; i < strings; ++i) {
        float sy = cy - rad * 0.65f + ((float)i / (float)(strings - 1u)) * (rad * 1.3f);
        int hit = (i == active);
        fl_ui_emit_line(l, cx - rad * 0.85f, sy, cx + rad * 0.85f, sy, hit ? 3.2f : 1.3f,
                        hit ? c->warn : c->grid);
        if (hit) {
            fl_ui_emit_circle(l, cx - rad * 0.4f + ((float)i / (float)strings) * (rad * 0.9f), sy, 8.0f, c->accent);
        }
    }
    fl_ui_emit_text(l, cx, cy - rad * 0.86f, 9.5f, FL_UI_ALIGN_CENTER, c->accent2,
                    fl_arp_mode_name(cfg->mode));
}

static void draw_acid_lane_anim(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                const fl_arp_config_t *cfg, const fl_arp_vis_telemetry_t *tel,
                                float cx, float cy, float rad)
{
    uint32_t steps = 8u, i;
    uint32_t head = tel->step_counter % steps;
    float x0 = cx - rad * 0.94f, w = rad * 1.88f, bw = w / (float)steps;
    for (i = 0u; i < steps; ++i) {
        int cur = (i == head);
        int oct = (i % 3u == 0u);
        float sh = oct ? rad * 0.90f : rad * 0.48f;
        fl_ui_emit_rect(l, x0 + (float)i * bw + 2.0f, cy + rad * 0.50f - sh,
                        bw - 4.0f, sh, 3.0f, cur ? c->warn : (oct ? c->accent : c->accent2));
    }
    fl_ui_emit_text(l, cx, cy - rad * 0.72f, 9.5f, FL_UI_ALIGN_CENTER, c->accent,
                    fl_arp_mode_name(cfg->mode));
}

void fl_ui_arp_draw_vis(fl_ui_t *ui, const fl_core_t *core, uint32_t track,
                        const fl_arp_config_t *cfg, const fl_ui_colors_t *c,
                        fl_ui_cmd_list_t *l, float cx, float cy, float rad)
{
    fl_arp_vis_telemetry_t tel;
    char buf[48];
    fl_core_get_arp_telemetry(core, track, &tel);

    switch (cfg->mode) {
    case FL_ARP_MODE_EUCLID:
    case FL_ARP_MODE_EUCLID_CHD:
        draw_euclid_anim(l, c, cfg, &tel, cx, cy, rad);
        break;
    case FL_ARP_MODE_CONVERGE:
    case FL_ARP_MODE_DIVERGE:
    case FL_ARP_MODE_CONV_DIV:
    case FL_ARP_MODE_THUMB_UP:
    case FL_ARP_MODE_THUMB_DOWN:
    case FL_ARP_MODE_PINKY_UP:
    case FL_ARP_MODE_PINKY_DOWN:
        draw_converge_anim(l, c, cfg, &tel, cx, cy, rad);
        break;
    case FL_ARP_MODE_RANDOM:
    case FL_ARP_MODE_BROWNIAN:
        draw_random_walk_anim(ui, l, c, cfg, &tel, cx, cy, rad);
        break;
    case FL_ARP_MODE_POLY_3_2:
    case FL_ARP_MODE_POLY_5_4:
        draw_polyrhythm_rings(l, c, cfg, &tel, cx, cy, rad);
        break;
    case FL_ARP_MODE_STRUM_UP:
    case FL_ARP_MODE_STRUM_DOWN:
    case FL_ARP_MODE_CHORD:
    case FL_ARP_MODE_HARP_GLISS:
    case FL_ARP_MODE_BROKEN_3:
        draw_strum_harp_anim(l, c, cfg, &tel, cx, cy, rad);
        break;
    case FL_ARP_MODE_BASSLINE:
    case FL_ARP_MODE_ACID_303:
    case FL_ARP_MODE_TRANCE_16:
    case FL_ARP_MODE_OCT_JUMP:
    case FL_ARP_MODE_AS_PLAYED:
        draw_acid_lane_anim(l, c, cfg, &tel, cx, cy, rad);
        break;
    default:
        draw_staircase_anim(l, c, cfg, &tel, cx, cy, rad);
        break;
    }
    (void)snprintf(buf, sizeof(buf), "T%u · HELD %u · #%u",
                   track + 1u, (unsigned)tel.held_count, (unsigned)tel.triggers_fired);
    fl_ui_emit_text(l, cx, cy + rad + 10.0f, 8.6f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
}
