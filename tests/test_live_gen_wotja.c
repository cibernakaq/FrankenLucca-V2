/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit tests for Wotja-inspired live generative music engine:
 *  - Global Mix Rules harmonic quantization (0 out-of-scale notes)
 *  - FOLLOW_PITCH / FOLLOW_CHORD / FOLLOW_RHYTHM leader-follower counterpoint
 *  - REPEATER exact-repeat then controlled mutation
 *  - Deterministic Text-to-Music & Cut-Up word permutation
 *  - Compact FLMIX (< 1 KB) Base64URL URI round-trip + CRC corruption rejection
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fl_v2/fl_gen_rules.h"
#include "fl_v2/fl_live_gen.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_text_seed.h"

static int check_scale_compliance(const fl_gen_rules_t *r, const fl_seq_t *seq, uint32_t trk)
{
    uint16_t mask = fl_gen_rules_scale_mask(r->scale_id);
    uint16_t rot = (uint16_t)(((mask << (r->root_pc % 12u)) | (mask >> (12u - (r->root_pc % 12u)))) & 0x0FFFu);
    uint32_t s;
    for (s = 0u; s < seq->tracks[trk].length; ++s) {
        fl_seq_step_t st;
        if (fl_seq_get_step(seq, trk, s, &st) != 0 && st.active) {
            uint8_t pc = (uint8_t)(st.note % 12u);
            if (((rot >> pc) & 1u) == 0u) {
                fprintf(stderr, "FAIL out-of-scale note %u (pc=%u) on track %u step %u\n",
                        st.note, pc, trk, s);
                return 0;
            }
        }
    }
    return 1;
}

static int count_active(const fl_seq_t *seq, uint32_t trk)
{
    uint32_t s;
    int c = 0;
    for (s = 0u; s < seq->tracks[trk].length; ++s) {
        fl_seq_step_t st;
        if (fl_seq_get_step(seq, trk, s, &st) != 0 && st.active) c++;
    }
    return c;
}

int main(void)
{
    fl_seq_t *seq = fl_seq_create(48000.0, 0x12345678u);
    fl_seq_t *seq2 = fl_seq_create(48000.0, 0x12345678u);
    fl_live_gen_t lg, lg2;
    char uri[FL_LIVE_GEN_URI_MAX];
    size_t ulen;
    fl_seq_step_t snap[16], cur;
    int diffs = 0, a1, a2;
    uint32_t s, t;

    if (seq == NULL || seq2 == NULL) return 1;

    /* 1. Global Mix Rules + FOLLOW_* + scale compliance */
    fl_live_gen_init(&lg, 0xCAFEBABE11223344ULL);
    lg.rules.root_pc = 2u; /* D */
    lg.rules.scale_id = 8u; /* Pentatonic Minor */
    lg.rules.tonnetz_op = 0u;
    lg.tracks[0].density_pct = 60u;
    fl_live_gen_apply_to_seq(&lg, seq, 16u);
    if (count_active(seq, 0u) == 0) { fprintf(stderr, "FAIL leader empty\n"); return 2; }
    for (t = 0u; t < 4u; ++t) {
        if (!check_scale_compliance(&lg.rules, seq, t)) return 3;
    }
    if (count_active(seq, 1u) == 0 || count_active(seq, 2u) == 0 || count_active(seq, 3u) == 0) {
        fprintf(stderr, "FAIL FOLLOW tracks should trigger from leader\n");
        return 4;
    }

    /* 2. REPEATER holds exact motif for repeat_bars-1 bars, then mutates */
    lg.tracks[0].archetype = (uint8_t)FL_GEN_ARCH_REPEATER;
    lg.tracks[0].repeat_bars = 3u;
    lg.tracks[0].mutate_pct = 100u;
    lg.rules.evolve_drift = 1.0f;
    lg.rules.seed_lock = 0u;
    for (s = 0u; s < 16u; ++s) (void)fl_seq_get_step(seq, 0u, s, &snap[s]);
    fl_live_gen_on_bar(&lg, seq);
    fl_live_gen_on_bar(&lg, seq);
    for (s = 0u; s < 16u; ++s) {
        (void)fl_seq_get_step(seq, 0u, s, &cur);
        if (cur.note != snap[s].note) {
            fprintf(stderr, "FAIL repeater mutated too early\n");
            return 5;
        }
    }
    fl_live_gen_on_bar(&lg, seq); /* 3rd bar triggers controlled mutation */
    for (s = 0u; s < 16u; ++s) {
        (void)fl_seq_get_step(seq, 0u, s, &cur);
        if (cur.active && cur.note != snap[s].note) diffs++;
    }
    if (diffs == 0) { fprintf(stderr, "FAIL repeater did not mutate on bar 3\n"); return 6; }
    if (!check_scale_compliance(&lg.rules, seq, 0u)) return 7;

    /* 3. Scene queuing promotes on next bar boundary */
    if (fl_live_gen_queue_scene(&lg, 3u) != 0) return 8;
    fl_live_gen_on_bar(&lg, seq);
    if (lg.active_scene != 3u || lg.rules.scale_id != 5u) {
        fprintf(stderr, "FAIL scene transition did not promote Lydian BLOOM\n");
        return 9;
    }

    /* 4. Text-to-Music determinism & Cut-Up */
    a1 = fl_text_seed_generate("ambient sunrise echoes across quiet mountains", &lg.rules, 0, 77u, seq, 4u);
    a2 = fl_text_seed_generate("ambient sunrise echoes across quiet mountains", &lg.rules, 0, 77u, seq2, 4u);
    if (a1 <= 0 || a1 != a2) { fprintf(stderr, "FAIL text seed not deterministic\n"); return 10; }
    if (!check_scale_compliance(&lg.rules, seq, 4u)) return 11;
    if (fl_text_seed_generate("one two three four five six", &lg.rules, 1, 99u, seq, 5u) <= 0) {
        fprintf(stderr, "FAIL text seed cutup empty\n");
        return 12;
    }

    /* 5. FLMIX compact URI round-trip + corruption rejection */
    ulen = fl_live_gen_export_uri(&lg, uri, sizeof(uri));
    if (ulen == 0u || ulen >= 256u || strncmp(uri, "flmix://", 8u) != 0) {
        fprintf(stderr, "FAIL flmix uri export len=%zu\n", ulen);
        return 13;
    }
    memset(&lg2, 0, sizeof(lg2));
    if (fl_live_gen_import_uri(&lg2, uri) != 0 || lg2.active_scene != lg.active_scene ||
        lg2.rules.scale_id != lg.rules.scale_id) {
        fprintf(stderr, "FAIL flmix uri import mismatch\n");
        return 14;
    }
    uri[20] = (uri[20] == 'A') ? 'B' : 'A';
    if (fl_live_gen_import_uri(&lg2, uri) == 0) {
        fprintf(stderr, "FAIL flmix uri accepted corrupted CRC\n");
        return 15;
    }

    fl_seq_destroy(seq);
    fl_seq_destroy(seq2);
    printf("PASS test_live_gen_wotja: rules, FOLLOW, REPEATER, scenes, text-seed & FLMIX URI (%zu B)\n", ulen);
    return 0;
}
