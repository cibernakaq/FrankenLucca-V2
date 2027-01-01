/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave INT-3 Signal-Flow 9x22 Subpage Renderers for libs/fl_ui_core:
 *   0 HOME:   HOME | MIXER | PARTS
 *   1 EDIT:   OSC  | DUAL-CTX | VOICE
 *   2 FLT:    DUAL-ZDF | DRAW-EQ
 *   3 ENV:    ADSR | MSEG-16 | SLOPE
 *   4 MOD:    LFO 1-2 | SMAT 40
 *   5 FX:     INS 1-3 | SENDS+VOC | MASTER
 *   6 SEQ:    ARP | SEQ 1024 | WORK/FORM
 *   7 PRST:   PRESETS (9 real families) | WAYPNTS
 *   8 SYS:    TUNING | SYS (21 palettes + nav tabs) */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>

static const char *const k_sub_0[3] = { "HOME", "MIXER", "PARTS" };
static const char *const k_sub_1[3] = { "OSC", "DUAL", "VOICE" };
static const char *const k_sub_2[2] = { "ZDF 1-2", "DRAW-EQ" };
static const char *const k_sub_3[3] = { "ADSR", "MSEG-16", "SLOPE" };
static const char *const k_sub_4[2] = { "SMAT 40", "LFO 1-2" };
static const char *const k_sub_5[3] = { "INS 1-3", "SENDS", "MASTER" };
static const char *const k_sub_6[3] = { "SEQ 1024", "ARP", "WORK" };
static const char *const k_sub_7[2] = { "PRESETS", "WAYPNTS" };
static const char *const k_sub_8[2] = { "SYS", "TUNING" };

void fl_ui_draw_subpage_pills(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t cnt = fl_ui_subpage_count(ui->active_page);
    uint32_t cur = fl_ui_get_subpage(ui);
    const char *const *names = NULL;
    uint32_t i;
    if (cnt <= 1u) { return; }
    switch (ui->active_page) {
    case FL_UI_PAGE_HOME:    names = k_sub_0; break;
    case FL_UI_PAGE_EDIT:    names = k_sub_1; break;
    case FL_UI_PAGE_FLT:     names = k_sub_2; break;
    case FL_UI_PAGE_ENV:     names = k_sub_3; break;
    case FL_UI_PAGE_MOD:     names = k_sub_4; break;
    case FL_UI_PAGE_FX:      names = k_sub_5; break;
    case FL_UI_PAGE_SEQ:     names = k_sub_6; break;
    case FL_UI_PAGE_PRESETS: names = k_sub_7; break;
    case FL_UI_PAGE_SYS:     names = k_sub_8; break;
    default: return;
    }
    for (i = 0u; i < cnt; ++i) {
        float w = (cnt == 2u) ? 128.0f : 84.0f;
        float gap = (cnt == 2u) ? 8.0f : 6.0f;
        float px = 678.0f + (float)i * (w + gap);
        int act = (i == cur);
        fl_ui_emit_rect(l, px, 106.0f, w, 19.0f, 4.0f, act ? c->accent : c->card_alt);
        if (!act) { fl_ui_emit_outline(l, px, 106.0f, w, 19.0f, 4.0f, 1.0f, c->border); }
        fl_ui_emit_text(l, px + w * 0.5f, 110.5f, 8.2f, FL_UI_ALIGN_CENTER,
                        act ? c->bg : c->text_dim, names[i]);
        fl_ui_add_hit(ui, px, 104.0f, w, 23.0f, FL_HIT_SUBPAGE, (uint16_t)i, 0u);
    }
}

static void render_mixer_sub(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t t, sb;
    uint32_t at = fl_core_get_active_track(core);
    char buf[24];
    for (t = 0u; t < 8u; ++t) {
        fl_track_telemetry_t tt;
        float x = 12.0f + (float)t * 118.0f;
        float pl, pr;
        int act = (t == at);
        fl_core_get_track_telemetry(core, t, &tt);
        fl_ui_emit_rect(l, x, 160.0f, 110.0f, 384.0f, 7.0f, act ? c->card_alt : c->card);
        fl_ui_emit_outline(l, x, 160.0f, 110.0f, 384.0f, 7.0f, act ? 2.0f : 1.0f,
                           act ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "T%u", t + 1u);
        fl_ui_emit_text(l, x + 55.0f, 174.0f, 12.0f, FL_UI_ALIGN_CENTER,
                        act ? c->accent : c->text, buf);
        pl = fl_ui_clampf(tt.peak_l, 0.0f, 1.0f);
        pr = fl_ui_clampf(tt.peak_r, 0.0f, 1.0f);
        fl_ui_emit_rect(l, x + 36.0f, 206.0f, 16.0f, 200.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, x + 36.0f, 406.0f - 200.0f * pl, 16.0f, 200.0f * pl, 3.0f, c->accent);
        fl_ui_emit_rect(l, x + 58.0f, 206.0f, 16.0f, 200.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, x + 58.0f, 406.0f - 200.0f * pr, 16.0f, 200.0f * pr, 3.0f, c->accent2);
        for (sb = 0u; sb < 3u; ++sb) {
            float sv = fl_core_get_track_send(core, t, sb);
            float sy = 424.0f + (float)sb * 26.0f;
            (void)snprintf(buf, sizeof(buf), "S%u", sb + 1u);
            fl_ui_emit_text(l, x + 12.0f, sy + 2.0f, 8.5f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
            fl_ui_emit_rect(l, x + 34.0f, sy + 3.0f, 64.0f, 9.0f, 2.5f, c->grid);
            fl_ui_emit_rect(l, x + 34.0f, sy + 3.0f, 64.0f * sv, 9.0f, 2.5f, c->accent2);
        }
        fl_ui_emit_rect(l, x + 14.0f, 506.0f, 82.0f, 26.0f, 4.0f,
                        tt.muted ? c->danger : (tt.enabled ? c->accent : c->grid));
        fl_ui_emit_text(l, x + 55.0f, 514.0f, 9.5f, FL_UI_ALIGN_CENTER,
                        tt.enabled ? c->bg : c->text_dim, tt.muted ? "MUTED" : (tt.enabled ? "ON" : "OFF"));
        fl_ui_add_hit(ui, x, 160.0f, 110.0f, 384.0f, FL_HIT_TRACK, (uint16_t)t, 0u);
    }
}

static void render_parts_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_pm[4] = { "MONO CH", "LAYER ALL", "SPLIT KEY", "ROUND-ROBIN" };
    fl_parts_mode_t pm = fl_core_parts_get_mode(core);
    uint8_t sp = fl_core_parts_get_split_note(core);
    uint32_t i;
    char buf[64];
    fl_ui_emit_rect(l, 12.0f, 160.0f, 936.0f, 384.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 160.0f, 936.0f, 384.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 32.0f, 180.0f, 13.0f, FL_UI_ALIGN_LEFT, c->accent, "PARTS PLAY ALLOCATION");
    for (i = 0u; i < 4u; ++i) {
        float bx = 32.0f + (float)i * 224.0f;
        int act = ((uint32_t)pm == i);
        fl_ui_emit_rect(l, bx, 224.0f, 206.0f, 74.0f, 7.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_outline(l, bx, 224.0f, 206.0f, 74.0f, 7.0f, 1.5f, act ? c->accent : c->border);
        fl_ui_emit_text(l, bx + 103.0f, 252.0f, 13.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_pm[i]);
    }
    (void)snprintf(buf, sizeof(buf), "SPLIT POINT: MIDI #%u  |  T1: 0..%u  |  T2..T8: %u..127",
                   (unsigned)sp, (unsigned)(sp > 0u ? sp - 1u : 0u), (unsigned)sp);
    fl_ui_emit_text(l, 32.0f, 340.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    fl_ui_emit_rect(l, 32.0f, 384.0f, 896.0f, 52.0f, 6.0f, c->bg);
    fl_ui_emit_rect(l, 32.0f, 384.0f, 896.0f * ((float)sp / 127.0f), 52.0f, 6.0f, c->accent);
    fl_ui_emit_rect(l, 32.0f + 896.0f * ((float)sp / 127.0f), 384.0f,
                    896.0f * (1.0f - (float)sp / 127.0f), 52.0f, 6.0f, c->accent2);
}

static void render_arp_necklace(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_modes[8] = { "UP", "DOWN", "UP/DN", "DN/UP", "RAND", "PLAYED", "CHORD", "EUCLID" };
    fl_arp_config_t cfg;
    uint32_t at = fl_core_get_active_track(core);
    uint32_t i, n, k;
    float cx = 260.0f, cy = 354.0f, rad = 132.0f;
    char buf[64];
    (void)fl_core_get_arp_config(core, at, &cfg);
    n = (cfg.euclid_n > 0u && cfg.euclid_n <= 32u) ? cfg.euclid_n : 16u;
    k = (cfg.euclid_k <= n) ? cfg.euclid_k : n;

    fl_ui_emit_rect(l, 12.0f, 160.0f, 496.0f, 384.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 160.0f, 496.0f, 384.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 28.0f, 176.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent, "EUCLIDEAN RHYTHM NECKLACE");
    fl_ui_emit_outline(l, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, rad, 1.5f, c->grid);
    for (i = 0u; i < n; ++i) {
        float ang = -1.5707963f + 6.2831853f * ((float)i / (float)n);
        float px = cx + cosf(ang) * rad;
        float py = cy + sinf(ang) * rad;
        int hit = (((i + 1u) * k) / n) > ((i * k) / n);
        fl_ui_emit_circle(l, px, py, hit ? 9.0f : 4.5f, hit ? c->accent : c->grid);
    }
    (void)snprintf(buf, sizeof(buf), "E(%u, %u)", k, n);
    fl_ui_emit_text(l, cx, cy - 8.0f, 18.0f, FL_UI_ALIGN_CENTER, c->text, buf);

    fl_ui_emit_rect(l, 520.0f, 160.0f, 428.0f, 384.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 520.0f, 160.0f, 428.0f, 384.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 540.0f, 176.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent2, "ARP ENGINE STATE");
    (void)snprintf(buf, sizeof(buf), "STATUS: %s   |   LATCH: %s",
                   cfg.enabled ? "ACTIVE" : "OFF", cfg.latch ? "ON" : "OFF");
    fl_ui_emit_text(l, 540.0f, 224.0f, 13.0f, FL_UI_ALIGN_LEFT, cfg.enabled ? c->accent : c->text_dim, buf);
    (void)snprintf(buf, sizeof(buf), "MODE: %s   |   OCT: %u   |   RATCHET: %ux",
                   k_modes[cfg.mode & 7u], (unsigned)cfg.octaves, (unsigned)cfg.ratchet);
    fl_ui_emit_text(l, 540.0f, 268.0f, 12.0f, FL_UI_ALIGN_LEFT, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "GATE: %.0f%%   |   SWING: %.0f%%   |   BPM: %.0f",
                   (double)cfg.gate_pct, (double)(cfg.swing * 100.0f), (double)cfg.bpm);
    fl_ui_emit_text(l, 540.0f, 312.0f, 12.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
}

static void render_waypnts_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float wx = 0.0f, wy = 0.0f;
    float ox = 280.0f, oy = 186.0f, sz = 310.0f;
    char buf[48];
    fl_core_waypnts_get_xy(core, &wx, &wy);
    fl_ui_emit_rect(l, 12.0f, 160.0f, 936.0f, 384.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 160.0f, 936.0f, 384.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 32.0f, 178.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent, "WAYPNTS 4-CORNER MORPH DIAMOND");
    fl_ui_emit_rect(l, ox, oy, sz, sz, 10.0f, c->bg);
    fl_ui_emit_outline(l, ox, oy, sz, sz, 10.0f, 1.5f, c->border);
    fl_ui_emit_line(l, ox, oy + sz * 0.5f, ox + sz, oy + sz * 0.5f, 1.0f, c->grid);
    fl_ui_emit_line(l, ox + sz * 0.5f, oy, ox + sz * 0.5f, oy + sz, 1.0f, c->grid);
    fl_ui_emit_text(l, ox + 12.0f, oy + 12.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "A");
    fl_ui_emit_text(l, ox + sz - 12.0f, oy + 12.0f, 11.0f, FL_UI_ALIGN_RIGHT, c->accent2, "B");
    fl_ui_emit_text(l, ox + 12.0f, oy + sz - 24.0f, 11.0f, FL_UI_ALIGN_LEFT, c->warn, "C");
    fl_ui_emit_text(l, ox + sz - 12.0f, oy + sz - 24.0f, 11.0f, FL_UI_ALIGN_RIGHT, c->text, "D");
    fl_ui_emit_circle(l, ox + wx * sz, oy + wy * sz, 11.0f, c->accent);
    fl_ui_emit_circle(l, ox + wx * sz, oy + wy * sz, 4.5f, c->bg);
    (void)snprintf(buf, sizeof(buf), "MORPH X: %d%%   Y: %d%%",
                   (int)(wx * 100.0f + 0.5f), (int)(wy * 100.0f + 0.5f));
    fl_ui_emit_text(l, 640.0f, 224.0f, 14.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}

static void render_simple_card(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                               const char *title, const char *line1, const char *line2)
{
    fl_ui_emit_rect(l, 12.0f, 160.0f, 936.0f, 384.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 160.0f, 936.0f, 384.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 36.0f, 192.0f, 14.0f, FL_UI_ALIGN_LEFT, c->accent, title);
    fl_ui_emit_text(l, 36.0f, 248.0f, 13.0f, FL_UI_ALIGN_LEFT, c->text, line1);
    fl_ui_emit_text(l, 36.0f, 294.0f, 12.0f, FL_UI_ALIGN_LEFT, c->text_dim, line2);
}

int fl_ui_render_ext_subpage(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = fl_ui_get_subpage(ui);
    char buf[96];
    if (sub == 0u) { return 0; }
    switch (ui->active_page) {
    case FL_UI_PAGE_HOME:
        if (sub == 1u) { render_mixer_sub(ui, core, c, l); return 1; }
        if (sub == 2u) { render_parts_sub(core, c, l); return 1; }
        break;
    case FL_UI_PAGE_EDIT:
        if (sub == 1u) {
            uint32_t ea = (uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_ID);
            uint32_t eb = (uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_B_ID);
            (void)snprintf(buf, sizeof(buf), "LAYER A: %s   |   LAYER B: %s   |   MORPH: %d%%",
                           fl_core_engine_name(core, ea), fl_core_engine_name(core, eb),
                           (int)(fl_core_get_param(core, FL_PARAM_ENGINE_MORPH) * 100.0f));
            render_simple_card(c, l, "DUAL-CTX ENGINE MORPH", buf,
                               "Equal-power cosine/sine crossfade between Engine A and Engine B.");
            return 1;
        }
        if (sub == 2u) {
            (void)snprintf(buf, sizeof(buf), "ACTIVE VOICES: %u / 32   |   PORTA: %.0f ms   |   FLAVOUR: %d%%",
                           fl_core_active_voices(core),
                           (double)fl_core_get_param(core, FL_PARAM_PORTAMENTO_MS),
                           (int)(fl_core_get_param(core, FL_PARAM_VOICE_FLAVOUR) * 100.0f));
            render_simple_card(c, l, "VOICE ALLOCATOR & MPE", buf,
                               "Click-free 3ms voice-stealing tail + per-note MPE Bend / Pressure / Slide.");
            return 1;
        }
        break;
    case FL_UI_PAGE_FLT:
        if (sub == 1u) {
            render_simple_card(c, l, "4-BAND PARAMETRIC DRAW-EQ",
                               "Low Shelf · Mid 1 · Mid 2 · High Shelf (Direct-Form II Transposed biquads).",
                               "Live curve rendered inside Studio Pro Deck Eq4SpectrumDeckCard.");
            return 1;
        }
        break;
    case FL_UI_PAGE_ENV:
        if (sub == 1u) {
            render_simple_card(c, l, "MSEG-16 MULTI-SEGMENT ENVELOPE",
                               "Up to 16 arbitrary nodes with exponential curve shaping & BPM sync.",
                               "Use Studio Pro MsegTouchCanvasCard to drag nodes directly.");
            return 1;
        }
        if (sub == 2u) {
            render_simple_card(c, l, "QUADRATURE SLOPE GENERATOR (4-PHASE)",
                               "AD One-Shot / AR Sustain / Looping LFO feeding SMAT source #14 SLOPE.",
                               "Zero-allocation FS-invariant TPT smoothing on all 4 staggered outputs.");
            return 1;
        }
        break;
    case FL_UI_PAGE_MOD:
        if (sub == 1u) {
            (void)snprintf(buf, sizeof(buf), "LFO 1: %.2f Hz   |   LFO 2: %.2f Hz   |   SMAT DST: %u",
                           (double)fl_core_get_param(core, FL_PARAM_LFO1_RATE_HZ),
                           (double)fl_core_get_param(core, FL_PARAM_LFO2_RATE_HZ),
                           (unsigned)FL_MOD_DST_COUNT);
            render_simple_card(c, l, "DUAL LFO & NPU LATENT ORBIT", buf,
                               "Advanced Delay/Fade/Phase/One-Shot/S&H-Slew + live NPU X/Y SMAT sources.");
            return 1;
        }
        break;
    case FL_UI_PAGE_FX:
        if (sub == 1u) {
            uint32_t at = fl_core_get_active_track(core);
            (void)snprintf(buf, sizeof(buf), "TRACK T%u SENDS  S1: %d%%   S2: %d%%   S3: %d%%",
                           at + 1u,
                           (int)(fl_core_get_track_send(core, at, 0u) * 100.0f),
                           (int)(fl_core_get_track_send(core, at, 1u) * 100.0f),
                           (int)(fl_core_get_track_send(core, at, 2u) * 100.0f));
            render_simple_card(c, l, "GLOBAL SEND BUSES (S1-S3) & 24-BAND VOCODER", buf,
                               "Sidechain/mic input wired to VOCODER 24 and TIDAL-DS AUDIN.");
            return 1;
        }
        if (sub == 2u) {
            fl_loudness_telemetry_t ld;
            fl_core_get_loudness_telemetry(core, &ld);
            (void)snprintf(buf, sizeof(buf), "M: %.1f LUFS  |  S: %.1f LUFS  |  I: %.1f LUFS  |  TP: %.1f dBTP",
                           (double)ld.momentary_lufs, (double)ld.short_term_lufs,
                           (double)ld.integrated_lufs, (double)ld.true_peak_db);
            render_simple_card(c, l, "MASTER BUS (ITU-R BS.1770-4 & TRUE PEAK LIMITER)", buf,
                               "4x oversampled look-ahead True Peak ceiling at -1.0 dBTP.");
            return 1;
        }
        break;
    case FL_UI_PAGE_SEQ:
        if (sub == 1u) { render_arp_necklace(core, c, l); return 1; }
        if (sub == 2u) { fl_ui_render_arranger(ui, core, seq, c, l); return 1; }
        break;
    case FL_UI_PAGE_PRESETS:
        if (sub == 1u) { render_waypnts_sub(core, c, l); return 1; }
        break;
    case FL_UI_PAGE_SYS:
        if (sub == 1u) {
            fl_tuning_table_t tun;
            fl_core_get_tuning_table(core, &tun);
            (void)snprintf(buf, sizeof(buf), "ACTIVE SCALE: %s   |   REF A4: %.1f Hz",
                           tun.name[0] ? tun.name : "12-TET", (double)tun.ref_a4_hz);
            render_simple_card(c, l, "MICROTUNING (.SCL) & MTS-ESP", buf,
                               "Supports 7 built-in scales, Scala .scl import, and ODDSound MTS-ESP client.");
            return 1;
        }
        break;
    default:
        break;
    }
    return 0;
}
