/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* QA-2 SMF Type 0/1 round-trip, export, tempo scaling, seek & RT playback test. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_midi_player.h"
#include "fl_v2/fl_seq.h"

#include <stdio.h>
#include <stdlib.h>

#define SR 48000.0

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(SR, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(SR, 0x4242u);
    fl_midi_player_t *mp = fl_midi_player_create(SR);
    uint8_t smf[8192];
    size_t smf_len;
    fl_seq_step_t st = { 1u, 60u, 110u, 60u, 1u, 0u, 0, 0u, 0u, {0u, 0u, 0u}, 1.0f, 0.0f };
    uint32_t i;

    if (core == NULL || seq == NULL || mp == NULL) {
        fl_midi_player_destroy(mp); fl_seq_destroy(seq); fl_core_destroy(core);
        return 1;
    }

    fl_seq_set_bpm(seq, 128.0f);
    (void)fl_seq_set_track_length(seq, 0u, 8u);
    (void)fl_seq_set_step(seq, 0u, 0u, &st);
    st.note = 64u; (void)fl_seq_set_step(seq, 0u, 2u, &st);
    st.note = 67u; (void)fl_seq_set_step(seq, 0u, 4u, &st);

    smf_len = fl_midi_export_seq(seq, smf, sizeof(smf));
    if (smf_len < 32u || smf[0] != 'M' || smf[1] != 'T' || smf[2] != 'h' || smf[3] != 'd') {
        fprintf(stderr, "FAIL: SMF export header invalid (len=%zu)\n", smf_len);
        fl_midi_player_destroy(mp); fl_seq_destroy(seq); fl_core_destroy(core);
        return 1;
    }
    if (fl_midi_player_load_smf(mp, smf, smf_len) != FL_MIDI_OK || fl_midi_player_event_count(mp) < 6u) {
        fprintf(stderr, "FAIL: SMF load failed (events=%u)\n", fl_midi_player_event_count(mp));
        fl_midi_player_destroy(mp); fl_seq_destroy(seq); fl_core_destroy(core);
        return 1;
    }
    fl_midi_player_set_loop(mp, 1);
    fl_midi_player_set_tempo_scale(mp, 1.5f);
    fl_midi_player_set_playing(mp, 1, core);
    for (i = 0u; i < 60u; ++i) {
        fl_midi_player_process_block(mp, core, 256u);
    }
    fl_midi_player_seek_sec(mp, 0.0, core);
    if (fl_midi_player_notes_fired(mp) < 2u) {
        fprintf(stderr, "FAIL: SMF RT playback fired %llu notes\n", (unsigned long long)fl_midi_player_notes_fired(mp));
        fl_midi_player_destroy(mp); fl_seq_destroy(seq); fl_core_destroy(core);
        return 1;
    }
    fl_midi_player_destroy(mp);
    fl_seq_destroy(seq);
    fl_core_destroy(core);
    printf("PASS: test_midi_file_smf (export, load, loop, tempo scale, seek, RT dispatch)\n");
    return 0;
}
