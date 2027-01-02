/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.9.0 Deep Finish Verification:
 *  - shared_destroy + live SignalsmithStretch STFT (STRETCH-RESYN #77 & SLICE #70 time_lock)
 *  - FL_RT_EVENT_SMAT_SLOT_EX full 6-bit dst (63) & 6-bit via (38 = SWARM, 35 = TIDE1)
 *  - fl_midi_player seek_sec, Loop A/B range wrap & GM 16-ch mute mask
 *  - fl_compress_lzfse / fl_decompress_lzfse ("FLLZ") roundtrip & tamper rejection */

#include "fl_v2/fl_compress.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_midi_player.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_smat.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond, msg) do {                                                \
    if (!(cond)) {                                                           \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg));      \
        return 1;                                                            \
    }                                                                        \
} while (0)

int main(void)
{
    uint32_t cyc, b, k;
    float l[256], r[256];

    /* 1. shared_destroy + live SignalsmithStretch STFT across 6 create/destroy cycles */
    for (cyc = 0u; cyc < 6u; ++cyc) {
        fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
        fl_core_t *core;
        float rms_str = 0.0f, rms_slc = 0.0f;
        fl_engines_attach_config(&cfg);
        core = fl_core_create(&cfg);
        CHECK(core != NULL, "core create");

        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_STRETCH_RESYN);
        fl_core_set_param(core, FL_PARAM_MACRO_0, 0.7f);
        fl_core_note_on(core, 60u, 110u);
        for (b = 0u; b < 36u; ++b) {
            fl_core_process(core, l, r, 256u);
            for (k = 0u; k < 256u; ++k) {
                CHECK(isfinite(l[k]) && isfinite(r[k]), "STRETCH-RESYN finite");
                rms_str += l[k] * l[k];
            }
        }
        CHECK(rms_str > 1e-4f, "STRETCH-RESYN non-silent");

        CHECK(fl_core_set_slice_pro(core, 0u, 16u, 1u, 0u) == 0, "enable SLICE time_lock");
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_SLICE);
        fl_core_note_on(core, 62u, 108u);
        for (b = 0u; b < 36u; ++b) {
            fl_core_process(core, l, r, 256u);
            for (k = 0u; k < 256u; ++k) {
                CHECK(isfinite(l[k]) && isfinite(r[k]), "SLICE time_lock finite");
                rms_slc += l[k] * l[k];
            }
        }
        CHECK(rms_slc > 1e-4f, "SLICE time_lock non-silent");
        fl_core_destroy(core);
    }

    /* 2. SMAT 6-bit src/dst/via RT event packing (zero 5-bit truncation!) */
    {
        fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
        fl_core_t *core;
        fl_smat_slot_t sl;
        fl_engines_attach_config(&cfg);
        core = fl_core_create(&cfg);
        CHECK(core != NULL, "core for smat6");
        CHECK(fl_core_set_smat_slot_ex(core, 0u, 3u,
                                       (fl_mod_src_t)FL_MOD_SRC_SWARM,
                                       (fl_mod_dst_t)(FL_MOD_DST_COUNT - 1),
                                       (fl_mod_src_t)FL_MOD_SRC_TIDE1,
                                       0.65f, FL_MOD_CURVE_EXP, FL_MOD_POL_UNI, 0) == 1,
              "set 6-bit SMAT slot");
        CHECK(fl_core_get_smat_slot(core, 0u, 3u, &sl) == 1, "get SMAT slot");
        CHECK(sl.src == (uint8_t)FL_MOD_SRC_SWARM, "src preserved (38)");
        CHECK(sl.dst == (uint8_t)(FL_MOD_DST_COUNT - 1), "dst preserved (63)");
        CHECK(sl.via_src == (uint8_t)FL_MOD_SRC_TIDE1, "via_src preserved (35)");
        /* Drain RT queue and ensure finite audio with high dst/via active */
        fl_core_note_on(core, 60u, 100u);
        for (b = 0u; b < 4u; ++b) {
            fl_core_process(core, l, r, 256u);
            for (k = 0u; k < 256u; ++k) {
                CHECK(isfinite(l[k]) && isfinite(r[k]), "SMAT6 RT finite");
            }
        }
        fl_core_destroy(core);
    }

    /* 3. fl_midi_player Loop A/B range & GM 16-ch mute mask */
    {
        fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
        fl_core_t *core = fl_core_create(&cfg);
        fl_seq_t *seq = fl_seq_create(48000.0, 0x29002900u);
        fl_midi_player_t *mp = fl_midi_player_create(48000.0);
        uint8_t smf[8192];
        size_t smf_len;
        fl_seq_step_t st;
        uint64_t fired_muted, fired_unmuted;

        CHECK(core && seq && mp, "midi player alloc");
        memset(&st, 0, sizeof(st));
        st.active = 1u; st.note = 60u; st.velocity = 110u; st.gate_pct = 50u; st.probability = 1.0f;
        fl_seq_set_step(seq, 0u, 0u, &st);
        fl_seq_set_step(seq, 0u, 4u, &st);
        fl_seq_set_step(seq, 0u, 8u, &st);
        fl_seq_set_step(seq, 0u, 12u, &st);
        smf_len = fl_midi_export_seq(seq, smf, sizeof(smf));
        CHECK(smf_len > 32u, "SMF export non-empty");
        CHECK(fl_midi_player_load_smf(mp, smf, smf_len) == FL_MIDI_OK, "SMF load OK");
        CHECK(fl_midi_player_get_channel_mask(mp) == 0xFFFFu, "default mask all enabled");

        /* Mute all channels: zero note-ons should fire */
        fl_midi_player_set_channel_mask(mp, 0x0000u);
        CHECK(fl_midi_player_get_channel_mask(mp) == 0x0000u, "mask updated to 0");
        fl_midi_player_set_loop(mp, 1);
        fl_midi_player_set_loop_range(mp, 0.0, 0.6);
        fl_midi_player_set_playing(mp, 1, core);
        for (b = 0u; b < 120u; ++b) {
            fl_midi_player_process_block(mp, core, 256u);
        }
        fired_muted = fl_midi_player_notes_fired(mp);
        CHECK(fired_muted == 0u, "muted GM mask suppresses all note-ons");

        /* Unmute all & verify Loop A/B wraps and fires notes */
        fl_midi_player_set_channel_mask(mp, 0xFFFFu);
        fl_midi_player_seek_sec(mp, 0.0, core);
        for (b = 0u; b < 200u; ++b) {
            fl_midi_player_process_block(mp, core, 256u);
        }
        fired_unmuted = fl_midi_player_notes_fired(mp);
        CHECK(fired_unmuted > 0u, "unmuted Loop A/B fires notes");
        CHECK(fl_midi_player_position_sec(mp) < 0.65, "Loop A/B stays bounded");

        fl_midi_player_destroy(mp);
        fl_seq_destroy(seq);
        fl_core_destroy(core);
    }

    /* 4. FLLZ / Apple LZFSE roundtrip + CRC tamper rejection */
    {
        uint8_t src[4096], cmp[4608], dec[4096];
        size_t i, clen, dlen = 0u;
        for (i = 0u; i < sizeof(src); ++i) {
            src[i] = (uint8_t)((i * 7u + (i >> 4)) & 0xFFu);
        }
        clen = fl_compress_lzfse(src, sizeof(src), cmp, sizeof(cmp));
        CHECK(clen > FL_COMPRESS_HEADER && clen < sizeof(src), "LZFSE compresses structured payload");
        CHECK(memcmp(cmp, FL_COMPRESS_LZFSE_MAGIC, 4u) == 0, "FLLZ magic present");
        CHECK(fl_decompress_lzfse(cmp, clen, dec, sizeof(dec), &dlen) == FL_CMP_OK &&
              dlen == sizeof(src) && memcmp(src, dec, sizeof(src)) == 0, "LZFSE exact roundtrip");
        cmp[clen - 1u] ^= 0x5Au;
        CHECK(fl_decompress_lzfse(cmp, clen, dec, sizeof(dec), &dlen) != FL_CMP_OK,
              "LZFSE rejects tampered payload");
    }

    printf("PASS: test_v29_deep_finish (shared_destroy+STFT, SMAT 6-bit, MIDI A/B+GM16, LZFSE)\n");
    return 0;
}
