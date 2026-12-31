/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 plate_2d_kernel.h) */
/* #82 PLATE-2D: 20x20 Kirchhoff-Love biharmonic plate & circular drum FDTD mesh. */

#include "fl_plate2d_internal.h"

const float FL_P2D_MODE_RATIOS[FL_P2D_MAT_N][FL_P2D_MODES] = {
    /* STEEL    */ { 1.000f, 2.000f, 3.140f, 4.460f },
    /* BRONZE   */ { 1.000f, 1.500f, 2.400f, 3.160f },
    /* GLASS    */ { 1.000f, 2.756f, 4.180f, 5.930f },
    /* MYLAR    */ { 1.000f, 1.593f, 2.135f, 2.917f },
    /* CALFSKIN */ { 1.000f, 1.540f, 2.080f, 2.650f },
    /* GONG     */ { 1.000f, 1.414f, 2.135f, 3.290f },
    /* TAKO     */ { 1.000f, 1.480f, 1.980f, 2.520f },
    /* CYMBAL   */ { 1.000f, 2.310f, 3.740f, 5.180f },
    /* WOODBX   */ { 1.000f, 1.780f, 2.860f, 4.120f },
    /* RATTLE   */ { 1.000f, 2.140f, 3.520f, 5.260f }
};

const FL_ALIGN16 float FL_P2D_MASK[2][FL_P2D_NX][FL_P2D_NY] = {
    /* rectangular */ {
        { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 }
    },
    /* circular */ {
        { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
        { 0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,0,0,0,0,0 },
        { 0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0 },
        { 0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0 },
        { 0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0 },
        { 0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0 },
        { 0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0 },
        { 0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,0,0,0,0,0 },
        { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 }
    }
};

static int fl_p2d_node_active(uint32_t ix, uint32_t iy, int circular)
{
    if (ix == 0u || ix == FL_P2D_NX - 1u || iy == 0u || iy == FL_P2D_NY - 1u) {
        return 0;
    }
    if (!circular) {
        return 1;
    }
    {
        float dx = (float)ix - 9.5f;
        float dy = (float)iy - 9.5f;
        return (dx * dx + dy * dy) <= (8.75f * 8.75f);
    }
}

static float fl_p2d_sample_grid(const float u[FL_P2D_NX][FL_P2D_NY], float x, float y)
{
    float xc = flm_clampf(x, 1.0f, (float)(FL_P2D_NX - 2u) - 0.001f);
    float yc = flm_clampf(y, 1.0f, (float)(FL_P2D_NY - 2u) - 0.001f);
    uint32_t x0 = (uint32_t)xc;
    uint32_t y0 = (uint32_t)yc;
    float fx = xc - (float)x0;
    float fy = yc - (float)y0;
    float a = u[x0][y0]      + fx * (u[x0 + 1u][y0]      - u[x0][y0]);
    float b = u[x0][y0 + 1u] + fx * (u[x0 + 1u][y0 + 1u] - u[x0][y0 + 1u]);
    return a + fy * (b - a);
}

void fl_p2d_inject_strike(fl_plate2d_voice_t *v, uint32_t mat,
                          float px, float py, float hard01, float amp)
{
    int circular = fl_p2d_is_circular(mat);
    float sigma = 3.10f - 2.25f * hard01;
    float inv_2s2 = 1.0f / (2.0f * sigma * sigma);
    float w[FL_P2D_NX][FL_P2D_NY];
    float energy = 0.0f;
    float norm;
    uint32_t ix, iy;

    for (ix = 1u; ix < FL_P2D_NX - 1u; ++ix) {
        for (iy = 1u; iy < FL_P2D_NY - 1u; ++iy) {
            float dx, dy, g;
            if (!fl_p2d_node_active(ix, iy, circular)) {
                w[ix][iy] = 0.0f;
                continue;
            }
            dx = (float)ix - px;
            dy = (float)iy - py;
            g = flm_expf(-(dx * dx + dy * dy) * inv_2s2);
            w[ix][iy] = g;
            energy += g * g;
        }
    }
    norm = amp / flm_sqrtf(energy > 1e-4f ? energy : 1e-4f);
    for (ix = 1u; ix < FL_P2D_NX - 1u; ++ix) {
        for (iy = 1u; iy < FL_P2D_NY - 1u; ++iy) {
            if (w[ix][iy] > 0.0f) {
                float dv = w[ix][iy] * norm;
                v->u[ix][iy]  = flm_clampf(v->u[ix][iy]  + 0.35f * dv, -4.0f, 4.0f);
                v->u1[ix][iy] = flm_clampf(v->u1[ix][iy] - 0.65f * dv, -4.0f, 4.0f);
            }
        }
    }
}

void fl_p2d_step_mesh(fl_plate2d_voice_t *v, uint32_t mat, float lam2, float mu2,
                      float sig0, float sig1, float inharm01,
                      float lx, float ly, float rx, float ry,
                      float *out_l, float *out_r)
{
    float lap[FL_P2D_NX][FL_P2D_NY];
    int circular = fl_p2d_is_circular(mat);
    float edge_refl = fl_p2d_is_free_rim(mat) ? 0.42f : 0.0f;
    float tension_mod = 1.0f + inharm01 * 0.45f * flm_clampf(v->plate_energy, 0.0f, 1.5f);
    float lam2_e = lam2 * tension_mod;
    float mu2_e = mu2;
    float sig1_e = sig1;
    float stab = 2.0f * lam2_e + 16.0f * mu2_e + 8.0f * sig1_e;
    const float (*mask)[FL_P2D_NY] = FL_P2D_MASK[circular ? 1 : 0];
    float inv_1p_s0, one_m_s0, e_tail = 0.0f, e_sum;
    const fl_f32x4_t v_m4 = fl_vsplat4(-4.0f);
    const fl_f32x4_t v_two = fl_vsplat4(2.0f);
    const fl_f32x4_t v_lo5 = fl_vsplat4(-5.0f);
    const fl_f32x4_t v_hi5 = fl_vsplat4(5.0f);
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    fl_f32x4_t v_n_oms0, v_lam2_e, v_n_mu2_e, v_sig1_e, v_inv1ps0, ve_sum;
    uint32_t ix, iy;

    if (stab > 0.90f) {
        float sc = 0.90f / stab;
        lam2_e *= sc;
        mu2_e *= sc;
        sig1_e *= sc;
    }

    if (edge_refl > 0.0f) {
        if (circular) {
            const float (*cmask)[FL_P2D_NY] = FL_P2D_MASK[1];
            for (ix = 1u; ix < FL_P2D_NX - 1u; ++ix) {
                for (iy = 1u; iy < FL_P2D_NY - 1u; ++iy) {
                    if (cmask[ix][iy] == 0.0f) {
                        float acc = 0.0f;
                        int cnt = 0;
                        if (cmask[ix - 1u][iy] > 0.0f) { acc += v->u[ix - 1u][iy]; cnt++; }
                        if (cmask[ix + 1u][iy] > 0.0f) { acc += v->u[ix + 1u][iy]; cnt++; }
                        if (cmask[ix][iy - 1u] > 0.0f) { acc += v->u[ix][iy - 1u]; cnt++; }
                        if (cmask[ix][iy + 1u] > 0.0f) { acc += v->u[ix][iy + 1u]; cnt++; }
                        v->u[ix][iy] = (cnt > 0) ? (edge_refl * acc / (float)cnt) : 0.0f;
                    }
                }
            }
        } else {
            for (ix = 1u; ix < FL_P2D_NX - 1u; ++ix) {
                v->u[ix][0] = edge_refl * v->u[ix][1];
                v->u[ix][FL_P2D_NY - 1u] = edge_refl * v->u[ix][FL_P2D_NY - 2u];
            }
            for (iy = 1u; iy < FL_P2D_NY - 1u; ++iy) {
                v->u[0][iy] = edge_refl * v->u[1][iy];
                v->u[FL_P2D_NX - 1u][iy] = edge_refl * v->u[FL_P2D_NX - 2u][iy];
            }
        }
    }

    for (iy = 0u; iy < FL_P2D_NY; ++iy) {
        lap[0][iy] = 0.0f;
        lap[FL_P2D_NX - 1u][iy] = 0.0f;
    }
    for (ix = 1u; ix < FL_P2D_NX - 1u; ++ix) {
        lap[ix][0] = 0.0f;
        lap[ix][FL_P2D_NY - 1u] = 0.0f;
        for (iy = 1u; iy <= 13u; iy += 4u) {
            fl_f32x4_t vm = fl_vloadu4(&mask[ix][iy]);
            fl_f32x4_t u0 = fl_vloadu4(&v->u[ix][iy]);
            fl_f32x4_t s = fl_vadd4(
                fl_vadd4(fl_vloadu4(&v->u[ix + 1u][iy]), fl_vloadu4(&v->u[ix - 1u][iy])),
                fl_vadd4(fl_vloadu4(&v->u[ix][iy + 1u]), fl_vloadu4(&v->u[ix][iy - 1u])));
            fl_vstoreu4(&lap[ix][iy], fl_vmul4(fl_vfma4(v_m4, u0, s), vm));
        }
        for (iy = 17u; iy < FL_P2D_NY - 1u; ++iy) {
            float m_ij = mask[ix][iy];
            float l_ij = v->u[ix + 1u][iy] + v->u[ix - 1u][iy]
                       + v->u[ix][iy + 1u] + v->u[ix][iy - 1u]
                       - 4.0f * v->u[ix][iy];
            lap[ix][iy] = l_ij * m_ij;
        }
    }

    inv_1p_s0 = 1.0f / (1.0f + sig0);
    one_m_s0 = 1.0f - sig0;
    v_n_oms0 = fl_vsplat4(-one_m_s0);
    v_lam2_e = fl_vsplat4(lam2_e);
    v_n_mu2_e = fl_vsplat4(-mu2_e);
    v_sig1_e = fl_vsplat4(sig1_e);
    v_inv1ps0 = fl_vsplat4(inv_1p_s0);
    ve_sum = v_zero;

    for (ix = 1u; ix < FL_P2D_NX - 1u; ++ix) {
        for (iy = 1u; iy <= 13u; iy += 4u) {
            fl_f32x4_t vm = fl_vloadu4(&mask[ix][iy]);
            fl_f32x4_t l0 = fl_vloadu4(&lap[ix][iy]);
            fl_f32x4_t bih = fl_vfma4(v_m4, l0, fl_vadd4(
                fl_vadd4(fl_vloadu4(&lap[ix + 1u][iy]), fl_vloadu4(&lap[ix - 1u][iy])),
                fl_vadd4(fl_vloadu4(&lap[ix][iy + 1u]), fl_vloadu4(&lap[ix][iy - 1u]))));
            fl_f32x4_t ld = fl_vsub4(l0, fl_vloadu4(&v->lap1[ix][iy]));
            fl_f32x4_t u0 = fl_vloadu4(&v->u[ix][iy]);
            fl_f32x4_t u1 = fl_vloadu4(&v->u1[ix][iy]);
            fl_f32x4_t exc = fl_vloadu4(&v->exc_grid[ix][iy]);
            fl_f32x4_t num = fl_vfma4(v_two, u0,
                             fl_vfma4(v_n_oms0, u1,
                             fl_vfma4(v_lam2_e, l0,
                             fl_vfma4(v_n_mu2_e, bih,
                             fl_vfma4(v_sig1_e, ld, exc)))));
            fl_f32x4_t un = fl_vmul4(fl_vclamp4(fl_vmul4(num, v_inv1ps0), v_lo5, v_hi5), vm);
            fl_vstoreu4(&v->exc_grid[ix][iy], v_zero);
            fl_vstoreu4(&v->u1[ix][iy], fl_vmul4(u0, vm));
            fl_vstoreu4(&v->u[ix][iy], un);
            fl_vstoreu4(&v->lap1[ix][iy], fl_vmul4(l0, vm));
            ve_sum = fl_vfma4(un, un, ve_sum);
        }
        for (iy = 17u; iy < FL_P2D_NY - 1u; ++iy) {
            float m_ij = mask[ix][iy];
            float l0, bih, ld, u0, un;
            if (m_ij == 0.0f) {
                v->u[ix][iy] = 0.0f;
                v->u1[ix][iy] = 0.0f;
                v->lap1[ix][iy] = 0.0f;
                v->exc_grid[ix][iy] = 0.0f;
                continue;
            }
            l0 = lap[ix][iy];
            bih = lap[ix + 1u][iy] + lap[ix - 1u][iy]
                + lap[ix][iy + 1u] + lap[ix][iy - 1u]
                - 4.0f * l0;
            ld = l0 - v->lap1[ix][iy];
            u0 = v->u[ix][iy];
            un = (2.0f * u0 - one_m_s0 * v->u1[ix][iy]
                + lam2_e * l0 - mu2_e * bih + sig1_e * ld
                + v->exc_grid[ix][iy]) * inv_1p_s0;
            v->exc_grid[ix][iy] = 0.0f;
            un = flm_clampf(un, -5.0f, 5.0f);
            v->u1[ix][iy] = u0;
            v->u[ix][iy] = un;
            v->lap1[ix][iy] = l0;
            e_tail += un * un;
        }
    }
    e_sum = fl_vhsum4(ve_sum) + e_tail;
    v->plate_energy += 0.015f * (e_sum * (1.0f / 64.0f) - v->plate_energy);
    *out_l = fl_p2d_sample_grid(v->u, lx, ly);
    *out_r = fl_p2d_sample_grid(v->u, rx, ry);
}
