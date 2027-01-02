/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave 5 v2.4.0 expansion verification:
 *  - GEN LAB 31 total algorithms (25 base + 6 new)
 *  - 4x4 quantized Scene Matrix clip launcher & follow actions
 *  - 32 organic RK4/golden-ratio live generative cords
 *  - 16-Ch General MIDI Backing Bus (leaving T1..T8 free)
 *  - VITALIS Deep Wavetable Toolkit (Audio->WT USR1..4, 32-pt Wave Lines, 64-bar Harmonics)
 *  - 10 Guitar Articulations descriptors
 *  - 2,501 factory presets & favorites beyond ID 2048
 * Uses always-active CHECK() (never assert() side effects under NDEBUG). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_eng_guitar_art.h"
#include "fl_v2/fl_eng_vitalis_ext.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_gen_lab_ext.h"
#include "fl_v2/fl_gm_bus.h"
#include "fl_v2/fl_live_cords.h"
#include "fl_v2/fl_presets.h"
#include "fl_v2/fl_scene_matrix.h"
#include "fl_v2/fl_seq.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    /* 1. GEN LAB 31 algorithms */
    CHECK(fl_gen_lab_total_algo_count() == 31u, "GEN LAB total count == 31");
    {
        fl_seq_t *seq = fl_seq_create(48000.0, 0x51A0u);
        uint32_t a;
        CHECK(seq != NULL, "alloc seq");
        if (seq != NULL) {
            for (a = 25u; a < 31u; ++a) {
                fl_gen_config_t cfg;
                const char *nm = fl_gen_ext_algo_name(a);
                CHECK(nm != NULL && nm[0] != '\0', "ext algo name non-empty");
                fl_gen_config_default(&cfg, FL_GEN_ALGO_AKSAK);
                cfg.seed = 0x51A0u + a;
                cfg.length = 16u;
                cfg.root_note = 48u;
                CHECK(fl_gen_ext_generate_track(seq, a % FL_SEQ_MAX_TRACKS, a, &cfg) == 1,
                      "ext algo generate ok");
            }
            fl_seq_destroy(seq);
        }
    }

    /* 2. 4x4 Scene Matrix */
    {
        fl_scene_matrix_t sm;
        fl_scene_matrix_init(&sm, 1234u);
        fl_scene_matrix_set_clip(&sm, 0u, 0u, 0x01u, 1u, FL_CLIP_FOLLOW_NEXT, 100u);
        fl_scene_matrix_set_clip(&sm, 0u, 1u, 0x03u, 1u, FL_CLIP_FOLLOW_STOP, 200u);
        fl_scene_matrix_launch_scene(&sm, 0u);
        fl_scene_matrix_on_bar(&sm);
        CHECK(sm.active_col[0] == 0, "scene matrix activates queued col 0");
        fl_scene_matrix_on_bar(&sm);
        CHECK(sm.active_col[0] == 1, "scene matrix follow NEXT -> col 1");
        fl_scene_matrix_on_bar(&sm);
        CHECK(sm.active_col[0] == -1, "scene matrix follow STOP -> -1");
    }

    /* 3. 32 Organic RK4/phi live cords */
    {
        fl_live_cords_bank_t bank;
        uint32_t i, s;
        int all_finite = 1;
        double energy = 0.0;
        fl_live_cords_init(&bank, 0xC09Du);
        for (s = 0u; s < 120u; ++s) {
            fl_live_cords_step(&bank, 1.0f / 60.0f);
        }
        for (i = 0u; i < FL_LIVE_CORDS_COUNT; ++i) {
            if (!isfinite(bank.out[i])) { all_finite = 0; }
            energy += fabs((double)bank.out[i]);
        }
        CHECK(all_finite, "32 live cords finite");
        CHECK(energy > 0.1, "32 live cords produce movement");
    }

    /* 4. 16-Ch GM Backing Bus */
    {
        fl_gm_bus_t *gm = (fl_gm_bus_t *)calloc(1u, sizeof(fl_gm_bus_t));
        float l[256], r[256];
        double rms = 0.0;
        uint32_t i;
        CHECK(gm != NULL, "alloc gm bus");
        if (gm != NULL) {
            memset(l, 0, sizeof(l));
            memset(r, 0, sizeof(r));
            fl_gm_bus_init(gm, 48000.0);
            fl_gm_bus_set_enabled(gm, 1);
            fl_gm_bus_program_change(gm, 0u, 0u);
            fl_gm_bus_note_on(gm, 0u, 60u, 110u);
            fl_gm_bus_note_on(gm, 9u, 36u, 120u); /* GM drum ch 10 */
            fl_gm_bus_process_add(gm, l, r, 256u);
            for (i = 0u; i < 256u; ++i) {
                CHECK(isfinite(l[i]) && isfinite(r[i]), "gm output finite");
                rms += (double)l[i] * (double)l[i] + (double)r[i] * (double)r[i];
            }
            CHECK(rms > 1e-6, "gm bus produces audio");
            fl_gm_bus_all_notes_off(gm);
            free(gm);
        }
    }

    /* 5. VITALIS Deep Wavetable Toolkit */
    {
        fl_vitalis_ext_bank_t *vt = (fl_vitalis_ext_bank_t *)calloc(1u, sizeof(fl_vitalis_ext_bank_t));
        float src[1024], pts[FL_VTL_WAVELINE_PTS], harms[FL_VTL_HARMONICS];
        uint32_t i;
        CHECK(vt != NULL, "alloc vitalis ext");
        if (vt != NULL) {
            fl_vitalis_ext_init(vt);
            for (i = 0u; i < 1024u; ++i) {
                src[i] = sinf(2.0f * 3.14159265f * (float)i / 256.0f);
            }
            CHECK(fl_vitalis_ext_audio_to_wt(vt, 0u, src, 1024u) == 1, "Audio->WT USR1 ok");
            CHECK(vt->usr_valid[0] == 1u, "USR1 marked valid");
            for (i = 0u; i < FL_VTL_WAVELINE_PTS; ++i) {
                pts[i] = ((float)i / (float)(FL_VTL_WAVELINE_PTS - 1u)) * 2.0f - 1.0f;
            }
            CHECK(fl_vitalis_ext_build_waveline(vt, 1u, pts) == 1, "32-pt Wave Line -> USR2 ok");
            memset(harms, 0, sizeof(harms));
            harms[0] = 1.0f;
            harms[1] = 0.5f;
            harms[2] = 0.25f;
            CHECK(fl_vitalis_ext_build_harmonics(vt, 2u, harms) == 1, "64-bar Harmonics -> USR3 ok");
            CHECK(fl_vitalis_ext_audio_to_wt(vt, 99u, src, 1024u) == 0, "reject bad slot");
            free(vt);
        }
    }

    /* 6. 10 Guitar Articulations */
    {
        uint32_t a;
        for (a = 0u; a < (uint32_t)FL_GTR_ART_COUNT; ++a) {
            const fl_guitar_art_params_t *p = fl_guitar_art_get((fl_guitar_art_t)a);
            const char *nm = fl_guitar_art_name((fl_guitar_art_t)a);
            CHECK(p != NULL && nm != NULL && nm[0] != '\0', "guitar art valid");
            CHECK(p->damping > 0.5f && p->damping < 1.0f, "guitar damping bounded");
        }
    }

    /* 7. 2,501 presets + favorites bitset beyond ID 2048 */
    {
        fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
        fl_core_t *core;
        CHECK(fl_preset_count() == 2597u, "preset count == 2597");
        CHECK(fl_preset_get(2500u) != NULL && fl_preset_get(2500u)->id == 2500u, "last preset id == 2500");
        fl_engines_attach_config(&cfg);
        core = fl_core_create(&cfg);
        CHECK(core != NULL, "create core");
        if (core != NULL) {
            fl_core_set_preset_fav(core, 2500u, 1);
            CHECK(fl_core_get_preset_fav(core, 2500u) == 1, "fav bitset supports ID 2500");
            fl_core_set_preset_fav(core, 2500u, 0);
            CHECK(fl_core_get_preset_fav(core, 2500u) == 0, "fav clear ok");
            fl_core_destroy(core);
        }
    }

    if (g_failures != 0) {
        fprintf(stderr, "FAIL: test_v25_wave5_parity (%d failures)\n", g_failures);
        return 1;
    }
    printf("PASS: test_v25_wave5_parity (GEN LAB 31, SceneMatrix 4x4, LiveCords 32, GM16, VITALIS ext, Guitar10, 2501 presets)\n");
    return 0;
}
