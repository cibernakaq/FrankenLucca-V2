/* SPDX-License-Identifier: Apache-2.0 */
/* Multi-instance verification test for WebAssembly /demo/ V2 C ABI bridge. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fl_wasm_demo_api.h"

static int g_failures = 0;

#define CHECK(cond, msg)                                                      \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
            g_failures++;                                                     \
        }                                                                     \
    } while (0)

int main(void)
{
    static const char *k_scl =
        "! slendro.scl\nSlendro 5\n5\n!\n240.0\n480.0\n720.0\n960.0\n2/1\n";
    fl_demo_ctx_t *a = fl_demo_create(48000.0);
    fl_demo_ctx_t *b = fl_demo_create(48000.0);
    float buf_a[256 * 2];
    float buf_b[256 * 2];
    double e_a = 0.0;
    double e_b = 0.0;
    int finite_ok = 1;
    uint32_t blk, i;

    CHECK(a != NULL && b != NULL, "fl_demo_create x2");
    if (a == NULL || b == NULL) {
        fl_demo_destroy(a);
        fl_demo_destroy(b);
        return 1;
    }

    CHECK(fl_demo_engine_count(a) == 78u, "78 engines exposed");
    CHECK(fl_demo_preset_count() == 2501u, "2501 presets exposed");
    CHECK(strlen(fl_demo_engine_name(a, 16u)) > 0u, "TZFM-LPG name non-empty");
    CHECK(strlen(fl_demo_engine_name(a, 55u)) > 0u, "CHORD-MEM name non-empty");
    CHECK(strlen(fl_demo_engine_family(48u)) > 0u, "TERRAIN-2D family non-empty");
    CHECK(strlen(fl_demo_engine_macro_name(49u, 0u)) > 0u, "SUPERSAW-7 macro 0 non-empty");
    CHECK(strlen(fl_demo_engine_name(a, 56u)) > 0u, "TIDAL-DS name non-empty");
    CHECK(strlen(fl_demo_preset_name(1183u)) > 0u, "preset 1183 name non-empty");
    CHECK(fl_demo_meta_preset_count() == 16u, "16 meta-presets exposed");
    CHECK(strlen(fl_demo_meta_preset_name(0u)) > 0u, "meta-preset 0 name non-empty");
    CHECK(fl_demo_apply_meta_preset(a, 0u) == 1, "apply meta-preset 0");
    fl_demo_mutate(a, 0xBEEFu);
    CHECK(fl_demo_undo(a) == 1, "undo mutate ok");
    fl_demo_seq_set_fill(a, 1);
    {
        uint8_t *rgba = (uint8_t *)calloc(480u * 300u * 4u, 1u);
        CHECK(rgba != NULL, "alloc rgba");
        fl_demo_ui_set_palette(a, 1u);
        fl_demo_ui_set_page(a, 1u);
        (void)fl_demo_ui_touch(a, 0u, 220.0f, 22.0f);
        fl_demo_ui_encoder(a, 0u, 2, 0);
        CHECK(fl_demo_ui_render_rgba(a, rgba, 480u, 300u) > 10u, "ui render rgba cmds > 10");
        CHECK(rgba[3] == 255u, "ui render alpha opaque");
        free(rgba);
    }

    CHECK(fl_demo_apply_preset(a, 322u), "apply TZFM-LPG preset");
    CHECK(fl_demo_apply_preset(b, 384u), "apply SWARM-3D preset");
    CHECK(fl_demo_gen_track(a, 0u, 1u, 1234u, 16u, 8u), "gen FL-PAT v2 on A");
    CHECK(fl_demo_gen_track(b, 0u, 6u, 5678u, 64u, 2u), "gen Tonnetz on B");
    CHECK(fl_demo_set_tuning_preset(a, 1u, 440.0f), "Just 5-Limit on A");
    CHECK(fl_demo_load_tuning_scl(b, k_scl, strlen(k_scl), 440.0f), "Scala .scl on B");

    fl_demo_seq_set_bpm(a, 138.0f);
    fl_demo_seq_set_bpm(b, 124.0f);
    fl_demo_seq_set_playing(a, 1);
    fl_demo_seq_set_playing(b, 1);

    for (blk = 0u; blk < 120u; ++blk) {
        fl_demo_process_interleaved(a, buf_a, 256u);
        fl_demo_process_interleaved(b, buf_b, 256u);
        for (i = 0u; i < 256u * 2u; ++i) {
            if (!isfinite(buf_a[i]) || !isfinite(buf_b[i])) {
                finite_ok = 0;
            }
            e_a += (double)buf_a[i] * (double)buf_a[i];
            e_b += (double)buf_b[i] * (double)buf_b[i];
        }
    }

    CHECK(finite_ok, "interleaved audio strictly finite");
    CHECK(sqrt(e_a / (120.0 * 512.0)) > 1e-4, "instance A RMS > 1e-4");
    CHECK(sqrt(e_b / (120.0 * 512.0)) > 1e-4, "instance B RMS > 1e-4");
    CHECK(isfinite(fl_demo_get_momentary_lufs(a)), "LUFS finite");
    CHECK(isfinite(fl_demo_get_true_peak_db(a)), "TP finite");

    /* v2.2.0: Live Gen WASM bridge */
    CHECK(fl_demo_live_gen_apply(a, 2u, 0.35f, 1) == 1, "live_gen apply ok");
    CHECK(fl_demo_live_gen_text_seed(a, "neon horizon pulse", 1, 0xCAFEu) >= 0, "live_gen text_seed ok");
    {
        char uri[1024];
        int n = fl_demo_live_gen_export_uri(a, uri, sizeof(uri));
        CHECK(n > 10 && strncmp(uri, "flmix://", 8u) == 0, "live_gen export flmix:// ok");
        CHECK(fl_demo_live_gen_import_uri(b, uri) == 0, "live_gen import flmix:// ok");
    }

    fl_demo_seq_set_playing(a, 0);
    fl_demo_seq_set_playing(b, 0);
    fl_demo_destroy(a);
    fl_demo_destroy(b);

    if (g_failures != 0) {
        fprintf(stderr, "test_wasm_demo_api FAILED (%d failure(s))\n", g_failures);
        return 1;
    }
    printf("test_wasm_demo_api PASS\n");
    return 0;
}
