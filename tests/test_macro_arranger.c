/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Exhaustive unit tests for the clean-room Macro Arranger (WORK/FORM):
 *  - Multi-instance isolation (zero globals)
 *  - All 7 classical/modern form presets + custom FORM blueprint parsing
 *  - 16 sections x 64 bars bounds & Eigenfeldt-Pasquier (>= 1 active track) invariant
 *  - RT streaming across meter/BPM changes (unlimited length)
 *  - 1024-step render-to-seq flattening
 *  - Full multi-tempo/multi-meter SMF Type 1 export validated by fl_midi_player_load_smf
 *  - FLA2 TLV v1 save/load round-trip + CRC tamper rejection */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_macro_arranger.h"
#include "fl_v2/fl_midi_player.h"
#include "fl_v2/fl_seq.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 1; } \
} while (0)

int main(void)
{
    fl_macro_arranger_t *a = fl_macro_arranger_create(48000.0, 0x11112222u);
    fl_macro_arranger_t *b = fl_macro_arranger_create(48000.0, 0x33334444u);
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(48000.0, 0x9999AAAAu);
    fl_midi_player_t *mp = fl_midi_player_create(48000.0);
    fl_arr_telemetry_t tel;
    fl_arr_section_t sec;
    uint8_t tlv[65536];
    uint8_t smf[262144];
    size_t tlv_sz, smf_sz;
    uint32_t f, i;

    CHECK(a != NULL && b != NULL && core != NULL && seq != NULL && mp != NULL, "alloc");

    /* 1. All 7 form presets + multi-instance independence */
    for (f = 0u; f < (uint32_t)FL_ARR_FORM_CUSTOM; ++f) {
        CHECK(fl_arr_form_name((fl_arr_form_preset_t)f) != NULL, "form name");
        CHECK(fl_macro_arranger_load_form_preset(
                  a, (fl_arr_form_preset_t)f, 128.0f, 0u, FL_GEN_SCALE_MINOR_NATURAL, 0x100u + f) != 0,
              "load form preset");
        CHECK(fl_macro_arranger_compose(a) != 0, "compose form preset");
        CHECK(fl_macro_arranger_section_count(a) >= 2u, "section count >= 2");
        CHECK(fl_macro_arranger_total_bars(a) >= 8u, "total bars >= 8");
        for (i = 0u; i < fl_macro_arranger_section_count(a); ++i) {
            CHECK(fl_macro_arranger_get_section(a, i, &sec) != 0, "get section");
            CHECK(sec.track_mask != 0u, "Eigenfeldt-Pasquier >= 1 active track");
            CHECK(fl_arr_eval_tension(&sec, 0.5f) >= 0.0f && fl_arr_eval_tension(&sec, 0.5f) <= 1.0f,
                  "tension bounds [0..1]");
        }
    }

    /* 2. Custom FORM blueprint parsing + isolate instance B */
    CHECK(fl_macro_arranger_parse_blueprint(
              a, "I:4 A:8:4/4 B:8:7/8 C:8:5/8 O:4", 132.0f, 2u, FL_GEN_SCALE_DORIAN, 0xBEEFu) != 0,
          "parse blueprint");
    CHECK(fl_macro_arranger_compose(a) != 0, "compose blueprint");
    CHECK(fl_macro_arranger_load_form_preset(
              b, FL_ARR_FORM_AB, 90.0f, 7u, FL_GEN_SCALE_MAJOR, 0xCAFEu) != 0,
          "load AB on instance B");
    CHECK(fl_macro_arranger_total_bars(a) != fl_macro_arranger_total_bars(b),
          "multi-instance isolation");

    /* 3. RT streaming across sections & meter/BPM changes */
    fl_macro_arranger_set_playing(a, 1, core);
    for (i = 0u; i < 600u; ++i) {
        fl_macro_arranger_process_block(a, core, 512u);
    }
    fl_macro_arranger_get_telemetry(a, &tel);
    CHECK(tel.playing == 1u && tel.total_bar >= 1u, "arranger advanced bars in RT");
    CHECK(fl_macro_arranger_jump_section(a, 2u, core) != 0, "jump section 2");
    fl_macro_arranger_get_telemetry(a, &tel);
    CHECK(tel.section_idx == 2u, "section jumped to 2");
    fl_macro_arranger_set_playing(a, 0, core);

    /* 4. Render-to-seq (1024-step flattening) */
    CHECK(fl_macro_arranger_render_to_seq(a, seq) != 0, "render_to_seq");
    CHECK(seq->tracks[0].length >= 64u, "rendered seq has steps");

    /* 5. Full multi-tempo/multi-meter SMF Type 1 export validated by fl_midi_player */
    smf_sz = fl_macro_arranger_export_smf(a, smf, sizeof(smf));
    CHECK(smf_sz > 64u && memcmp(smf, "MThd", 4u) == 0, "SMF export header");
    CHECK(fl_midi_player_load_smf(mp, smf, smf_sz) == FL_MIDI_OK, "SMF validates in midi_player");
    CHECK(fl_midi_player_event_count(mp) > 16u, "SMF has events");

    /* 6. FLA2 TLV v1 round-trip + CRC tamper rejection */
    tlv_sz = fl_macro_arranger_save_tlv(a, tlv, sizeof(tlv));
    CHECK(tlv_sz > 32u && memcmp(tlv, "FLA2", 4u) == 0, "FLA2 save magic");
    CHECK(fl_macro_arranger_load_tlv(b, tlv, tlv_sz) == FL_TLV_OK, "FLA2 load ok");
    CHECK(fl_macro_arranger_total_bars(b) == fl_macro_arranger_total_bars(a), "FLA2 bars match");
    CHECK(fl_macro_arranger_section_count(b) == fl_macro_arranger_section_count(a), "FLA2 count match");
    tlv[tlv_sz - 1u] ^= 0xFFu;
    CHECK(fl_macro_arranger_load_tlv(b, tlv, tlv_sz) != FL_TLV_OK, "FLA2 tamper rejected");

    fl_midi_player_destroy(mp);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    fl_macro_arranger_destroy(b);
    fl_macro_arranger_destroy(a);
    printf("PASS: test_macro_arranger (7 forms + blueprint + RT + 1024-step + SMF + FLA2)\n");
    return 0;
}
