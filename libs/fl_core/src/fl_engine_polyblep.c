/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_engine.h"
#include "fl_v2/fl_polyblep.h"

#include <math.h>
#include <stddef.h>

#ifdef __cplusplus
static_assert(sizeof(fl_polyblep_osc_t) <= FL_ENGINE_VOICE_STATE_MAX,
              "fl_polyblep_osc_t exceeds FL_ENGINE_VOICE_STATE_MAX");
#else
_Static_assert(sizeof(fl_polyblep_osc_t) <= FL_ENGINE_VOICE_STATE_MAX,
               "fl_polyblep_osc_t exceeds FL_ENGINE_VOICE_STATE_MAX");
#endif

static void polyblep_v_init(void *state, double sample_rate)
{
    fl_polyblep_osc_t *osc = (fl_polyblep_osc_t *)state;
    fl_polyblep_init(osc, sample_rate);
}

static void polyblep_v_note_on(void *state, float freq_hz, float velocity, uint32_t seed)
{
    fl_polyblep_osc_t *osc = (fl_polyblep_osc_t *)state;
    (void)velocity;
    (void)seed;
    fl_polyblep_set_freq(osc, (double)freq_hz);
}

static void polyblep_v_render(void *state, const fl_engine_render_ctx_t *ctx,
                              float *out_l, float *out_r, uint32_t frames)
{
    fl_polyblep_osc_t *osc = (fl_polyblep_osc_t *)state;
    double detune_ratio;
    double freq_hz;
    uint32_t i;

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

static const fl_engine_vtable_t k_polyblep_vtable = {
    FL_ENGINE_ABI_VERSION,
    "fl.polyblep.smoke",
    "PolyBLEP Smoke",
    sizeof(fl_polyblep_osc_t),
    polyblep_v_init,
    polyblep_v_note_on,
    polyblep_v_render
};

const fl_engine_vtable_t *fl_engine_polyblep_vtable(void)
{
    return &k_polyblep_vtable;
}
