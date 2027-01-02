/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 Lote 11 Dual-Scene DSP core by sole author cibernakaq; 100% original presets and procedural wavetables) */
/* 12-algorithm oscillator bank, procedural band-limited wavetable generator,
 * stereo HIIR 2x hard-sync, 2048-sample Thiran KS, and clean AUDIN input. */

#include "fl_tidal_ds_internal.h"

#include <math.h>
#include <string.h>

#define TDS_PI_D  3.14159265358979323846
#define TDS_TAU_D 6.28318530717958647692

static void tds_build_wavetable_frame(float *dst, uint32_t table_idx)
{
    uint32_t i, h;
    float max_abs = 1e-6f;
    uint32_t bank = table_idx >> 4u;      /* 0..3 procedural families across 64 frames */
    uint32_t sub = table_idx & 15u;       /* 0..15 morph variation */
    float t_norm = (float)table_idx / (float)(TDS_WT_COUNT - 1u);
    float s_norm = (float)sub / 15.0f;

    for (i = 0u; i < TDS_WT_LEN; ++i) {
        double ph = TDS_TAU_D * (double)i / (double)TDS_WT_LEN;
        double acc = 0.0;
        for (h = 1u; h <= 24u; ++h) {
            double hd = (double)h;
            double amp = 0.0;
            double taper = 1.0 - ((hd - 1.0) / 26.0) * ((hd - 1.0) / 26.0);
            if (taper < 0.0) { taper = 0.0; }

            if (bank == 0u) {
                /* Analog / Classic / PWM / Brass family (0..15) */
                switch (sub) {
                case 0u:  amp = (1.0 / hd) * exp(-0.08 * hd); break;
                case 1u:  amp = ((h & 1u) != 0u ? 1.0 : 0.45) / hd; break;
                case 2u:  amp = exp(-0.18 * fabs(hd - 3.0)) + 0.7 * exp(-0.16 * fabs(hd - 6.0)); break;
                case 3u:  amp = exp(-0.22 * fabs(hd - 2.0)) + 0.85 * exp(-0.15 * fabs(hd - 10.0)); break;
                case 4u:  if (h == 1u || h == 2u || h == 3u || h == 4u || h == 6u || h == 8u) { amp = 0.75 / sqrt(hd); } break;
                case 5u:  if (h == 1u || h == 3u || h == 5u || h == 7u || h == 11u || h == 14u) { amp = 1.0 / pow(hd, 0.55); } break;
                case 6u:  amp = (h == 1u ? 1.0 : 0.0) + (h == 4u ? 0.55 : 0.0) + (h == 7u ? 0.35 : 0.0) + (h == 13u ? 0.25 : 0.0); break;
                case 7u:  amp = (1.0 / hd) * (1.0 + 1.4 * exp(-0.22 * (hd - 8.0) * (hd - 8.0))); break;
                case 8u:  amp = exp(-0.12 * fabs(hd - (1.5 + 10.0 * (double)t_norm))); break;
                case 9u:  amp = (1.0 / pow(hd, 0.7)) * cos(hd * 0.55); break;
                case 10u: amp = ((h & 1u) != 0u) ? (1.0 / hd) : 0.0; break;
                case 11u: amp = (h == 1u ? 1.0 : (h == 2u ? 0.8 : 0.0)) + 0.35 / hd; break;
                case 12u: amp = (1.0 / pow(hd, 0.65)) * (1.0 - exp(-0.35 * hd)); break;
                case 13u: amp = exp(-0.12 * (hd - 4.0) * (hd - 4.0)) + 0.6 * exp(-0.14 * (hd - 9.0) * (hd - 9.0)); break;
                case 14u: amp = ((h & 1u) != 0u) ? (cos(hd * 0.35) / pow(hd, 0.5)) : (0.15 / hd); break;
                default:  amp = 1.0 / (hd * hd * 0.35 + 0.65); break;
                }
            } else if (bank == 1u) {
                /* Formant / Vocal / Reed / Choir sweeps (16..31) */
                double f1 = 2.0 + 4.5 * (double)s_norm;
                double f2 = 6.0 + 11.0 * fabs(sin(3.14159265 * (double)s_norm));
                double f3 = 13.0 + 5.0 * cos(2.0 * 3.14159265 * (double)s_norm);
                amp = exp(-0.32 * (hd - f1) * (hd - f1))
                    + 0.72 * exp(-0.24 * (hd - f2) * (hd - f2))
                    + 0.38 * exp(-0.18 * (hd - f3) * (hd - f3))
                    + 0.12 / hd;
            } else if (bank == 2u) {
                /* FM / Metallic / Bell / Chordal spectra (32..47) */
                double mod = 0.8 + 3.2 * (double)s_norm;
                double comb = 0.5 + 0.5 * cos(hd * (0.4 + 1.8 * (double)s_norm));
                amp = (comb / pow(hd, 0.45 + 0.35 * (double)s_norm)) * (1.0 + 0.45 * sin(hd * mod));
                if (h == 1u || h == 5u || h == 8u) { amp += 0.25 * (1.0 - (double)s_norm * 0.5); }
            } else {
                /* Modern Digital / Folded / Fractal / Drone spectra (48..63) */
                double warp = 1.0 + 4.0 * (double)s_norm;
                double notch = fabs(sin(hd * (0.28 + 0.14 * (double)sub)));
                amp = notch / (pow(hd, 0.40 + 0.50 * (1.0 - (double)s_norm))) * (0.65 + 0.35 * cos(hd * warp));
                if ((sub & 3u) == 0u && (h & 1u) == 0u) { amp *= 0.25; }
            }
            acc += amp * taper * sin(hd * ph + 0.13 * (double)(table_idx * h));
        }
        dst[i] = (float)acc;
        if (fabsf(dst[i]) > max_abs) { max_abs = fabsf(dst[i]); }
    }
    for (i = 0u; i < TDS_WT_LEN; ++i) {
        dst[i] *= (0.92f / max_abs);
    }
}

void fl_tidal_ds_init_tables(fl_tidal_ds_shared_t *sh, double sample_rate)
{
    double sr = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    uint32_t i;

    if (sh == NULL) {
        return;
    }
    memset(sh, 0, sizeof(*sh));
    sh->sample_rate = sr;
    sh->dc_r = (float)exp(-TDS_TAU_D * 20.0 / sr);
    sh->drift_inc = (float)(0.21 / sr);

    for (i = 0u; i < 128u; ++i) {
        double fc = 20.0 * pow(2.0, ((double)i / 127.0) * 9.96578428466); /* 20 Hz .. 20 kHz */
        double max_fc = 0.45 * sr;
        if (fc > max_fc) {
            fc = max_fc;
        }
        sh->fc_lut[i] = (float)fc;
        sh->g_lut[i] = (float)tan(TDS_PI_D * fc / sr);
    }

    for (i = 0u; i < TDS_WT_COUNT; ++i) {
        tds_build_wavetable_frame(sh->wt_bank[i], i);
    }
}

static float tds_read_wt(const fl_tidal_ds_shared_t *sh, float ph, float wt_pos)
{
    float p = tds_wrap01(ph) * (float)TDS_WT_LEN;
    uint32_t i0 = ((uint32_t)p) & (TDS_WT_LEN - 1u);
    uint32_t i1 = (i0 + 1u) & (TDS_WT_LEN - 1u);
    float frac = p - floorf(p);

    float pos = tds_clamp01(wt_pos) * (float)(TDS_WT_COUNT - 1u);
    uint32_t t0 = (uint32_t)pos;
    uint32_t t1 = (t0 + 1u < TDS_WT_COUNT) ? (t0 + 1u) : t0;
    float tf = pos - (float)t0;

    float v0 = sh->wt_bank[t0][i0] + (sh->wt_bank[t0][i1] - sh->wt_bank[t0][i0]) * frac;
    float v1 = sh->wt_bank[t1][i0] + (sh->wt_bank[t1][i1] - sh->wt_bank[t1][i0]) * frac;
    return v0 + (v1 - v0) * tf;
}

void fl_tidal_ds_osc_init(tds_scene_state_t *sc, double sr, uint32_t seed)
{
    uint32_t o, l;
    memset(sc->osc, 0, sizeof(sc->osc));
    sc->rng = seed ? (seed * 0x9E3779B1u ^ 0xA5A55A5Au) : 0x13579BDFu;
    sc->pink_b0 = 0.0f;
    sc->pink_b1 = 0.0f;
    sc->pink_b2 = 0.0f;
    memset(sc->ks_buf, 0, sizeof(sc->ks_buf));
    memset(sc->ks_pick_z, 0, sizeof(sc->ks_pick_z));
    sc->ks_w = 0u;
    sc->ks_pick_w = 0u;
    sc->ks_lp_z = 0.0f;
    sc->ks_ap_x1 = 0.0f;
    sc->ks_ap_y1 = 0.0f;
    sc->ks_excited = 0.0f;
    sc->drift_ph = (float)(seed & 0xFFu) / 256.0f;
    sc->fenv = 1.0f;
    sc->fenv_alpha = (float)(1.0 - exp(-6.908755 / (0.28 * (sr > 8000.0 ? sr : 48000.0))));

    for (o = 0u; o < TDS_OSC_PER_SC; ++o) {
        flm_hiir_2x_init(&sc->osc[o].hiir_m);
        flm_hiir_2x_init(&sc->osc[o].hiir_s);
        for (l = 0u; l < TDS_UNISON_LANES; ++l) {
            sc->osc[o].phase[l] = (float)((o * 17u + l * 61u + (seed & 31u)) & 255u) / 256.0f;
            sc->osc[o].sync_ph[l] = sc->osc[o].phase[l];
        }
    }
}

void fl_tidal_ds_osc_note_on(tds_scene_state_t *sc, float freq_hz, double sr,
                             float velocity, uint32_t seed)
{
    uint32_t i, period;
    float vel = tds_clampf(velocity, 0.05f, 1.0f);
    double d_period = sr / (double)(freq_hz > 24.0f ? freq_hz : 24.0f);

    sc->rng = (seed ? seed : 1u) * 0x27D4EB2Du ^ 0x6C8E9CF5u;
    sc->fenv = 1.0f;
    sc->ks_lp_z = 0.0f;
    sc->ks_ap_x1 = 0.0f;
    sc->ks_ap_y1 = 0.0f;
    sc->ks_pick_w = 0u;
    sc->ks_w = 0u;
    sc->ks_excited = 1.0f;
    memset(sc->ks_pick_z, 0, sizeof(sc->ks_pick_z));
    memset(sc->ks_buf, 0, sizeof(sc->ks_buf));

    if (d_period < 8.0) {
        d_period = 8.0;
    }
    if (d_period > (double)(TDS_KS_MAX - 8u)) {
        d_period = (double)(TDS_KS_MAX - 8u);
    }
    period = (uint32_t)d_period;
    {
        float mean = 0.0f;
        for (i = 0u; i < period; ++i) {
            float n = tds_rand_bipolar(&sc->rng) * vel;
            /* Triangular pick excitation blended with noise for acoustic pluck clarity. */
            float pos = (float)i / (float)period;
            float tri = (pos < 0.28f) ? (pos / 0.28f) : ((1.0f - pos) / 0.72f);
            float s = 0.65f * n + 0.35f * (tri - 0.5f) * 2.0f * vel;
            sc->ks_buf[i] = s;
            mean += s;
        }
        mean /= (float)period;
        for (i = 0u; i < period; ++i) {
            sc->ks_buf[i] -= mean;
        }
    }
}

static float tds_colored_noise(tds_scene_state_t *sc, float tilt_01)
{
    float white = tds_rand_bipolar(&sc->rng);
    /* Paul Kellet 3-stage pink approximation. */
    sc->pink_b0 = 0.99765f * sc->pink_b0 + white * 0.0990460f;
    sc->pink_b1 = 0.96300f * sc->pink_b1 + white * 0.2965164f;
    sc->pink_b2 = 0.57000f * sc->pink_b2 + white * 1.0526913f;
    {
        float pink = (sc->pink_b0 + sc->pink_b1 + sc->pink_b2 + white * 0.1848f) * 0.22f;
        return pink * (1.0f - tilt_01) + white * tilt_01;
    }
}

static float tds_sine_variant(float ph, float shape)
{
    float s = flm_sin_turns(ph);
    int mode = (int)(tds_clamp01(shape) * 7.99f);
    switch (mode) {
    case 0: return s;
    case 1: return fabsf(s) * 2.0f - 1.0f;
    case 2: return s * s * (s >= 0.0f ? 1.0f : -1.0f);
    case 3: return (ph < 0.5f) ? s : 0.0f;
    case 4: return flm_sin_turns(ph * 2.0f) * 0.5f + s * 0.65f;
    case 5: return tanhf(s * 2.4f);
    case 6: return s * (1.0f - 0.5f * s * s);
    default: return (ph < 0.5f) ? fabsf(flm_sin_turns(ph * 2.0f)) * 2.0f - 1.0f : -s;
    }
}

static void tds_step_clsc(tds_osc_state_t *osc, float dt, float pw, float shape,
                          float unison, float width, float fm_in, float *out_m, float *out_s)
{
    static const float k_det[TDS_UNISON_LANES] = { -1.0f, -0.33f, 0.33f, 1.0f };
    static const float k_pan[TDS_UNISON_LANES] = { -1.0f,  0.40f, -0.40f, 1.0f };
    float spread = 0.018f * unison;
    float pw_c = tds_clampf(pw, 0.06f, 0.94f);
    float dc_comp = 2.0f * pw_c - 1.0f; /* Exact Välimäki/Huovilainen pulse DC cancellation. */
    float saw_w = tds_clamp01(1.0f - shape * 2.0f);
    float pul_w = (shape < 0.5f) ? (shape * 2.0f) : (2.0f - shape * 2.0f);
    float tri_w = tds_clamp01(shape * 2.0f - 1.0f);
    float l_vals[4], r_vals[4];
    float norm = 0.25f;
    uint32_t k;

    for (k = 0u; k < TDS_UNISON_LANES; ++k) {
        float dtk = tds_clampf(dt * (1.0f + k_det[k] * spread + fm_in), 0.00001f, 0.44f);
        float p = tds_wrap01(osc->phase[k] + dtk);
        float saw = 2.0f * p - 1.0f - tds_polyblep(p, dtk);
        float pw_p = tds_wrap01(p + pw_c);
        float pul = ((p < pw_c) ? 1.0f : -1.0f) + tds_polyblep(p, dtk) - tds_polyblep(pw_p, dtk) - dc_comp;
        float tri = flm_tri_blamp(p, dtk);
        float v = saw * saw_w + pul * pul_w + tri * tri_w;
        float pan = k_pan[k] * width * (0.25f + 0.75f * unison);
        osc->phase[k] = p;
        l_vals[k] = v * (1.0f - 0.5f * pan);
        r_vals[k] = v * (1.0f + 0.5f * pan);
    }
    /* Sum 4 unison lanes using fl_simd.h vector ops. */
    {
        fl_f32x4_t vl = fl_vloadu4(l_vals);
        fl_f32x4_t vr = fl_vloadu4(r_vals);
        fl_f32x4_t mid_v = fl_vmul4(fl_vadd4(vl, vr), fl_vsplat4(0.5f * norm));
        fl_f32x4_t sid_v = fl_vmul4(fl_vsub4(vl, vr), fl_vsplat4(0.5f * norm));
        float mid_arr[4], sid_arr[4];
        fl_vstoreu4(mid_arr, mid_v);
        fl_vstoreu4(sid_arr, sid_v);
        *out_m = mid_arr[0] + mid_arr[1] + mid_arr[2] + mid_arr[3];
        *out_s = sid_arr[0] + sid_arr[1] + sid_arr[2] + sid_arr[3];
    }
}

static void tds_step_modrn_hiir(tds_osc_state_t *osc, float dt, float shape, float mod,
                                float unison, float width, float fm_in, float *out_m, float *out_s)
{
    float dt_os = tds_clampf(0.5f * dt * (1.0f + fm_in), 0.00001f, 0.24f);
    float sync_ratio = 1.0f + mod * 5.0f;
    float dt_s = tds_clampf(dt_os * sync_ratio, 0.00001f, 0.44f);
    float os_m[2], os_s[2];
    uint32_t s;

    for (s = 0u; s < 2u; ++s) {
        float m_acc = 0.0f, s_acc = 0.0f;
        uint32_t lane;
        for (lane = 0u; lane < 2u; ++lane) {
            float det = (lane == 0u ? -1.0f : 1.0f) * 0.012f * unison;
            float dtm = dt_os * (1.0f + det);
            float dts = dt_s * (1.0f + det);
            float pm = osc->phase[lane] + dtm;
            float ps = osc->sync_ph[lane] + dts;
            float blep = 0.0f;
            float sig, sub;
            if (pm >= 1.0f) {
                float frac = (pm - 1.0f) / dtm;
                pm -= 1.0f;
                /* PolyBLEP hard-sync reset discontinuity cancellation. */
                blep = -tds_polyblep(tds_clamp01(frac), dts);
                ps = frac * dts;
            } else if (ps >= 1.0f) {
                ps -= 1.0f;
            }
            osc->phase[lane] = pm;
            osc->sync_ph[lane] = ps;
            sig = (2.0f * ps - 1.0f) - tds_polyblep(ps, dts) + blep;
            sub = (pm < 0.5f) ? 0.5f : -0.5f;
            sig = sig * (1.0f - shape * 0.5f) + sub * (shape * 0.5f);
            m_acc += sig * 0.5f;
            s_acc += (lane == 0u ? -sig : sig) * (0.45f * width);
        }
        os_m[s] = m_acc;
        os_s[s] = s_acc;
    }
    /* Elliptic polyphase IIR halfband 2x decimation on BOTH Mid and Side channels. */
    *out_m = flm_hiir_2x_down(&osc->hiir_m, os_m[0], os_m[1]);
    *out_s = flm_hiir_2x_down(&osc->hiir_s, os_s[0], os_s[1]);
}

static void tds_step_strng_ks(tds_scene_state_t *sc, float freq_hz, double sr,
                              float shape, float mod, float *out_m, float *out_s)
{
    double exact_d = sr / (double)(freq_hz > 24.0f ? freq_hz : 24.0f);
    double damp_delay = 0.5;
    double delay_s = exact_d - damp_delay;
    uint32_t d_int, r_idx, pick_tap;
    float frac, ap_a, raw, ap_out, lp_g, lp_out, pick_sig, fb;

    if (delay_s < 4.0) {
        delay_s = 4.0;
    }
    if (delay_s > (double)(TDS_KS_MAX - 4u)) {
        delay_s = (double)(TDS_KS_MAX - 4u);
    }
    d_int = (uint32_t)floor(delay_s);
    frac = (float)(delay_s - (double)d_int);
    /* First-order Thiran allpass coefficient (Jaffe & Smith 1983). */
    if (frac < 0.05f) {
        frac += 1.0f;
        if (d_int > 2u) {
            d_int--;
        }
    }
    ap_a = (1.0f - frac) / (1.0f + frac);
    ap_a = tds_clampf(ap_a, -0.95f, 0.95f);

    r_idx = (sc->ks_w + TDS_KS_MAX - d_int) & (TDS_KS_MAX - 1u);
    raw = sc->ks_buf[r_idx];
    ap_out = ap_a * (raw - sc->ks_ap_y1) + sc->ks_ap_x1;
    sc->ks_ap_x1 = raw;
    sc->ks_ap_y1 = fabsf(ap_out) < 1e-20f ? 0.0f : ap_out;

    lp_g = 0.25f + 0.65f * tds_clamp01(1.0f - shape);
    lp_out = sc->ks_lp_z + lp_g * (ap_out - sc->ks_lp_z);
    sc->ks_lp_z = fabsf(lp_out) < 1e-20f ? 0.0f : lp_out;

    fb = 0.985f + 0.012f * tds_clamp01(mod);
    if (fb > 0.996f) {
        fb = 0.996f;
    }
    sc->ks_buf[sc->ks_w] = tanhf(lp_out * fb * 1.15f) * 0.92f;
    sc->ks_w = (sc->ks_w + 1u) & (TDS_KS_MAX - 1u);

    /* Jaffe-Smith pick-position comb tap (0..15 samples). */
    pick_tap = 2u + (uint32_t)(tds_clamp01(shape) * 12.0f);
    sc->ks_pick_z[sc->ks_pick_w] = lp_out;
    pick_sig = lp_out - 0.55f * sc->ks_pick_z[(sc->ks_pick_w + 16u - pick_tap) & 15u];
    sc->ks_pick_w = (sc->ks_pick_w + 1u) & 15u;

    *out_m = pick_sig * 0.90f;
    *out_s = (raw - lp_out) * 0.35f;
}

static void tds_step_single_osc(tds_scene_state_t *sc,
                                tds_osc_state_t *osc,
                                const fl_tidal_ds_shared_t *sh,
                                const fl_engine_render_ctx_t *ctx,
                                const tds_params_t *p,
                                int osc_type,
                                float dt,
                                float freq_hz,
                                float fm_in,
                                uint32_t sample_idx,
                                float *out_m,
                                float *out_s)
{
    float ph, m = 0.0f, s = 0.0f;

    switch (osc_type) {
    case TDS_OSC_CLSC:
        tds_step_clsc(osc, dt, p->pw, p->osc_shape, p->unison, p->width, fm_in, &m, &s);
        break;
    case TDS_OSC_MODRN:
        tds_step_modrn_hiir(osc, dt, p->osc_shape, p->wt_mod, p->unison, p->width, fm_in, &m, &s);
        break;
    case TDS_OSC_WTBL: {
        float det = 0.014f * p->unison;
        float p0 = tds_wrap01(osc->phase[0] + dt * (1.0f - det + fm_in));
        float p1 = tds_wrap01(osc->phase[1] + dt * (1.0f + det + fm_in));
        float v0 = tds_read_wt(sh, p0, p->wt_mod);
        float v1 = tds_read_wt(sh, p1, tds_clamp01(p->wt_mod + 0.08f * p->osc_shape));
        osc->phase[0] = p0;
        osc->phase[1] = p1;
        m = 0.5f * (v0 + v1);
        s = 0.5f * (v0 - v1) * p->width;
        break;
    }
    case TDS_OSC_WINDO: {
        float dtm = tds_clampf(dt * (1.0f + fm_in), 0.00001f, 0.44f);
        float form = 1.0f + p->wt_mod * 7.0f;
        float win, car;
        ph = tds_wrap01(osc->phase[0] + dtm);
        osc->phase[0] = ph;
        win = 0.5f * (1.0f - flm_cosf(ph * FLM_TAU));
        car = flm_sin_turns(ph * form + p->osc_shape * 0.5f);
        m = win * car * 1.15f;
        s = win * flm_sin_turns(ph * (form + 0.25f)) * 0.35f * p->width;
        break;
    }
    case TDS_OSC_SINE: {
        float det = 0.010f * p->unison;
        float l_v[4], r_v[4];
        uint32_t k;
        for (k = 0u; k < TDS_UNISON_LANES; ++k) {
            float off = ((float)k - 1.5f) * 0.66f * det;
            float pk = tds_wrap01(osc->phase[k] + dt * (1.0f + off + fm_in));
            float vk = tds_sine_variant(pk, p->osc_shape);
            osc->phase[k] = pk;
            l_v[k] = vk * (k < 2u ? 1.0f : (1.0f - 0.5f * p->width));
            r_v[k] = vk * (k >= 2u ? 1.0f : (1.0f - 0.5f * p->width));
        }
        m = 0.125f * (l_v[0] + l_v[1] + l_v[2] + l_v[3] + r_v[0] + r_v[1] + r_v[2] + r_v[3]);
        s = 0.125f * ((l_v[0] + l_v[1] + l_v[2] + l_v[3]) - (r_v[0] + r_v[1] + r_v[2] + r_v[3]));
        break;
    }
    case TDS_OSC_FM2: {
        float ratio = 1.0f + floorf(p->wt_mod * 7.0f + 0.5f) * 0.5f;
        float idx = 0.2f + p->osc_shape * 4.5f;
        float pm, pc, modv;
        pc = tds_wrap01(osc->phase[0] + dt * (1.0f + fm_in));
        pm = tds_wrap01(osc->phase[1] + dt * ratio);
        osc->phase[0] = pc;
        osc->phase[1] = pm;
        modv = flm_sin_turns(pm + osc->fm_fb * 0.22f * p->osc_shape);
        osc->fm_fb = tanhf(modv);
        m = flm_sin_turns(pc + modv * idx * 0.16f);
        s = flm_sin_turns(pc + modv * idx * 0.18f + 0.08f) * 0.3f * p->width;
        break;
    }
    case TDS_OSC_FM3: {
        float r2 = 1.0f + floorf(p->wt_mod * 5.0f + 0.5f);
        float r3 = 1.5f + floorf(p->osc_shape * 6.0f + 0.5f) * 0.5f;
        float pc = tds_wrap01(osc->phase[0] + dt * (1.0f + fm_in));
        float p2 = tds_wrap01(osc->phase[1] + dt * r2);
        float p3 = tds_wrap01(osc->phase[2] + dt * r3);
        float o3 = flm_sin_turns(p3 + osc->fm_fb2 * 0.20f);
        float o2 = flm_sin_turns(p2 + o3 * (0.15f + p->wt_mod * 0.35f) + osc->fm_fb * 0.12f);
        osc->phase[0] = pc;
        osc->phase[1] = p2;
        osc->phase[2] = p3;
        osc->fm_fb2 = tanhf(o3);
        osc->fm_fb = tanhf(o2);
        m = flm_sin_turns(pc + o2 * (0.18f + p->osc_shape * 0.45f));
        s = (o2 - o3) * 0.20f * p->width;
        break;
    }
    case TDS_OSC_SHNOI: {
        float rate_hz = freq_hz * (0.5f + 8.0f * p->wt_mod);
        float dtn = tds_clampf(rate_hz / (float)sh->sample_rate, 0.0005f, 0.49f);
        osc->sh_cnt += dtn;
        if (osc->sh_cnt >= 1.0f) {
            osc->sh_cnt -= floorf(osc->sh_cnt);
            osc->sh_val = tds_colored_noise(sc, p->osc_shape);
        }
        m = osc->sh_val * 0.85f;
        s = (tds_rand_bipolar(&sc->rng) * 0.18f + osc->sh_val * 0.12f) * p->width;
        break;
    }
    case TDS_OSC_STRNG:
        tds_step_strng_ks(sc, freq_hz, sh->sample_rate, p->osc_shape, p->wt_mod, &m, &s);
        break;
    case TDS_OSC_TWIST: {
        float dtm = tds_clampf(dt * (1.0f + fm_in), 0.00001f, 0.44f);
        float fold_g = 1.0f + p->osc_shape * 4.5f;
        float tilt = p->wt_mod;
        float twisted, y;
        ph = tds_wrap01(osc->phase[0] + dtm);
        osc->phase[0] = ph;
        twisted = ph + tilt * 0.35f * flm_sin_turns(ph * 2.0f);
        y = flm_sin_turns(twisted * fold_g);
        m = tanhf(y * 1.2f) * 0.90f;
        s = flm_sin_turns(twisted * (fold_g + 0.35f)) * 0.28f * p->width;
        break;
    }
    case TDS_OSC_ALIAS: {
        float crush = 2.0f + (1.0f - p->wt_mod) * 14.0f;
        float rate_div = 1.0f + p->osc_shape * 6.0f;
        ph = tds_wrap01(osc->phase[0] + dt * (1.0f + fm_in));
        osc->phase[0] = ph;
        osc->alias_cnt += 1.0f;
        if (osc->alias_cnt >= rate_div) {
            float raw = 2.0f * ph - 1.0f;
            float q = floorf(raw * crush + 0.5f) / crush;
            osc->alias_cnt -= rate_div;
            osc->alias_hold = tds_clampf(q, -1.0f, 1.0f);
        }
        m = osc->alias_hold * 0.85f;
        s = (osc->alias_hold - (2.0f * ph - 1.0f)) * 0.25f * p->width;
        break;
    }
    case TDS_OSC_AUDIN:
    default: {
        if (ctx != NULL && (ctx->audio_in_l != NULL || ctx->audio_in_r != NULL)) {
            float il = (ctx->audio_in_l != NULL) ? ctx->audio_in_l[sample_idx] : ctx->audio_in_r[sample_idx];
            float ir = (ctx->audio_in_r != NULL) ? ctx->audio_in_r[sample_idx] : il;
            if (!isfinite(il)) { il = 0.0f; }
            if (!isfinite(ir)) { ir = 0.0f; }
            m = 0.5f * (il + ir);
            s = 0.5f * (il - ir) * (0.5f + 0.5f * p->width);
        } else {
            /* Safe warm analog fallback when host provides no sidechain audio. */
            float p_sub = tds_wrap01(osc->phase[0] + dt * 0.5f);
            float ns = tds_colored_noise(sc, 0.25f) * 0.22f;
            osc->phase[0] = p_sub;
            m = 0.65f * flm_sin_turns(p_sub) + ns;
            s = ns * 0.35f * p->width;
        }
        break;
    }
    }

    *out_m = isfinite(m) ? m : 0.0f;
    *out_s = isfinite(s) ? s : 0.0f;
}

void fl_tidal_ds_render_osc_bank(tds_scene_state_t *sc,
                                 const fl_tidal_ds_shared_t *sh,
                                 const fl_engine_render_ctx_t *ctx,
                                 const tds_params_t *p,
                                 float freq_hz,
                                 int scene_idx,
                                 float *out_m,
                                 float *out_s,
                                 uint32_t frames)
{
    uint32_t i;
    float base_dt = (freq_hz > 16.0f ? freq_hz : 16.0f) / (float)sh->sample_rate;
    float sc_det = (scene_idx == 1) ? 1.0038f : 1.0f;
    float o2_ratio = (scene_idx == 1) ? 1.0045f : 0.9965f;
    float o3_ratio = (scene_idx == 1) ? 0.5f : 0.5008f;
    float xmod = tds_clamp01(p->cross_mod);
    float noise_lvl = 0.04f + 0.08f * p->wt_mod;

    for (i = 0u; i < frames; ++i) {
        float drift, f_eff, m0, s0, m1, s1, m2, s2, ns, fm1, fm2, ring;
        sc->drift_ph = tds_wrap01(sc->drift_ph + sh->drift_inc);
        drift = 1.0f + 0.0018f * flm_sin_turns(sc->drift_ph + (float)scene_idx * 0.37f);
        f_eff = freq_hz * sc_det * drift;

        tds_step_single_osc(sc, &sc->osc[0], sh, ctx, p, p->osc_type[0],
                            base_dt * sc_det * drift, f_eff, 0.0f, i, &m0, &s0);
        fm1 = xmod * 0.35f * m0;
        tds_step_single_osc(sc, &sc->osc[1], sh, ctx, p, p->osc_type[1],
                            base_dt * sc_det * o2_ratio * drift, f_eff * o2_ratio, fm1, i, &m1, &s1);
        fm2 = xmod * 0.25f * m1;
        tds_step_single_osc(sc, &sc->osc[2], sh, ctx, p, p->osc_type[2],
                            base_dt * sc_det * o3_ratio * drift, f_eff * o3_ratio, fm2, i, &m2, &s2);

        ring = (m0 * m1) * (xmod * 0.45f);
        ns = tds_colored_noise(sc, p->osc_shape) * noise_lvl;

        out_m[i] = 0.42f * m0 + 0.34f * m1 + 0.26f * m2 + ring + ns;
        out_s[i] = 0.45f * s0 + 0.35f * s1 + 0.22f * s2 + ns * 0.15f * p->width;
    }
}
