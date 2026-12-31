/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 hyper8_kernel.h) */
/* Topological feedforward SIMD DAG pre-renderer and carrier reducer for HYPER8. */

#include "fl_hyper8_internal.h"

#include <stddef.h>

uint32_t fl_h8_dag_prerender(const fl_h8_dag_ctx_t *dc, uint8_t is_pre[FL_H8_NOP])
{
    static const FL_ALIGN16 float k_dg_step_os2[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    static const FL_ALIGN16 float k_dg_step_os1[4] = { 0.0f, 1.0f, 2.0f, 3.0f };
    const fl_h8_render_cfg_t *cfg = dc->cfg;
    const fl_h8_frame_in_t *in = dc->in;
    fl_h8_voice_io_t *vio = dc->vio;
    uint32_t total_os = dc->n * dc->os_n;
    uint32_t pre_mask = 0u;
    const fl_f32x4_t v_dg_step = fl_vload4(dc->os_n == 2u ? k_dg_step_os2 : k_dg_step_os1);
    const float dg_adv_mul = (dc->os_n == 2u) ? 2.0f : 4.0f;
    uint32_t k;

    for (k = 0u; k < FL_H8_NOP; ++k) {
        is_pre[k] = 0u;
    }

    for (k = FL_H8_NOP; k-- > 0u;) {
        const int16_t *T;
        uint32_t wv, ph_u, inc_u, nm, idx = 0u, j;
        int is_va_pre, deps_ok = 1;
        float g_k, dg_k, nbl, mod_k;
        float *pre_k;
        fl_f32x4_t v_gk, v_dg4;

        if (!((dc->act >> k) & 1u) || dc->has_fb[k] || (cfg->mode[k] & 7u) != FL_H8M_PM) {
            continue;
        }
        T = dc->wt_ptr[k];
        wv = cfg->wave[k];
        is_va_pre = (!in->ws_on && (wv == FL_H8W_SAW || wv == FL_H8W_SQR ||
                                    wv == FL_H8W_TRI || wv == FL_H8W_PULSE));
        if (T == NULL && wv != FL_H8W_SINE && !is_va_pre) {
            continue;
        }
        for (j = 0u; j < dc->n_mod[k]; ++j) {
            uint32_t q = dc->src_mod[k][j];
            if (!(q > k && is_pre[q])) { deps_ok = 0; break; }
        }
        if (!deps_ok) {
            continue;
        }

        ph_u = vio->ph[k];
        inc_u = dc->inc_os_u32[k];
        g_k = dc->g0_f[k];
        dg_k = dc->dg_f[k];
        nbl = dc->nyq_bl_k[k];
        mod_k = 0.48f * dc->mod_taper_k[k];
        nm = dc->n_mod[k];
        pre_k = dc->op_pre_ws + (size_t)k * (size_t)dc->op_pre_stride;
        is_pre[k] = 1u;
        pre_mask |= (1u << k);

        v_gk = fl_vfma4(fl_vsplat4(dg_k), v_dg_step, fl_vsplat4(g_k));
        v_dg4 = fl_vsplat4(dg_k * dg_adv_mul);

        if (T == NULL && wv == FL_H8W_SINE) {
            const float inv_u32 = 1.0f / 4294967296.0f;
            const float dt_s = (float)inc_u * inv_u32;
            float ph01 = (float)ph_u * inv_u32;
            FL_ALIGN16 float ph_off_a[4];
            fl_f32x4_t v_ph_off;
            ph_off_a[0] = 0.0f;
            ph_off_a[1] = dt_s;
            ph_off_a[2] = 2.0f * dt_s;
            ph_off_a[3] = 3.0f * dt_s;
            v_ph_off = fl_vload4(ph_off_a);
            if (nm == 0u) {
                for (; idx + 4u <= total_os; idx += 4u) {
                    fl_f32x4_t v_ph = fl_vadd4(fl_vsplat4(ph01), v_ph_off);
                    fl_vstoreu4(&pre_k[idx], fl_vmul4(fl_vsin_turns4(v_ph), v_gk));
                    v_gk = fl_vadd4(v_gk, v_dg4);
                    ph01 += 4.0f * dt_s;
                    if (ph01 >= 1.0f) { ph01 -= flm_floorf(ph01); }
                }
            } else {
                const fl_f32x4_t v_mod_k = fl_vsplat4(mod_k);
                for (; idx + 4u <= total_os; idx += 4u) {
                    fl_f32x4_t v_acc = fl_vsplat4(0.0f);
                    fl_f32x4_t v_ph;
                    for (j = 0u; j < nm; ++j) {
                        uint32_t q = dc->src_mod[k][j];
                        const float *pre_q = dc->op_pre_ws + (size_t)q * (size_t)dc->op_pre_stride;
                        v_acc = fl_vfma4(fl_vloadu4(&pre_q[idx]), fl_vsplat4(dc->amt_f[k][j]), v_acc);
                    }
                    v_ph = fl_vfma4(v_acc, v_mod_k, fl_vadd4(fl_vsplat4(ph01), v_ph_off));
                    fl_vstoreu4(&pre_k[idx], fl_vmul4(fl_vsin_turns4(v_ph), v_gk));
                    v_gk = fl_vadd4(v_gk, v_dg4);
                    ph01 += 4.0f * dt_s;
                    if (ph01 >= 1.0f) { ph01 -= flm_floorf(ph01); }
                }
            }
            for (; idx < total_os; ++idx) {
                float acc = 0.0f;
                uint32_t ii;
                for (j = 0u; j < nm; ++j) {
                    uint32_t q = dc->src_mod[k][j];
                    acc += dc->op_pre_ws[(size_t)q * (size_t)dc->op_pre_stride + idx] * dc->amt_f[k][j];
                }
                ii = (dc->os_n == 2u) ? (idx >> 1u) : idx;
                pre_k[idx] = flm_sin_turns(ph01 + acc * mod_k) * (g_k + dg_k * (float)ii);
                ph01 += dt_s;
            }
        } else if (is_va_pre) {
            const float inv_u32 = 1.0f / 4294967296.0f;
            const float dt_f = dc->dt_os[k];
            const fl_f32x4_t v_dt = fl_vsplat4(dt_f);
            const fl_f32x4_t v_idt = fl_vsplat4(dc->inv_dt_os[k]);
            const fl_f32x4_t v_one = fl_vsplat4(1.0f);
            const fl_f32x4_t v_half = fl_vsplat4(0.5f);
            const fl_f32x4_t v_mod_u32 = fl_vsplat4(mod_k * 4294967296.0f);
            const int blep_ok = (dt_f > 0.0f && dt_f < 0.5f);
            uint32_t p_cur = ph_u;
            for (; idx + 4u <= total_os; idx += 4u) {
                uint32_t p0 = p_cur, p1 = p0 + inc_u, p2 = p1 + inc_u, p3 = p2 + inc_u;
                FL_ALIGN16 float ph_v[4];
                fl_f32x4_t v_p1, v_w;
                p_cur = p3 + inc_u;
                if (nm > 0u) {
                    fl_f32x4_t v_acc = fl_vsplat4(0.0f);
                    FL_ALIGN16 float pm_off[4];
                    for (j = 0u; j < nm; ++j) {
                        uint32_t q = dc->src_mod[k][j];
                        const float *pre_q = dc->op_pre_ws + (size_t)q * (size_t)dc->op_pre_stride;
                        v_acc = fl_vfma4(fl_vloadu4(&pre_q[idx]), fl_vsplat4(dc->amt_f[k][j]), v_acc);
                    }
                    fl_vstore4(pm_off, fl_vmul4(v_acc, v_mod_u32));
                    p0 += (uint32_t)(int32_t)pm_off[0];
                    p1 += (uint32_t)(int32_t)pm_off[1];
                    p2 += (uint32_t)(int32_t)pm_off[2];
                    p3 += (uint32_t)(int32_t)pm_off[3];
                }
                ph_v[0] = (float)p0 * inv_u32;
                ph_v[1] = (float)p1 * inv_u32;
                ph_v[2] = (float)p2 * inv_u32;
                ph_v[3] = (float)p3 * inv_u32;
                v_p1 = fl_vload4(ph_v);
                if (wv == FL_H8W_SAW) {
                    v_w = fl_vfma4(fl_vsplat4(2.0f), v_p1, fl_vsplat4(-1.0f));
                    if (blep_ok) { v_w = fl_vsub4(v_w, fl_h8_polyblep4_f32(v_p1, v_dt, v_idt)); }
                } else if (wv == FL_H8W_SQR) {
                    v_w = fl_vselect_gt4(v_half, v_p1, v_one, fl_vsplat4(-1.0f));
                    if (blep_ok) {
                        FL_ALIGN16 float ph2_v[4];
                        ph2_v[0] = (float)(p0 + 0x80000000u) * inv_u32;
                        ph2_v[1] = (float)(p1 + 0x80000000u) * inv_u32;
                        ph2_v[2] = (float)(p2 + 0x80000000u) * inv_u32;
                        ph2_v[3] = (float)(p3 + 0x80000000u) * inv_u32;
                        v_w = fl_vadd4(v_w, fl_vsub4(fl_h8_polyblep4_f32(v_p1, v_dt, v_idt),
                                                     fl_h8_polyblep4_f32(fl_vload4(ph2_v), v_dt, v_idt)));
                    }
                } else if (wv == FL_H8W_PULSE) {
                    v_w = fl_vselect_gt4(fl_vsplat4(0.25f), v_p1, fl_vsplat4(0.75f), fl_vsplat4(-0.25f));
                    if (blep_ok) {
                        FL_ALIGN16 float ph2_v[4];
                        ph2_v[0] = (float)(p0 + 0xC0000000u) * inv_u32;
                        ph2_v[1] = (float)(p1 + 0xC0000000u) * inv_u32;
                        ph2_v[2] = (float)(p2 + 0xC0000000u) * inv_u32;
                        ph2_v[3] = (float)(p3 + 0xC0000000u) * inv_u32;
                        v_w = fl_vfma4(v_half,
                                       fl_vsub4(fl_h8_polyblep4_f32(v_p1, v_dt, v_idt),
                                                fl_h8_polyblep4_f32(fl_vload4(ph2_v), v_dt, v_idt)),
                                       v_w);
                    }
                    v_w = fl_vmul4(v_w, fl_vsplat4(1.25f));
                } else {
                    v_w = blep_ok ? fl_h8_tri_blamp4_f32(v_p1, v_dt, v_idt)
                                  : fl_vselect_gt4(v_half, v_p1,
                                                   fl_vfma4(fl_vsplat4(4.0f), v_p1, fl_vsplat4(-1.0f)),
                                                   fl_vfma4(fl_vsplat4(-4.0f), v_p1, fl_vsplat4(3.0f)));
                }
                fl_vstoreu4(&pre_k[idx], fl_vmul4(v_w, v_gk));
                v_gk = fl_vadd4(v_gk, v_dg4);
            }
            for (; idx < total_os; ++idx) {
                float acc = 0.0f, w;
                uint32_t pe, ii;
                for (j = 0u; j < nm; ++j) {
                    uint32_t q = dc->src_mod[k][j];
                    acc += dc->op_pre_ws[(size_t)q * (size_t)dc->op_pre_stride + idx] * dc->amt_f[k][j];
                }
                pe = p_cur + (uint32_t)(int32_t)(acc * mod_k * 4294967296.0f);
                w = fl_h8_wave_slow_f32(wv, pe, dt_f, dc->band_s[k], vio->rnd, &vio->vs->n_lp[k],
                                        cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                ii = (dc->os_n == 2u) ? (idx >> 1u) : idx;
                pre_k[idx] = w * (g_k + dg_k * (float)ii);
                p_cur += inc_u;
            }
        } else {
            const float inv_s15 = 1.0f / 32768.0f;
            const float inv_u32 = 1.0f / 4294967296.0f;
            const fl_f32x4_t v_inv_s15 = fl_vsplat4(inv_s15);
            const fl_f32x4_t v_mod_u32 = fl_vsplat4(mod_k * 4294967296.0f);
            const fl_f32x4_t v_nbl = fl_vsplat4(nbl);
            uint32_t p_cur = ph_u;
            for (; idx + 4u <= total_os; idx += 4u) {
                uint32_t p0 = p_cur, p1 = p0 + inc_u, p2 = p1 + inc_u, p3 = p2 + inc_u;
                uint32_t j0, j1, j2, j3;
                FL_ALIGN16 float a_v[4], b_v[4], mu_v[4];
                fl_f32x4_t va, vw;
                p_cur = p3 + inc_u;
                if (nm > 0u) {
                    fl_f32x4_t v_acc = fl_vsplat4(0.0f);
                    FL_ALIGN16 float pm_off[4];
                    for (j = 0u; j < nm; ++j) {
                        uint32_t q = dc->src_mod[k][j];
                        const float *pre_q = dc->op_pre_ws + (size_t)q * (size_t)dc->op_pre_stride;
                        v_acc = fl_vfma4(fl_vloadu4(&pre_q[idx]), fl_vsplat4(dc->amt_f[k][j]), v_acc);
                    }
                    fl_vstore4(pm_off, fl_vmul4(v_acc, v_mod_u32));
                    p0 += (uint32_t)(int32_t)pm_off[0];
                    p1 += (uint32_t)(int32_t)pm_off[1];
                    p2 += (uint32_t)(int32_t)pm_off[2];
                    p3 += (uint32_t)(int32_t)pm_off[3];
                }
                j0 = p0 >> 24; j1 = p1 >> 24; j2 = p2 >> 24; j3 = p3 >> 24;
                a_v[0] = (float)T[j0]; a_v[1] = (float)T[j1]; a_v[2] = (float)T[j2]; a_v[3] = (float)T[j3];
                b_v[0] = (float)T[(j0 + 1u) & 255u]; b_v[1] = (float)T[(j1 + 1u) & 255u];
                b_v[2] = (float)T[(j2 + 1u) & 255u]; b_v[3] = (float)T[(j3 + 1u) & 255u];
                mu_v[0] = (float)((p0 >> 9) & 0x7FFFu) * inv_s15;
                mu_v[1] = (float)((p1 >> 9) & 0x7FFFu) * inv_s15;
                mu_v[2] = (float)((p2 >> 9) & 0x7FFFu) * inv_s15;
                mu_v[3] = (float)((p3 >> 9) & 0x7FFFu) * inv_s15;
                va = fl_vload4(a_v);
                vw = fl_vmul4(fl_vfma4(fl_vsub4(fl_vload4(b_v), va), fl_vload4(mu_v), va), v_inv_s15);
                if (nbl > 0.0f) {
                    FL_ALIGN16 float sph[4];
                    fl_f32x4_t vs;
                    sph[0] = (float)p0 * inv_u32; sph[1] = (float)p1 * inv_u32;
                    sph[2] = (float)p2 * inv_u32; sph[3] = (float)p3 * inv_u32;
                    vs = fl_vsin_turns4(fl_vload4(sph));
                    vw = fl_vfma4(v_nbl, fl_vsub4(vs, vw), vw);
                }
                fl_vstoreu4(&pre_k[idx], fl_vmul4(vw, v_gk));
                v_gk = fl_vadd4(v_gk, v_dg4);
            }
            for (; idx < total_os; ++idx) {
                float acc = 0.0f, mu, a, w;
                uint32_t pe, jj0, jj1, ii;
                for (j = 0u; j < nm; ++j) {
                    uint32_t q = dc->src_mod[k][j];
                    acc += dc->op_pre_ws[(size_t)q * (size_t)dc->op_pre_stride + idx] * dc->amt_f[k][j];
                }
                pe = p_cur + (uint32_t)(int32_t)(acc * mod_k * 4294967296.0f);
                jj0 = pe >> 24;
                jj1 = (jj0 + 1u) & 255u;
                mu = (float)((pe >> 9) & 0x7FFFu) * inv_s15;
                a = (float)T[jj0];
                w = (a + ((float)T[jj1] - a) * mu) * inv_s15;
                if (nbl > 0.0f) {
                    float s = flm_sin_turns((float)pe * inv_u32);
                    w += nbl * (s - w);
                }
                ii = (dc->os_n == 2u) ? (idx >> 1u) : idx;
                pre_k[idx] = w * (g_k + dg_k * (float)ii);
                p_cur += inc_u;
            }
        }
        vio->ph[k] = ph_u + inc_u * total_os;
    }

    return pre_mask;
}

void fl_h8_dag_reduce_all_pre(const fl_h8_dag_ctx_t *dc, const uint8_t is_pre[FL_H8_NOP],
                              float *out_l, float *out_r)
{
    uint8_t car_lo[FL_H8_NOP], car_hi[FL_H8_NOP];
    uint32_t n_car_lo = 0u, n_car_hi = 0u;
    const int is_split = (dc->flt_route == FL_H8_FLT_SPLIT_OP_03_47);
    float amp_cur_b = dc->amp0;
    const float vfs_lfo = dc->vfs_scale * dc->lfo_amp_mul;
    uint32_t total_os = dc->n * dc->os_n;
    uint32_t k, blk_off;

    for (k = 0u; k < FL_H8_NOP; ++k) {
        if (!is_pre[k]) { continue; }
        if (flm_fabsf(dc->outg_l[k]) > 1e-7f || flm_fabsf(dc->outg_r[k]) > 1e-7f) {
            if (is_split && k >= 4u) { car_hi[n_car_hi++] = (uint8_t)k; }
            else { car_lo[n_car_lo++] = (uint8_t)k; }
        }
    }

    for (blk_off = 0u; blk_off < dc->n; blk_off += 64u) {
        uint32_t blk_n = dc->n - blk_off;
        uint32_t blk_os, os_off, t = 0u, j;
        FL_ALIGN16 float m_ll[128], m_lr[128], m_hl[128], m_hr[128];
        if (blk_n > 64u) { blk_n = 64u; }
        blk_os = blk_n * dc->os_n;
        os_off = blk_off * dc->os_n;

        for (; t + 4u <= blk_os; t += 4u) {
            fl_f32x4_t v_ll = fl_vsplat4(0.0f);
            fl_f32x4_t v_lr = fl_vsplat4(0.0f);
            uint32_t c;
            for (c = 0u; c < n_car_lo; ++c) {
                uint32_t ck = car_lo[c];
                fl_f32x4_t v_s = fl_vloadu4(&dc->op_pre_ws[(size_t)ck * (size_t)dc->op_pre_stride + os_off + t]);
                v_ll = fl_vfma4(v_s, fl_vsplat4(dc->outg_l[ck]), v_ll);
                if (dc->has_stereo) { v_lr = fl_vfma4(v_s, fl_vsplat4(dc->outg_r[ck]), v_lr); }
            }
            fl_vstore4(&m_ll[t], v_ll);
            if (dc->has_stereo) { fl_vstore4(&m_lr[t], v_lr); }
            if (is_split) {
                fl_f32x4_t v_hl = fl_vsplat4(0.0f);
                fl_f32x4_t v_hr = fl_vsplat4(0.0f);
                for (c = 0u; c < n_car_hi; ++c) {
                    uint32_t ck = car_hi[c];
                    fl_f32x4_t v_s = fl_vloadu4(&dc->op_pre_ws[(size_t)ck * (size_t)dc->op_pre_stride + os_off + t]);
                    v_hl = fl_vfma4(v_s, fl_vsplat4(dc->outg_l[ck]), v_hl);
                    if (dc->has_stereo) { v_hr = fl_vfma4(v_s, fl_vsplat4(dc->outg_r[ck]), v_hr); }
                }
                fl_vstore4(&m_hl[t], v_hl);
                if (dc->has_stereo) { fl_vstore4(&m_hr[t], v_hr); }
            }
        }
        for (; t < blk_os; ++t) {
            float sl = 0.0f, sr = 0.0f;
            uint32_t c;
            for (c = 0u; c < n_car_lo; ++c) {
                uint32_t ck = car_lo[c];
                float sv = dc->op_pre_ws[(size_t)ck * (size_t)dc->op_pre_stride + os_off + t];
                sl += sv * dc->outg_l[ck];
                if (dc->has_stereo) { sr += sv * dc->outg_r[ck]; }
            }
            m_ll[t] = sl;
            if (dc->has_stereo) { m_lr[t] = sr; }
            if (is_split) {
                float hl = 0.0f, hr = 0.0f;
                for (c = 0u; c < n_car_hi; ++c) {
                    uint32_t ck = car_hi[c];
                    float sv = dc->op_pre_ws[(size_t)ck * (size_t)dc->op_pre_stride + os_off + t];
                    hl += sv * dc->outg_l[ck];
                    if (dc->has_stereo) { hr += sv * dc->outg_r[ck]; }
                }
                m_hl[t] = hl;
                if (dc->has_stereo) { m_hr[t] = hr; }
            }
        }
        for (j = 0u; j < blk_n; ++j) {
            uint32_t oi = blk_off + j;
            uint32_t ti = j * dc->os_n;
            float amp_cur = amp_cur_b * vfs_lfo;
            amp_cur_b += dc->d_amp;
            fl_h8_finish_sample(dc->vio->vs, dc->flt1_c, dc->flt2_mode,
                                dc->f2_G, dc->f2_G2, dc->f2_G3, dc->f2_inv_den, dc->f2_k,
                                dc->f2_drv, dc->f2_comp, dc->flt_route, dc->cfg->flt_mix, dc->flt_mix01,
                                dc->os_n, dc->has_stereo, dc->gain_f, amp_cur, *dc->fade_f,
                                &m_ll[ti], dc->has_stereo ? &m_lr[ti] : &m_ll[ti],
                                &m_hl[ti], dc->has_stereo ? &m_hr[ti] : &m_hl[ti],
                                &out_l[oi], &out_r[oi]);
            if (*dc->fade_df > 0.0f) {
                *dc->fade_f += *dc->fade_df;
                if (*dc->fade_f >= 1.0f) { *dc->fade_f = 1.0f; *dc->fade_df = 0.0f; }
            }
        }
    }

    for (k = 0u; k < FL_H8_NOP; ++k) {
        if (is_pre[k]) {
            const float *pre_k = dc->op_pre_ws + (size_t)k * (size_t)dc->op_pre_stride;
            if (total_os >= 2u) {
                dc->vio->vs->y2_f[k] = flm_clampf(pre_k[total_os - 2u], -1.5f, 1.5f);
                dc->vio->vs->y1_f[k] = flm_clampf(pre_k[total_os - 1u], -1.5f, 1.5f);
            } else {
                dc->vio->vs->y2_f[k] = dc->vio->vs->y1_f[k];
                dc->vio->vs->y1_f[k] = flm_clampf(pre_k[0], -1.5f, 1.5f);
            }
        } else {
            dc->vio->vs->y2_f[k] = (total_os >= 2u) ? 0.0f : dc->vio->vs->y1_f[k];
            dc->vio->vs->y1_f[k] = 0.0f;
        }
    }
    if (dc->vio->vs->fade_pos < dc->vio->vs->fade_len) {
        uint32_t np_pos = (uint32_t)dc->vio->vs->fade_pos + dc->n;
        dc->vio->vs->fade_pos = (np_pos > dc->vio->vs->fade_len) ? dc->vio->vs->fade_len : (uint16_t)np_pos;
    }
}
