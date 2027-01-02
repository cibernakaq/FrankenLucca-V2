/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Selective 2x Polyphase IIR Halfband Oversampler (Regalia-Mitra / Valimaki-Laakso).
 * 17th-order bireciprocal equiripple design: 4+4 real allpass sections in z^-2:
 *   H(z) = 0.5 * (A0(z^2) + z^-1 * A1(z^2))
 *   A_b(z^2) = prod_{k=0..3} (a_{b,k} + z^-2) / (1 + a_{b,k} * z^-2)
 * Passband [0..0.42*fs]: ripple < 1e-7 dB (0..20.16 kHz @ 48 kHz).
 * Stopband [0.58*fs..fs]: attenuation > 125.4 dB in IEEE-754 float32.
 * Zero mutable globals, zero heap allocation, FTZ/DAZ guarded, SIMD 4-lane stereo. */

#include "fl_v2/fl_zdf_oversample.h"
#include "fl_v2/fl_simd.h"

#include <math.h>
#include <string.h>

#define FL_ZDF_OS2X_PI       3.14159265358979323846
#define FL_ZDF_OS2X_AUTO_SR  88200.0

/* Equiripple bireciprocal halfband allpass coefficients (4+4, order 17). */
static const float k_hb_a0[FL_ZDF_OS2X_STAGES] = {
    0.0268065456f, 0.2144388512f, 0.4893435189f, 0.7736704685f
};
static const float k_hb_a1[FL_ZDF_OS2X_STAGES] = {
    0.1024169021f, 0.3477280618f, 0.6316940020f, 0.9208111767f
};

static inline float os2x_ap_step(float x, float a, float *x_prev, float *y_prev)
{
    float y = a * (x - *y_prev) + *x_prev;
    if (!isfinite(y)) {
        y = 0.0f;
        *x_prev = 0.0f;
        *y_prev = 0.0f;
        return 0.0f;
    }
    *x_prev = x;
    *y_prev = y;
    return y;
}

void fl_zdf_os2x_reset(fl_zdf_os2x_t *os)
{
    if (os == NULL) { return; }
    memset(os->ch, 0, sizeof(os->ch));
    memset(os->up_x4, 0, sizeof(os->up_x4));
    memset(os->up_y4, 0, sizeof(os->up_y4));
    memset(os->dn_x4, 0, sizeof(os->dn_x4));
    memset(os->dn_y4, 0, sizeof(os->dn_y4));
    os->dn_prev_odd_r = 0.0f;
}

void fl_zdf_os2x_init(fl_zdf_os2x_t *os, double sample_rate, int enabled)
{
    if (os == NULL) { return; }
    memset(os, 0, sizeof(*os));
    os->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    os->enabled = enabled ? 1u : 0u;
}

void fl_zdf_os2x_set_enabled(fl_zdf_os2x_t *os, int enabled)
{
    uint8_t next = enabled ? 1u : 0u;
    if (os == NULL) { return; }
    if (os->enabled != next) {
        os->enabled = next;
        fl_zdf_os2x_reset(os);
    }
}

int fl_zdf_os2x_is_active(const fl_zdf_os2x_t *os)
{
    if (os == NULL || os->enabled == 0u) { return 0; }
    return (os->sample_rate < FL_ZDF_OS2X_AUTO_SR) ? 1 : 0;
}

void fl_zdf_os2x_up_sample(fl_zdf_os2x_ch_t *ch, float x,
                           float *out_even, float *out_odd)
{
    float v0, v1;
    uint32_t k;
    if (ch == NULL || out_even == NULL || out_odd == NULL) { return; }
    v0 = isfinite(x) ? x : 0.0f;
    v1 = v0;
    for (k = 0u; k < FL_ZDF_OS2X_STAGES; ++k) {
        v0 = os2x_ap_step(v0, k_hb_a0[k], &ch->up_a0_x[k], &ch->up_a0_y[k]);
        v1 = os2x_ap_step(v1, k_hb_a1[k], &ch->up_a1_x[k], &ch->up_a1_y[k]);
    }
    *out_even = v0;
    *out_odd  = v1;
}

float fl_zdf_os2x_down_sample(fl_zdf_os2x_ch_t *ch, float in_even, float in_odd)
{
    float v0, v1, prev;
    uint32_t k;
    if (ch == NULL) { return 0.0f; }
    v0 = isfinite(in_even) ? in_even : 0.0f;
    prev = ch->dn_prev_odd;
    ch->dn_prev_odd = isfinite(in_odd) ? in_odd : 0.0f;
    v1 = prev;
    for (k = 0u; k < FL_ZDF_OS2X_STAGES; ++k) {
        v0 = os2x_ap_step(v0, k_hb_a0[k], &ch->dn_a0_x[k], &ch->dn_a0_y[k]);
        v1 = os2x_ap_step(v1, k_hb_a1[k], &ch->dn_a1_x[k], &ch->dn_a1_y[k]);
    }
    return 0.5f * (v0 + v1);
}

static inline fl_f32x4_t os2x_stereo_step4(fl_f32x4_t x,
                                           float x_state[FL_ZDF_OS2X_STAGES][4],
                                           float y_state[FL_ZDF_OS2X_STAGES][4])
{
    uint32_t k;
    for (k = 0u; k < FL_ZDF_OS2X_STAGES; ++k) {
        float c_arr[4] = { k_hb_a0[k], k_hb_a1[k], k_hb_a0[k], k_hb_a1[k] };
        fl_f32x4_t c = fl_vloadu4(c_arr);
        fl_f32x4_t xp = fl_vloadu4(x_state[k]);
        fl_f32x4_t yp = fl_vloadu4(y_state[k]);
        fl_f32x4_t y = fl_vfma4(c, fl_vsub4(x, yp), xp);
        fl_vstoreu4(x_state[k], x);
        fl_vstoreu4(y_state[k], y);
        x = y;
    }
    return x;
}

static void os2x_save_and_double_sr(fl_zdf_filter_t *f, double *sr, double *g, double *G)
{
    double os_sr;
    float max_fc, fc;
    *sr = f->sample_rate;
    *g  = f->g;
    *G  = f->G;
    os_sr = f->sample_rate * 2.0;
    f->sample_rate = os_sr;
    max_fc = (float)(0.45 * os_sr);
    fc = (f->cutoff_hz > max_fc) ? max_fc : ((f->cutoff_hz < 20.0f) ? 20.0f : f->cutoff_hz);
    f->g = tan(FL_ZDF_OS2X_PI * (double)fc / os_sr);
    if (!isfinite(f->g) || f->g < 1e-6) { f->g = 1e-6; }
    f->G = f->g / (1.0 + f->g);
}

static void os2x_restore_sr(fl_zdf_filter_t *f, double sr, double g, double G)
{
    f->sample_rate = sr;
    f->g = g;
    f->G = G;
}

void fl_zdf_os2x_process_block(fl_zdf_os2x_t *os,
                               fl_zdf_filter_t *flt_l,
                               fl_zdf_filter_t *flt_r,
                               float *buf_l, float *buf_r,
                               uint32_t frames)
{
    fl_audio_ftz_state_t ftz;
    uint32_t i;
    int stereo;

    if (flt_l == NULL || buf_l == NULL || frames == 0u) { return; }
    stereo = (flt_r != NULL && buf_r != NULL) ? 1 : 0;

    if (os == NULL || !fl_zdf_os2x_is_active(os)) {
        fl_zdf_process_block(flt_l, buf_l, buf_l, frames);
        if (stereo) {
            fl_zdf_process_block(flt_r, buf_r, buf_r, frames);
        }
        return;
    }

    ftz = fl_audio_ftz_enter();

    if (!stereo) {
        double sr_l, g_l, G_l;
        os2x_save_and_double_sr(flt_l, &sr_l, &g_l, &G_l);
        for (i = 0u; i < frames; ++i) {
            float u0, u1, y0, y1;
            fl_zdf_os2x_up_sample(&os->ch[0], buf_l[i], &u0, &u1);
            y0 = fl_zdf_process_sample(flt_l, u0);
            y1 = fl_zdf_process_sample(flt_l, u1);
            buf_l[i] = fl_zdf_os2x_down_sample(&os->ch[0], y0, y1);
        }
        os2x_restore_sr(flt_l, sr_l, g_l, G_l);
    } else {
        double sr_l, g_l, G_l, sr_r, g_r, G_r;
        os2x_save_and_double_sr(flt_l, &sr_l, &g_l, &G_l);
        os2x_save_and_double_sr(flt_r, &sr_r, &g_r, &G_r);
        for (i = 0u; i < frames; ++i) {
            float xl = isfinite(buf_l[i]) ? buf_l[i] : 0.0f;
            float xr = isfinite(buf_r[i]) ? buf_r[i] : 0.0f;
            float in_up[4] = { xl, xl, xr, xr };
            float u4[4], y_in[4], d4[4];
            fl_f32x4_t uv = os2x_stereo_step4(fl_vloadu4(in_up), os->up_x4, os->up_y4);
            float yl0, yl1, yr0, yr1, prev_l, prev_r;
            fl_f32x4_t dv;

            fl_vstoreu4(u4, uv);
            yl0 = fl_zdf_process_sample(flt_l, u4[0]);
            yl1 = fl_zdf_process_sample(flt_l, u4[1]);
            yr0 = fl_zdf_process_sample(flt_r, u4[2]);
            yr1 = fl_zdf_process_sample(flt_r, u4[3]);

            prev_l = os->ch[0].dn_prev_odd;
            prev_r = os->dn_prev_odd_r;
            os->ch[0].dn_prev_odd = isfinite(yl1) ? yl1 : 0.0f;
            os->dn_prev_odd_r     = isfinite(yr1) ? yr1 : 0.0f;

            y_in[0] = isfinite(yl0) ? yl0 : 0.0f;
            y_in[1] = prev_l;
            y_in[2] = isfinite(yr0) ? yr0 : 0.0f;
            y_in[3] = prev_r;

            dv = os2x_stereo_step4(fl_vloadu4(y_in), os->dn_x4, os->dn_y4);
            fl_vstoreu4(d4, dv);
            if (!isfinite(d4[0] + d4[1] + d4[2] + d4[3])) {
                fl_zdf_os2x_reset(os);
                buf_l[i] = 0.0f;
                buf_r[i] = 0.0f;
            } else {
                buf_l[i] = 0.5f * (d4[0] + d4[1]);
                buf_r[i] = 0.5f * (d4[2] + d4[3]);
            }
        }
        os2x_restore_sr(flt_l, sr_l, g_l, G_l);
        os2x_restore_sr(flt_r, sr_r, g_r, G_r);
    }

    fl_audio_ftz_leave(ftz);
}
