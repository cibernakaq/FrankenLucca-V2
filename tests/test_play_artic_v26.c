/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit test for v2.6.0 Wave 3: 14 string articulations, C1-C#2 keyswitches,
 * AT->Palm Mute, MW->Pinch Harmonic, Note Repeat timing, 2 ms Flam,
 * HH Choke (MIDI 42->46), and FLV2 TLV round-trip persistence. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_eng_guitar_art.h"
#include "fl_v2/fl_play_artic.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond, msg) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", (msg)); return 1; } } while (0)

int main(void)
{
    uint32_t i;
    fl_core_config_t ccfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&ccfg);
    fl_play_artic_cfg_t cfg, back;
    float out_l[256], out_r[256];
    uint8_t tlv[8192];
    size_t n_tlv;
    CHECK(core != NULL, "fl_core_create");

    /* 1. Verify all 14 guitar/string articulations & descriptors */
    CHECK(FL_GTR_ART_COUNT == 14, "14 guitar/string articulations");
    for (i = 0u; i < (uint32_t)FL_GTR_ART_COUNT; ++i) {
        const fl_guitar_art_params_t *p = fl_guitar_art_get((fl_guitar_art_t)i);
        CHECK(p != NULL && p->label != NULL && p->label[0] != '\0', "valid articulation label");
        CHECK(isfinite(p->damping) && p->damping > 0.8f && p->damping < 1.0f, "damping bounds");
    }

    /* 2. Verify Note Repeat period math (1/16 @ 120 BPM @ 48 kHz = 6000 samples) */
    CHECK(fl_note_repeat_period_samples(FL_NR_OFF, 120.0f, 48000.0) == 0u, "NR OFF = 0");
    CHECK(fl_note_repeat_period_samples(FL_NR_1_16, 120.0f, 48000.0) == 6000u, "NR 1/16 @120 = 6000");

    /* 3. Set custom config, verify TLV round-trip */
    fl_play_artic_default(&cfg);
    cfg.string_art = (uint8_t)FL_GTR_RASGUEO;
    cfg.keyswitch_en = 1u;
    cfg.at_palm_mute = 1u;
    cfg.mw_pinch_hrm = 1u;
    cfg.note_repeat_div = (uint8_t)FL_NR_1_16;
    cfg.flam_en = 1u;
    cfg.hh_choke_en = 1u;
    cfg.pad_16lvl_en = 1u;
    cfg.choke_group = 2u;
    cfg.strike_pos = 0.72f;
    CHECK(fl_core_set_play_artic(core, 0u, &cfg) == 1, "set play_artic");
    n_tlv = fl_core_save_state(core, tlv, sizeof(tlv));
    CHECK(n_tlv > 32u, "TLV save");

    fl_play_artic_default(&back);
    CHECK(fl_core_set_play_artic(core, 0u, &back) == 1, "reset play_artic");
    CHECK(fl_core_load_state(core, tlv, n_tlv) == FL_TLV_OK, "TLV load");
    CHECK(fl_core_get_play_artic(core, 0u, &back) == 1, "get play_artic");
    CHECK(back.string_art == (uint8_t)FL_GTR_RASGUEO, "TLV restores string_art");
    CHECK(back.keyswitch_en == 1u && back.flam_en == 1u && back.note_repeat_div == (uint8_t)FL_NR_1_16, "TLV restores flags");
    CHECK(fabsf(back.strike_pos - 0.72f) < 1e-4f, "TLV restores strike_pos");

    /* 4. Exercise RT audio with Keyswitch, HH Choke (42->46), 2 ms Flam & Note Repeat */
    fl_core_note_on(core, 24u + (uint8_t)FL_GTR_HARMONIC, 110u); /* C1+2 keyswitch -> HARMONIC */
    fl_core_process(core, out_l, out_r, 256u);
    fl_core_note_on(core, FL_MIDI_HH_OPEN, 100u);
    fl_core_process(core, out_l, out_r, 256u);
    fl_core_note_on(core, FL_MIDI_HH_CLOSED, 115u); /* Chokes open HH + triggers 2 ms Flam */
    for (i = 0u; i < 4u; ++i) {
        fl_core_process(core, out_l, out_r, 256u);
        CHECK(isfinite(out_l[128]) && isfinite(out_r[128]), "finite audio under flam/choke/NR");
    }
    fl_core_note_off(core, FL_MIDI_HH_CLOSED);

    /* 5. v2.6.1: auto-activation by canonical engine family */
    fl_play_artic_auto_for_engine(76u, &cfg); /* STRING-BBD */
    CHECK(cfg.string_art == 0u && cfg.at_palm_mute == 1u && cfg.mw_pinch_hrm == 1u, "auto string artic");
    fl_play_artic_auto_for_engine(74u, &cfg); /* X0X-KIT */
    CHECK(cfg.string_art == 0u && cfg.hh_choke_en == 1u && cfg.choke_group == 1u, "auto perc artic");

    fl_core_destroy(core);
    printf("PASS: test_play_artic_v26\n");
    return 0;
}
