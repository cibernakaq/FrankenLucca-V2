/* SPDX-License-Identifier: Apache-2.0 */
/* Studio FX 10: Stereo Ping-Pong / Tape Delay (Q15 ring, wow/flutter, tanh saturation). */

#include "fl_v2/fl_fx.h"

#include <math.h>
#include <string.h>

static float dly_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) { return lo; }
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

static float dly_read_q15(const int16_t *buf, uint32_t wp, float dly)
{
    float d = dly_clampf(dly, 16.0f, (float)(FL_TDLY_MAX_SAMP - 2u));
    uint32_t i0 = (uint32_t)d;
    float frac = d - (float)i0;
    uint32_t idx0 = (wp + FL_TDLY_MAX_SAMP - i0) & (FL_TDLY_MAX_SAMP - 1u);
    uint32_t idx1 = (idx0 + FL_TDLY_MAX_SAMP - 1u) & (FL_TDLY_MAX_SAMP - 1u);
    float a = (float)buf[idx0] * (1.0f / 32768.0f);
    float b = (float)buf[idx1] * (1.0f / 32768.0f);
    return a * (1.0f - frac) + b * frac;
}

void fl_tape_delay_reset(fl_tape_delay_st_t *st)
{
    if (st != NULL) {
        memset(st, 0, sizeof(*st));
    }
}

void fl_tape_delay_process_f32(fl_tape_delay_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float time01, float fb01, float tone01, float wet_mix)
{
    float safe_fs = (isfinite(fs) && fs >= 8000.0f) ? fs : 48000.0f;
    float w = dly_clampf(wet_mix, 0.0f, 1.0f);
    float base_s = (0.04f + 0.28f * dly_clampf(time01, 0.0f, 1.0f)) * safe_fs;
    float fb = 0.08f + 0.80f * dly_clampf(fb01, 0.0f, 1.0f);
    float lp_c = 1.0f - expf(-6.2831853f * (600.0f + 9000.0f * dly_clampf(tone01, 0.0f, 1.0f)) / safe_fs);
    float wow_inc = 0.85f / safe_fs;
    uint32_t i;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u || w <= 0.0f) {
        return;
    }
    if (base_s > (float)(FL_TDLY_MAX_SAMP - 64u)) {
        base_s = (float)(FL_TDLY_MAX_SAMP - 64u);
    }

    for (i = 0u; i < frames; ++i) {
        float xl = isfinite(io_l[i]) ? io_l[i] : 0.0f;
        float xr = isfinite(io_r[i]) ? io_r[i] : 0.0f;
        float wow = sinf(6.2831853f * st->wow_ph) * 6.0f;
        float yl = dly_read_q15(st->buf[0], st->wp, base_s + wow);
        float yr = dly_read_q15(st->buf[1], st->wp, base_s * 0.75f - wow);
        float wl, wr;

        st->lp_l += lp_c * (yl - st->lp_l);
        st->lp_r += lp_c * (yr - st->lp_r);
        /* Gentle cross-fed ping-pong with tape tanh saturation */
        wl = tanhf((xl + st->lp_r * fb) * 1.15f);
        wr = tanhf((xr + st->lp_l * fb) * 1.15f);
        st->buf[0][st->wp] = (int16_t)dly_clampf(wl * 32767.0f, -32767.0f, 32767.0f);
        st->buf[1][st->wp] = (int16_t)dly_clampf(wr * 32767.0f, -32767.0f, 32767.0f);
        st->wp = (st->wp + 1u) & (FL_TDLY_MAX_SAMP - 1u);

        io_l[i] = xl * (1.0f - w) + yl * w;
        io_r[i] = xr * (1.0f - w) + yr * w;
        st->wow_ph += wow_inc;
        if (st->wow_ph >= 1.0f) { st->wow_ph -= 1.0f; }
    }
}
