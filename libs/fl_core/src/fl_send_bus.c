/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 3 global stereo Send/Return FX buses with atomic control-thread updates
 * and automatic silence tail-gating (0% CPU when sends are 0). */

#include "fl_core_internal.h"

#include <math.h>
#include <stddef.h>

static float fl_sb_clampf(float v, float lo, float hi)
{
    if (!isfinite(v)) { return lo; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

void fl_send_bus_init(fl_core_t *core, double sample_rate)
{
    static const uint32_t k_def_fx[FL_SEND_BUS_COUNT] = {
        (uint32_t)FL_FX_FDN8_REVERB,
        (uint32_t)FL_FX_PINGPONG,
        (uint32_t)FL_FX_SHIMMER
    };
    uint32_t t, b;
    if (core == NULL) { return; }

    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        for (b = 0u; b < FL_SEND_BUS_COUNT; ++b) {
            FL_ATOMIC_INIT(&core->track_send[t][b], fl_f2u(0.0f));
        }
    }
    for (b = 0u; b < FL_SEND_BUS_COUNT; ++b) {
        FL_ATOMIC_INIT(&core->send_bus_type[b], k_def_fx[b]);
        FL_ATOMIC_INIT(&core->send_bus_gain[b], fl_f2u(0.75f));
        FL_ATOMIC_INIT(&core->send_bus_p0[b], fl_f2u(0.55f));
        FL_ATOMIC_INIT(&core->send_bus_p1[b], fl_f2u(0.45f));
        FL_ATOMIC_INIT(&core->send_bus_p2[b], fl_f2u(0.35f));
        fl_fx_insert_init(&core->send_fx[b], sample_rate);
        core->send_tail_rem[b] = 0u;
    }
}

void fl_core_set_track_send(fl_core_t *core, uint32_t track_idx,
                            uint32_t bus_idx, float level_01)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || bus_idx >= FL_SEND_BUS_COUNT) {
        return;
    }
    FL_ATOMIC_STORE(&core->track_send[track_idx][bus_idx],
                    fl_f2u(fl_sb_clampf(level_01, 0.0f, 1.0f)), FL_MO_RELEASE);
}

float fl_core_get_track_send(const fl_core_t *core, uint32_t track_idx,
                             uint32_t bus_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || bus_idx >= FL_SEND_BUS_COUNT) {
        return 0.0f;
    }
    return fl_u2f(FL_ATOMIC_LOAD(&((fl_core_t *)core)->track_send[track_idx][bus_idx], FL_MO_ACQUIRE));
}

void fl_core_set_send_bus(fl_core_t *core, uint32_t bus_idx,
                          const fl_send_bus_cfg_t *cfg)
{
    uint32_t ftype;
    if (core == NULL || cfg == NULL || bus_idx >= FL_SEND_BUS_COUNT) {
        return;
    }
    ftype = (cfg->fx_type < (uint32_t)FL_FX_TYPE_COUNT) ? cfg->fx_type : (uint32_t)FL_FX_BYPASS;
    FL_ATOMIC_STORE(&core->send_bus_type[bus_idx], ftype, FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->send_bus_gain[bus_idx], fl_f2u(fl_sb_clampf(cfg->return_gain, 0.0f, 1.5f)), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->send_bus_p0[bus_idx], fl_f2u(fl_sb_clampf(cfg->p0, 0.0f, 1.0f)), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->send_bus_p1[bus_idx], fl_f2u(fl_sb_clampf(cfg->p1, 0.0f, 1.0f)), FL_MO_RELEASE);
    FL_ATOMIC_STORE(&core->send_bus_p2[bus_idx], fl_f2u(fl_sb_clampf(cfg->p2, 0.0f, 1.0f)), FL_MO_RELEASE);
}

void fl_core_get_send_bus(const fl_core_t *core, uint32_t bus_idx,
                          fl_send_bus_cfg_t *out_cfg)
{
    fl_core_t *c = (fl_core_t *)core;
    if (core == NULL || out_cfg == NULL || bus_idx >= FL_SEND_BUS_COUNT) {
        return;
    }
    out_cfg->fx_type     = FL_ATOMIC_LOAD(&c->send_bus_type[bus_idx], FL_MO_ACQUIRE);
    out_cfg->return_gain = fl_u2f(FL_ATOMIC_LOAD(&c->send_bus_gain[bus_idx], FL_MO_ACQUIRE));
    out_cfg->p0          = fl_u2f(FL_ATOMIC_LOAD(&c->send_bus_p0[bus_idx], FL_MO_ACQUIRE));
    out_cfg->p1          = fl_u2f(FL_ATOMIC_LOAD(&c->send_bus_p1[bus_idx], FL_MO_ACQUIRE));
    out_cfg->p2          = fl_u2f(FL_ATOMIC_LOAD(&c->send_bus_p2[bus_idx], FL_MO_ACQUIRE));
}

void fl_send_bus_process(fl_core_t *core,
                         float send_l[FL_SEND_BUS_COUNT][FL_VOICE_SUBBLOCK],
                         float send_r[FL_SEND_BUS_COUNT][FL_VOICE_SUBBLOCK],
                         float *out_l, float *out_r, uint32_t frames)
{
    uint32_t b, i;
    for (b = 0u; b < FL_SEND_BUS_COUNT; ++b) {
        float pk = 0.0f;
        uint32_t ftype = FL_ATOMIC_LOAD(&core->send_bus_type[b], FL_MO_ACQUIRE);
        float ret_gain = fl_u2f(FL_ATOMIC_LOAD(&core->send_bus_gain[b], FL_MO_ACQUIRE));
        float p0, p1, p2;

        if (ftype == (uint32_t)FL_FX_BYPASS || ftype >= (uint32_t)FL_FX_TYPE_COUNT || ret_gain <= 0.0f) {
            core->send_tail_rem[b] = 0u;
            continue;
        }
        for (i = 0u; i < frames; ++i) {
            float al = fabsf(send_l[b][i]);
            float ar = fabsf(send_r[b][i]);
            if (al > pk) { pk = al; }
            if (ar > pk) { pk = ar; }
        }
        if (pk > 1e-5f) {
            core->send_tail_rem[b] = 48000u;
        } else if (core->send_tail_rem[b] == 0u) {
            continue;
        } else if (core->send_tail_rem[b] > frames) {
            core->send_tail_rem[b] -= frames;
        } else {
            core->send_tail_rem[b] = 0u;
        }

        p0 = fl_u2f(FL_ATOMIC_LOAD(&core->send_bus_p0[b], FL_MO_ACQUIRE));
        p1 = fl_u2f(FL_ATOMIC_LOAD(&core->send_bus_p1[b], FL_MO_ACQUIRE));
        p2 = fl_u2f(FL_ATOMIC_LOAD(&core->send_bus_p2[b], FL_MO_ACQUIRE));
        fl_fx_insert_process_stereo(&core->send_fx[b], (fl_fx_type_t)ftype,
                                    1.0f, p0, p1, p2,
                                    send_l[b], send_r[b], frames);
        for (i = 0u; i < frames; ++i) {
            out_l[i] += send_l[b][i] * ret_gain;
            out_r[i] += send_r[b][i] * ret_gain;
        }
    }
}
