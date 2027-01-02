/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 seeds_kernel.h) */
/* #57 SEEDS: 4-seed waypoint morphing synthesizer (ADD/RM/FM/HYBRD) with
 * 2x OS nonlinear ZDF SVF, ADAA2 saturation, HIIR decimation, and stereo grain side. */

#include "fl_seeds_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_SEEDS_CHUNK 128u

static int fl_seeds_render_block(fl_seeds_vst_t *vs,
                                 const fl_seeds_cfg_t *sc_in,
                                 float sample_rate,
                                 float dt_base_os,
                                 float morph_in,
                                 uint32_t topo,
                                 uint32_t wave,
                                 float scat01,
                                 float dust01,
                                 float cut_c_in,
                                 float res01,
                                 float feedb01,
                                 float *mid_out,
                                 float *side_out,
                                 uint32_t n)
{
    static const float SCAT_CENTS[FL_SEEDS_OSC_N] = { -0.25f, 0.55f, -0.95f, 1.30f };
    static const float SCAT_RATIO[FL_SEEDS_OSC_N] = {  0.000f, 0.007f, -0.010f, 0.015f };
    static const float SEED_PAN[FL_SEEDS_OSC_N]   = { -0.68f, 0.36f, -0.36f, 0.68f };
    static const FL_ALIGN16 float FB_ADD_C[4]     = { 0.0f, 0.12f, -0.08f,  0.16f };
    static const FL_ALIGN16 float FB_RM_C[4]      = { 0.0f, 0.14f,  0.00f, -0.14f };

    fl_seeds_cfg_t def_cfg;
    const fl_seeds_cfg_t *sc = sc_in;
    float fs = sample_rate > 1.0f ? sample_rate : 48000.0f;
    float morph_t = fl_seeds_clampf(morph_in, 0.0f, 1.0f);
    float dt_base = fl_seeds_clampf(dt_base_os, 1e-6f, 0.22f);
    float cut_c = fl_seeds_clampf(cut_c_in, 0.0f, 127.0f);
    uint8_t senv_mode;
    float sdec_01, dt_blk, inv_n;
    fl_seeds_wp_t wp0, wp1;
    float d_ratio[FL_SEEDS_OSC_N], d_amp[FL_SEEDS_OSC_N];
    float ratio[FL_SEEDS_OSC_N], amp[FL_SEEDS_OSC_N];
    float scat_mul[FL_SEEDS_OSC_N];
    float mod_d, d_mod, col, d_col;
    float fc_hz, g_svf, k_svf, a1_svf, a2_svf, a3_svf;
    float g_svf_1x, a1_svf_1x, a2_svf_1x, a3_svf_1x;
    float dust_fc, dg, dk, da1, da2, da3, dust_prob, dust_gain;
    float svf_s1, svf_s2, side_s1, side_s2, dust_s1, dust_s2;
    float fb_z, fb_dc_x, fb_dc_y, dc_x, dc_y;
    float agc, dagc, blk_sq = 0.0f;
    float spread_w;
    int stereo_on, use_dust, use_fold, do_stereo;
    float xin_gain, side_gain, fold_mix, dust_imp_amp;
    float col_res_k, d_col_res_k;
    float adaa_x1, adaa_x2, adaa_F1_1, adaa_F1_2, adaa_d1, adaa_y_prev;
    uint32_t rng, k, i;
    fl_f32x4_t v_fb_add_c, v_fb_rm_c, v_pan, v_dt_lo, v_dt_hi;
    fl_f32x4_t v_dt_mul, v_dratio, v_damp, v_ph, v_ratio, v_amp;

    if (vs == NULL || mid_out == NULL || n == 0u) {
        return 0;
    }
    if (sc == NULL) {
        fl_seeds_cfg_default(&def_cfg);
        sc = &def_cfg;
    }
    if (topo >= FL_SEEDS_TOPO_N) {
        topo = FL_SEEDS_TOPO_ADD;
    }
    if (wave >= FL_SEEDS_WAVE_N) {
        wave = FL_SEEDS_WAVE_SINE;
    }

    if (sc->wp_auto_traj) {
        uint32_t seg = (uint32_t)vs->traj_phase;
        float dur_s, dph;
        if (seg > 3u) { seg = 3u; }
        dur_s = (float)(sc->wp_ms[seg] ? sc->wp_ms[seg] : 300u) * 0.001f;
        dph = ((float)n / fs) / dur_s;
        if (sc->wp_loop == 2u) {
            vs->traj_phase += vs->traj_dir ? dph : -dph;
            if (vs->traj_phase >= 3.0f) { vs->traj_phase = 3.0f; vs->traj_dir = 0u; }
            else if (vs->traj_phase <= 0.0f) { vs->traj_phase = 0.0f; vs->traj_dir = 1u; }
        } else if (sc->wp_loop == 1u) {
            vs->traj_phase += dph;
            if (vs->traj_phase >= 4.0f) { vs->traj_phase -= 4.0f; }
        } else {
            vs->traj_phase += dph;
            if (vs->traj_phase > 3.0f) { vs->traj_phase = 3.0f; }
        }
        morph_t = fl_seeds_clampf(0.25f * morph_t + vs->traj_phase * (1.0f / 3.0f), 0.0f, 1.0f);
    }

    if (!vs->inited) {
        vs->morph_prev = morph_t;
        vs->inited = 1u;
    }

    senv_mode = sc->seed_env_mode;
    sdec_01 = (float)sc->seed_decay * (1.0f / 127.0f);
    dt_blk = (float)n / fs;
    for (k = 0u; k < FL_SEEDS_OSC_N; ++k) {
        if (senv_mode == FL_SEEDS_ENV_PLUCK) {
            float tau = (0.045f + 0.70f * (1.0f - sdec_01)) / (1.0f + 0.75f * (float)k);
            vs->seed_env[k] *= flm_expf(-dt_blk / tau);
            if (vs->seed_env[k] < 0.08f && k == 0u) { vs->seed_env[k] = 0.08f; }
        } else if (senv_mode == FL_SEEDS_ENV_SWELL) {
            float tau = 0.06f + 0.28f * (float)k * (0.4f + sdec_01);
            vs->seed_env[k] += (1.0f - vs->seed_env[k]) * (1.0f - flm_expf(-dt_blk / tau));
        } else if (senv_mode == FL_SEEDS_ENV_SPARK) {
            float tau = 0.035f + 0.14f * (1.0f - sdec_01);
            vs->seed_env[k] *= flm_expf(-dt_blk / tau);
            if ((fl_seeds_rng(&vs->rng) & 1023u) < (uint32_t)(18.0f + 120.0f * dust01)) {
                vs->seed_env[k] = 1.0f;
            }
        } else {
            vs->seed_env[k] = 1.0f;
        }
    }

    fl_seeds_eval_wp_cfg(sc, topo, vs->morph_prev, &wp0);
    fl_seeds_eval_wp_cfg(sc, topo, morph_t, &wp1);
    vs->morph_prev = morph_t;

    inv_n = 1.0f / (float)n;
    for (k = 0u; k < FL_SEEDS_OSC_N; ++k) {
        ratio[k]   = wp0.ratio[k];
        amp[k]     = wp0.amp[k] * vs->seed_env[k];
        d_ratio[k] = (wp1.ratio[k] - wp0.ratio[k]) * inv_n;
        d_amp[k]   = (wp1.amp[k] * vs->seed_env[k] - amp[k]) * inv_n;
    }
    mod_d = wp0.mod_depth;
    d_mod = (wp1.mod_depth - wp0.mod_depth) * inv_n;
    col   = wp0.color;
    d_col = (wp1.color - wp0.color) * inv_n;

    for (k = 0u; k < FL_SEEDS_OSC_N; ++k) {
        float cents = SCAT_CENTS[k] * (28.0f * scat01);
        float det = flm_exp2f(cents * (1.0f / 1200.0f));
        scat_mul[k] = det * (1.0f + SCAT_RATIO[k] * scat01);
    }

    fc_hz = 38.0f * flm_exp2f(cut_c * (9.00f / 127.0f));
    if (fc_hz > fs * 0.42f) { fc_hz = fs * 0.42f; }
    g_svf = flm_tanf(FLM_PI * fc_hz / (2.0f * fs));
    k_svf = 2.0f - res01 * 1.88f;
    a1_svf = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
    a2_svf = g_svf * a1_svf;
    a3_svf = g_svf * a2_svf;

    g_svf_1x = flm_tanf(FLM_PI * fc_hz / fs);
    a1_svf_1x = 1.0f / (1.0f + g_svf_1x * (g_svf_1x + k_svf));
    a2_svf_1x = g_svf_1x * a1_svf_1x;
    a3_svf_1x = g_svf_1x * a2_svf_1x;

    dust_fc = (dt_base * 2.0f) * fs * (2.8f + 4.2f * morph_t);
    dust_fc = fl_seeds_clampf(dust_fc, 380.0f, fs * 0.36f);
    dg = flm_tanf(FLM_PI * dust_fc / (2.0f * fs));
    dk = 0.16f;
    da1 = 1.0f / (1.0f + dg * (dg + dk));
    da2 = dg * da1;
    da3 = dg * da2;
    dust_prob = 0.5f * (0.002f + 0.045f * dust01 * dust01);
    dust_gain = 0.42f * dust01;

    svf_s1 = vs->svf_s1; svf_s2 = vs->svf_s2;
    side_s1 = vs->side_s1; side_s2 = vs->side_s2;
    dust_s1 = vs->dust_s1; dust_s2 = vs->dust_s2;
    fb_z = vs->fb_z; fb_dc_x = vs->fb_dc_x; fb_dc_y = vs->fb_dc_y;
    dc_x = vs->dc_x; dc_y = vs->dc_y;
    agc = vs->agc_g;
    dagc = (vs->agc_tgt - agc) * inv_n;
    spread_w = (float)sc->stereo_spread * (1.0f / 127.0f) * (0.35f + 0.65f * scat01 + 0.35f * dust01);
    stereo_on = (spread_w > 0.05f);

    v_fb_add_c = fl_vload4(FB_ADD_C);
    v_fb_rm_c  = fl_vload4(FB_RM_C);
    v_pan      = fl_vloadu4(SEED_PAN);
    v_dt_lo    = fl_vsplat4(1e-6f);
    v_dt_hi    = fl_vsplat4(0.24f);
    v_dt_mul   = fl_vmul4(fl_vsplat4(dt_base), fl_vloadu4(scat_mul));
    v_dratio   = fl_vloadu4(d_ratio);
    v_damp     = fl_vloadu4(d_amp);
    v_ph       = fl_vloadu4(vs->ph);
    v_ratio    = fl_vloadu4(ratio);
    v_amp      = fl_vloadu4(amp);

    xin_gain     = 1.0f + 0.35f * feedb01 + 0.25f * res01;
    side_gain    = 1.0f + 0.20f * res01;
    fold_mix     = feedb01 * 0.18f;
    dust_imp_amp = 0.45f + 0.55f * dust01;
    use_dust     = (dust01 > 0.002f);
    use_fold     = (feedb01 > 0.01f);
    do_stereo    = (stereo_on && side_out != NULL);
    col_res_k    = 0.12f * col * res01;
    d_col_res_k  = 0.12f * d_col * res01;

    adaa_x1     = vs->adaa_out.x1;
    adaa_x2     = vs->adaa_out.x2;
    adaa_F1_1   = vs->adaa_out.F1_1;
    adaa_F1_2   = vs->adaa_out.F1_2;
    adaa_d1     = adaa_x1 - adaa_x2;
    adaa_y_prev = (fabsf(adaa_d1) < 1e-2f)
                ? fl_seeds_fast_tanhf(0.5f * (adaa_x1 + adaa_x2))
                : ((adaa_F1_1 - adaa_F1_2) / adaa_d1);
    rng = vs->rng;

    for (i = 0u; i < n; ++i) {
        fl_f32x4_t v_dt = fl_vclamp4(fl_vmul4(v_ratio, v_dt_mul), v_dt_lo, v_dt_hi);
        FL_ALIGN16 float dt_a[4], amp_a[4], ph_a[4];
        float os2x[2];
        float fout_pair[2] = { 0.0f, 0.0f };
        float side2x = 0.0f;
        uint32_t sub;

        if (topo == FL_SEEDS_TOPO_FM || topo == FL_SEEDS_TOPO_HYBRD) {
            fl_vstore4(dt_a, v_dt);
            fl_vstore4(amp_a, v_amp);
        }

        for (sub = 0u; sub < 2u; ++sub) {
            float fb_sig = fb_z * feedb01;
            float sig = 0.0f;
            float grain_side = 0.0f;

            if (topo == FL_SEEDS_TOPO_ADD) {
                fl_f32x4_t v_s = fl_seeds_wave4(fl_vfma4(v_fb_add_c, fl_vsplat4(fb_sig), v_ph), v_dt, wave);
                float wsum = fl_vhsum4(v_amp);
                float inv_w = (wsum > 0.1f) ? (1.0f / wsum) : 1.0f;
                fl_f32x4_t v_ws = fl_vmul4(v_amp, v_s);
                sig = fl_vhsum4(v_ws) * inv_w;
                grain_side = fl_vhsum4(fl_vmul4(v_ws, v_pan)) * inv_w;
                if (use_fold) {
                    sig = sig + fold_mix * flm_fold_adaa2(sig * 1.25f, &vs->adaa_fold);
                }
                v_ph = fl_vwrap01_4(fl_vadd4(v_ph, v_dt));
            } else if (topo == FL_SEEDS_TOPO_RM) {
                fl_f32x4_t v_s = fl_seeds_wave4(fl_vfma4(v_fb_rm_c, fl_vsplat4(fb_sig), v_ph), v_dt, wave);
                FL_ALIGN16 float sa[4], aa[4];
                float rm1, rm2, dry, ring;
                fl_vstore4(sa, v_s);
                fl_vstore4(aa, v_amp);
                rm1 = sa[0] * sa[1];
                rm2 = sa[2] * sa[3];
                dry = aa[0] * sa[0] + 0.38f * aa[2] * sa[2];
                ring = (aa[1] * rm1 + aa[3] * rm2) * 1.45f;
                sig = ((1.0f - 0.55f * mod_d) * dry + mod_d * ring) * 0.88f;
                grain_side = (aa[0] * sa[0] * SEED_PAN[0] + aa[1] * rm1 * SEED_PAN[1] +
                              aa[2] * sa[2] * SEED_PAN[2] + aa[3] * rm2 * SEED_PAN[3]) * 0.65f;
                v_ph = fl_vwrap01_4(fl_vadd4(v_ph, v_dt));
            } else if (topo == FL_SEEDS_TOPO_FM) {
                float s3, s2, s1, s0;
                fl_vstore4(ph_a, v_ph);
                s3 = fl_seeds_wave_fast(ph_a[3] + fb_sig * 0.28f, dt_a[3], wave);
                s2 = fl_seeds_wave_fast(ph_a[2] + mod_d * 0.15f * amp_a[3] * s3, dt_a[2], wave);
                s1 = fl_seeds_wave_fast(ph_a[1] + mod_d * 0.19f * amp_a[2] * s2, dt_a[1], wave);
                s0 = fl_seeds_wave_fast(ph_a[0] + mod_d * 0.23f * amp_a[1] * s1 + fb_sig * 0.14f, dt_a[0], wave);
                sig = (amp_a[0] * s0 + 0.24f * amp_a[1] * s1 + 0.14f * amp_a[2] * s2) * 0.85f;
                grain_side = (amp_a[1] * s1 * SEED_PAN[1] + amp_a[2] * s2 * SEED_PAN[2] +
                              amp_a[3] * s3 * SEED_PAN[3]) * 0.45f;
                v_ph = fl_vwrap01_4(fl_vadd4(v_ph, v_dt));
            } else {
                FL_ALIGN16 float p23_a[4], s23_a[4], p01_a[4], s01_a[4];
                float p0_next, p1_next, s2, s3, s0, s1, rm_hyb;
                fl_vstore4(ph_a, v_ph);
                p0_next = ph_a[0] + dt_a[0];
                p1_next = ph_a[1] + dt_a[1];
                p23_a[0] = 0.0f;
                p23_a[1] = 0.0f;
                p23_a[2] = ph_a[2] - fb_sig * 0.16f;
                p23_a[3] = ph_a[3] + fb_sig * 0.20f;
                fl_vstore4(s23_a, fl_seeds_wave4(fl_vload4(p23_a), v_dt, wave));
                s2 = s23_a[2];
                s3 = s23_a[3];

                p01_a[0] = ph_a[0] + mod_d * 0.14f * s2 + fb_sig * 0.14f;
                p01_a[1] = ph_a[1] + mod_d * 0.18f * s2;
                p01_a[2] = 0.0f;
                p01_a[3] = 0.0f;
                fl_vstore4(s01_a, fl_seeds_wave4(fl_vload4(p01_a), v_dt, wave));
                s0 = s01_a[0];
                s1 = s01_a[1];
                if (ph_a[0] > 0.88f) {
                    s1 *= (1.0f - ph_a[0]) * (1.0f / 0.12f);
                }
                if (p0_next >= 1.0f) {
                    float frac = (p0_next - 1.0f) / (dt_a[0] > 1e-6f ? dt_a[0] : 1e-6f);
                    p0_next -= 1.0f;
                    p1_next = fl_seeds_wrap01(frac * dt_a[1]);
                } else {
                    p1_next = fl_seeds_wrap01(p1_next);
                }
                ph_a[0] = fl_seeds_wrap01(p0_next);
                ph_a[1] = p1_next;
                ph_a[2] = fl_seeds_wrap01(ph_a[2] + dt_a[2]);
                ph_a[3] = fl_seeds_wrap01(ph_a[3] + dt_a[3]);
                v_ph = fl_vload4(ph_a);
                rm_hyb = s1 * s3;
                sig = (amp_a[0] * s0 + 0.64f * amp_a[1] * s1 + 0.60f * amp_a[3] * rm_hyb) * 0.82f;
                grain_side = (amp_a[1] * s1 * SEED_PAN[1] + amp_a[2] * s2 * SEED_PAN[2] +
                              amp_a[3] * rm_hyb * SEED_PAN[3]) * 0.62f;
            }

            if (use_dust) {
                uint32_t r = fl_seeds_rng(&rng);
                float ur = (float)(r & 0xFFFFu) * (1.0f / 65536.0f);
                float wn = (float)((int32_t)(r >> 16) - 32768) * (1.0f / 32768.0f);
                float imp = (ur < dust_prob) ? (((r & 0x10000u) ? 1.0f : -1.0f) * dust_imp_amp) : 0.0f;
                float din = imp + wn * 0.05f;
                float dv3 = din - dust_s2;
                float dv1 = da1 * dust_s1 + da2 * dv3;
                float dv2 = dust_s2 + da2 * dust_s1 + da3 * dv3;
                float dust_out;
                dust_s1 = fl_seeds_fast_tanhf((2.0f * dv1 - dust_s1) * 0.85f) * 1.15f;
                dust_s2 = 2.0f * dv2 - dust_s2;
                dust_out = (dv1 + din * 0.14f) * dust_gain;
                sig += dust_out;
                grain_side += dust_out * ((r & 0x20000u) ? 0.85f : -0.85f);
            }

            {
                float fb_hp = sig - fb_dc_x + 0.9925f * fb_dc_y;
                float xin = sig * xin_gain;
                float v3 = xin - svf_s2;
                float v1 = a1_svf * svf_s1 + a2_svf * v3;
                float v2 = svf_s2 + a2_svf * svf_s1 + a3_svf * v3;
                FL_ALIGN16 float th_in[4];
                FL_ALIGN16 float th_out[4];
                float v1_sat, fout;
                th_in[0] = fb_hp * 1.25f;
                th_in[1] = v1 * 0.90f;
                th_in[2] = 0.0f;
                th_in[3] = 0.0f;
                fl_vstore4(th_out, fl_vfast_tanh4(fl_vload4(th_in)));

                fb_dc_x = sig;
                fb_dc_y = fb_hp;
                fb_z = th_out[0];

                v1_sat = th_out[1] * 1.11f;
                svf_s1 = 2.0f * v1_sat - svf_s1;
                svf_s2 = 2.0f * v2 - svf_s2;
                fout = v2 + col_res_k * v1_sat;
                if (sub == 0u) {
                    blk_sq += fout * fout;
                    side2x = grain_side * spread_w;
                } else {
                    side2x = 0.5f * (side2x + grain_side * spread_w);
                }
                fout_pair[sub] = fout * agc;
            }
        }

        fl_seeds_tanh_adaa2_pair(fout_pair[0], fout_pair[1],
                                 &adaa_x1, &adaa_x2, &adaa_F1_1, &adaa_F1_2,
                                 &adaa_y_prev, &os2x[0], &os2x[1]);

        {
            float y_lim = flm_hiir_2x_down(&vs->hiir, os2x[0], os2x[1]);
            float dc = y_lim - dc_x + 0.9965f * dc_y;
            dc_x = y_lim;
            dc_y = dc;
            mid_out[i] = fl_seeds_clampf(dc, -0.96f, 0.96f);
            if (do_stereo) {
                float sxin = side2x * side_gain;
                float sv3 = sxin - side_s2;
                float sv1 = a1_svf_1x * side_s1 + a2_svf_1x * sv3;
                float sv2 = side_s2 + a2_svf_1x * side_s1 + a3_svf_1x * sv3;
                float ys;
                side_s1 = flm_clampf(2.0f * sv1 - side_s1, -2.5f, 2.5f);
                side_s2 = flm_clampf(2.0f * sv2 - side_s2, -2.5f, 2.5f);
                ys = fl_seeds_fast_tanhf(sv2 * agc);
                side_out[i] = fl_seeds_clampf(ys, -0.96f, 0.96f);
            } else if (side_out != NULL) {
                side_out[i] = 0.0f;
            }
            agc += dagc;
        }

        v_ratio = fl_vadd4(v_ratio, v_dratio);
        v_amp   = fl_vadd4(v_amp, v_damp);
        mod_d += d_mod;
        col   += d_col;
        col_res_k += d_col_res_k;
    }

    fl_vstoreu4(vs->ph, v_ph);
    vs->adaa_out.x1   = adaa_x1;
    vs->adaa_out.x2   = adaa_x2;
    vs->adaa_out.F1_1 = adaa_F1_1;
    vs->adaa_out.F1_2 = adaa_F1_2;
    vs->rng = rng;

    {
        float blk_ms = blk_sq * inv_n;
        float rms_est, tgt;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) { blk_ms = 0.048f; }
        vs->rms_sq = fl_seeds_flushf(vs->rms_sq + 0.12f * (blk_ms - vs->rms_sq));
        rms_est = flm_sqrtf(vs->rms_sq + 1e-6f);
        tgt = 0.54f / (rms_est > 0.025f ? rms_est : 0.025f);
        vs->agc_tgt = fl_seeds_clampf(tgt, 0.55f, 5.20f);
        vs->agc_g = fl_seeds_flushf(agc);
    }

    vs->svf_s1  = fl_seeds_flushf(svf_s1);
    vs->svf_s2  = fl_seeds_flushf(svf_s2);
    vs->side_s1 = fl_seeds_flushf(side_s1);
    vs->side_s2 = fl_seeds_flushf(side_s2);
    vs->dust_s1 = fl_seeds_flushf(dust_s1);
    vs->dust_s2 = fl_seeds_flushf(dust_s2);
    vs->fb_z    = fl_seeds_flushf(fb_z);
    vs->fb_dc_x = fl_seeds_flushf(fb_dc_x);
    vs->fb_dc_y = fl_seeds_flushf(fb_dc_y);
    vs->dc_x    = fl_seeds_flushf(dc_x);
    vs->dc_y    = fl_seeds_flushf(dc_y);
    return stereo_on;
}

static void seeds_v_init(void *state, const void *shared, double sample_rate)
{
    fl_seeds_vst_t *vs = (fl_seeds_vst_t *)state;
    (void)shared;
    (void)sample_rate;
    if (vs == NULL) {
        return;
    }
    memset(vs, 0, sizeof(*vs));
    vs->rng = 0x5EED5701u;
    vs->traj_dir = 1u;
    vs->rms_sq = 0.032f;
    vs->agc_g = 1.85f;
    vs->agc_tgt = 1.85f;
}

static void seeds_v_note_on(void *state, const void *shared,
                            const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_seeds_vst_t *vs = (fl_seeds_vst_t *)state;
    uint32_t k;
    uint32_t init_ph = seed * 2654435761u;
    float sc01 = (ctx != NULL) ? fl_seeds_clampf(ctx->macro[3], 0.0f, 1.0f) : 0.5f;
    (void)shared;
    if (vs == NULL) {
        return;
    }
    memset(vs, 0, sizeof(*vs));
    for (k = 0u; k < FL_SEEDS_OSC_N; ++k) {
        vs->ph[k] = fl_seeds_wrap01((float)init_ph * (1.0f / 4294967296.0f) +
                                    (float)k * (0.13f + 0.19f * sc01));
        vs->seed_env[k] = 1.0f;
    }
    vs->rng      = seed ? seed : 0x5EED5701u;
    vs->inited   = 0u;
    vs->traj_dir = 1u;
    vs->rms_sq   = 0.032f;
    vs->agc_g    = 1.85f;
    vs->agc_tgt  = 1.85f;
}

static void seeds_v_render(void *state, const void *shared,
                           const fl_engine_render_ctx_t *ctx,
                           float *out_l, float *out_r, uint32_t frames)
{
    fl_seeds_vst_t *vs = (fl_seeds_vst_t *)state;
    fl_seeds_cfg_t cfg;
    float fs, f0, dt_os;
    float morph, scat, dust, cut_c, res, fb;
    uint32_t topo, wave;
    uint32_t done = 0u;
    (void)shared;

    if (vs == NULL || ctx == NULL || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    fs = (float)(ctx->sample_rate > 1000.0 ? ctx->sample_rate : 48000.0);
    f0 = ctx->freq_hz * flm_exp2f(ctx->detune_cents * (1.0f / 1200.0f));
    dt_os = 0.5f * f0 / fs;

    morph = fl_seeds_clampf(ctx->macro[0], 0.0f, 1.0f);
    topo  = (uint32_t)(fl_seeds_clampf(ctx->macro[1], 0.0f, 0.999f) * (float)FL_SEEDS_TOPO_N);
    wave  = (uint32_t)(fl_seeds_clampf(ctx->macro[2], 0.0f, 0.999f) * (float)FL_SEEDS_WAVE_N);
    scat  = fl_seeds_clampf(ctx->macro[3], 0.0f, 1.0f);
    dust  = fl_seeds_clampf(ctx->macro[4], 0.0f, 1.0f);
    cut_c = fl_seeds_clampf((ctx->macro[5] * 127.0f) + ctx->mod_cutoff * 64.0f, 0.0f, 127.0f);
    res   = fl_seeds_clampf(ctx->macro[6], 0.0f, 1.0f);
    fb    = fl_seeds_clampf(ctx->macro[7], 0.0f, 1.0f);

    fl_seeds_cfg_default(&cfg);

    while (done < frames) {
        float mid[FL_SEEDS_CHUNK];
        float side[FL_SEEDS_CHUNK];
        uint32_t chunk = frames - done;
        uint32_t i;
        if (chunk > FL_SEEDS_CHUNK) {
            chunk = FL_SEEDS_CHUNK;
        }
        (void)fl_seeds_render_block(vs, &cfg, fs, dt_os, morph, topo, wave,
                                    scat, dust, cut_c, res, fb, mid, side, chunk);
        for (i = 0u; i < chunk; ++i) {
            float l = mid[i] + side[i];
            float r = mid[i] - side[i];
            l = fl_seeds_clampf(l, -1.0f, 1.0f);
            r = fl_seeds_clampf(r, -1.0f, 1.0f);
            out_l[done + i] = isfinite(l) ? l : 0.0f;
            out_r[done + i] = isfinite(r) ? r : 0.0f;
        }
        done += chunk;
    }
}

const fl_engine_vtable_t fl_vtable_seeds = {
    FL_ENGINE_ABI_VERSION,
    "fl.seeds",
    "SEEDS",
    0u,
    sizeof(fl_seeds_vst_t),
    NULL,
    seeds_v_init,
    seeds_v_note_on,
    seeds_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_seeds_vtable(void)
{
    return &fl_vtable_seeds;
}
