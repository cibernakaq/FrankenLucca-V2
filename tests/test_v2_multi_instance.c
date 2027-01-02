/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_voice_mgr.h"

#include <math.h>
#include <stdio.h>

#define BLOCK_FRAMES 256u

typedef struct test_log_ctx {
    uint32_t msg_count;
    int      last_level;
} test_log_ctx_t;

static void test_log_cb(void *ctx, int level, const char *msg)
{
    test_log_ctx_t *lc = (test_log_ctx_t *)ctx;
    if (lc != NULL && msg != NULL) {
        lc->msg_count++;
        lc->last_level = level;
    }
}

static float compute_rms(const float *buf, uint32_t frames)
{
    double sum_sq = 0.0;
    uint32_t i;
    for (i = 0u; i < frames; ++i) {
        if (!isfinite(buf[i])) {
            return -1.0f;
        }
        sum_sq += (double)buf[i] * (double)buf[i];
    }
    return (float)sqrt(sum_sq / (double)frames);
}

static float compute_mean(const float *buf, uint32_t frames)
{
    double sum = 0.0;
    uint32_t i;
    for (i = 0u; i < frames; ++i) {
        sum += (double)buf[i];
    }
    return (float)(sum / (double)frames);
}

static int verify_param_descriptors(void)
{
    uint32_t count = fl_param_count();
    uint32_t i;

    if (count != (uint32_t)FL_PARAM_COUNT) {
        fprintf(stderr, "FAIL: fl_param_count mismatch (%u != %u)\n", count, (uint32_t)FL_PARAM_COUNT);
        return 0;
    }
    if (fl_param_get_desc(FL_PARAM_COUNT) != NULL) {
        fprintf(stderr, "FAIL: out-of-range descriptor should be NULL\n");
        return 0;
    }

    for (i = 0u; i < count; ++i) {
        const fl_param_desc_t *d = fl_param_get_desc((fl_param_id_t)i);
        fl_param_id_t found = FL_PARAM_COUNT;
        float norm_def;
        float roundtrip;
        if (d == NULL || d->name == NULL || d->unit == NULL || d->min_val >= d->max_val) {
            fprintf(stderr, "FAIL: invalid descriptor at index %u\n", i);
            return 0;
        }
        if (!fl_param_find_by_tag(d->stable_tag, &found) || found != d->id) {
            fprintf(stderr, "FAIL: fl_param_find_by_tag failed for %s\n", d->name);
            return 0;
        }
        if (fl_param_sanitize(d->id, NAN) != d->safe_nan_val ||
            fl_param_sanitize(d->id, INFINITY) != d->safe_nan_val ||
            fl_param_sanitize(d->id, -INFINITY) != d->safe_nan_val) {
            fprintf(stderr, "FAIL: non-finite sanitize mismatch for %s\n", d->name);
            return 0;
        }
        norm_def = fl_param_to_normalized(d->id, d->default_val);
        roundtrip = fl_param_from_normalized(d->id, norm_def);
        if (norm_def < 0.0f || norm_def > 1.0f || fabsf(roundtrip - d->default_val) > 1.0e-3f) {
            fprintf(stderr, "FAIL: normalize roundtrip failed for %s\n", d->name);
            return 0;
        }
    }

    if (fl_param_sanitize(FL_PARAM_OSC_WAVEFORM, 1.4f) != 1.0f ||
        fl_param_sanitize(FL_PARAM_OSC_WAVEFORM, 1.6f) != 2.0f ||
        fl_param_sanitize(FL_PARAM_OSC_WAVEFORM, 9.0f) != 2.0f) {
        fprintf(stderr, "FAIL: stepped waveform sanitize failed\n");
        return 0;
    }

    return 1;
}

static int test_poly32_steal_mpe_smat(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, BLOCK_FRAMES);
    fl_core_t *core = fl_core_create(&cfg);
    float out_l[BLOCK_FRAMES];
    float out_r[BLOCK_FRAMES];
    float prev_l = 0.0f;
    uint32_t i;
    uint32_t k;
    float rms_low_press;
    float rms_high_press;

    if (core == NULL) {
        fprintf(stderr, "FAIL: poly32 fl_core_create returned NULL\n");
        return 0;
    }

    /* Scale down gain for 32 simultaneous voices. */
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.05f);
    fl_core_set_param(core, FL_PARAM_OSC_WAVEFORM, 0.0f);
    fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, 2.0f);
    fl_core_set_param(core, FL_PARAM_ENV_RELEASE_MS, 50.0f);

    /* Trigger 32 notes, let them warm up, then steal with 8 more (40 total). */
    for (i = 0u; i < FL_MAX_VOICES; ++i) {
        fl_core_note_on_ch(core, (uint8_t)(i & 0x0Fu), (uint8_t)(36u + i), 100u);
    }
    for (k = 0u; k < 4u; ++k) {
        fl_core_process(core, out_l, out_r, BLOCK_FRAMES);
    }
    if (fl_core_active_voices(core) != FL_MAX_VOICES) {
        fprintf(stderr, "FAIL: expected 32 active voices, got %u\n", fl_core_active_voices(core));
        fl_core_destroy(core);
        return 0;
    }
    prev_l = out_l[BLOCK_FRAMES - 1u];

    for (i = FL_MAX_VOICES; i < 40u; ++i) {
        fl_core_note_on_ch(core, (uint8_t)(i & 0x0Fu), (uint8_t)(36u + i), 100u);
        fl_core_process(core, out_l, out_r, 64u);
        for (k = 0u; k < 64u; ++k) {
            if (!isfinite(out_l[k]) || !isfinite(out_r[k])) {
                fprintf(stderr, "FAIL: non-finite sample during voice steal\n");
                fl_core_destroy(core);
                return 0;
            }
            if (fabsf(out_l[k] - prev_l) > 0.5f) {
                fprintf(stderr, "FAIL: excessive discontinuity during voice steal (jump=%f)\n",
                        (double)fabsf(out_l[k] - prev_l));
                fl_core_destroy(core);
                return 0;
            }
            prev_l = out_l[k];
        }
    }
    if (fl_core_active_voices(core) > FL_MAX_VOICES) {
        fprintf(stderr, "FAIL: voice count exceeded 32 (%u)\n", fl_core_active_voices(core));
        fl_core_destroy(core);
        return 0;
    }

    fl_core_all_notes_off(core);
    for (k = 0u; k < 40u; ++k) {
        fl_core_process(core, out_l, out_r, BLOCK_FRAMES);
    }
    fl_core_destroy(core);

    /* Test MPE + SMAT (MPE_PRESSURE -> AMP_GAIN, LFO1 -> PITCH_SEMITONES) + portamento. */
    core = fl_core_create(&cfg);
    if (core == NULL) {
        return 0;
    }
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.3f);
    fl_core_set_param(core, FL_PARAM_PORTAMENTO_MS, 20.0f);
    fl_core_set_param(core, FL_PARAM_LFO1_RATE_HZ, 5.0f);
    if (!fl_core_set_smat_slot(core, 0u, FL_MOD_SRC_MPE_PRESSURE, FL_MOD_DST_AMP_GAIN, FL_MOD_SRC_NONE, 1.0f) ||
        !fl_core_set_smat_slot(core, 1u, FL_MOD_SRC_LFO1, FL_MOD_DST_PITCH_SEMITONES, FL_MOD_SRC_NONE, 0.1f)) {
        fprintf(stderr, "FAIL: fl_core_set_smat_slot failed\n");
        fl_core_destroy(core);
        return 0;
    }

    fl_core_mpe_pressure(core, 2u, 0.0f);
    fl_core_mpe_pitch_bend(core, 2u, 2.0f);
    fl_core_mpe_slide(core, 2u, 0.7f);
    fl_core_note_on_ch(core, 2u, 60u, 110u);
    for (k = 0u; k < 4u; ++k) {
        fl_core_process(core, out_l, out_r, BLOCK_FRAMES);
    }
    rms_low_press = compute_rms(out_l, BLOCK_FRAMES);

    fl_core_mpe_pressure(core, 2u, 1.0f);
    fl_core_note_on_ch(core, 2u, 67u, 110u); /* triggers portamento glide */
    for (k = 0u; k < 4u; ++k) {
        fl_core_process(core, out_l, out_r, BLOCK_FRAMES);
    }
    rms_high_press = compute_rms(out_l, BLOCK_FRAMES);
    fl_core_destroy(core);

    if (rms_high_press <= rms_low_press * 1.25f) {
        fprintf(stderr, "FAIL: SMAT MPE_PRESSURE -> AMP_GAIN did not increase level (lo=%f hi=%f)\n",
                (double)rms_low_press, (double)rms_high_press);
        return 0;
    }
    return 1;
}

int main(void)
{
    test_log_ctx_t log_a = {0u, -1};
    test_log_ctx_t log_b = {0u, -1};
    fl_core_config_t cfg_a = fl_core_default_config(48000.0, BLOCK_FRAMES);
    fl_core_config_t cfg_b = fl_core_default_config(48000.0, BLOCK_FRAMES);
    fl_core_t *inst_a = NULL;
    fl_core_t *inst_b = NULL;
    float a_l[BLOCK_FRAMES], a_r[BLOCK_FRAMES];
    float b_l[BLOCK_FRAMES], b_r[BLOCK_FRAMES];
    float rms_a, rms_b;
    uint32_t k;

    if (!verify_param_descriptors()) {
        return 1;
    }

    cfg_a.hal.log.ctx = &log_a;
    cfg_a.hal.log.log_msg = test_log_cb;
    cfg_b.hal.log.ctx = &log_b;
    cfg_b.hal.log.log_msg = test_log_cb;

    inst_a = fl_core_create(&cfg_a);
    inst_b = fl_core_create(&cfg_b);

    if (inst_a == NULL || inst_b == NULL) {
        fprintf(stderr, "FAIL: fl_core_create returned NULL\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    if (log_a.msg_count != 1u || log_b.msg_count != 1u ||
        log_a.last_level != (int)FL_LOG_INFO || log_b.last_level != (int)FL_LOG_INFO) {
        fprintf(stderr, "FAIL: per-instance HAL log callback mismatch (a=%u b=%u)\n",
                log_a.msg_count, log_b.msg_count);
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    /* Invalid sample rate guard. */
    {
        fl_core_config_t bad = fl_core_default_config(100.0, BLOCK_FRAMES);
        if (fl_core_create(&bad) != NULL) {
            fprintf(stderr, "FAIL: invalid sample rate should return NULL\n");
            fl_core_destroy(inst_a);
            fl_core_destroy(inst_b);
            return 1;
        }
    }

    /* Parameter clamping and isolation. */
    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_set_param(inst_b, FL_PARAM_MASTER_GAIN, 0.25f);
    if (fabsf(fl_core_get_param(inst_a, FL_PARAM_MASTER_GAIN) - 0.5f) > 1.0e-6f ||
        fabsf(fl_core_get_param(inst_b, FL_PARAM_MASTER_GAIN) - 0.25f) > 1.0e-6f) {
        fprintf(stderr, "FAIL: parameter isolation mismatch\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, 9.0f);
    if (fabsf(fl_core_get_param(inst_a, FL_PARAM_MASTER_GAIN) - 1.0f) > 1.0e-6f) {
        fprintf(stderr, "FAIL: master gain upper clamp failed\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }
    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, NAN);
    if (fl_core_get_param(inst_a, FL_PARAM_MASTER_GAIN) != 0.0f) {
        fprintf(stderr, "FAIL: NaN parameter clamp failed\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    /* Configure distinct waveforms: A = PolyBLEP Saw, B = Sine. */
    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_set_param(inst_a, FL_PARAM_OSC_WAVEFORM, 1.0f);
    fl_core_set_param(inst_b, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_set_param(inst_b, FL_PARAM_OSC_WAVEFORM, 0.0f);
    fl_core_set_param(inst_b, FL_PARAM_OSC_DETUNE_CENTS, 12.0f);

    fl_core_note_on(inst_a, 60u, 127u);
    fl_core_note_on(inst_b, 69u, 127u);

    for (k = 0u; k < 4u; ++k) {
        fl_core_process(inst_a, a_l, a_r, BLOCK_FRAMES);
        fl_core_process(inst_b, b_l, b_r, BLOCK_FRAMES);
    }

    rms_a = compute_rms(a_l, BLOCK_FRAMES);
    rms_b = compute_rms(b_l, BLOCK_FRAMES);
    if (rms_a <= 0.05f || rms_b <= 0.03f || fabsf(rms_a - rms_b) < 0.02f) {
        fprintf(stderr, "FAIL: unexpected RMS values (a=%f, b=%f)\n", (double)rms_a, (double)rms_b);
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    /* Release instance A; instance B must remain unaffected (zero cross-talk). */
    fl_core_note_off(inst_a, 60u);
    for (k = 0u; k < 20u; ++k) {
        fl_core_process(inst_a, a_l, a_r, BLOCK_FRAMES);
        fl_core_process(inst_b, b_l, b_r, BLOCK_FRAMES);
    }

    rms_a = compute_rms(a_l, BLOCK_FRAMES);
    rms_b = compute_rms(b_l, BLOCK_FRAMES);
    if (rms_a > 0.005f || rms_b < 0.03f) {
        fprintf(stderr, "FAIL: cross-talk detected after note_off(A) (a=%f, b=%f)\n",
                (double)rms_a, (double)rms_b);
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    /* Verify asymmetric PolyBLEP Pulse (PW = 0.25) keeps near-zero DC offset. */
    {
        enum { PULSE_FRAMES = 4800u };
        float p_l[PULSE_FRAMES];
        float p_r[PULSE_FRAMES];
        float mean_dc;

        fl_core_set_param(inst_a, FL_PARAM_OSC_WAVEFORM, 2.0f);
        fl_core_set_param(inst_a, FL_PARAM_OSC_PULSE_WIDTH, 0.25f);
        fl_core_set_param(inst_a, FL_PARAM_ENV_ATTACK_MS, 0.5f);
        fl_core_note_on(inst_a, 69u, 127u);

        for (k = 0u; k < 4u; ++k) {
            fl_core_process(inst_a, a_l, a_r, BLOCK_FRAMES);
        }
        fl_core_process(inst_a, p_l, p_r, PULSE_FRAMES);
        mean_dc = compute_mean(p_l, PULSE_FRAMES);
        if (!isfinite(mean_dc) || fabsf(mean_dc) > 0.05f) {
            fprintf(stderr, "FAIL: PolyBLEP Pulse DC offset too high (mean=%f)\n", (double)mean_dc);
            fl_core_destroy(inst_a);
            fl_core_destroy(inst_b);
            return 1;
        }
    }

    /* Verify lock-free stereo oscilloscope ring buffer & .rodata metadata tables. */
    {
        float sc_l[128], sc_r[128];
        uint32_t got = fl_core_read_scope(inst_a, sc_l, sc_r, 128u);
        float sc_rms = (got == 128u) ? compute_rms(sc_l, 128u) : -1.0f;
        uint32_t ei, mi;
        if (got != 128u || !isfinite(sc_rms) || sc_rms < 0.01f) {
            fprintf(stderr, "FAIL: fl_core_read_scope invalid (got=%u rms=%f)\n", got, (double)sc_rms);
            fl_core_destroy(inst_a);
            fl_core_destroy(inst_b);
            return 1;
        }
        for (ei = 0u; ei < (uint32_t)FL_ENGINE_REGISTRY_COUNT; ++ei) {
            const char *fam = fl_engine_family_name(ei);
            if (fam == NULL || fam[0] == '\0') {
                fprintf(stderr, "FAIL: empty family name for engine %u\n", ei);
                fl_core_destroy(inst_a);
                fl_core_destroy(inst_b);
                return 1;
            }
            for (mi = 0u; mi < 8u; ++mi) {
                const char *mn = fl_engine_macro_name(ei, mi);
                if (mn == NULL || mn[0] == '\0') {
                    fprintf(stderr, "FAIL: empty macro name for eng %u macro %u\n", ei, mi);
                    fl_core_destroy(inst_a);
                    fl_core_destroy(inst_b);
                    return 1;
                }
            }
        }
        for (ei = 0u; ei < 8u; ++ei) {
            for (mi = 0u; mi < 3u; ++mi) {
                const char *pn = fl_fx_param_name(ei, mi);
                if (pn == NULL || pn[0] == '\0') {
                    fprintf(stderr, "FAIL: empty fx param name for fx %u p %u\n", ei, mi);
                    fl_core_destroy(inst_a);
                    fl_core_destroy(inst_b);
                    return 1;
                }
            }
        }
    }

    if (fl_core_get_dropped_events(inst_a) != 0u || fl_core_get_dropped_events(inst_b) != 0u) {
        fprintf(stderr, "FAIL: unexpected dropped events\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    fl_core_destroy(inst_a);
    fl_core_destroy(inst_b);

    if (!test_poly32_steal_mpe_smat()) {
        return 1;
    }

    printf("PASS: test_v2_multi_instance (%s) rms_a=%.5f rms_b=%.5f poly32+mpe+smat=OK\n",
           fl_core_version_string(), (double)rms_a, (double)rms_b);
    return 0;
}
