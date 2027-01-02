/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Insert FX #61 (62nd slot): MICRO-LOOP — Clean-room always-listening stereo
 * micro-looper inspired by clock-stretched Tape/Stretch/Env looping + Slip echo
 * and cumulative Overdub. Zero heap, zero globals, FTZ/DAZ safe. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <string.h>

/* Musical clock ratios (sub-octave, -5th, -4th, unity, +4th, +5th, +octave) */
static const float k_mloop_clock_ratios[7] = {
    0.50f, 0.6666667f, 0.75f, 1.00f, 1.3333333f, 1.50f, 2.00f
};

void fl_fx_microloop_process_f32(fl_fx_microloop_st_t *st,
                                 float *io_l, float *io_r,
                                 uint32_t frames, float fs,
                                 float p0_mode_clk, float p1_loop_len,
                                 float p2_dub_slip, float wet_mix)
{
    uint32_t i, mode, clk_idx, len_samp;
    float clock_rate, overdub, slip_amt, w, inv_w;
    float env_a = expf(-1.0f / (0.008f * (fs > 8000.0f ? fs : 48000.0f)));
    float env_r = expf(-1.0f / (0.090f * (fs > 8000.0f ? fs : 48000.0f)));

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) {
        return;
    }
    if (fs < 8000.0f) { fs = 48000.0f; }

    /* p0: 0..0.33=TAPE, 0.33..0.66=STRETCH, 0.66..1.0=ENV stutter; fractional part picks clock step */
    {
        float p0 = flm_clampf(p0_mode_clk, 0.0f, 1.0f);
        float scaled = p0 * 3.0f;
        mode = (uint32_t)scaled;
        if (mode > 2u) { mode = 2u; }
        clk_idx = (uint32_t)((scaled - (float)mode) * 6.99f);
        if (clk_idx > 6u) { clk_idx = 6u; }
        clock_rate = k_mloop_clock_ratios[clk_idx];
    }

    len_samp = (uint32_t)(1024.0f + flm_clampf(p1_loop_len, 0.0f, 1.0f) * (float)(FL_MLOOP_BUF_LEN - 1025u));
    if (len_samp < 512u) { len_samp = 512u; }
    if (len_samp > FL_MLOOP_BUF_LEN) { len_samp = FL_MLOOP_BUF_LEN; }

    /* p2: lower half controls Overdub retention, upper half adds Slip reverse/octave scatter */
    overdub = flm_clampf(p2_dub_slip * 1.15f, 0.0f, 0.88f);
    slip_amt = flm_clampf((p2_dub_slip - 0.35f) / 0.65f, 0.0f, 1.0f);
    w = flm_clampf(wet_mix, 0.0f, 1.0f);
    inv_w = 1.0f - w;

    for (i = 0u; i < frames; ++i) {
        float xl = isfinite(io_l[i]) ? io_l[i] : 0.0f;
        float xr = isfinite(io_r[i]) ? io_r[i] : 0.0f;
        float abs_in = 0.5f * (fabsf(xl) + fabsf(xr));
        float yl, yr, r_pos, frac, sl0, sl1, sr0, sr1;
        uint32_t idx0, idx1, wr;

        /* Envelope follower for ENV stutter & dynamic freeze trigger */
        if (abs_in > st->env) {
            st->env = env_a * st->env + (1.0f - env_a) * abs_in;
        } else {
            st->env = env_r * st->env + (1.0f - env_r) * abs_in;
        }

        /* Clock-stretched write (cumulative overdub inside rolling window) */
        st->clk_acc += clock_rate;
        while (st->clk_acc >= 1.0f) {
            st->clk_acc -= 1.0f;
            wr = st->wpos % len_samp;
            if (mode == 2u && st->env > 0.22f) {
                /* ENV mode holds micro-loop on loud transients */
                st->buf_l[wr] = flm_clampf(st->buf_l[wr] * 0.94f + xl * 0.18f, -1.5f, 1.5f);
                st->buf_r[wr] = flm_clampf(st->buf_r[wr] * 0.94f + xr * 0.18f, -1.5f, 1.5f);
            } else {
                float prev_l = st->buf_l[wr];
                float prev_r = st->buf_r[wr];
                float feed = 0.25f + 0.65f * overdub;
                st->buf_l[wr] = flm_clampf(prev_l * overdub + xl * (1.0f - 0.35f * overdub) + prev_r * (0.08f * slip_amt), -1.5f, 1.5f);
                st->buf_r[wr] = flm_clampf(prev_r * overdub + xr * (1.0f - 0.35f * overdub) + prev_l * (0.08f * slip_amt), -1.5f, 1.5f);
                (void)feed;
            }
            st->wpos = (st->wpos + 1u) % len_samp;
        }

        /* Read head by algorithm */
        if (mode == 0u) {
            /* TAPE: stepped speed & direction */
            st->rpos += clock_rate;
        } else if (mode == 1u) {
            /* STRETCH: dual Hann-windowed overlapping granular read heads */
            st->rpos += clock_rate * 0.5f;
            st->grain_ph += 1.0f / (float)((len_samp / 4u) + 64u);
            if (st->grain_ph >= 1.0f) { st->grain_ph -= 1.0f; }
        } else {
            /* ENV: tight micro-stutter locked to onset length */
            uint32_t stutter_len = (len_samp / 8u) + 64u;
            st->rpos += 1.0f;
            if (st->rpos >= (float)stutter_len) { st->rpos -= (float)stutter_len; }
        }
        while (st->rpos >= (float)len_samp) { st->rpos -= (float)len_samp; }
        while (st->rpos < 0.0f) { st->rpos += (float)len_samp; }

        r_pos = st->rpos;
        idx0 = ((uint32_t)r_pos) % len_samp;
        idx1 = (idx0 + 1u) % len_samp;
        frac = r_pos - floorf(r_pos);
        sl0 = st->buf_l[idx0]; sl1 = st->buf_l[idx1];
        sr0 = st->buf_r[idx0]; sr1 = st->buf_r[idx1];
        yl = sl0 + (sl1 - sl0) * frac;
        yr = sr0 + (sr1 - sr0) * frac;

        if (mode == 1u) {
            /* Second offset Hann grain for seamless time-stretch */
            float gp = st->grain_ph;
            float g2 = gp + 0.5f; if (g2 >= 1.0f) { g2 -= 1.0f; }
            float w1 = 0.5f - 0.5f * cosf(FLM_TAU * gp);
            float w2 = 0.5f - 0.5f * cosf(FLM_TAU * g2);
            uint32_t idx_b = (idx0 + (len_samp / 2u)) % len_samp;
            yl = yl * w1 + st->buf_l[idx_b] * w2;
            yr = yr * w1 + st->buf_r[idx_b] * w2;
        }

        if (slip_amt > 0.01f) {
            /* SLIP: reverse/octave auto-sampled texture overlay */
            uint32_t rev_idx = (len_samp - 1u) - ((idx0 * 2u) % len_samp);
            yl = yl * (1.0f - 0.45f * slip_amt) + st->buf_r[rev_idx] * (0.45f * slip_amt);
            yr = yr * (1.0f - 0.45f * slip_amt) + st->buf_l[rev_idx] * (0.45f * slip_amt);
        }

        /* Subtle soft-knee output conditioning */
        yl = tanhf(yl * 0.90f);
        yr = tanhf(yr * 0.90f);
        io_l[i] = xl * inv_w + yl * w;
        io_r[i] = xr * inv_w + yr * w;
    }
}
