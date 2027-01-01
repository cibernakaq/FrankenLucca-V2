/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave W5 verification: 11 new engines (57..67: 4 solo kernels, FM6-DX,
 * PROPHET-R4, MI-BRAIDS/RINGS/WARPS/PLAITS/ELEMENTS), DX7 .syx parser
 * (128/155/4104 bytes), DC/peak/RMS health, and multi-instance isolation. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define SR    48000.0
#define BLOCK 256u

static int check(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        return 0;
    }
    return 1;
}

static int test_w5_engines_health(void)
{
    fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
    fl_core_t *c_a, *c_b;
    float l[BLOCK], r[BLOCK], lb[BLOCK], rb[BLOCK];
    uint32_t e, blk, i;

    fl_engines_attach_config(&cfg);
    c_a = fl_core_create(&cfg);
    c_b = fl_core_create(&cfg);
    if (!check(c_a != NULL && c_b != NULL, "core create")) {
        fl_core_destroy(c_a); fl_core_destroy(c_b); return 0;
    }
    if (!check(fl_core_engine_count(c_a) >= 68u, "at least 68 engines registered")) {
        fl_core_destroy(c_a); fl_core_destroy(c_b); return 0;
    }

    for (e = 57u; e < 68u; ++e) {
        double sum_sq = 0.0, sum_dc = 0.0, max_pk = 0.0;
        uint32_t total = 0u;
        fl_core_all_notes_off(c_a);
        fl_core_set_param(c_a, FL_PARAM_ENGINE_ID, (float)e);
        fl_core_set_param(c_a, FL_PARAM_MASTER_GAIN, 0.50f);
        fl_core_set_param(c_a, FL_PARAM_FX_TYPE, 0.0f);
        fl_core_set_param(c_a, FL_PARAM_FILTER_ENABLED, 0.0f);
        fl_core_set_param(c_a, FL_PARAM_MACRO_0, 0.25f);
        fl_core_set_param(c_a, FL_PARAM_MACRO_1, 0.55f);
        fl_core_set_param(c_a, FL_PARAM_MACRO_2, 0.60f);
        fl_core_set_param(c_a, FL_PARAM_MACRO_3, 0.45f);
        fl_core_set_param(c_a, FL_PARAM_MACRO_4, 0.65f);
        fl_core_set_param(c_a, FL_PARAM_MACRO_5, 0.72f);
        fl_core_set_param(c_a, FL_PARAM_MACRO_6, 0.35f);
        fl_core_set_param(c_a, FL_PARAM_MACRO_7, 0.50f);
        fl_core_note_on(c_a, 60u, 112u);

        for (blk = 0u; blk < 40u; ++blk) {
            fl_core_process(c_a, l, r, BLOCK);
            for (i = 0u; i < BLOCK; ++i) {
                float sl = l[i], sr_v = r[i];
                if (!check(isfinite(sl) && isfinite(sr_v), "finite output")) {
                    fl_core_destroy(c_a); fl_core_destroy(c_b); return 0;
                }
                if (fabsf(sl) > max_pk) { max_pk = fabsf(sl); }
                if (fabsf(sr_v) > max_pk) { max_pk = fabsf(sr_v); }
                sum_sq += (double)sl * sl + (double)sr_v * sr_v;
                sum_dc += (double)sl + (double)sr_v;
                total += 2u;
            }
        }
        {
            double rms = sqrt(sum_sq / (double)total);
            double dc = fabs(sum_dc / (double)total);
            printf("INFO: eng[%2u] %-12s rms=%.4f peak=%.4f dc=%.5f\n",
                   e, fl_core_engine_name(c_a, e), rms, max_pk, dc);
            if (!check(rms > 0.02 && max_pk <= 1.25 && dc < 0.025,
                       "W5 engine RMS/peak/DC gate")) {
                fl_core_destroy(c_a); fl_core_destroy(c_b); return 0;
            }
        }
    }

    /* Multi-instance isolation check (engine 63 vs 61). */
    fl_core_all_notes_off(c_a);
    fl_core_set_param(c_a, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_MI_BRAIDS);
    fl_core_set_param(c_b, FL_PARAM_ENGINE_ID, (float)FL_ENGINE_FM6_DX);
    fl_core_note_on(c_a, 60u, 110u);
    fl_core_note_on(c_b, 60u, 110u);
    {
        double diff = 0.0;
        for (blk = 0u; blk < 10u; ++blk) {
            fl_core_process(c_a, l, r, BLOCK);
            fl_core_process(c_b, lb, rb, BLOCK);
            for (i = 0u; i < BLOCK; ++i) { diff += fabs((double)(l[i] - lb[i])); }
        }
        if (!check(diff > 1.0, "multi-instance isolation")) {
            fl_core_destroy(c_a); fl_core_destroy(c_b); return 0;
        }
    }

    fl_core_destroy(c_a);
    fl_core_destroy(c_b);
    return 1;
}

static int test_fm6_syx_parser(void)
{
    uint8_t v155[155];
    uint8_t v128[128];
    uint8_t bank[4104];
    fl_fm6_patch_t p;

    memset(v155, 0, sizeof(v155));
    v155[134] = 4u; /* Alg 5 */
    v155[135] = 6u; /* FB 6 */
    v155[144] = 24u;
    memcpy(v155 + 145u, "E.PIANO 1 ", 10u);
    if (!check(fl_fm6_parse_syx(v155, sizeof(v155), &p) && p.algorithm == 4u &&
               p.feedback == 6u && strncmp(p.name, "E.PIANO 1", 9u) == 0,
               "parse 155B DX7 voice")) { return 0; }

    memset(v128, 0, sizeof(v128));
    v128[110] = 17u;
    v128[111] = 5u;
    v128[117] = 24u;
    memcpy(v128 + 118u, "BRASS 1   ", 10u);
    if (!check(fl_fm6_parse_syx(v128, sizeof(v128), &p) && p.algorithm == 17u &&
               p.feedback == 5u && strncmp(p.name, "BRASS 1", 7u) == 0,
               "parse 128B packed DX7 voice")) { return 0; }

    memset(bank, 0, sizeof(bank));
    bank[0] = 0xF0u; bank[1] = 0x43u; bank[3] = 0x09u; bank[4103] = 0xF7u;
    memcpy(bank + 6u, v128, 128u);
    if (!check(fl_fm6_parse_syx(bank, sizeof(bank), &p) && p.algorithm == 17u,
               "parse 4104B DX7 bank")) { return 0; }

    if (!check(!fl_fm6_parse_syx(v128, 10u, &p) && !fl_fm6_parse_syx(NULL, 128u, &p),
               "reject corrupt/NULL syx")) { return 0; }
    return 1;
}

int main(void)
{
    if (!test_w5_engines_health()) { return 1; }
    if (!test_fm6_syx_parser()) { return 1; }
    printf("PASS: test_engines_w5_expansion (68 engines, 11 new healthy, DX7 .syx parser)\n");
    return 0;
}
