/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room spatial & granular FX: SHIMMER, AIR-VERB (4x4 Householder),
 * and GRAN CLOUD. Zero V1 GPL code, zero mutable globals, zero heap. */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <stddef.h>

#define FL_RG_TAU 6.28318530717958647692f

static uint32_t fl_rg_rng(uint32_t *s)
{
    uint32_t x = *s;
    if (x == 0u) { x = 0x6D2B79F5u; }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static float fl_rg_read_lin_f32(const float *buf, uint32_t len, uint32_t wp, float delay)
{
    int32_t idx;
    uint32_t i0, i1;
    float f = delay - floorf(delay);
    idx = (int32_t)wp - (int32_t)floorf(delay);
    while (idx < 0) { idx += (int32_t)len; }
    i0 = (uint32_t)idx % len;
    i1 = (i0 + 1u) % len;
    return buf[i0] + f * (buf[i1] - buf[i0]);
}

void fl_shimmer_process_f32(fl_shimmer_st_t *st, float *io_l, float *io_r,
                            uint32_t frames, float fs,
                            float p0, float p1, float p2, float wet_mix)
{
    static const uint32_t k_lens[4] = { 643u, 877u, 1103u, 1399u };
    float fb = 0.42f + p0 * 0.46f;
    float shim_amt = p1 * 0.55f;
    float lp_a = 1.0f - expf(-FL_RG_TAU * (1200.0f + p2 * 8500.0f) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i, k;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float d[4], sum = 0.0f;
        float sh_in, p0_s, p1_s, w0, w1, pitch_up;
        float ph0 = st->pt_ph;
        float ph1 = ph0 + 0.5f;
        if (ph1 >= 1.0f) { ph1 -= 1.0f; }

        for (k = 0u; k < 4u; ++k) {
            uint32_t wp = st->wp[k];
            d[k] = st->buf[k][wp];
            st->lp[k] += lp_a * (d[k] - st->lp[k]);
            d[k] = st->lp[k];
            sum += d[k];
        }

        sh_in = 0.5f * (d[0] + d[2]);
        st->pt_buf[0][st->pt_wp] = sh_in;
        p0_s = fl_rg_read_lin_f32(st->pt_buf[0], FL_SHIM_PT_BUF, st->pt_wp, 64.0f + (1.0f - ph0) * 620.0f);
        p1_s = fl_rg_read_lin_f32(st->pt_buf[0], FL_SHIM_PT_BUF, st->pt_wp, 64.0f + (1.0f - ph1) * 620.0f);
        w0 = 0.5f * (1.0f - cosf(ph0 * FL_RG_TAU));
        w1 = 0.5f * (1.0f - cosf(ph1 * FL_RG_TAU));
        pitch_up = (p0_s * w0 + p1_s * w1) * shim_amt;
        st->pt_wp = (st->pt_wp + 1u) % FL_SHIM_PT_BUF;
        st->pt_ph += 1.0f / 620.0f;
        if (st->pt_ph >= 1.0f) { st->pt_ph -= 1.0f; }

        /* 4x4 Householder orthogonal feedback matrix H = I - 0.5 * 1 * 1^T */
        for (k = 0u; k < 4u; ++k) {
            float inj = ((k & 1u) == 0u) ? xl : xr;
            float mix = d[k] - 0.5f * sum;
            st->buf[k][st->wp[k]] = tanhf(inj * 0.45f + (mix + pitch_up) * fb);
            st->wp[k] = (st->wp[k] + 1u) % k_lens[k];
        }

        io_l[i] = dry * xl + wet_mix * flm_clampf(0.55f * (d[0] + d[2]), -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(0.55f * (d[1] + d[3]), -2.0f, 2.0f);
    }
}

void fl_householder_process_f32(fl_householder_st_t *st, float *io_l, float *io_r,
                                uint32_t frames, float fs,
                                float p0, float p1, float p2, float wet_mix)
{
    /* Clean-room prime delay lengths per stage (all < FL_HH_MAX_DLY = 512). */
    static const uint16_t k_dly[FL_HH_STAGES][FL_HH_LINES] = {
        {  53u,  79u, 113u, 149u },
        {  89u, 131u, 181u, 229u },
        { 139u, 199u, 263u, 331u },
        { 211u, 283u, 373u, 467u }
    };
    float size = 0.45f + p0 * 0.54f;
    float fb = 0.28f + p1 * 0.64f;
    float lp_a = 1.0f - expf(-FL_RG_TAU * (1500.0f + p2 * 9500.0f) / fs);
    float dry = 1.0f - wet_mix;
    uint32_t i, s, k, ch;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float v[2][FL_HH_LINES];
        float out_l, out_r;

        for (k = 0u; k < FL_HH_LINES; ++k) {
            v[0][k] = xl * 0.45f + st->lp[1][k] * fb;
            v[1][k] = xr * 0.45f + st->lp[0][k] * fb;
        }
        for (s = 0u; s < FL_HH_STAGES; ++s) {
            for (ch = 0u; ch < 2u; ++ch) {
                float d[FL_HH_LINES], sum = 0.0f;
                for (k = 0u; k < FL_HH_LINES; ++k) {
                    uint32_t len = (uint32_t)((float)k_dly[s][k] * size);
                    uint32_t rd;
                    if (len < 8u) { len = 8u; }
                    if (len >= FL_HH_MAX_DLY) { len = FL_HH_MAX_DLY - 1u; }
                    rd = (st->wp[s][k] + FL_HH_MAX_DLY - len) & (FL_HH_MAX_DLY - 1u);
                    d[k] = (float)st->buf[ch][s][k][rd] * (1.0f / 32767.0f);
                    sum += d[k];
                    st->buf[ch][s][k][st->wp[s][k]] = (int16_t)(tanhf(v[ch][k]) * 32767.0f);
                }
                for (k = 0u; k < FL_HH_LINES; ++k) {
                    v[ch][k] = d[k] - 0.5f * sum;
                }
            }
            for (k = 0u; k < FL_HH_LINES; ++k) {
                st->wp[s][k] = (st->wp[s][k] + 1u) & (FL_HH_MAX_DLY - 1u);
            }
        }
        for (k = 0u; k < FL_HH_LINES; ++k) {
            st->lp[0][k] += lp_a * (v[0][k] - st->lp[0][k]);
            st->lp[1][k] += lp_a * (v[1][k] - st->lp[1][k]);
        }
        out_l = 0.5f * (v[0][0] + v[0][1] + v[0][2] + v[0][3]);
        out_r = 0.5f * (v[1][0] + v[1][1] + v[1][2] + v[1][3]);
        io_l[i] = dry * xl + wet_mix * flm_clampf(out_l, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(out_r, -2.0f, 2.0f);
    }
}

void fl_gran_cloud_process_f32(fl_gran_cloud_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix)
{
    int freeze = (p0 > 0.85f) ? 1 : 0;
    float spawn_hz = 6.0f + p0 * 32.0f;
    float rate = powf(2.0f, (p1 - 0.5f) * 2.0f); /* -12..+12 semitones */
    float g_dur_s = 0.045f + p2 * 0.140f;
    float dry = 1.0f - wet_mix;
    uint32_t i, g;

    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) { return; }
    if (st->rng == 0u) { st->rng = 0xB7E15163u; }

    for (i = 0u; i < frames; ++i) {
        float xl = io_l[i], xr = io_r[i];
        float wl = 0.0f, wr = 0.0f;

        if (!freeze) {
            st->buf[0][st->wp] = (int16_t)(flm_clampf(xl, -1.0f, 1.0f) * 32767.0f);
            st->buf[1][st->wp] = (int16_t)(flm_clampf(xr, -1.0f, 1.0f) * 32767.0f);
            st->wp = (st->wp + 1u) & (FL_GCLOUD_BUF - 1u);
        }

        st->spawn_acc += spawn_hz / fs;
        if (st->spawn_acc >= 1.0f) {
            st->spawn_acc -= 1.0f;
            for (g = 0u; g < FL_GCLOUD_GRAINS; ++g) {
                if (!st->grains[g].active) {
                    float rnd = (float)(fl_rg_rng(&st->rng) >> 8u) * (1.0f / 16777216.0f);
                    float back = 64.0f + rnd * (float)(FL_GCLOUD_BUF - 1024u);
                    float pos = (float)st->wp - back;
                    while (pos < 0.0f) { pos += (float)FL_GCLOUD_BUF; }
                    st->grains[g].pos = pos;
                    st->grains[g].rate = rate;
                    st->grains[g].phase = 0.0f;
                    st->grains[g].inc = 1.0f / (g_dur_s * fs);
                    st->grains[g].pan = (float)(fl_rg_rng(&st->rng) >> 8u) * (1.0f / 16777216.0f);
                    st->grains[g].active = 1u;
                    break;
                }
            }
        }

        for (g = 0u; g < FL_GCLOUD_GRAINS; ++g) {
            fl_gc_grain_t *gr = &st->grains[g];
            uint32_t i0, i1;
            float frac, env, sl, sr;
            if (!gr->active) { continue; }
            env = 0.5f * (1.0f - cosf(gr->phase * FL_RG_TAU));
            i0 = ((uint32_t)gr->pos) & (FL_GCLOUD_BUF - 1u);
            i1 = (i0 + 1u) & (FL_GCLOUD_BUF - 1u);
            frac = gr->pos - floorf(gr->pos);
            sl = ((float)st->buf[0][i0] + frac * (float)(st->buf[0][i1] - st->buf[0][i0])) * (1.0f / 32767.0f);
            sr = ((float)st->buf[1][i0] + frac * (float)(st->buf[1][i1] - st->buf[1][i0])) * (1.0f / 32767.0f);
            wl += sl * env * (1.0f - 0.5f * gr->pan);
            wr += sr * env * (0.5f + 0.5f * gr->pan);
            gr->pos += gr->rate;
            while (gr->pos >= (float)FL_GCLOUD_BUF) { gr->pos -= (float)FL_GCLOUD_BUF; }
            while (gr->pos < 0.0f) { gr->pos += (float)FL_GCLOUD_BUF; }
            gr->phase += gr->inc;
            if (gr->phase >= 1.0f) { gr->active = 0u; }
        }

        io_l[i] = dry * xl + wet_mix * flm_clampf(wl * 0.55f, -2.0f, 2.0f);
        io_r[i] = dry * xr + wet_mix * flm_clampf(wr * 0.55f, -2.0f, 2.0f);
    }
}
