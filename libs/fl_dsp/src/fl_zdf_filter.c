/* SPDX-License-Identifier: Apache-2.0 */
/* Standalone Zavalishin ZDF (TPT) VA filter suite: SVF, Ladder NR2, Diode 303,
 * Sallen-Key LP/HP, and Oberheim SEM morph. Zero globals, zero heap allocations. */

#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_ZDF_PI 3.14159265358979323846

static float fl_zdf_clampf(float v, float lo, float hi, float fb)
{
    if (!isfinite(v)) {
        return fb;
    }
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static float fl_zdf_sanitize_state(float s)
{
    if (!isfinite(s) || fabsf(s) < 1e-24f) {
        return 0.0f;
    }
    if (s > 12.0f) {
        return 12.0f;
    }
    if (s < -12.0f) {
        return -12.0f;
    }
    return s;
}

static float fl_zdf_tanh_fast(float x)
{
    if (x > 3.5f) {
        return 1.0f;
    }
    if (x < -3.5f) {
        return -1.0f;
    }
    {
        float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
}

void fl_zdf_reset(fl_zdf_filter_t *f)
{
    if (f == NULL) {
        return;
    }
    f->s[0] = 0.0f;
    f->s[1] = 0.0f;
    f->s[2] = 0.0f;
    f->s[3] = 0.0f;
}

void fl_zdf_set_params(fl_zdf_filter_t *f, float cutoff_hz, float reso_01,
                       float drive, float morph_01)
{
    float max_fc;
    if (f == NULL) {
        return;
    }
    max_fc = (float)(0.45 * f->sample_rate);
    f->cutoff_hz = fl_zdf_clampf(cutoff_hz, 20.0f, max_fc, 1000.0f);
    f->reso_01 = fl_zdf_clampf(reso_01, 0.0f, 1.0f, 0.0f);
    f->drive = fl_zdf_clampf(drive, 0.25f, 8.0f, 1.0f);
    f->morph_01 = fl_zdf_clampf(morph_01, 0.0f, 1.0f, 0.0f);
    f->g = tan(FL_ZDF_PI * (double)f->cutoff_hz / f->sample_rate);
    if (!isfinite(f->g) || f->g < 1e-6) {
        f->g = 1e-6;
    }
    f->G = f->g / (1.0 + f->g);
}

void fl_zdf_init(fl_zdf_filter_t *f, double sample_rate, fl_zdf_mode_t mode)
{
    if (f == NULL) {
        return;
    }
    memset(f, 0, sizeof(*f));
    f->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    f->mode = ((uint32_t)mode < (uint32_t)FL_ZDF_MODE_COUNT) ? mode : FL_ZDF_SVF_LP;
    fl_zdf_set_params(f, 1000.0f, 0.0f, 1.0f, 0.0f);
}

static float fl_zdf_svf_step(fl_zdf_filter_t *f, float x)
{
    float g = (float)f->g;
    float R = 1.0f - 0.96f * f->reso_01; /* R in [0.04..1.0], R=0.707 at Butterworth */
    float two_r;
    float denom;
    float v_hp, v_bp, v_lp, v_notch;
    float s1 = f->s[0];
    float s2 = f->s[1];

    if (f->reso_01 < 0.01f) {
        R = 0.70710678f; /* maximally flat Butterworth (-3.01 dB at fc) */
    }
    two_r = 2.0f * R;
    denom = 1.0f / (1.0f + two_r * g + g * g);

    v_hp = (x - (two_r + g) * s1 - s2) * denom;
    v_bp = g * v_hp + s1;
    v_lp = g * v_bp + s2;
    v_notch = v_hp + v_lp;

    f->s[0] = fl_zdf_sanitize_state(2.0f * v_bp - s1);
    f->s[1] = fl_zdf_sanitize_state(2.0f * v_lp - s2);

    switch (f->mode) {
    case FL_ZDF_SVF_LP:    return v_lp;
    case FL_ZDF_SVF_BP:    return v_bp;
    case FL_ZDF_SVF_HP:    return v_hp;
    case FL_ZDF_SVF_NOTCH: return v_notch;
    case FL_ZDF_OBERHEIM_SEM: {
        float m = f->morph_01;
        if (m < 0.5f) {
            float t = m * 2.0f;
            return v_lp * (1.0f - t) + v_notch * t;
        }
        {
            float t = (m - 0.5f) * 2.0f;
            return v_notch * (1.0f - t) + v_hp * t;
        }
    }
    default: return v_lp;
    }
}

static float fl_zdf_ladder_nr2(fl_zdf_filter_t *f, float x)
{
    double G = f->G;
    double G2 = G * G;
    double G3 = G2 * G;
    double G4 = G2 * G2;
    double k = (double)(f->reso_01 * 4.18f); /* slight margin above 4.0 for reliable self-oscillation */
    double S = G3 * (double)f->s[0] + G2 * (double)f->s[1] + G * (double)f->s[2] + (double)f->s[3];
    double inp = (double)x * (1.0 + 0.45 * k);
    double u = (inp - k * S) / (1.0 + k * G4);
    int it;
    double v[4];
    double y[4];

    /* 2-iteration Newton-Raphson with analytic Jacobian J = 1 + k*G^4*sech^2(u) >= 1. */
    for (it = 0; it < 2; ++it) {
        double tu = tanh(u);
        double sech2 = 1.0 - tu * tu;
        double err = u + k * G4 * tu + k * S - inp;
        double jac = 1.0 + k * G4 * sech2;
        if (jac < 1.0) {
            jac = 1.0;
        }
        u -= err / jac;
    }

    u = tanh(u);
    {
        double sig = u;
        int i;
        for (i = 0; i < 4; ++i) {
            v[i] = G * (sig - (double)f->s[i]);
            y[i] = v[i] + (double)f->s[i];
            f->s[i] = fl_zdf_sanitize_state((float)(y[i] + v[i]));
            sig = y[i];
        }
    }
    return fl_zdf_sanitize_state((float)y[3]);
}

static float fl_zdf_diode_303(fl_zdf_filter_t *f, float x)
{
    double G = f->G;
    double k = (double)(f->reso_01 * 16.5f);
    double a1 = 1.0 / (1.0 + G);
    double g0 = G;
    double s0 = (double)f->s[0];
    double s1 = (double)f->s[1];
    double s2 = (double)f->s[2];
    double s3 = (double)f->s[3];
    /* Estimate feedback from previous 4-pole output + linearized instant term. */
    double G2 = G * G;
    double G4 = G2 * G2;
    double S = 0.5 * (G2 * G * s0 + G2 * s1 + G * s2 + s3);
    double u = ((double)x * (1.0 + 0.14 * k) - k * S) / (1.0 + 0.5 * k * G4);
    double y0, y1, y2, y3;
    double v0, v1, v2, v3;

    u = tanh(u);
    v0 = G * (u + 0.5 * s1 - s0) * a1;
    y0 = tanh(v0 + s0);
    v1 = g0 * (y0 + 0.5 * s2 - s1) * a1;
    y1 = tanh(v1 + s1);
    v2 = g0 * (y1 + 0.5 * s3 - s2) * a1;
    y2 = tanh(v2 + s2);
    v3 = g0 * (y2 - s3) * a1;
    y3 = tanh(v3 + s3);

    f->s[0] = fl_zdf_sanitize_state((float)(2.0 * y0 - s0));
    f->s[1] = fl_zdf_sanitize_state((float)(2.0 * y1 - s1));
    f->s[2] = fl_zdf_sanitize_state((float)(2.0 * y2 - s2));
    f->s[3] = fl_zdf_sanitize_state((float)(2.0 * y3 - s3));
    return fl_zdf_sanitize_state((float)y3);
}

static float fl_zdf_sallen_key(fl_zdf_filter_t *f, float x, int is_hp)
{
    double G = f->G;
    double G2 = G * G;
    double k = (double)(f->reso_01 * 1.96f);
    double s1 = (double)f->s[0];
    double s2 = (double)f->s[1];
    double y1, y2, hp;

    if (!is_hp) {
        double alpha = 1.0 / (1.0 + G * (1.0 - G * k) + 1e-6);
        double u = ((double)x - k * (s2 + G * (s1 - s2))) * alpha;
        u = tanh(u);
        {
            double v1 = G * (u - s1);
            y1 = v1 + s1;
            double v2 = G * (y1 - s2);
            y2 = v2 + s2;
            f->s[0] = fl_zdf_sanitize_state((float)(y1 + v1));
            f->s[1] = fl_zdf_sanitize_state((float)(y2 + v2));
            return fl_zdf_sanitize_state((float)y2);
        }
    }

    {
        double alpha = 1.0 / (1.0 + G * (1.0 + k * (1.0 - G)) + 1e-6);
        double u = ((double)x + k * G * (s1 - s2)) * alpha;
        hp = tanh(u - s1);
        {
            double v1 = G * hp;
            y1 = v1 + s1;
            double hp2 = y1 - s2;
            double v2 = G * hp2;
            y2 = v2 + s2;
            f->s[0] = fl_zdf_sanitize_state((float)(y1 + v1));
            f->s[1] = fl_zdf_sanitize_state((float)(y2 + v2));
            return fl_zdf_sanitize_state((float)(tanh(hp2) * (1.0 / (1.0 + 0.1 * k * G2))));
        }
    }
}

float fl_zdf_process_sample(fl_zdf_filter_t *f, float x)
{
    float driven;
    if (f == NULL) {
        return 0.0f;
    }
    if (!isfinite(x)) {
        x = 0.0f;
    }
    driven = (f->drive > 1.01f) ? (fl_zdf_tanh_fast(x * f->drive) / fl_zdf_tanh_fast(f->drive)) : (x * f->drive);

    switch (f->mode) {
    case FL_ZDF_SVF_LP:
    case FL_ZDF_SVF_BP:
    case FL_ZDF_SVF_HP:
    case FL_ZDF_SVF_NOTCH:
    case FL_ZDF_OBERHEIM_SEM:
        return fl_zdf_svf_step(f, driven);
    case FL_ZDF_LADDER_4P:
        return fl_zdf_ladder_nr2(f, driven);
    case FL_ZDF_DIODE_303:
        return fl_zdf_diode_303(f, driven);
    case FL_ZDF_SALLEN_KEY_LP:
        return fl_zdf_sallen_key(f, driven, 0);
    case FL_ZDF_SALLEN_KEY_HP:
        return fl_zdf_sallen_key(f, driven, 1);
    default:
        return driven;
    }
}

float fl_zdf_process_sample_fm(fl_zdf_filter_t *f, float x, float fm_octaves)
{
    double old_g, old_G, fc_mod, max_fc;
    float y;
    if (f == NULL) { return 0.0f; }
    if (!isfinite(fm_octaves) || fabsf(fm_octaves) < 1e-4f) {
        return fl_zdf_process_sample(f, x);
    }
    if (fm_octaves > 4.0f) { fm_octaves = 4.0f; }
    if (fm_octaves < -4.0f) { fm_octaves = -4.0f; }
    old_g = f->g;
    old_G = f->G;
    max_fc = 0.45 * f->sample_rate;
    fc_mod = (double)f->cutoff_hz * pow(2.0, (double)fm_octaves);
    if (!isfinite(fc_mod) || fc_mod < 20.0) { fc_mod = 20.0; }
    if (fc_mod > max_fc) { fc_mod = max_fc; }
    f->g = tan(FL_ZDF_PI * fc_mod / f->sample_rate);
    if (!isfinite(f->g) || f->g < 1e-6) { f->g = 1e-6; }
    f->G = f->g / (1.0 + f->g);
    y = fl_zdf_process_sample(f, x);
    f->g = old_g;
    f->G = old_G;
    return y;
}

void fl_zdf_process_block(fl_zdf_filter_t *f, const float *in,
                          float *out, uint32_t frames)
{
    uint32_t i;
    if (f == NULL || in == NULL || out == NULL) {
        return;
    }
    for (i = 0u; i < frames; ++i) {
        out[i] = fl_zdf_process_sample(f, in[i]);
    }
}
