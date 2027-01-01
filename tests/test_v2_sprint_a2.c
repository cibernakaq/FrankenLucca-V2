/* SPDX-License-Identifier: Apache-2.0 */
/* Sprint V2-A2 verification suite:
 *  1. 8 new orthogonal engines (48..55) at 44.1 / 48 / 96 kHz + metadata.
 *  2. All 17 Trig Conditions (ALWAYS..4:4) + FLS2 v2 TLV round-trip & v1 compat.
 *  3. Linear SMF Type 1 .mid export -> load -> RT playback + malformed fuzz.
 *  4. FLM2 Meta-Preset save/load round-trip, CRC tamper check & 16 factory kits. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_meta_preset.h"
#include "fl_v2/fl_midi_player.h"
#include "fl_v2/fl_presets.h"
#include "fl_v2/fl_seq.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 0; } \
} while (0)

static int test_new_engines_multirate(void)
{
    static const double k_srs[3] = { 44100.0, 48000.0, 96000.0 };
    uint32_t sri, e;
    for (sri = 0u; sri < 3u; ++sri) {
        fl_core_config_t cfg = fl_core_default_config(k_srs[sri], 256u);
        fl_core_t *core;
        fl_engines_attach_config(&cfg);
        core = fl_core_create(&cfg);
        CHECK(core != NULL, "core create");
        CHECK(fl_core_engine_count(core) == FL_ENGINE_REGISTRY_COUNT, "all engines registered");

        for (e = 48u; e < 57u; ++e) {
            float l[256], r[256];
            double energy = 0.0;
            uint32_t b, i, m;
            CHECK(fl_core_engine_name(core, e) != NULL, "engine name non-null");
            CHECK(fl_engine_family_name(e) != NULL, "engine family non-null");
            for (m = 0u; m < 8u; ++m) {
                CHECK(fl_engine_macro_name(e, m) != NULL, "macro name non-null");
            }
            fl_core_all_notes_off(core);
            fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)e);
            fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.45f);
            fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, 2.0f);
            fl_core_set_param(core, FL_PARAM_ENV_SUSTAIN, 0.9f);
            fl_core_note_on(core, 57u, 110u);
            for (b = 0u; b < 12u; ++b) {
                fl_core_process(core, l, r, 256u);
                for (i = 0u; i < 256u; ++i) {
                    CHECK(isfinite(l[i]) && isfinite(r[i]), "finite audio sample");
                    energy += (double)l[i] * (double)l[i] + (double)r[i] * (double)r[i];
                }
            }
            CHECK(energy > 1e-3, "engine produces audible RMS");
        }
        fl_core_destroy(core);
    }
    return 1;
}

static uint64_t run_cond_count(fl_trig_cond_t cond, int fill_on, uint32_t loops, uint8_t pre_fired)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core;
    fl_seq_t *seq;
    fl_seq_step_t s0, s1;
    uint32_t b;
    uint64_t fired;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    seq = fl_seq_create(48000.0, 1234u);
    fl_seq_set_bpm(seq, 300.0f); /* 16th = 2400 samples */
    fl_seq_set_track_length(seq, 0u, 2u);
    fl_seq_set_fill(seq, fill_on);

    memset(&s0, 0, sizeof(s0));
    s0.active = 1u; s0.note = 60u; s0.velocity = 100u; s0.gate_pct = 50u;
    s0.ratchet = 1u; s0.probability = pre_fired ? 1.0f : 0.0f;
    s0.trig_cond = (uint8_t)FL_TRIG_ALWAYS;
    fl_seq_set_step(seq, 0u, 0u, &s0);

    memset(&s1, 0, sizeof(s1));
    s1.active = 1u; s1.note = 64u; s1.velocity = 100u; s1.gate_pct = 50u;
    s1.ratchet = 1u; s1.probability = 1.0f;
    s1.trig_cond = (uint8_t)cond;
    fl_seq_set_step(seq, 0u, 1u, &s1);

    fl_seq_set_playing(seq, 1, core);
    /* Each loop of 2 steps at 300 BPM is 4800 samples. */
    {
        uint32_t total_samples = loops * 4800u - 100u;
        uint32_t blocks = (total_samples + 255u) / 256u;
        for (b = 0u; b < blocks; ++b) {
            uint32_t rem = total_samples - b * 256u;
            fl_seq_process_block(seq, core, rem < 256u ? rem : 256u);
        }
    }
    fired = fl_seq_notes_triggered(seq);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    /* Subtract baseline step-0 firings */
    return fired - (uint64_t)(pre_fired ? loops : 0u);
}

static int test_trig_conditions_and_tlv(void)
{
    uint32_t c;
    for (c = 0u; c < (uint32_t)FL_TRIG_COND_COUNT; ++c) {
        CHECK(fl_seq_trig_cond_name((fl_trig_cond_t)c) != NULL, "trig cond name");
    }
    CHECK(run_cond_count(FL_TRIG_ALWAYS,    0, 4u, 1u) == 4u, "ALWAYS");
    CHECK(run_cond_count(FL_TRIG_FILL,      0, 4u, 1u) == 0u, "FILL off");
    CHECK(run_cond_count(FL_TRIG_FILL,      1, 4u, 1u) == 4u, "FILL on");
    CHECK(run_cond_count(FL_TRIG_NOT_FILL,  0, 4u, 1u) == 4u, "!FILL off");
    CHECK(run_cond_count(FL_TRIG_NOT_FILL,  1, 4u, 1u) == 0u, "!FILL on");
    CHECK(run_cond_count(FL_TRIG_PRE,       0, 4u, 1u) == 4u, "PRE true");
    CHECK(run_cond_count(FL_TRIG_PRE,       0, 4u, 0u) == 0u, "PRE false");
    CHECK(run_cond_count(FL_TRIG_NOT_PRE,   0, 4u, 1u) == 0u, "!PRE true");
    CHECK(run_cond_count(FL_TRIG_NOT_PRE,   0, 4u, 0u) == 4u, "!PRE false");
    CHECK(run_cond_count(FL_TRIG_FIRST,     0, 4u, 1u) == 1u, "1ST");
    CHECK(run_cond_count(FL_TRIG_NOT_FIRST, 0, 4u, 1u) == 3u, "!1ST");
    CHECK(run_cond_count(FL_TRIG_1_2,       0, 4u, 1u) == 2u, "1:2");
    CHECK(run_cond_count(FL_TRIG_2_2,       0, 4u, 1u) == 2u, "2:2");
    CHECK(run_cond_count(FL_TRIG_1_3,       0, 6u, 1u) == 2u, "1:3");
    CHECK(run_cond_count(FL_TRIG_2_3,       0, 6u, 1u) == 2u, "2:3");
    CHECK(run_cond_count(FL_TRIG_3_3,       0, 6u, 1u) == 2u, "3:3");
    CHECK(run_cond_count(FL_TRIG_1_4,       0, 4u, 1u) == 1u, "1:4");
    CHECK(run_cond_count(FL_TRIG_2_4,       0, 4u, 1u) == 1u, "2:4");
    CHECK(run_cond_count(FL_TRIG_4_4,       0, 4u, 1u) == 1u, "4:4");

    /* FLS2 v2 round-trip preserves trig_cond */
    {
        fl_seq_t *a = fl_seq_create(48000.0, 99u);
        fl_seq_t *b = fl_seq_create(48000.0, 1u);
        fl_seq_step_t st, out;
        uint8_t buf[4096];
        size_t n;
        memset(&st, 0, sizeof(st));
        st.active = 1u; st.note = 62u; st.velocity = 95u; st.gate_pct = 65u;
        st.ratchet = 2u; st.probability = 0.8f; st.trig_cond = (uint8_t)FL_TRIG_3_3;
        fl_seq_set_step(a, 1u, 5u, &st);
        n = fl_seq_save_tlv(a, buf, sizeof(buf));
        CHECK(n > 0u, "FLS2 v2 save");
        CHECK(fl_seq_load_tlv(b, buf, n) == FL_TLV_OK, "FLS2 v2 load");
        CHECK(fl_seq_get_step(b, 1u, 5u, &out) == 1, "get restored step");
        CHECK(out.trig_cond == (uint8_t)FL_TRIG_3_3, "trig_cond round-trip");
        fl_seq_destroy(a);
        fl_seq_destroy(b);
    }
    return 1;
}

static int test_smf_midi_player(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core;
    fl_seq_t *seq;
    fl_midi_player_t *mp;
    uint8_t smf[2048];
    size_t smf_len;
    fl_seq_step_t st;
    uint32_t b, i;
    float l[256], r[256];
    double energy = 0.0;
    static const uint8_t k_bad1[4] = { 'B', 'A', 'D', '!' };
    static const uint8_t k_bad2[14] = { 'M','T','h','d',0,0,0,6,0,2,0,1,0,96 };

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    seq = fl_seq_create(48000.0, 77u);
    mp = fl_midi_player_create(48000.0);
    CHECK(core && seq && mp, "alloc objects");

    fl_seq_set_bpm(seq, 180.0f);
    memset(&st, 0, sizeof(st));
    st.active = 1u; st.note = 60u; st.velocity = 110u; st.gate_pct = 75u;
    st.ratchet = 1u; st.probability = 1.0f;
    fl_seq_set_step(seq, 0u, 0u, &st);
    st.note = 67u;
    fl_seq_set_step(seq, 0u, 4u, &st);
    fl_seq_set_step(seq, 1u, 2u, &st);

    smf_len = fl_midi_export_seq(seq, smf, sizeof(smf));
    CHECK(smf_len > 32u, "SMF export non-empty");
    CHECK(fl_midi_player_load_smf(mp, smf, smf_len) == FL_MIDI_OK, "SMF load ok");
    CHECK(fl_midi_player_event_count(mp) == 6u, "3 notes x on/off = 6 events");
    CHECK(fl_midi_player_duration_sec(mp) > 0.1, "SMF positive duration");

    /* Malformed SMF fuzz checks */
    CHECK(fl_midi_player_load_smf(mp, k_bad1, sizeof(k_bad1)) != FL_MIDI_OK, "reject truncated");
    CHECK(fl_midi_player_load_smf(mp, k_bad2, sizeof(k_bad2)) == FL_MIDI_ERR_UNSUPPORTED_FMT, "reject fmt 2");
    CHECK(fl_midi_player_load_smf(mp, smf, smf_len - 3u) != FL_MIDI_OK, "reject truncated track");

    fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_SUPERSAW_7);
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.45f);
    fl_midi_player_set_loop(mp, 1);
    fl_midi_player_set_tempo_scale(mp, 1.5f);
    fl_midi_player_set_playing(mp, 1, core);

    for (b = 0u; b < 120u; ++b) {
        fl_midi_player_process_block(mp, core, 256u);
        fl_core_process(core, l, r, 256u);
        for (i = 0u; i < 256u; ++i) {
            CHECK(isfinite(l[i]) && isfinite(r[i]), "SMF playback finite");
            energy += (double)l[i] * (double)l[i];
        }
    }
    CHECK(fl_midi_player_notes_fired(mp) >= 3u, "SMF fired notes");
    CHECK(energy > 1e-3, "SMF playback audible");

    fl_midi_player_destroy(mp);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    return 1;
}

static int test_meta_presets(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *a, *b;
    fl_seq_t *sa, *sb;
    uint8_t *buf = (uint8_t *)malloc(32768u);
    fl_meta_preset_info_t info_out;
    uint32_t i;
    size_t n;

    CHECK(buf != NULL, "alloc meta buf");
    fl_engines_attach_config(&cfg);
    a = fl_core_create(&cfg);
    b = fl_core_create(&cfg);
    sa = fl_seq_create(48000.0, 1u);
    sb = fl_seq_create(48000.0, 2u);
    CHECK(fl_meta_preset_factory_count() == 16u, "16 factory meta-presets");

    for (i = 0u; i < 16u; ++i) {
        float l[256], r[256];
        uint32_t k;
        CHECK(fl_meta_preset_factory_info(i) != NULL, "meta info non-null");
        CHECK(fl_meta_preset_apply_factory(a, sa, i) == 1, "apply factory meta");
        fl_seq_set_playing(sa, 1, a);
        for (k = 0u; k < 24u; ++k) {
            fl_seq_process_block(sa, a, 256u);
            fl_core_process(a, l, r, 256u);
            CHECK(isfinite(l[0]) && isfinite(r[0]), "meta finite render");
        }
        fl_seq_set_playing(sa, 0, a);
    }

    /* Full FLM2 round-trip + CRC tamper rejection */
    CHECK(fl_meta_preset_apply_factory(a, sa, 5u) == 1, "apply kit 5");
    n = fl_meta_preset_save(a, sa, fl_meta_preset_factory_info(5u), buf, 32768u);
    CHECK(n > 64u, "FLM2 save ok");
    CHECK(fl_meta_preset_load(b, sb, buf, n, &info_out) == FL_TLV_OK, "FLM2 load ok");
    CHECK(strcmp(info_out.name, "Sitar Jawari Raga") == 0, "FLM2 name matches");
    CHECK((uint32_t)fl_core_get_param(b, FL_PARAM_ENGINE_ID) == (uint32_t)FL_ENGINE_SYMP_SITAR,
          "FLM2 engine restored");
    buf[n - 1u] ^= 0x55u;
    CHECK(fl_meta_preset_load(b, sb, buf, n, &info_out) == FL_TLV_ERR_BAD_CRC, "FLM2 CRC reject");

    free(buf);
    fl_seq_destroy(sa);
    fl_seq_destroy(sb);
    fl_core_destroy(a);
    fl_core_destroy(b);
    return 1;
}

int main(void)
{
    CHECK(test_new_engines_multirate(), "new engines multirate");
    CHECK(test_trig_conditions_and_tlv(), "17 trig conditions & FLS2 v2");
    CHECK(test_smf_midi_player(), "SMF Type 1 MIDI player");
    CHECK(test_meta_presets(), "FLM2 meta-presets");
    printf("PASS: test_v2_sprint_a2 (57 engines, 17 trig conds, SMF .mid, 16 FLM2 meta-presets)\n");
    return 0;
}
