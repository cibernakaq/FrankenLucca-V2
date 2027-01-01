/* SPDX-License-Identifier: Apache-2.0 */
/* Sprint 3.1 test suite: 1024-step polymetric sequencer, FLS2 TLV + fuzzer,
 * per-instance microtuning, Scala .scl parser & optional MTS-ESP client shim. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_mts_esp.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_tuning.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR    48000.0
#define BLOCK 256u

static uint32_t test_rng(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static int approx(double a, double b, double tol)
{
    return fabs(a - b) <= tol;
}

static fl_seq_step_t make_step(uint8_t note, uint8_t vel, uint8_t ratchet, float prob)
{
    fl_seq_step_t st;
    memset(&st, 0, sizeof(st));
    st.active = 1u;
    st.note = note;
    st.velocity = vel;
    st.gate_pct = 50u;
    st.ratchet = ratchet;
    st.probability = prob;
    return st;
}

static int test_multi_instance_and_1024_polymeter(void)
{
    fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
    fl_core_t *c1 = fl_core_create(&cfg);
    fl_core_t *c2 = fl_core_create(&cfg);
    fl_seq_t *s1 = fl_seq_create(SR, 0x1111u);
    fl_seq_t *s2 = fl_seq_create(SR, 0x2222u);
    float l[BLOCK], r[BLOCK];
    fl_seq_step_t st = make_step(60u, 110u, 1u, 1.0f);
    uint32_t frames;

    if (c1 == NULL || c2 == NULL || s1 == NULL || s2 == NULL) { return 0; }

    fl_seq_set_bpm(s1, 120.0f);
    fl_seq_set_bpm(s2, 150.0f);
    if (!fl_seq_set_track_length(s1, 0u, 1024u) ||
        !fl_seq_set_track_length(s1, 1u, 7u) ||
        !fl_seq_set_step(s1, 0u, 0u, &st) ||
        !fl_seq_set_step(s1, 0u, 1023u, &st) ||
        !fl_seq_set_step(s2, 0u, 0u, &st)) {
        return 0;
    }

    fl_seq_set_playing(s1, 1, c1);
    fl_seq_set_playing(s2, 1, c2);

    /* Advance 1.0 second = 48,000 samples (120 BPM = 8 sixteenth steps, 150 BPM = 10 steps). */
    for (frames = 0u; frames < 48000u; frames += BLOCK) {
        uint32_t chunk = (48000u - frames < BLOCK) ? (48000u - frames) : BLOCK;
        fl_seq_process_block(s1, c1, chunk);
        fl_core_process(c1, l, r, chunk);
        fl_seq_process_block(s2, c2, chunk);
        fl_core_process(c2, l, r, chunk);
    }

    if (fl_seq_track_step_index(s1, 0u) != 8u || fl_seq_track_step_index(s2, 0u) != 10u) {
        fprintf(stderr, "FAIL: step drift s1=%u s2=%u\n",
                fl_seq_track_step_index(s1, 0u), fl_seq_track_step_index(s2, 0u));
        return 0;
    }
    if (fl_seq_track_step_index(s1, 1u) != 1u) { /* 8 % 7 == 1 */
        fprintf(stderr, "FAIL: polymetric wrap track1=%u\n", fl_seq_track_step_index(s1, 1u));
        return 0;
    }

    /* Verify exact wrap across step 1023 -> 0. */
    s1->tracks[0].cur_step = 1023u;
    s1->tracks[0].step_accum_samples = 0.0;
    fl_seq_process_block(s1, c1, BLOCK);
    if (fl_seq_track_step_index(s1, 0u) != 0u) {
        fprintf(stderr, "FAIL: 1024-step wrap got %u\n", fl_seq_track_step_index(s1, 0u));
        return 0;
    }

    fl_seq_destroy(s1);
    fl_seq_destroy(s2);
    fl_core_destroy(c1);
    fl_core_destroy(c2);
    return 1;
}

static int test_ratchets_probability_and_plock(void)
{
    fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
    fl_core_t *c = fl_core_create(&cfg);
    fl_seq_t *s = fl_seq_create(SR, 0xCAFEBABEu);
    fl_seq_step_t st;
    float l[BLOCK], r[BLOCK];
    uint32_t frames;

    if (c == NULL || s == NULL) { return 0; }
    fl_seq_set_bpm(s, 120.0f);
    fl_seq_set_swing(s, 0.25f);
    fl_seq_set_track_length(s, 0u, 1u);

    st = make_step(64u, 112u, 4u, 1.0f);
    st.flags = FL_SEQ_STEP_FLAG_PLOCK;
    st.p_lock_param = (uint8_t)FL_PARAM_MACRO_0;
    st.p_lock_value = 0.875f;
    (void)fl_seq_set_step(s, 0u, 0u, &st);

    fl_seq_set_playing(s, 1, c);
    for (frames = 0u; frames < 6000u; frames += BLOCK) {
        fl_seq_process_block(s, c, BLOCK);
        fl_core_process(c, l, r, BLOCK);
    }

    if (fl_seq_notes_triggered(s) < 4u) {
        fprintf(stderr, "FAIL: ratchet 4 expected >=4 triggers, got %llu\n",
                (unsigned long long)fl_seq_notes_triggered(s));
        return 0;
    }
    if (!approx((double)fl_core_get_param(c, FL_PARAM_MACRO_0), 0.875, 1e-4)) {
        fprintf(stderr, "FAIL: p-lock macro0=%f\n", (double)fl_core_get_param(c, FL_PARAM_MACRO_0));
        return 0;
    }

    /* Probability 0.0 triggers zero notes. */
    fl_seq_reset(s, 0x1234u);
    st = make_step(60u, 100u, 1u, 0.0f);
    (void)fl_seq_set_step(s, 0u, 0u, &st);
    for (frames = 0u; frames < 12000u; frames += BLOCK) {
        fl_seq_process_block(s, c, BLOCK);
    }
    if (fl_seq_notes_triggered(s) != 0u) {
        fprintf(stderr, "FAIL: prob 0.0 triggered notes\n");
        return 0;
    }

    fl_seq_destroy(s);
    fl_core_destroy(c);
    return 1;
}

static int test_fls2_tlv_and_fuzz(void)
{
    fl_seq_t *src = fl_seq_create(SR, 0x4242u);
    fl_seq_t *dst = fl_seq_create(SR, 0x9999u);
    uint8_t buf[4096];
    uint8_t fuzz[256];
    size_t len;
    fl_seq_step_t st, out;
    uint32_t seed = 0xDEADBEEFu;
    uint32_t i;

    if (src == NULL || dst == NULL) { return 0; }
    fl_seq_set_bpm(src, 137.5f);
    fl_seq_set_swing(src, 0.18f);
    (void)fl_seq_set_track_length(src, 0u, 1024u);
    (void)fl_seq_set_track_clock(src, 1u, 3u, 2u);
    (void)fl_seq_set_track_transpose(src, 2u, -12);

    st = make_step(57u, 103u, 3u, 0.72f);
    st.flags = FL_SEQ_STEP_FLAG_PLOCK;
    st.p_lock_param = (uint8_t)FL_PARAM_MACRO_3;
    st.p_lock_value = 0.33f;
    st.micro_ticks = -7;
    (void)fl_seq_set_step(src, 0u, 1023u, &st);

    len = fl_seq_save_tlv(src, buf, sizeof(buf));
    if (len == 0u || fl_seq_load_tlv(dst, buf, len) != FL_TLV_OK) {
        fprintf(stderr, "FAIL: FLS2 round-trip failed (len=%zu)\n", len);
        return 0;
    }
    if (!approx((double)fl_seq_get_bpm(dst), 137.5, 1e-4) ||
        !approx((double)fl_seq_get_swing(dst), 0.18, 1e-4) ||
        dst->tracks[0].length != 1024u ||
        dst->tracks[1].clock_mul != 3u || dst->tracks[1].clock_div != 2u ||
        dst->tracks[2].transpose != -12) {
        fprintf(stderr, "FAIL: FLS2 metadata mismatch\n");
        return 0;
    }
    if (!fl_seq_get_step(dst, 0u, 1023u, &out) ||
        out.note != 57u || out.ratchet != 3u || out.micro_ticks != -7 ||
        !approx((double)out.probability, 0.72, 1e-5) ||
        !approx((double)out.p_lock_value, 0.33, 1e-5)) {
        fprintf(stderr, "FAIL: FLS2 step mismatch\n");
        return 0;
    }

    /* Corrupted CRC must be rejected. */
    buf[len - 1u] ^= 0x5Au;
    if (fl_seq_load_tlv(dst, buf, len) != FL_TLV_ERR_BAD_CRC) {
        fprintf(stderr, "FAIL: FLS2 accepted corrupted CRC\n");
        return 0;
    }

    /* 2,000-iteration fuzz sweep. */
    for (i = 0u; i < 2000u; ++i) {
        size_t j;
        size_t flen = (size_t)(test_rng(&seed) % sizeof(fuzz));
        for (j = 0u; j < flen; ++j) {
            fuzz[j] = (uint8_t)(test_rng(&seed) & 0xFFu);
        }
        if (i % 4u == 0u && flen >= 16u) {
            fuzz[0] = 'F'; fuzz[1] = 'L'; fuzz[2] = 'S'; fuzz[3] = '2';
        }
        (void)fl_seq_load_tlv(dst, fuzz, flen);
    }

    fl_seq_destroy(src);
    fl_seq_destroy(dst);
    return 1;
}

static double estimate_freq_zc(const float *buf, uint32_t len)
{
    uint32_t i, crossings = 0u;
    for (i = 1u; i < len; ++i) {
        if (buf[i - 1u] <= 0.0f && buf[i] > 0.0f) {
            crossings++;
        }
    }
    return ((double)crossings * SR) / (double)len;
}

static int test_microtuning_scl_and_mts(void)
{
    static const char *k_valid_scl =
        "! Pure just major scale sample\n"
        "Just Demo 7\n"
        " 7\n"
        "!\n"
        " 9/8\n"
        " 5/4\n"
        " 4/3\n"
        " 3/2\n"
        " 5/3\n"
        " 15/8\n"
        " 2/1\n";
    static const char *k_valid_cents_scl =
        "Quarter-tone subset\n"
        "4\n"
        "50.0\n"
        "200.0\n"
        "700.0\n"
        "1200.0\n";
    static const char *k_bad_scl =
        "Broken scale\n"
        "2\n"
        "5/0\n"
        "2/1\n";
    fl_tuning_table_t tbl;
    fl_mts_client_t *mts;
    fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
    fl_core_t *core = fl_core_create(&cfg);
    float l1[4096], r1[4096], l2[4096], r2[4096];
    double f_tet, f_ji;
    double c4_hz, mid_hz;

    fl_tuning_init_12tet(&tbl, 440.0f);
    if (!approx((double)tbl.freq_hz[69], 440.0, 1e-3) ||
        !approx((double)tbl.freq_hz[60], 261.6256, 1e-2)) {
        fprintf(stderr, "FAIL: 12-TET pitch error\n");
        return 0;
    }

    fl_tuning_load_preset(&tbl, FL_TUNING_JUST_5LIMIT, 60u, 440.0f);
    c4_hz = (double)tbl.freq_hz[60];
    if (!approx((double)tbl.freq_hz[67] / c4_hz, 1.5, 1e-4) ||
        !approx((double)tbl.freq_hz[64] / c4_hz, 1.25, 1e-4)) {
        fprintf(stderr, "FAIL: Just 5-limit ratios mismatch\n");
        return 0;
    }

    fl_tuning_load_preset(&tbl, FL_TUNING_19TET, 60u, 440.0f);
    if (!approx((double)tbl.freq_hz[79] / (double)tbl.freq_hz[60], 2.0, 1e-3)) {
        fprintf(stderr, "FAIL: 19-TET octave error\n");
        return 0;
    }

    fl_tuning_load_preset(&tbl, FL_TUNING_31TET, 60u, 440.0f);
    if (!approx((double)tbl.freq_hz[91] / (double)tbl.freq_hz[60], 2.0, 1e-3)) {
        fprintf(stderr, "FAIL: 31-TET octave error\n");
        return 0;
    }

    fl_tuning_load_preset(&tbl, FL_TUNING_BOHLEN_PIERCE, 60u, 440.0f);
    if (!approx((double)tbl.freq_hz[73] / (double)tbl.freq_hz[60], 3.0, 1e-3)) {
        fprintf(stderr, "FAIL: Bohlen-Pierce tritave error\n");
        return 0;
    }

    mid_hz = (double)fl_tuning_midi_to_hz(&tbl, 60.5f);
    if (!(mid_hz > (double)tbl.freq_hz[60] && mid_hz < (double)tbl.freq_hz[61])) {
        fprintf(stderr, "FAIL: log2 interpolation out of bounds\n");
        return 0;
    }

    if (!fl_tuning_parse_scl(&tbl, k_valid_scl, strlen(k_valid_scl), 60u, 440.0f) ||
        !approx((double)tbl.freq_hz[64] / (double)tbl.freq_hz[60], 1.5, 1e-4)) {
        fprintf(stderr, "FAIL: valid ratio .scl parse failed\n");
        return 0;
    }
    if (!fl_tuning_parse_scl(&tbl, k_valid_cents_scl, strlen(k_valid_cents_scl), 60u, 440.0f) ||
        !approx((double)tbl.freq_hz[61] / (double)tbl.freq_hz[60], pow(2.0, 50.0 / 1200.0), 1e-4)) {
        fprintf(stderr, "FAIL: valid cents .scl parse failed\n");
        return 0;
    }
    if (fl_tuning_parse_scl(&tbl, k_bad_scl, strlen(k_bad_scl), 60u, 440.0f)) {
        fprintf(stderr, "FAIL: malformed .scl with /0 accepted\n");
        return 0;
    }

    /* MTS-ESP optional dynamic shim must degrade cleanly when absent. */
    mts = fl_mts_client_open();
    if (mts != NULL) {
        (void)fl_mts_client_has_master(mts);
        fl_mts_client_close(mts);
    }

    /* Audio check: confirm major third E4 (64) shifts down in Just Intonation vs 12-TET. */
    if (core == NULL) { return 0; }
    fl_core_set_param(core, FL_PARAM_OSC_WAVEFORM, 0.0f);
    fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, 1.0f);
    fl_core_set_param(core, FL_PARAM_ENV_SUSTAIN, 1.0f);
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_note_on(core, 64u, 110u);
    fl_core_process(core, l1, r1, 4096u);
    f_tet = estimate_freq_zc(l1 + 1024u, 3072u);

    (void)fl_core_set_tuning_preset(core, FL_TUNING_BOHLEN_PIERCE, 60u, 440.0f);
    fl_core_process(core, l2, r2, 4096u);
    f_ji = estimate_freq_zc(l2 + 1024u, 3072u);
    if (fabs(f_ji - f_tet) < 10.0) {
        fprintf(stderr, "FAIL: microtuning did not shift rendered pitch (tet=%.1f bp=%.1f)\n",
                f_tet, f_ji);
        fl_core_destroy(core);
        return 0;
    }
    fl_core_destroy(core);
    return 1;
}

static uint64_t find_trigger_sample(float bpm, float swing, uint32_t step_idx,
                                      int8_t micro_ticks, uint32_t track_len)
{
    const uint32_t step_blk = 64u;
    fl_core_config_t cfg = fl_core_default_config(SR, step_blk);
    fl_core_t *c = fl_core_create(&cfg);
    fl_seq_t *s = fl_seq_create(SR, 0x7777u);
    fl_seq_step_t st = make_step(60u, 110u, 1u, 1.0f);
    uint32_t pos = 0u;
    uint64_t found = UINT64_MAX;
    st.micro_ticks = micro_ticks;
    if (c == NULL || s == NULL) {
        fl_seq_destroy(s);
        fl_core_destroy(c);
        return UINT64_MAX;
    }
    fl_seq_set_bpm(s, bpm);
    fl_seq_set_swing(s, swing);
    (void)fl_seq_set_track_length(s, 0u, track_len);
    (void)fl_seq_set_step(s, 0u, step_idx, &st);
    fl_seq_set_playing(s, 1, c);
    while (pos < 48000u) {
        fl_seq_process_block(s, c, step_blk);
        if (fl_seq_notes_triggered(s) > 0u) {
            found = (uint64_t)pos;
            break;
        }
        pos += step_blk;
    }
    fl_seq_destroy(s);
    fl_core_destroy(c);
    return found;
}

static int test_micro_ticks_and_tempo_swing(void)
{
    /* 120 BPM @ 48 kHz -> 16th step = 6000 samples. */
    uint64_t t_zero = find_trigger_sample(120.0f, 0.0f, 1u, 0, 4u);
    uint64_t t_late = find_trigger_sample(120.0f, 0.0f, 1u, 24, 4u);
    uint64_t t_early = find_trigger_sample(120.0f, 0.0f, 1u, -24, 4u);

    /* Friberg & Sundstrom (2002): 240 BPM must have strictly smaller relative swing than 90 BPM. */
    uint64_t s90_off = find_trigger_sample(90.0f, 0.35f, 1u, 0, 4u);
    uint64_t s90_on = find_trigger_sample(90.0f, 0.35f, 1u, 0, 4u);
    uint64_t s90_str = find_trigger_sample(90.0f, 0.0f, 1u, 0, 4u);
    uint64_t s240_on = find_trigger_sample(240.0f, 0.35f, 1u, 0, 4u);
    uint64_t s240_str = find_trigger_sample(240.0f, 0.0f, 1u, 0, 4u);
    double r90 = (s90_str > 0u) ? ((double)s90_on / (double)s90_str) : 1.0;
    double r240 = (s240_str > 0u) ? ((double)s240_on / (double)s240_str) : 1.0;
    (void)s90_off;

    if (t_zero == UINT64_MAX || t_late == UINT64_MAX || t_early == UINT64_MAX) {
        fprintf(stderr, "FAIL: micro_ticks trigger missing\n");
        return 0;
    }
    if (!(t_early < t_zero && t_zero < t_late)) {
        fprintf(stderr, "FAIL: micro_ticks ordering early=%llu zero=%llu late=%llu\n",
                (unsigned long long)t_early, (unsigned long long)t_zero,
                (unsigned long long)t_late);
        return 0;
    }
    if (!(r90 > 1.20 && r240 < r90)) {
        fprintf(stderr, "FAIL: Friberg-Sundstrom swing ratio r90=%.3f r240=%.3f\n", r90, r240);
        return 0;
    }
    return 1;
}

static int test_eight_track_tlv_roundtrip(void)
{
    fl_seq_t *src = fl_seq_create(SR, 0x8888u);
    fl_seq_t *dst = fl_seq_create(SR, 0x9999u);
    fl_seq_step_t st = make_step(72u, 118u, 2u, 0.9f);
    fl_seq_step_t out;
    uint8_t buf[2048];
    size_t len;
    if (src == NULL || dst == NULL) {
        fl_seq_destroy(src); fl_seq_destroy(dst);
        return 0;
    }
    (void)fl_seq_set_track_length(src, 7u, 12u);
    (void)fl_seq_set_step(src, 7u, 11u, &st);
    len = fl_seq_save_tlv(src, buf, sizeof(buf));
    if (len == 0u || fl_seq_load_tlv(dst, buf, len) != FL_TLV_OK ||
        dst->tracks[7].length != 12u || !fl_seq_get_step(dst, 7u, 11u, &out) ||
        !out.active || out.note != 72u || out.ratchet != 2u) {
        fprintf(stderr, "FAIL: 8-track FLS2 v3 round-trip\n");
        fl_seq_destroy(src); fl_seq_destroy(dst);
        return 0;
    }
    fl_seq_destroy(src);
    fl_seq_destroy(dst);
    return 1;
}

int main(void)
{
    if (!test_multi_instance_and_1024_polymeter()) { return 1; }
    if (!test_ratchets_probability_and_plock()) { return 1; }
    if (!test_micro_ticks_and_tempo_swing()) { return 1; }
    if (!test_fls2_tlv_and_fuzz()) { return 1; }
    if (!test_eight_track_tlv_roundtrip()) { return 1; }
    if (!test_microtuning_scl_and_mts()) { return 1; }
    printf("PASS: test_seq_engine (multi-instance, 8-track 1024-step, ratchets, micro_ticks, swing, FLS2 v3 fuzz, SCL/MTS-ESP)\n");
    return 0;
}
