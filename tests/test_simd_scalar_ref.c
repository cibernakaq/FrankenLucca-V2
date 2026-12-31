/* SPDX-License-Identifier: Apache-2.0 */
#ifndef FL_SIMD_FORCE_SCALAR
#  define FL_SIMD_FORCE_SCALAR 1
#endif

#include "fl_v2/fl_simd.h"
#include "test_simd_scalar_ref.h"

const char *fl_ref_backend_name(void)
{
    return fl_simd_backend_name();
}

void fl_ref_vadd4(const float *a, const float *b, float *out)
{
    fl_vstoreu4(out, fl_vadd4(fl_vloadu4(a), fl_vloadu4(b)));
}

void fl_ref_vsub4(const float *a, const float *b, float *out)
{
    fl_vstoreu4(out, fl_vsub4(fl_vloadu4(a), fl_vloadu4(b)));
}

void fl_ref_vmul4(const float *a, const float *b, float *out)
{
    fl_vstoreu4(out, fl_vmul4(fl_vloadu4(a), fl_vloadu4(b)));
}

void fl_ref_vdiv4(const float *a, const float *b, float *out)
{
    fl_vstoreu4(out, fl_vdiv4(fl_vloadu4(a), fl_vloadu4(b)));
}

void fl_ref_vfma4(const float *a, const float *b, const float *c, float *out)
{
    fl_vstoreu4(out, fl_vfma4(fl_vloadu4(a), fl_vloadu4(b), fl_vloadu4(c)));
}

void fl_ref_vmin4(const float *a, const float *b, float *out)
{
    fl_vstoreu4(out, fl_vmin4(fl_vloadu4(a), fl_vloadu4(b)));
}

void fl_ref_vmax4(const float *a, const float *b, float *out)
{
    fl_vstoreu4(out, fl_vmax4(fl_vloadu4(a), fl_vloadu4(b)));
}

void fl_ref_vclamp4(const float *x, const float *lo, const float *hi, float *out)
{
    fl_vstoreu4(out, fl_vclamp4(fl_vloadu4(x), fl_vloadu4(lo), fl_vloadu4(hi)));
}

void fl_ref_vabs4(const float *a, float *out)
{
    fl_vstoreu4(out, fl_vabs4(fl_vloadu4(a)));
}

float fl_ref_vhsum4(const float *a)
{
    return fl_vhsum4(fl_vloadu4(a));
}

void fl_ref_vfloor4(const float *x, float *out)
{
    fl_vstoreu4(out, fl_vfloor4(fl_vloadu4(x)));
}

void fl_ref_vselect_gt4(const float *a, const float *b, const float *t_val, const float *f_val, float *out)
{
    fl_vstoreu4(out, fl_vselect_gt4(fl_vloadu4(a), fl_vloadu4(b), fl_vloadu4(t_val), fl_vloadu4(f_val)));
}

void fl_ref_vwrap01_4(const float *x, float *out)
{
    fl_vstoreu4(out, fl_vwrap01_4(fl_vloadu4(x)));
}

void fl_ref_vsin_turns4(const float *ph, float *out)
{
    fl_vstoreu4(out, fl_vsin_turns4(fl_vloadu4(ph)));
}

void fl_ref_vexp2_4(const float *x, float *out)
{
    fl_vstoreu4(out, fl_vexp2_4(fl_vloadu4(x)));
}

void fl_ref_vexp_4(const float *x, float *out)
{
    fl_vstoreu4(out, fl_vexp_4(fl_vloadu4(x)));
}

void fl_ref_vrsqrt4(const float *x, float *out)
{
    fl_vstoreu4(out, fl_vrsqrt4(fl_vloadu4(x)));
}

void fl_ref_vfast_tanh4(const float *x, float *out)
{
    fl_vstoreu4(out, fl_vfast_tanh4(fl_vloadu4(x)));
}
