/* SPDX-License-Identifier: Apache-2.0 */
#ifndef FL_TEST_SIMD_SCALAR_REF_H
#define FL_TEST_SIMD_SCALAR_REF_H

const char *fl_ref_backend_name(void);
void fl_ref_vadd4(const float *a, const float *b, float *out);
void fl_ref_vsub4(const float *a, const float *b, float *out);
void fl_ref_vmul4(const float *a, const float *b, float *out);
void fl_ref_vdiv4(const float *a, const float *b, float *out);
void fl_ref_vfma4(const float *a, const float *b, const float *c, float *out);
void fl_ref_vmin4(const float *a, const float *b, float *out);
void fl_ref_vmax4(const float *a, const float *b, float *out);
void fl_ref_vclamp4(const float *x, const float *lo, const float *hi, float *out);
void fl_ref_vabs4(const float *a, float *out);
float fl_ref_vhsum4(const float *a);
void fl_ref_vfloor4(const float *x, float *out);
void fl_ref_vselect_gt4(const float *a, const float *b, const float *t_val, const float *f_val, float *out);
void fl_ref_vwrap01_4(const float *x, float *out);
void fl_ref_vsin_turns4(const float *ph, float *out);
void fl_ref_vexp2_4(const float *x, float *out);
void fl_ref_vexp_4(const float *x, float *out);
void fl_ref_vrsqrt4(const float *x, float *out);
void fl_ref_vfast_tanh4(const float *x, float *out);

#endif /* FL_TEST_SIMD_SCALAR_REF_H */
