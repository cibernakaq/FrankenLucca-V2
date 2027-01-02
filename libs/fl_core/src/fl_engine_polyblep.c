/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_engine.h"
#include "fl_v2/fl_polyblep.h"

#include <math.h>
#include <stddef.h>

static void polyblep_v_init(void *state, const void *shared, double sample_rate)
{
    fl_polyblep_osc_t *osc = (fl_polyblep_osc_t *)state;
    (void)shared;
    fl_polyblep_init(osc, sample_rate);
}

static void polyblep_v_note_on(void *state, const void *shared,
                               const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_polyblep_osc_t *osc = (fl_polyblep_osc_t *)state;
    (void)shared;
    (void)seed;
    if (osc != NULL && ctx != NULL) {
        fl_polyblep_set_freq(osc, (double)ctx->freq_hz);
    }
}

static void polyblep_v_render(void *state, const void *shared,
                              const fl_engine_render_ctx_t *ctx,
                              float *out_l, float *out_r, uint32_t frames)
{
    fl_polyblep_osc_t *osc = (fl_polyblep_osc_t *)state;
    double detune_ratio;
    double freq_hz;
    uint32_t i;
    (void)shared;

    if (osc == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    detune_ratio = pow(2.0, (double)ctx->detune_cents / 1200.0);
    freq_hz = (double)ctx->freq_hz * detune_ratio;
    fl_polyblep_set_freq(osc, freq_hz);
    fl_polyblep_set_wave(osc, (fl_polyblep_wave_t)(int)ctx->waveform);
    fl_polyblep_set_pulse_width(osc, ctx->pulse_width);

    for (i = 0u; i < frames; ++i) {
        float s = fl_polyblep_next(osc);
        out_l[i] = s;
        out_r[i] = s;
    }
}

const fl_engine_vtable_t fl_vtable_polyblep = {
    FL_ENGINE_ABI_VERSION,
    "fl.polyblep.smoke",
    "PolyBLEP Smoke",
    0u,
    sizeof(fl_polyblep_osc_t),
    NULL,
    polyblep_v_init,
    polyblep_v_note_on,
    polyblep_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_polyblep_vtable(void)
{
    return &fl_vtable_polyblep;
}
