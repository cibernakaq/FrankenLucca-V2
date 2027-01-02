/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Optional 2nd-Order Ambisonics (HOA2, 9-ch ACN/SN3D) auxiliary encoder and
 * binaural virtual-speaker / HRIR-lite fold-down decoder for CLAP hosts.
 * Default stereo main bus remains 100% unchanged when HOA2 aux bus is disabled.
 * Zero mutable globals, zero heap/locks/IO in RT, FTZ/DAZ guarded. */

#include "fl_hoa2_aux.h"
#include "fl_v2/fl_simd.h"

#include <math.h>
#include <string.h>

#define FL_HOA2_PI        3.14159265358979323846f
#define FL_HOA2_TAU       6.28318530717958647692f
#define FL_HOA2_HEAD_R    0.0875f /* Woodworth spherical head radius (m) */
#define FL_HOA2_SOUND_C   343.0f  /* Speed of sound in air (m/s) */

void fl_hoa2_encode_mono_sn3d(float x, float azimuth_rad, float elevation_rad, float out9[9])
{
    float ce = cosf(elevation_rad), se = sinf(elevation_rad);
    float ca = cosf(azimuth_rad), sa = sinf(azimuth_rad);
    float ca2 = cosf(2.0f * azimuth_rad), sa2 = sinf(2.0f * azimuth_rad);
    float ce2 = ce * ce, se2 = se * se;
    const float k_r3_2 = 0.8660254037844386f; /* sqrt(3)/2 */

    /* ACN ordering: W, Y, Z, X, V, T, R, S, U (SN3D normalization) */
    out9[0] = x;                                   /* W (0,0) */
    out9[1] = x * sa * ce;                         /* Y (1,-1) */
    out9[2] = x * se;                              /* Z (1,0) */
    out9[3] = x * ca * ce;                         /* X (1,1) */
    out9[4] = x * k_r3_2 * sa2 * ce2;              /* V (2,-2) */
    out9[5] = x * k_r3_2 * sa * 2.0f * se * ce;    /* T (2,-1) */
    out9[6] = x * 0.5f * (3.0f * se2 - 1.0f);      /* R (2,0) */
    out9[7] = x * k_r3_2 * ca * 2.0f * se * ce;    /* S (2,1) */
    out9[8] = x * k_r3_2 * ca2 * ce2;              /* U (2,2) */
}

void fl_hoa2_encode_stereo_bus(const float *in_l, const float *in_r, uint32_t frames,
                               float spread_deg, float out9[9])
{
    float az = (spread_deg * FL_HOA2_PI) / 180.0f;
    float sl = 0.0f, sr = 0.0f;
    float l9[9], r9[9];
    uint32_t i, c;
    if (in_l == NULL || in_r == NULL || frames == 0u || out9 == NULL) { return; }
    for (i = 0u; i < frames; ++i) { sl += in_l[i]; sr += in_r[i]; }
    sl /= (float)frames;
    sr /= (float)frames;
    fl_hoa2_encode_mono_sn3d(sl, az, 0.0f, l9);
    fl_hoa2_encode_mono_sn3d(sr, -az, 0.0f, r9);
    for (c = 0u; c < 9u; ++c) { out9[c] = l9[c] + r9[c]; }
}

void fl_hoa2_encode_stereo_block(const float *in_l, const float *in_r,
                                 float *const out9[FL_HOA2_CHANNELS],
                                 uint32_t frames, float spread_deg)
{
    fl_audio_ftz_state_t ftz;
    float az, l9[FL_HOA2_CHANNELS], r9[FL_HOA2_CHANNELS];
    uint32_t i, c;
    if (in_l == NULL || in_r == NULL || out9 == NULL || frames == 0u) { return; }
    for (c = 0u; c < FL_HOA2_CHANNELS; ++c) {
        if (out9[c] == NULL) { return; }
    }
    ftz = fl_audio_ftz_enter();
    az = (spread_deg * FL_HOA2_PI) / 180.0f;
    fl_hoa2_encode_mono_sn3d(1.0f, az, 0.0f, l9);
    fl_hoa2_encode_mono_sn3d(1.0f, -az, 0.0f, r9);
    for (c = 0u; c < FL_HOA2_CHANNELS; ++c) {
        float *dst = out9[c];
        float gl = l9[c];
        float gr = r9[c];
        for (i = 0u; i < frames; ++i) {
            dst[i] = in_l[i] * gl + in_r[i] * gr;
        }
    }
    fl_audio_ftz_leave(ftz);
}

static float hoa2_woodworth_itd_sec(float theta_rad)
{
    float th = fabsf(theta_rad);
    while (th > FL_HOA2_PI) { th = fabsf(th - FL_HOA2_TAU); }
    if (th > 0.5f * FL_HOA2_PI) {
        /* Contralateral path wraps around back of head: extra arc length (pi/2 -> pi). */
        float extra = th - 0.5f * FL_HOA2_PI;
        return (FL_HOA2_HEAD_R / FL_HOA2_SOUND_C) * (0.5f * FL_HOA2_PI + 1.0f - cosf(extra));
    }
    return (FL_HOA2_HEAD_R / FL_HOA2_SOUND_C) * (th + sinf(th));
}

static float hoa2_angle_diff(float a, float b)
{
    float d = a - b;
    while (d > FL_HOA2_PI) { d -= FL_HOA2_TAU; }
    while (d < -FL_HOA2_PI) { d += FL_HOA2_TAU; }
    return fabsf(d);
}

void fl_hoa2_binaural_init(fl_hoa2_binaural_t *state, double sample_rate)
{
    /* Order-2 horizontal max-rE weights (Zotter & Frank 2012) */
    static const float k_max_re[FL_HOA2_CHANNELS] = {
        1.0f, 0.775f, 0.775f, 0.775f, 0.400f, 0.400f, 0.400f, 0.400f, 0.400f
    };
    const float k_norm = 1.0f / (float)FL_HOA2_VIRTUAL_SPKRS;
    const float k_ear_l_az = 0.5f * FL_HOA2_PI;  /* +90 deg (ACN left) */
    const float k_ear_r_az = -0.5f * FL_HOA2_PI; /* -90 deg (ACN right) */
    double fs;
    uint32_t k, c;

    if (state == NULL) { return; }
    memset(state, 0, sizeof(*state));
    fs = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    state->sample_rate = fs;

    for (k = 0u; k < FL_HOA2_VIRTUAL_SPKRS; ++k) {
        float az = (FL_HOA2_TAU * (float)k) / (float)FL_HOA2_VIRTUAL_SPKRS;
        float basis[FL_HOA2_CHANNELS];
        float dl = hoa2_angle_diff(az, k_ear_l_az);
        float dr = hoa2_angle_diff(az, k_ear_r_az);
        float itd_l = hoa2_woodworth_itd_sec(dl);
        float itd_r = hoa2_woodworth_itd_sec(dr);
        float min_itd = (itd_l < itd_r) ? itd_l : itd_r;
        float d_samp_l = (float)((double)(itd_l - min_itd) * fs);
        float d_samp_r = (float)((double)(itd_r - min_itd) * fs);
        float fc_l = 1800.0f + 9200.0f * (0.5f + 0.5f * cosf(dl));
        float fc_r = 1800.0f + 9200.0f * (0.5f + 0.5f * cosf(dr));
        float a_l = 1.0f - expf(-FL_HOA2_TAU * fc_l / (float)fs);
        float a_r = 1.0f - expf(-FL_HOA2_TAU * fc_r / (float)fs);

        fl_hoa2_encode_mono_sn3d(1.0f, az, 0.0f, basis);
        for (c = 0u; c < FL_HOA2_CHANNELS; ++c) {
            state->dec_mat[k][c] = basis[c] * k_max_re[c] * k_norm * 2.0f;
        }
        /* Match speaker DC normalization for order-0 W component */
        state->dec_mat[k][0] *= 0.5f;

        if (d_samp_l > (float)(FL_HOA2_MAX_ITD_SAMPLES - 1u)) {
            d_samp_l = (float)(FL_HOA2_MAX_ITD_SAMPLES - 1u);
        }
        if (d_samp_r > (float)(FL_HOA2_MAX_ITD_SAMPLES - 1u)) {
            d_samp_r = (float)(FL_HOA2_MAX_ITD_SAMPLES - 1u);
        }
        state->itd_delay_l[k] = (uint32_t)(d_samp_l + 0.5f);
        state->itd_delay_r[k] = (uint32_t)(d_samp_r + 0.5f);
        state->shadow_a_l[k] = (a_l < 0.05f) ? 0.05f : (a_l > 0.99f ? 0.99f : a_l);
        state->shadow_a_r[k] = (a_r < 0.05f) ? 0.05f : (a_r > 0.99f ? 0.99f : a_r);
        /* Mild interaural level cue (0.55 contralateral .. 1.0 ipsilateral) */
        state->ild_gain_l[k] = 0.55f + 0.45f * (0.5f + 0.5f * cosf(dl));
        state->ild_gain_r[k] = 0.55f + 0.45f * (0.5f + 0.5f * cosf(dr));
    }
}

void fl_hoa2_binaural_reset(fl_hoa2_binaural_t *state)
{
    if (state == NULL) { return; }
    state->wr_idx = 0u;
    memset(state->lp_l, 0, sizeof(state->lp_l));
    memset(state->lp_r, 0, sizeof(state->lp_r));
    memset(state->ring_l, 0, sizeof(state->ring_l));
    memset(state->ring_r, 0, sizeof(state->ring_r));
}

void fl_hoa2_decode_binaural_block(const float *const in9[FL_HOA2_CHANNELS],
                                   float *out_l, float *out_r,
                                   uint32_t frames, fl_hoa2_binaural_t *state)
{
    fl_audio_ftz_state_t ftz;
    uint32_t i, k, c;
    if (in9 == NULL || out_l == NULL || out_r == NULL || state == NULL || frames == 0u) {
        return;
    }
    for (c = 0u; c < FL_HOA2_CHANNELS; ++c) {
        if (in9[c] == NULL) { return; }
    }

    ftz = fl_audio_ftz_enter();
    for (i = 0u; i < frames; ++i) {
        float acc_l = 0.0f, acc_r = 0.0f;
        uint32_t wr = state->wr_idx;
        for (k = 0u; k < FL_HOA2_VIRTUAL_SPKRS; ++k) {
            float spk = 0.0f;
            float sl, sr;
            uint32_t rl = (wr + FL_HOA2_MAX_ITD_SAMPLES - state->itd_delay_l[k]) &
                          (FL_HOA2_MAX_ITD_SAMPLES - 1u);
            uint32_t rr = (wr + FL_HOA2_MAX_ITD_SAMPLES - state->itd_delay_r[k]) &
                          (FL_HOA2_MAX_ITD_SAMPLES - 1u);
            for (c = 0u; c < FL_HOA2_CHANNELS; ++c) {
                spk += state->dec_mat[k][c] * in9[c][i];
            }
            state->ring_l[k][wr] = spk * state->ild_gain_l[k];
            state->ring_r[k][wr] = spk * state->ild_gain_r[k];
            sl = state->ring_l[k][rl];
            sr = state->ring_r[k][rr];
            state->lp_l[k] += state->shadow_a_l[k] * (sl - state->lp_l[k]);
            state->lp_r[k] += state->shadow_a_r[k] * (sr - state->lp_r[k]);
            acc_l += state->lp_l[k];
            acc_r += state->lp_r[k];
        }
        out_l[i] = acc_l;
        out_r[i] = acc_r;
        state->wr_idx = (wr + 1u) & (FL_HOA2_MAX_ITD_SAMPLES - 1u);
    }
    fl_audio_ftz_leave(ftz);
}
