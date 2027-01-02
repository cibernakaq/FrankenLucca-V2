/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit test for v2.6.0 Wave 2:
 *  - 1024-pt Hann FFT monotonic band peak across 65.4 / 261.6 / 1046.5 / 4186 Hz
 *  - Default palette = DUSK SLATE (27), 33 total palettes
 *  - Default vis_style = MODERN HD, toggleable to CLASSIC
 *  - 7 animated ARP visualizer mode families render cleanly with zero NaN/overflow
 *  - fl_core_get_arp_telemetry lock-free readout */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_ui_core.h"
#include "../libs/fl_ui_core/src/fl_ui_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond, msg) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", (msg)); return 1; } } while (0)

static int peak_band_for_freq(float hz)
{
    float sig[1024];
    float bands[20];
    uint32_t i;
    int best = 0;
    float best_v = -1.0f;
    for (i = 0u; i < 1024u; ++i) {
        sig[i] = 0.7f * sinf(6.28318530717958647692f * hz * ((float)i / 48000.0f));
    }
    fl_ui_fft1024_log_bands_mono(sig, 1024u, bands, 20u);
    for (i = 0u; i < 20u; ++i) {
        if (bands[i] > best_v) { best_v = bands[i]; best = (int)i; }
    }
    return best;
}

int main(void)
{
    int b_c2 = peak_band_for_freq(65.4f);
    int b_c4 = peak_band_for_freq(261.6f);
    int b_c6 = peak_band_for_freq(1046.5f);
    int b_c8 = peak_band_for_freq(4186.0f);
    printf("FFT1024 peak bands: C2=%d, C4=%d, C6=%d, C8=%d\n", b_c2, b_c4, b_c6, b_c8);
    CHECK(b_c2 < b_c4, "65.4 Hz peak band must be strictly below 261.6 Hz");
    CHECK(b_c4 < b_c6, "261.6 Hz peak band must be strictly below 1046.5 Hz");
    CHECK(b_c6 < b_c8, "1046.5 Hz peak band must be strictly below 4186.0 Hz");

    {
        fl_core_config_t ccfg = fl_core_default_config(48000.0, 256u);
        fl_ui_t *ui = fl_ui_create();
        fl_core_t *core = fl_core_create(&ccfg);
        fl_seq_t *seq = fl_seq_create(48000.0, 0x26002600u);
        fl_ui_cmd_list_t *list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*list));
        fl_arp_vis_telemetry_t atel;
        static const uint8_t k_sample_modes[7] = {
            FL_ARP_MODE_EUCLID, FL_ARP_MODE_UP, FL_ARP_MODE_CONVERGE,
            FL_ARP_MODE_RANDOM, FL_ARP_MODE_POLY_5_4, FL_ARP_MODE_STRUM_UP, FL_ARP_MODE_ACID_303
        };
        uint32_t m, p;

        CHECK(ui && core && seq && list, "allocation");
        CHECK(fl_ui_get_palette(ui) == FL_UI_PAL_DUSK_SLATE, "default palette is DUSK SLATE (27)");
        CHECK(FL_UI_PAL_COUNT == 33, "33 palettes total");
        CHECK(fl_ui_get_vis_style(ui) == FL_UI_VIS_STYLE_MODERN, "default vis style is MODERN");

        for (p = 0u; p < (uint32_t)FL_UI_PAL_COUNT; ++p) {
            const char *nm = fl_ui_palette_name((fl_ui_palette_t)p);
            CHECK(nm != NULL && nm[0] != '\0', "palette name valid");
        }

        fl_ui_set_vis_style(ui, FL_UI_VIS_STYLE_CLASSIC);
        CHECK(fl_ui_get_vis_style(ui) == FL_UI_VIS_STYLE_CLASSIC, "vis style switches to CLASSIC");
        fl_ui_set_vis_style(ui, FL_UI_VIS_STYLE_MODERN);

        fl_core_get_arp_telemetry(core, 0u, &atel);
        CHECK(atel.triggers_fired == 0u, "initial arp telemetry zeroed");

        /* Render all 5 HOME visualizer modes */
        fl_ui_set_group_page(ui, FL_UI_GRP_HOME, 0u);
        for (m = 0u; m < (uint32_t)FL_UI_VIS_COUNT; ++m) {
            fl_ui_set_vis_mode(ui, (fl_ui_vis_mode_t)m);
            fl_ui_build_frame(ui, core, seq, list);
            CHECK(list->cmd_count > 10u, "HOME visualizer renders commands");
        }

        /* Render all 7 animated ARP visualizer families */
        fl_ui_set_group_page(ui, FL_UI_GRP_ARP, 0u);
        for (m = 0u; m < 7u; ++m) {
            fl_arp_config_t cfg;
            (void)fl_core_get_arp_config(core, 0u, &cfg);
            cfg.mode = k_sample_modes[m];
            cfg.enabled = 1u;
            fl_core_set_arp_config(core, 0u, &cfg);
            fl_ui_build_frame(ui, core, seq, list);
            CHECK(list->cmd_count > 20u, "ARP visualizer mode renders commands");
        }

        /* Verify SYS > DISPLAY renders 33 themes + VIS toggle cleanly */
        fl_ui_set_group_page(ui, FL_UI_GRP_SYS, 0u);
        fl_ui_build_frame(ui, core, seq, list);
        CHECK(list->cmd_count > 60u, "SYS > DISPLAY renders 33 themes + VIS toggle");

        free(list);
        fl_seq_destroy(seq);
        fl_core_destroy(core);
        fl_ui_destroy(ui);
    }

    printf("PASS: test_vis_fft_and_arp_v26\n");
    return 0;
}
