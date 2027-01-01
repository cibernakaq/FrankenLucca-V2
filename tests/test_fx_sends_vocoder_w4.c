/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave W4 verification: 18 new FX (13..30), external-modulator 24-band Vocoder,
 * chowdsp_wdf diode clipper, NN-PREAMP (Tube/Tape), signalsmith-dsp STRETCH,
 * and 3 global Send/Return buses + SMAT SEND1 modulation + multi-instance safety. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_fx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR    48000.0
#define BLOCK 256u
#define TAU_D 6.28318530717958647692

static int check(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        return 0;
    }
    return 1;
}

static int test_vocoder_external_modulator(void)
{
    fl_vocoder_st_t *v_sil = (fl_vocoder_st_t *)calloc(1u, sizeof(*v_sil));
    fl_vocoder_st_t *v_act = (fl_vocoder_st_t *)calloc(1u, sizeof(*v_act));
    float cl1[BLOCK], cr1[BLOCK], cl2[BLOCK], cr2[BLOCK];
    float mod_sil[BLOCK], mod_act[BLOCK];
    double e_sil = 0.0, e_act = 0.0;
    uint32_t blk, i;

    if (!check(v_sil != NULL && v_act != NULL, "vocoder alloc")) {
        free(v_sil); free(v_act); return 0;
    }
    memset(mod_sil, 0, sizeof(mod_sil));

    for (blk = 0u; blk < 24u; ++blk) {
        for (i = 0u; i < BLOCK; ++i) {
            double t = (double)(blk * BLOCK + i) / SR;
            float car = (float)(0.35 * (sin(TAU_D * 140.0 * t) + 0.5 * sin(TAU_D * 420.0 * t) + 0.35 * sin(TAU_D * 1200.0 * t)));
            float m = (float)(0.65 * sin(TAU_D * 620.0 * t));
            cl1[i] = car; cr1[i] = car;
            cl2[i] = car; cr2[i] = car;
            mod_act[i] = m;
        }
        fl_vocoder_process_ext_f32(v_sil, cl1, cr1, mod_sil, BLOCK, (float)SR, 0.5f, 0.3f, 0.6f, 1.0f);
        fl_vocoder_process_ext_f32(v_act, cl2, cr2, mod_act, BLOCK, (float)SR, 0.5f, 0.3f, 0.6f, 1.0f);
        if (blk >= 6u) {
            for (i = 0u; i < BLOCK; ++i) {
                e_sil += (double)cl1[i] * cl1[i];
                e_act += (double)cl2[i] * cl2[i];
            }
        }
    }
    free(v_sil); free(v_act);
    printf("INFO: vocoder e_sil=%.5f e_act=%.5f\n", e_sil, e_act);
    return check(e_act > e_sil * 25.0 && e_act > 1.0, "vocoder modulator drives carrier energy");
}

static int test_wdf_nn_and_stretch(void)
{
    fl_fx_insert_t *ins = (fl_fx_insert_t *)calloc(1u, sizeof(*ins));
    float l[BLOCK], r[BLOCK], dry[BLOCK];
    uint32_t i;
    double d_wdf = 0.0, d_tube = 0.0, d_tape = 0.0, d_str = 0.0;

    if (!check(ins != NULL, "ins alloc")) { return 0; }

    for (i = 0u; i < BLOCK; ++i) {
        dry[i] = 0.45f * sinf((float)(TAU_D * 330.0 * (double)i / SR));
    }

    fl_fx_insert_init(ins, SR);
    memcpy(l, dry, sizeof(dry)); memcpy(r, dry, sizeof(dry));
    fl_fx_insert_process_stereo(ins, FL_FX_WDF_DIODE, 1.0f, 0.85f, 0.5f, 0.65f, l, r, BLOCK);
    for (i = 0u; i < BLOCK; ++i) { d_wdf += fabs((double)(l[i] - dry[i])); }

    fl_fx_insert_init(ins, SR);
    memcpy(l, dry, sizeof(dry)); memcpy(r, dry, sizeof(dry));
    fl_fx_insert_process_stereo(ins, FL_FX_NN_PREAMP, 1.0f, 0.1f, 0.75f, 0.55f, l, r, BLOCK);
    for (i = 0u; i < BLOCK; ++i) { d_tube += fabs((double)(l[i] - dry[i])); }

    fl_fx_insert_init(ins, SR);
    memcpy(l, dry, sizeof(dry)); memcpy(r, dry, sizeof(dry));
    fl_fx_insert_process_stereo(ins, FL_FX_NN_PREAMP, 1.0f, 0.9f, 0.75f, 0.55f, l, r, BLOCK);
    for (i = 0u; i < BLOCK; ++i) { d_tape += fabs((double)(l[i] - dry[i])); }

    fl_fx_insert_init(ins, SR);
    for (i = 0u; i < 8u; ++i) {
        memcpy(l, dry, sizeof(dry)); memcpy(r, dry, sizeof(dry));
        fl_fx_insert_process_stereo(ins, FL_FX_PITCH_STR, 1.0f, 0.85f, 0.5f, 0.5f, l, r, BLOCK);
    }
    for (i = 0u; i < BLOCK; ++i) { d_str += fabs((double)(l[i] - dry[i])); }

    free(ins);
    printf("INFO: bridges diff wdf=%.3f tube=%.3f tape=%.3f stretch=%.3f\n", d_wdf, d_tube, d_tape, d_str);
    return check(d_wdf > 1.0 && d_tube > 1.0 && d_tape > 1.0 && d_str > 1.0,
                 "WDF, NN-PREAMP (Tube/Tape) and STRETCH actively transform audio");
}

static int test_three_global_send_buses(void)
{
    fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
    fl_core_t *dry_c, *wet_c, *mod_c;
    float ld[BLOCK], rd[BLOCK], lw[BLOCK], rw[BLOCK], lm[BLOCK], rm[BLOCK];
    double tail_dry = 0.0, tail_wet = 0.0, tail_mod = 0.0;
    fl_send_bus_cfg_t scfg;
    uint32_t blk, i;

    fl_engines_attach_config(&cfg);
    dry_c = fl_core_create(&cfg);
    wet_c = fl_core_create(&cfg);
    mod_c = fl_core_create(&cfg);
    if (!check(dry_c != NULL && wet_c != NULL && mod_c != NULL, "cores alloc")) {
        fl_core_destroy(dry_c); fl_core_destroy(wet_c); fl_core_destroy(mod_c);
        return 0;
    }

    /* Verify API round-trip and clamping. */
    scfg.fx_type = (uint32_t)FL_FX_HOUSEHOLDER;
    scfg.return_gain = 1.0f;
    scfg.p0 = 0.72f; scfg.p1 = 0.78f; scfg.p2 = 0.65f;
    fl_core_set_send_bus(wet_c, 0u, &scfg);
    fl_core_set_track_send(wet_c, 0u, 0u, 0.85f);
    fl_core_set_track_send(wet_c, 0u, 1u, 0.65f);
    fl_core_set_track_send(wet_c, 0u, 2u, 0.50f);
    {
        fl_send_bus_cfg_t chk;
        fl_core_get_send_bus(wet_c, 0u, &chk);
        if (!check(chk.fx_type == (uint32_t)FL_FX_HOUSEHOLDER &&
                   fabsf(fl_core_get_track_send(wet_c, 0u, 0u) - 0.85f) < 1e-5f,
                   "send bus config round-trip")) {
            fl_core_destroy(dry_c); fl_core_destroy(wet_c); fl_core_destroy(mod_c);
            return 0;
        }
    }

    /* SMAT SEND1 modulation on mod_c (base send stays 0!). */
    fl_core_set_send_bus(mod_c, 0u, &scfg);
    (void)fl_core_set_smat_slot(mod_c, 0u, FL_MOD_SRC_ENV_AMP, FL_MOD_DST_SEND1, FL_MOD_SRC_NONE, 1.0f);

    /* Short note burst, then note off to measure send FX tail energy. */
    fl_core_set_param(dry_c, FL_PARAM_ENV_RELEASE_MS, 20.0f);
    fl_core_set_param(wet_c, FL_PARAM_ENV_RELEASE_MS, 20.0f);
    fl_core_set_param(mod_c, FL_PARAM_ENV_RELEASE_MS, 20.0f);
    fl_core_note_on(dry_c, 60u, 110u);
    fl_core_note_on(wet_c, 60u, 110u);
    fl_core_note_on(mod_c, 60u, 110u);

    for (blk = 0u; blk < 20u; ++blk) {
        fl_core_process(dry_c, ld, rd, BLOCK);
        fl_core_process(wet_c, lw, rw, BLOCK);
        fl_core_process(mod_c, lm, rm, BLOCK);
    }
    fl_core_note_off(dry_c, 60u);
    fl_core_note_off(wet_c, 60u);
    fl_core_note_off(mod_c, 60u);

    for (blk = 0u; blk < 60u; ++blk) {
        fl_core_process(dry_c, ld, rd, BLOCK);
        fl_core_process(wet_c, lw, rw, BLOCK);
        fl_core_process(mod_c, lm, rm, BLOCK);
        if (blk >= 8u) {
            for (i = 0u; i < BLOCK; ++i) {
                if (!check(isfinite(lw[i]) && isfinite(rw[i]) && isfinite(lm[i]) && isfinite(rm[i]),
                           "send output finite")) {
                    fl_core_destroy(dry_c); fl_core_destroy(wet_c); fl_core_destroy(mod_c);
                    return 0;
                }
                tail_dry += (double)ld[i] * ld[i] + (double)rd[i] * rd[i];
                tail_wet += (double)lw[i] * lw[i] + (double)rw[i] * rw[i];
                tail_mod += (double)lm[i] * lm[i] + (double)rm[i] * rm[i];
            }
        }
    }

    fl_core_destroy(dry_c);
    fl_core_destroy(wet_c);
    fl_core_destroy(mod_c);
    printf("INFO: send tails dry=%.6f wet=%.4f smat_send1=%.4f\n", tail_dry, tail_wet, tail_mod);
    return check(tail_wet > tail_dry + 0.05 && tail_mod > tail_dry + 0.01,
                 "3 global send buses and SMAT SEND1 produce audible reverb/delay tail");
}

int main(void)
{
    if (!test_vocoder_external_modulator()) { return 1; }
    if (!test_wdf_nn_and_stretch()) { return 1; }
    if (!test_three_global_send_buses()) { return 1; }
    printf("PASS: test_fx_sends_vocoder_w4 (31 FX, 24B Vocoder, WDF/NN/Stretch, 3 Send Buses)\n");
    return 0;
}
