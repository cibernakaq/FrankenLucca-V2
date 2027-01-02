/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.3.0 Group 3 (ENV: 4p) & Group 4 (LFO: 5p) — real MSEG-16, Slope, Motion 16 & SMAT 40. */

#include "fl_ui_internal.h"

#include <math.h>
#include <stdio.h>

#ifndef FL_UI_PI
#define FL_UI_PI 3.14159265358979323846f
#endif

static const char *const k_src_nm[FL_MOD_SRC_COUNT] = {
    "OFF", "ENV_A", "ENV_M", "MSEG", "LFO1", "LFO2", "VEL",
    "PRESS", "SLIDE", "PITCH", "KEY", "MW", "FLAV", "RND",
    "SLOPE", "NPU_X", "NPU_Y", "LFO3", "ENV3", "MOT1", "MOT2",
    "VEL_I", "MAC1", "MAC2", "MAC3", "MAC4", "MAC5", "MAC6",
    "MAC7", "MAC8", "BPM_P", "CHAOS", "VID", "MOT3", "MOT4",
    "TIDE1", "TIDE2", "TIDE3", "SWARM"
};
static const char *const k_dst_nm[FL_MOD_DST_COUNT] = {
    "OFF", "PITCH", "DETUN", "PW", "AMP", "PAN", "LFO1R",
    "CUTOF", "RESO", "M1", "M2", "M3", "M4", "MORPH", "FXMIX",
    "M5", "M6", "M7", "M8", "SEND1", "SEND2"
};

static void render_env_mod3(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float fm = fl_param_to_normalized(FL_PARAM_FILTER_MORPH, fl_core_get_param(core, FL_PARAM_FILTER_MORPH));
    float drv = fl_param_to_normalized(FL_PARAM_FILTER_DRIVE, fl_core_get_param(core, FL_PARAM_FILTER_DRIVE));
    float flv = fl_param_to_normalized(FL_PARAM_VOICE_FLAVOUR, fl_core_get_param(core, FL_PARAM_VOICE_FLAVOUR));
    float prt = fl_param_to_normalized(FL_PARAM_PORTAMENTO_MS, fl_core_get_param(core, FL_PARAM_PORTAMENTO_MS));
    static const char *const k_nm[4] = { "FILTER MORPH", "FILTER DRIVE", "VOICE FLAVOUR", "GLIDE / PORTA" };
    float vals[4];
    uint32_t i;
    char buf[32];
    vals[0] = fm; vals[1] = drv; vals[2] = flv; vals[3] = prt;
    fl_ui_draw_card(c, l, "MOD ENV & ENV 3 DESTINATIONS", "ASSIGN VIA SMAT 40 (LFO GRP)");
    for (i = 0u; i < 4u; ++i) {
        float y = 232.0f + (float)i * 68.0f;
        fl_ui_emit_text(l, 36.0f, y + 8.0f, 12.0f, FL_UI_ALIGN_LEFT, c->text, k_nm[i]);
        fl_ui_emit_rect(l, 240.0f, y + 6.0f, 590.0f, 24.0f, 5.0f, c->bg);
        fl_ui_emit_rect(l, 240.0f, y + 6.0f, 590.0f * fl_ui_clampf(vals[i], 0.0f, 1.0f), 24.0f, 5.0f,
                        (i < 2u) ? c->accent : c->accent2);
        (void)snprintf(buf, sizeof(buf), "%d%%", (int)(vals[i] * 100.0f + 0.5f));
        fl_ui_emit_text(l, 922.0f, y + 8.0f, 13.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
    }
    fl_ui_emit_text(l, 36.0f, 504.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "ENV3 source (#18) routes directly to any parameter inside LFO > SMAT 40.");
}

static void render_env_mseg(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float atk = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENV_ATTACK_MS), 1.0f, 4000.0f);
    float dec = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENV_DECAY_MS), 1.0f, 4000.0f);
    float sus = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENV_SUSTAIN), 0.0f, 1.0f);
    float rel = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENV_RELEASE_MS), 1.0f, 4000.0f);
    float px[16], py[16];
    uint32_t i;
    char buf[72];
    (void)snprintf(buf, sizeof(buf), "NODE #%u SEL  ·  TAP ANY NODE TO SHAPE", ui->mseg_sel_node + 1u);
    fl_ui_draw_card(c, l, "MSEG-16 TOUCH BREAKPOINT ENVELOPE", buf);
    fl_ui_emit_rect(l, 32.0f, 224.0f, 896.0f, 260.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 896.0f, 260.0f, 6.0f, 1.0f, c->border);
    for (i = 0u; i < 16u; ++i) {
        float u = (float)i / 15.0f;
        float lvl = (u < 0.25f) ? (u * 4.0f) :
                    ((u < 0.55f) ? (1.0f - (1.0f - sus) * ((u - 0.25f) / 0.30f)) :
                     ((u < 0.80f) ? sus : (sus * (1.0f - (u - 0.80f) / 0.20f))));
        px[i] = 48.0f + u * 864.0f;
        py[i] = 468.0f - fl_ui_clampf(lvl, 0.0f, 1.0f) * 218.0f;
        fl_ui_add_hit(ui, px[i] - 24.0f, 224.0f, 48.0f, 260.0f, FL_HIT_MSEG_PT, (uint16_t)i, 0u);
    }
    fl_ui_emit_poly(l, px, py, 16u, 2.5f, c->accent);
    for (i = 0u; i < 16u; ++i) {
        fl_ui_emit_circle(l, px[i], py[i], (i == ui->mseg_sel_node) ? 8.0f : 4.5f,
                          (i == ui->mseg_sel_node) ? c->warn : c->accent2);
    }
    (void)snprintf(buf, sizeof(buf), "A %.0fms · D %.0fms · S %d%% · R %.0fms  ·  BPM Sync Active",
                   (double)atk, (double)dec, (int)(sus * 100.0f), (double)rel);
    fl_ui_emit_text(l, 36.0f, 502.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
    if (ui->vis_style == FL_UI_VIS_STYLE_MODERN) {
        fl_mod_vis_telemetry_t mv;
        float ph;
        uint32_t pi;
        fl_core_get_mod_vis_telemetry(core, fl_core_get_active_track(core), &mv);
        ph = fl_ui_clampf(mv.active ? mv.mseg_phase : 0.0f, 0.0f, 1.0f);
        pi = (uint32_t)(ph * 15.0f + 0.5f);
        if (pi > 15u) { pi = 15u; }
        fl_ui_emit_line(l, px[pi], 226.0f, px[pi], 482.0f, 1.1f, c->warn & 0xFFFFFF88u);
        fl_ui_emit_circle(l, px[pi], py[pi], 7.0f, mv.active ? c->warn : c->accent2);
        (void)snprintf(buf, sizeof(buf), "DSP LIVE · AMP %.0f%% · PH %.0f%%",
                       (double)(mv.env_amp_lvl * 100.0f), (double)(ph * 100.0f));
        fl_ui_emit_text(l, 922.0f, 232.0f, 8.2f, FL_UI_ALIGN_RIGHT, mv.active ? c->warn : c->text_dim, buf);
    }
}

static void render_env_slope(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_modes[4] = { "AR", "LOOP", "AD", "QUANT" };
    float px[64], py[64];
    uint32_t k, i;
    fl_ui_draw_card(c, l, "TIDES POLYSLOPE GENERATOR (4-PHASE)", "SMAT SOURCE #14 SLOPE");
    for (i = 0u; i < 4u; ++i) {
        float bx = 32.0f + (float)i * 120.0f;
        fl_ui_emit_rect(l, bx, 218.0f, 110.0f, 30.0f, 5.0f, (i == 1u) ? c->accent : c->card_alt);
        fl_ui_emit_text(l, bx + 55.0f, 227.0f, 10.0f, FL_UI_ALIGN_CENTER, (i == 1u) ? c->bg : c->text, k_modes[i]);
        fl_ui_add_hit(ui, bx, 218.0f, 110.0f, 30.0f, FL_HIT_SLOPE_CTL, (uint16_t)i, 0u);
    }
    fl_ui_emit_rect(l, 32.0f, 260.0f, 896.0f, 240.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 260.0f, 896.0f, 240.0f, 6.0f, 1.0f, c->border);
    for (k = 0u; k < 4u; ++k) {
        float ph = (float)k * (FL_UI_PI * 0.5f);
        uint32_t col = (k == 0u) ? c->accent : ((k == 1u) ? c->accent2 : ((k == 2u) ? c->warn : c->text_dim));
        for (i = 0u; i < 64u; ++i) {
            float t = (float)i / 63.0f;
            px[i] = 48.0f + t * 864.0f;
            py[i] = 380.0f - sinf(t * 2.0f * FL_UI_PI + ph) * 88.0f;
        }
        fl_ui_emit_poly(l, px, py, 64u, (k == 0u) ? 2.8f : 1.7f, col);
    }
}

static void render_lfo_12(const fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float r1 = fl_core_get_param(core, FL_PARAM_LFO1_RATE_HZ);
    float r2 = fl_core_get_param(core, FL_PARAM_LFO2_RATE_HZ);
    float px[64], py[64];
    uint32_t i;
    char buf[64];
    fl_ui_draw_card(c, l, "LFO 1 & LFO 2 MODULATORS", "TURN E1/E2 FOR RATE");
    fl_ui_emit_rect(l, 32.0f, 224.0f, 896.0f, 130.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 896.0f, 130.0f, 6.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "LFO 1 (SINE)  ·  %.2f Hz", (double)r1);
    fl_ui_emit_text(l, 48.0f, 234.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        px[i] = 48.0f + t * 864.0f;
        py[i] = 298.0f - sinf(t * 2.0f * FL_UI_PI * (1.0f + r1 * 0.25f)) * 40.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.5f, c->accent);
    if (ui->vis_style == FL_UI_VIS_STYLE_MODERN) {
        fl_mod_vis_telemetry_t mv;
        uint32_t ci1;
        fl_core_get_mod_vis_telemetry(core, fl_core_get_active_track(core), &mv);
        ci1 = (uint32_t)(fl_ui_clampf(mv.lfo1_phase, 0.0f, 0.999f) * 63.0f + 0.5f);
        fl_ui_emit_line(l, px[ci1], 228.0f, px[ci1], 350.0f, 1.2f, c->warn & 0xFFFFFF88u);
        fl_ui_emit_circle(l, px[ci1], py[ci1], 6.0f, mv.active ? c->warn : c->accent2);
    }
    fl_ui_emit_rect(l, 32.0f, 372.0f, 896.0f, 130.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 372.0f, 896.0f, 130.0f, 6.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "LFO 2 (TRIANGLE)  ·  %.2f Hz", (double)r2);
    fl_ui_emit_text(l, 48.0f, 382.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        float tri = 2.0f * fabsf(2.0f * fmodf(t * (1.0f + r2 * 0.25f), 1.0f) - 1.0f) - 1.0f;
        py[i] = 446.0f - tri * 40.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.5f, c->accent2);
    if (ui->vis_style == FL_UI_VIS_STYLE_MODERN) {
        fl_mod_vis_telemetry_t mv;
        uint32_t ci2;
        fl_core_get_mod_vis_telemetry(core, fl_core_get_active_track(core), &mv);
        ci2 = (uint32_t)(fl_ui_clampf(mv.lfo2_phase, 0.0f, 0.999f) * 63.0f + 0.5f);
        fl_ui_emit_line(l, px[ci2], 376.0f, px[ci2], 498.0f, 1.2f, c->warn & 0xFFFFFF88u);
        fl_ui_emit_circle(l, px[ci2], py[ci2], 6.0f, mv.active ? c->warn : c->accent);
    }
}

static void render_lfo_chaos(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float lx = 0.5f, ly = 0.5f, conf = 0.0f;
    float px[64], py[64];
    uint32_t i;
    char buf[64];
    (void)fl_core_get_npu_latent(core, &lx, &ly, &conf);
    fl_ui_draw_card(c, l, "LFO 3, CHAOS ORBIT & NPU LATENT XY", "SMAT #15 NPU_X / #16 NPU_Y / #17 LFO3");
    fl_ui_emit_rect(l, 32.0f, 224.0f, 520.0f, 280.0f, 8.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 520.0f, 280.0f, 8.0f, 1.0f, c->border);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f * 4.0f * FL_UI_PI;
        px[i] = 292.0f + sinf(t * 1.5f) * 180.0f * (0.4f + 0.6f * cosf(t * 0.25f));
        py[i] = 364.0f + sinf(t) * 100.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.0f, c->accent2);
    fl_ui_emit_text(l, 48.0f, 236.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, "LORENZ / LISSAJOUS ATTRACTOR");

    fl_ui_emit_rect(l, 576.0f, 224.0f, 352.0f, 280.0f, 8.0f, c->bg);
    fl_ui_emit_outline(l, 576.0f, 224.0f, 352.0f, 280.0f, 8.0f, 1.5f, c->warn);
    fl_ui_emit_line(l, 576.0f, 364.0f, 928.0f, 364.0f, 1.0f, c->grid);
    fl_ui_emit_line(l, 752.0f, 224.0f, 752.0f, 504.0f, 1.0f, c->grid);
    fl_ui_emit_circle(l, 592.0f + lx * 320.0f, 250.0f + (1.0f - ly) * 228.0f, 10.0f, c->warn);
    (void)snprintf(buf, sizeof(buf), "NPU X %.2f · Y %.2f · CONF %.0f%%", (double)lx, (double)ly, (double)(conf * 100.0f));
    fl_ui_emit_text(l, 752.0f, 514.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
}

static void render_lfo_motion(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), lane = ui->mot_lane_sel & 3u, s;
    char buf[48];
    (void)snprintf(buf, sizeof(buf), "LANE %u (MOT%u)", lane + 1u, lane + 1u);
    fl_ui_draw_card(c, l, "16-STEP BIPOLAR MOTION LANES (1..4)", buf);
    {
        uint32_t ml;
        for (ml = 0u; ml < 4u; ++ml) {
            float mx = 32.0f + (float)ml * 102.0f;
            int act = (lane == ml);
            (void)snprintf(buf, sizeof(buf), "MOT %u", ml + 1u);
            fl_ui_emit_rect(l, mx, 218.0f, 94.0f, 28.0f, 5.0f, act ? ((ml & 1u) ? c->accent2 : c->accent) : c->card_alt);
            fl_ui_emit_text(l, mx + 47.0f, 227.0f, 9.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, buf);
            fl_ui_add_hit(ui, mx, 218.0f, 94.0f, 28.0f, FL_HIT_LFO_CTL, (uint16_t)ml, 0u);
        }
    }

    fl_ui_emit_rect(l, 32.0f, 258.0f, 896.0f, 240.0f, 6.0f, c->bg);
    fl_ui_emit_line(l, 32.0f, 378.0f, 928.0f, 378.0f, 1.2f, c->grid);
    for (s = 0u; s < 16u; ++s) {
        float v = fl_ui_clampf(fl_core_get_motion_step(core, at, lane, s), -1.0f, 1.0f);
        float bx = 42.0f + (float)s * 55.0f;
        float bh = v * 100.0f;
        fl_ui_emit_rect(l, bx, (bh >= 0.0f) ? (378.0f - bh) : 378.0f, 42.0f, fabsf(bh) + 3.0f, 3.0f,
                        (v >= 0.0f) ? c->accent : c->accent2);
        (void)snprintf(buf, sizeof(buf), "%02u", s + 1u);
        fl_ui_emit_text(l, bx + 21.0f, 504.0f, 8.5f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
        fl_ui_add_hit(ui, bx - 4.0f, 258.0f, 50.0f, 240.0f, FL_HIT_MOT_STEP, (uint16_t)s, (uint16_t)lane);
    }
}

static void render_lfo_smat(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), p, r;
    char buf[40];
    for (p = 0u; p < 5u; ++p) {
        float px = 12.0f + (float)p * 104.0f;
        int act = (ui->smat_page == p);
        fl_ui_emit_rect(l, px, 140.0f, 96.0f, 28.0f, 5.0f, act ? c->accent : c->card);
        (void)snprintf(buf, sizeof(buf), "S%u-%u", p * 8u + 1u, p * 8u + 8u);
        fl_ui_emit_text(l, px + 48.0f, 149.0f, 10.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, buf);
        fl_ui_add_hit(ui, px, 140.0f, 96.0f, 28.0f, FL_HIT_MOD_PAGE, (uint16_t)p, 0u);
    }
    fl_ui_emit_text(l, 944.0f, 149.0f, 9.5f, FL_UI_ALIGN_RIGHT, c->text_dim,
                    "TAP SRC / DST / AMT BAR TO EDIT");
    for (r = 0u; r < 8u; ++r) {
        uint32_t slot = (uint32_t)ui->smat_page * 8u + r;
        fl_smat_slot_t sl;
        float y = 178.0f + (float)r * 46.0f;
        if (!fl_core_get_smat_slot(core, at, slot, &sl)) { continue; }
        fl_ui_emit_rect(l, 12.0f, y, 936.0f, 40.0f, 6.0f, c->card);
        fl_ui_emit_outline(l, 12.0f, y, 936.0f, 40.0f, 6.0f, 1.0f, c->border);
        (void)snprintf(buf, sizeof(buf), "#%02u", slot + 1u);
        fl_ui_emit_text(l, 26.0f, y + 14.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text_dim, buf);

        fl_ui_emit_rect(l, 68.0f, y + 6.0f, 120.0f, 28.0f, 4.0f, c->card_alt);
        fl_ui_emit_text(l, 128.0f, y + 14.0f, 10.0f, FL_UI_ALIGN_CENTER, c->accent,
                        (sl.src < FL_MOD_SRC_COUNT) ? k_src_nm[sl.src] : "?");
        fl_ui_add_hit(ui, 68.0f, y + 6.0f, 120.0f, 28.0f, FL_HIT_SMAT_CELL, (uint16_t)slot, 0u);

        fl_ui_emit_rect(l, 200.0f, y + 6.0f, 120.0f, 28.0f, 4.0f, c->card_alt);
        fl_ui_emit_text(l, 260.0f, y + 14.0f, 10.0f, FL_UI_ALIGN_CENTER, c->accent2,
                        (sl.dst < FL_MOD_DST_COUNT) ? k_dst_nm[sl.dst] : "?");
        fl_ui_add_hit(ui, 200.0f, y + 6.0f, 120.0f, 28.0f, FL_HIT_SMAT_CELL, (uint16_t)slot, 1u);

        /* Bipolar amount bar */
        fl_ui_emit_rect(l, 338.0f, y + 10.0f, 520.0f, 20.0f, 4.0f, c->bg);
        fl_ui_emit_line(l, 598.0f, y + 8.0f, 598.0f, y + 32.0f, 1.0f, c->grid);
        if (sl.amount >= 0.0f) {
            fl_ui_emit_rect(l, 598.0f, y + 11.0f, 250.0f * fl_ui_clampf(sl.amount, 0.0f, 1.0f), 18.0f, 3.0f, c->accent2);
        } else {
            float w = 250.0f * fl_ui_clampf(-sl.amount, 0.0f, 1.0f);
            fl_ui_emit_rect(l, 598.0f - w, y + 11.0f, w, 18.0f, 3.0f, c->accent);
        }
        fl_ui_add_hit(ui, 338.0f, y + 6.0f, 520.0f, 28.0f, FL_HIT_SMAT_CELL, (uint16_t)slot, 2u);

        fl_ui_emit_rect(l, 874.0f, y + 6.0f, 58.0f, 28.0f, 4.0f, sl.bypass ? c->grid : c->accent);
        fl_ui_emit_text(l, 903.0f, y + 14.0f, 10.0f, FL_UI_ALIGN_CENTER,
                        sl.bypass ? c->text_dim : c->bg, sl.bypass ? "BYP" : "ON");
        fl_ui_add_hit(ui, 874.0f, y + 6.0f, 58.0f, 28.0f, FL_HIT_MOD_BYPASS, (uint16_t)slot, 0u);
    }
}

static void render_lfo_monitor(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), d;
    float mods[FL_MOD_DST_COUNT];
    char buf[48];
    fl_core_get_mod_telemetry(core, at, mods);
    fl_ui_draw_card(c, l, "LIVE MODULATION MONITOR", "ACTIVE DESTINATION OFFSETS");
    for (d = 1u; d < FL_MOD_DST_COUNT; ++d) {
        uint32_t col = (d - 1u) / 10u, row = (d - 1u) % 10u;
        float x = 36.0f + (float)col * 450.0f;
        float y = 216.0f + (float)row * 31.0f;
        float v = fl_ui_clampf(mods[d], -1.0f, 1.0f);
        fl_ui_emit_text(l, x, y + 4.0f, 9.5f, FL_UI_ALIGN_LEFT, c->text_dim, k_dst_nm[d]);
        fl_ui_emit_rect(l, x + 76.0f, y + 4.0f, 280.0f, 14.0f, 3.0f, c->bg);
        if (v >= 0.0f) { fl_ui_emit_rect(l, x + 216.0f, y + 5.0f, 136.0f * v, 12.0f, 2.0f, c->accent2); }
        else { fl_ui_emit_rect(l, x + 216.0f + 136.0f * v, y + 5.0f, -136.0f * v, 12.0f, 2.0f, c->accent); }
        (void)snprintf(buf, sizeof(buf), "%+d%%", (int)(v * 100.0f));
        fl_ui_emit_text(l, x + 412.0f, y + 4.0f, 9.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
    }
}

void fl_ui_grp_env_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_ENV];
    if (sub == 0u) { fl_ui_render_env(ui, core, seq, c, l); }
    else if (sub == 1u) { render_env_mod3(core, c, l); }
    else if (sub == 2u) { render_env_mseg(ui, core, c, l); }
    else if (sub == 3u) { render_env_slope(ui, c, l); }
    else { fl_ui_parity_ext_render(ui, core, seq, FL_UI_GRP_ENV, sub, c, l); }
}

void fl_ui_grp_lfo_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_LFO];
    if (sub == 0u) { render_lfo_12(ui, core, c, l); }
    else if (sub == 1u) { render_lfo_chaos(core, c, l); }
    else if (sub == 2u) { render_lfo_motion(ui, core, c, l); }
    else if (sub == 3u) { render_lfo_smat(ui, core, c, l); }
    else if (sub == 4u) { render_lfo_monitor(core, c, l); }
    else { fl_ui_parity_ext_render(ui, core, seq, FL_UI_GRP_LFO, sub, c, l); }
}

int fl_ui_grp_env_lfo_hit(fl_ui_t *ui, fl_core_t *core, const fl_ui_hit_t *h, float x, float y)
{
    uint32_t at = fl_core_get_active_track(core);
    switch ((fl_ui_hit_kind_t)h->kind) {
    case FL_HIT_MSEG_PT: {
        fl_mseg_node_t nd;
        float lvl = fl_ui_clampf(1.0f - (y - h->y) / h->h, 0.0f, 1.0f);
        ui->mseg_sel_node = (uint8_t)(h->arg0 & 15u);
        nd.time_s = ((float)ui->mseg_sel_node / 15.0f) * 2.0f;
        nd.level = lvl;
        nd.curve = 0.0f;
        nd.flags = (ui->mseg_sel_node == 8u) ? FL_MSEG_FLAG_SUSTAIN : 0u;
        fl_core_set_mseg_node(core, ui->mseg_sel_node, &nd);
        return 1;
    }
    case FL_HIT_SLOPE_CTL:
        fl_core_set_slope_gen(core, at, h->arg0 & 3u, 1.0f, 0.5f, 0.5f, 0.2f, 0.0f);
        return 1;
    case FL_HIT_LFO_CTL:
        ui->mot_lane_sel = (uint8_t)(h->arg0 & 3u);
        return 1;
    case FL_HIT_MOT_STEP: {
        float v = fl_ui_clampf((1.0f - (y - h->y) / h->h) * 2.0f - 1.0f, -1.0f, 1.0f);
        fl_core_set_motion_step(core, at, h->arg1 & 3u, h->arg0 & 15u, v);
        fl_core_set_motion_config(core, at, h->arg1 & 3u, 1, 16u, 0.25f, 0.25f);
        return 1;
    }
    case FL_HIT_SMAT_CELL: {
        fl_smat_slot_t sl;
        if (!fl_core_get_smat_slot(core, at, h->arg0, &sl)) { return 0; }
        if (h->arg1 == 0u) { sl.src = (uint8_t)((sl.src + 1u) % FL_MOD_SRC_COUNT); }
        else if (h->arg1 == 1u) { sl.dst = (uint8_t)((sl.dst + 1u) % FL_MOD_DST_COUNT); }
        else { sl.amount = fl_ui_clampf(((x - h->x) / h->w) * 2.0f - 1.0f, -1.0f, 1.0f); }
        (void)fl_core_set_smat_slot_ex(core, at, h->arg0, (fl_mod_src_t)sl.src,
            (fl_mod_dst_t)sl.dst, (fl_mod_src_t)sl.via_src, sl.amount,
            (fl_mod_curve_t)sl.curve, (fl_mod_polarity_t)sl.polarity, sl.bypass);
        return 1;
    }
    default:
        break;
    }
    return 0;
}
