/* SPDX-License-Identifier: Apache-2.0 */
/* Portable C11 standalone / Linux ARM64 SBC (Raspberry Pi 5 / CM5) synth host. */

#include "fl_hw_panel.h"
#include "fl_sbc_display.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_presets.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_ui_core.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef FL_V2_SBC_ALSA
#include <alsa/asoundlib.h>
#endif

#define SBC_BLOCK 256u

static void w16_le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void w32_le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static int write_wav_stereo16(const char *path, uint32_t sr,
                              const float *interleaved, uint32_t frames)
{
    FILE *fp = fopen(path, "wb");
    uint8_t hdr[44];
    uint32_t data_bytes = frames * 2u * 2u;
    uint32_t i;

    if (fp == NULL) {
        return 0;
    }
    memcpy(hdr + 0u, "RIFF", 4u);
    w32_le(hdr + 4u, 36u + data_bytes);
    memcpy(hdr + 8u, "WAVEfmt ", 8u);
    w32_le(hdr + 16u, 16u);
    w16_le(hdr + 20u, 1u);
    w16_le(hdr + 22u, 2u);
    w32_le(hdr + 24u, sr);
    w32_le(hdr + 28u, sr * 4u);
    w16_le(hdr + 32u, 4u);
    w16_le(hdr + 34u, 16u);
    memcpy(hdr + 36u, "data", 4u);
    w32_le(hdr + 40u, data_bytes);
    if (fwrite(hdr, 1u, sizeof(hdr), fp) != sizeof(hdr)) {
        (void)fclose(fp);
        return 0;
    }
    for (i = 0u; i < frames * 2u; ++i) {
        float s = interleaved[i];
        int32_t q;
        uint8_t b[2];
        if (!isfinite(s)) { s = 0.0f; }
        if (s > 1.0f) { s = 1.0f; }
        if (s < -1.0f) { s = -1.0f; }
        q = (int32_t)(s * 32767.0f);
        b[0] = (uint8_t)(q & 0xFF);
        b[1] = (uint8_t)((q >> 8) & 0xFF);
        if (fwrite(b, 1u, 2u, fp) != 2u) {
            (void)fclose(fp);
            return 0;
        }
    }
    (void)fclose(fp);
    return 1;
}

static int run_self_test(double sr)
{
    fl_core_config_t cfg = fl_core_default_config(sr, SBC_BLOCK);
    fl_core_t *core;
    fl_seq_t *seq;
    fl_gen_config_t gcfg;
    float l[SBC_BLOCK], r[SBC_BLOCK];
    uint32_t frames_total = (uint32_t)(sr * 0.5);
    uint32_t pos = 0u;
    double sq = 0.0;
    int all_finite = 1;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    seq = fl_seq_create(sr, 0x5BC02026u);
    if (core == NULL || seq == NULL) {
        fl_seq_destroy(seq);
        fl_core_destroy(core);
        return 1;
    }
    if (fl_core_engine_count(core) < 56u || fl_preset_count() < 1120u) {
        fprintf(stderr, "FAIL: expected >=56 engines & >=1120 presets\n");
        fl_seq_destroy(seq);
        fl_core_destroy(core);
        return 1;
    }
    (void)fl_preset_apply(core, 384u); /* SWARM-3D pad */
    (void)fl_core_set_tuning_preset(core, FL_TUNING_JUST_5LIMIT, 69u, 440.0f);
    fl_gen_config_default(&gcfg, FL_GEN_ALGO_TONNETZ_MACRO);
    gcfg.length = 64u;
    (void)fl_gen_generate_ensemble(seq, &gcfg);
    fl_seq_set_bpm(seq, 136.0f);
    fl_seq_set_playing(seq, 1, core);

    while (pos < frames_total) {
        uint32_t n = frames_total - pos;
        uint32_t i;
        if (n > SBC_BLOCK) { n = SBC_BLOCK; }
        fl_seq_process_block(seq, core, n);
        fl_core_process(core, l, r, n);
        for (i = 0u; i < n; ++i) {
            if (!isfinite(l[i]) || !isfinite(r[i])) {
                all_finite = 0;
            }
            sq += (double)l[i] * (double)l[i] + (double)r[i] * (double)r[i];
        }
        pos += n;
    }
    fl_seq_set_playing(seq, 0, core);
    sq = sqrt(sq / (double)(frames_total * 2u));

    {
        fl_hw_panel_t panel;
        fl_hw_display_state_t disp;
        int ab_ok;
        fl_hw_panel_init(&panel);
        ab_ok = fl_hw_panel_save_ab(&panel, core, 0u);
        fl_hw_panel_turn_encoder(&panel, core, seq, 0u, 3, 0);
        ab_ok = ab_ok && fl_hw_panel_save_ab(&panel, core, 1u);
        fl_hw_panel_set_page(&panel, FL_HW_PAGE_ZDF_FILTER);
        fl_hw_panel_turn_encoder(&panel, core, seq, 0u, 1, 0);
        fl_hw_panel_turn_encoder(&panel, core, seq, 1u, 4, 0);
        fl_hw_panel_turn_quad(&panel, core, seq, FL_HW_QUAD_BPM, 4, 0);
        fl_hw_panel_turn_quad(&panel, core, seq, FL_HW_QUAD_CUTOFF, -2, 0);
        fl_hw_panel_turn_quad(&panel, core, seq, FL_HW_QUAD_RESO, 3, 0);
        fl_hw_panel_snapshot(&panel, core, seq, &disp);
        ab_ok = ab_ok && fl_hw_panel_flip_ab(&panel, core);
        printf("fl_sbc_host hw-panel: page=%s eng=%s fam=%s k0=%s q1=%s trk_mask=0x%02x ab=%d\n",
               disp.page_title, disp.engine_name, disp.engine_family,
               disp.knobs[0].label, disp.quad[FL_HW_QUAD_BPM].value_text,
               (unsigned)disp.track_enabled_mask, ab_ok);
        if (!ab_ok || disp.engine_name == NULL || disp.engine_family == NULL) {
            all_finite = 0;
        }
    }

    printf("fl_sbc_host self-test: engines=%u presets=%u notes=%llu rms=%.5f finite=%d\n",
           fl_core_engine_count(core), fl_preset_count(),
           (unsigned long long)fl_seq_notes_triggered(seq), sq, all_finite);

    fl_seq_destroy(seq);
    fl_core_destroy(core);
    return (all_finite && sq > 1e-4) ? 0 : 1;
}

static int run_ui_self_test(double sr)
{
    fl_core_config_t cfg = fl_core_default_config(sr, SBC_BLOCK);
    fl_core_t *core;
    fl_seq_t *seq;
    fl_ui_t *ui;
    fl_ui_cmd_list_t *list;
    uint8_t *rgba;
    uint32_t p, pal;
    int ok = 1;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    seq = fl_seq_create(sr, 0x01C02026u);
    ui = fl_ui_create();
    list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
    rgba = (uint8_t *)calloc(480u * 300u * 4u, 1u);
    if (core == NULL || seq == NULL || ui == NULL || list == NULL || rgba == NULL) {
        ok = 0;
    } else {
        for (pal = 0u; pal < (uint32_t)FL_UI_PAL_COUNT; ++pal) {
            fl_ui_set_palette(ui, (fl_ui_palette_t)pal);
            for (p = 0u; p < (uint32_t)FL_UI_PAGE_COUNT; ++p) {
                fl_ui_set_page(ui, (fl_ui_page_t)p);
                fl_ui_build_frame(ui, core, seq, list);
                if (list->cmd_count < 10u || list->cmd_count > FL_UI_MAX_CMDS) { ok = 0; }
            }
        }
        fl_ui_set_palette(ui, FL_UI_PAL_FREAK);
        fl_ui_set_page(ui, FL_UI_PAGE_HOME);
        fl_ui_build_frame(ui, core, seq, list);
        fl_ui_rasterize_rgba8888(list, rgba, 480u, 300u);
        if (rgba[3] != 255u) { ok = 0; }
    }
    printf("fl_sbc_host ui-self-test: pages=%u palettes=%u cmds=%u ok=%d\n",
           (unsigned)FL_UI_PAGE_COUNT, (unsigned)FL_UI_PAL_COUNT,
           list ? list->cmd_count : 0u, ok);
    free(rgba);
    free(list);
    fl_ui_destroy(ui);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    return ok ? 0 : 1;
}

static int run_drm_self_test(double sr, const char *ppm_path, uint32_t page, uint32_t pal)
{
    fl_core_config_t cfg = fl_core_default_config(sr, SBC_BLOCK);
    fl_core_t *core;
    fl_seq_t *seq;
    fl_sbc_display_t *disp;
    uint32_t p, pl;
    int ok = 1;
    uint64_t luma_sum = 0u;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    seq = fl_seq_create(sr, 0xD24D0001u);
    disp = fl_sbc_display_create(FL_UI_WIDTH, FL_UI_HEIGHT, NULL);
    if (core == NULL || seq == NULL || disp == NULL) {
        ok = 0;
    } else {
        (void)fl_preset_apply(core, 960u); /* TERRAIN-2D */
        for (pl = 0u; pl < (uint32_t)FL_UI_PAL_COUNT; ++pl) {
            fl_sbc_display_set_palette(disp, (fl_ui_palette_t)pl);
            for (p = 0u; p < (uint32_t)FL_UI_PAGE_COUNT; ++p) {
                fl_sbc_display_set_page(disp, (fl_ui_page_t)p);
                if (!fl_sbc_display_render_frame(disp, core, seq) ||
                    fl_sbc_display_last_cmd_count(disp) < 10u) {
                    ok = 0;
                }
            }
        }
        (void)fl_sbc_display_inject_touch(disp, core, seq, FL_UI_TOUCH_DOWN, 220.0f, 22.0f);
        (void)fl_sbc_display_inject_touch(disp, core, seq, FL_UI_TOUCH_UP, 220.0f, 22.0f);
        fl_sbc_display_inject_encoder(disp, core, seq, 8u, 2, 0);
        fl_sbc_display_set_palette(disp, (fl_ui_palette_t)(pal % (uint32_t)FL_UI_PAL_COUNT));
        fl_sbc_display_set_page(disp, (fl_ui_page_t)(page % (uint32_t)FL_UI_PAGE_COUNT));
        if (!fl_sbc_display_render_frame(disp, core, seq)) { ok = 0; }
        {
            const uint8_t *px = fl_sbc_display_rgba(disp);
            uint32_t i, total = fl_sbc_display_width(disp) * fl_sbc_display_height(disp);
            for (i = 0u; i < total; ++i) {
                luma_sum += (uint64_t)px[(size_t)i * 4u] + px[(size_t)i * 4u + 1u] + px[(size_t)i * 4u + 2u];
            }
            if (luma_sum == 0u || px[3] != 255u) { ok = 0; }
        }
        if (ppm_path != NULL) {
            if (!fl_sbc_display_write_ppm(disp, ppm_path)) { ok = 0; }
        }
        printf("fl_sbc_host drm-self-test: backend=%s %ux%u cmds=%u ok=%d\n",
               fl_sbc_display_backend_name(disp), fl_sbc_display_width(disp),
               fl_sbc_display_height(disp), fl_sbc_display_last_cmd_count(disp), ok);
    }
    fl_sbc_display_destroy(disp);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    double sr = 48000.0;
    double duration_s = 2.0;
    uint32_t preset_idx = 0u;
    int engine_override = -1;
    uint32_t gen_algo = (uint32_t)FL_GEN_ALGO_FL_PAT_V2;
    uint32_t tuning_preset = (uint32_t)FL_TUNING_12TET;
    float bpm = 120.0f;
    const char *wav_path = NULL;
    const char *ppm_path = NULL;
    uint32_t ui_page = 0u;
    uint32_t ui_pal = 0u;
    int run_drm = 0;
    int i;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--self-test") == 0 || strcmp(argv[i], "--hw-panel-test") == 0) {
            return run_self_test(sr);
        } else if (strcmp(argv[i], "--ui-self-test") == 0) {
            return run_ui_self_test(sr);
        } else if (strcmp(argv[i], "--drm-self-test") == 0) {
            run_drm = 1;
        } else if (strcmp(argv[i], "--render-ui-ppm") == 0 && i + 1 < argc) {
            ppm_path = argv[++i];
            run_drm = 1;
        } else if (strcmp(argv[i], "--ui-page") == 0 && i + 1 < argc) {
            ui_page = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--ui-palette") == 0 && i + 1 < argc) {
            ui_pal = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--list-engines") == 0) {
            const fl_engine_vtable_t *const *list = NULL;
            uint32_t count = fl_engines_get_registry(&list);
            uint32_t e;
            for (e = 0u; e < count; ++e) {
                printf("%2u: %s\n", e, list[e]->name);
            }
            return 0;
        } else if (strcmp(argv[i], "--list-presets") == 0) {
            uint32_t p;
            for (p = 0u; p < fl_preset_count(); ++p) {
                const fl_preset_t *pr = fl_preset_get(p);
                if (pr != NULL) {
                    printf("%3u: [E%02u] %s\n", p, pr->engine_id, pr->name);
                }
            }
            return 0;
        } else if (strcmp(argv[i], "--preset") == 0 && i + 1 < argc) {
            preset_idx = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--engine") == 0 && i + 1 < argc) {
            engine_override = (int)strtol(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--bpm") == 0 && i + 1 < argc) {
            bpm = (float)atof(argv[++i]);
        } else if (strcmp(argv[i], "--gen") == 0 && i + 1 < argc) {
            gen_algo = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--tuning") == 0 && i + 1 < argc) {
            tuning_preset = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--duration") == 0 && i + 1 < argc) {
            duration_s = atof(argv[++i]);
        } else if (strcmp(argv[i], "--sample-rate") == 0 && i + 1 < argc) {
            sr = atof(argv[++i]);
        } else if (strcmp(argv[i], "--render-wav") == 0 && i + 1 < argc) {
            wav_path = argv[++i];
        }
    }

    if (run_drm) {
        return run_drm_self_test(sr, ppm_path, ui_page, ui_pal);
    }
    if (duration_s < 0.1) { duration_s = 0.1; }
    if (duration_s > 60.0) { duration_s = 60.0; }
    if (sr < 8000.0 || sr > 192000.0) { sr = 48000.0; }

    {
        uint32_t frames_total = (uint32_t)(sr * duration_s);
        float *inter = (float *)calloc((size_t)frames_total * 2u, sizeof(float));
        fl_core_config_t cfg = fl_core_default_config(sr, SBC_BLOCK);
        fl_core_t *core;
        fl_seq_t *seq;
        fl_gen_config_t gcfg;
        float l[SBC_BLOCK], r[SBC_BLOCK];
        uint32_t pos = 0u;
        int ok = 1;

        fl_engines_attach_config(&cfg);
        core = fl_core_create(&cfg);
        seq = fl_seq_create(sr, 0x20264200u);
        if (inter == NULL || core == NULL || seq == NULL) {
            free(inter);
            fl_seq_destroy(seq);
            fl_core_destroy(core);
            return 1;
        }

        (void)fl_preset_apply(core, preset_idx);
        if (engine_override >= 0) {
            fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)engine_override);
        }
        (void)fl_core_set_tuning_preset(core, (fl_tuning_preset_t)tuning_preset, 69u, 440.0f);
        fl_gen_config_default(&gcfg, (fl_gen_algo_t)(gen_algo % (uint32_t)FL_GEN_ALGO_COUNT));
        gcfg.length = 64u;
        (void)fl_gen_generate_track(seq, 0u, &gcfg);
        fl_seq_set_bpm(seq, bpm);
        fl_seq_set_playing(seq, 1, core);

        while (pos < frames_total) {
            uint32_t n = frames_total - pos;
            uint32_t k;
            if (n > SBC_BLOCK) { n = SBC_BLOCK; }
            fl_seq_process_block(seq, core, n);
            fl_core_process(core, l, r, n);
            for (k = 0u; k < n; ++k) {
                inter[(pos + k) * 2u] = l[k];
                inter[(pos + k) * 2u + 1u] = r[k];
            }
            pos += n;
        }
        fl_seq_set_playing(seq, 0, core);

        if (wav_path != NULL) {
            ok = write_wav_stereo16(wav_path, (uint32_t)sr, inter, frames_total);
            printf("%s: %s (%u frames @ %.0f Hz)\n",
                   ok ? "Wrote WAV" : "ERROR writing WAV", wav_path, frames_total, sr);
        } else {
            printf("Rendered %u frames @ %.0f Hz (preset=%u notes=%llu). Use --render-wav <file>.\n",
                   frames_total, sr, preset_idx, (unsigned long long)fl_seq_notes_triggered(seq));
        }

        free(inter);
        fl_seq_destroy(seq);
        fl_core_destroy(core);
        return ok ? 0 : 1;
    }
}
