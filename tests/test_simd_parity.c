/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_simd.h"
#include "test_simd_scalar_ref.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define FL_TEST_TAU 6.28318530717958647692

static int check_vec4_abs(const char *name, const float *got, const float *exp, float tol)
{
    int i;
    for (i = 0; i < 4; ++i) {
        float diff = fabsf(got[i] - exp[i]);
        if (!isfinite(got[i]) || !isfinite(exp[i]) || diff > tol) {
            fprintf(stderr, "FAIL: %s lane %d got=%.9g exp=%.9g diff=%.9g tol=%.9g\n",
                    name, i, (double)got[i], (double)exp[i], (double)diff, (double)tol);
            return 0;
        }
    }
    return 1;
}

static int check_vec4_rel(const char *name, const float *got, const float *exp, float rel_tol, float abs_tol)
{
    int i;
    for (i = 0; i < 4; ++i) {
        float diff = fabsf(got[i] - exp[i]);
        float limit = abs_tol + rel_tol * fabsf(exp[i]);
        if (!isfinite(got[i]) || !isfinite(exp[i]) || diff > limit) {
            fprintf(stderr, "FAIL: %s lane %d got=%.9g exp=%.9g diff=%.9g limit=%.9g\n",
                    name, i, (double)got[i], (double)exp[i], (double)diff, (double)limit);
            return 0;
        }
    }
    return 1;
}

static int test_basic_ops(void)
{
    const FL_ALIGN16 float a[4] = {-3.5f, -0.25f, 1.75f, 4.125f};
    const FL_ALIGN16 float b[4] = {1.25f, -2.5f, 0.5f, -1.0f};
    const FL_ALIGN16 float c[4] = {0.1f, -0.2f, 0.3f, -0.4f};
    const FL_ALIGN16 float lo[4] = {-1.0f, -1.0f, -1.0f, -1.0f};
    const FL_ALIGN16 float hi[4] = {2.0f, 2.0f, 2.0f, 2.0f};
    FL_ALIGN16 float got[4];
    FL_ALIGN16 float ref[4];
    float hsum_got;
    float hsum_ref;

    fl_vstore4(got, fl_vadd4(fl_vload4(a), fl_vload4(b)));
    fl_ref_vadd4(a, b, ref);
    if (!check_vec4_abs("vadd4", got, ref, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vsub4(fl_vload4(a), fl_vload4(b)));
    fl_ref_vsub4(a, b, ref);
    if (!check_vec4_abs("vsub4", got, ref, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vmul4(fl_vload4(a), fl_vload4(b)));
    fl_ref_vmul4(a, b, ref);
    if (!check_vec4_abs("vmul4", got, ref, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vdiv4(fl_vload4(a), fl_vload4(b)));
    fl_ref_vdiv4(a, b, ref);
    if (!check_vec4_rel("vdiv4", got, ref, 1.0e-6f, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vfma4(fl_vload4(a), fl_vload4(b), fl_vload4(c)));
    fl_ref_vfma4(a, b, c, ref);
    if (!check_vec4_rel("vfma4", got, ref, 1.0e-6f, 1.0e-7f)) { return 0; }

    fl_vstore4(got, fl_vmin4(fl_vload4(a), fl_vload4(b)));
    fl_ref_vmin4(a, b, ref);
    if (!check_vec4_abs("vmin4", got, ref, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vmax4(fl_vload4(a), fl_vload4(b)));
    fl_ref_vmax4(a, b, ref);
    if (!check_vec4_abs("vmax4", got, ref, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vclamp4(fl_vload4(a), fl_vload4(lo), fl_vload4(hi)));
    fl_ref_vclamp4(a, lo, hi, ref);
    if (!check_vec4_abs("vclamp4", got, ref, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vabs4(fl_vload4(a)));
    fl_ref_vabs4(a, ref);
    if (!check_vec4_abs("vabs4", got, ref, 0.0f)) { return 0; }

    hsum_got = fl_vhsum4(fl_vload4(a));
    hsum_ref = fl_ref_vhsum4(a);
    if (fabsf(hsum_got - hsum_ref) > 1.0e-6f) {
        fprintf(stderr, "FAIL: vhsum4 got=%f ref=%f\n", (double)hsum_got, (double)hsum_ref);
        return 0;
    }

    fl_vstore4(got, fl_vfloor4(fl_vload4(a)));
    fl_ref_vfloor4(a, ref);
    if (!check_vec4_abs("vfloor4", got, ref, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vselect_gt4(fl_vload4(a), fl_vload4(b), fl_vload4(lo), fl_vload4(hi)));
    fl_ref_vselect_gt4(a, b, lo, hi, ref);
    if (!check_vec4_abs("vselect_gt4", got, ref, 0.0f)) { return 0; }

    fl_vstore4(got, fl_vwrap01_4(fl_vload4(a)));
    fl_ref_vwrap01_4(a, ref);
    if (!check_vec4_abs("vwrap01_4", got, ref, 1.0e-6f)) { return 0; }

    return 1;
}

static int test_transcendental_parity(void)
{
    static const float phases[8] = {-1.75f, -0.5f, -0.125f, 0.0f, 0.125f, 0.25f, 0.5f, 3.333f};
    static const float exp2_in[8] = {-130.0f, -12.5f, -1.0f, 0.0f, 0.5f, 3.25f, 10.0f, 20.5f};
    static const float exp_in[8] = {-95.0f, -20.0f, -1.5f, 0.0f, 0.5f, 2.0f, 8.0f, 15.0f};
    static const float rsqrt_in[8] = {0.01f, 0.25f, 0.5f, 1.0f, 2.0f, 9.0f, 64.0f, 1000.0f};
    static const float tanh_in[8] = {-10.0f, -4.5f, -2.0f, -0.5f, 0.0f, 0.5f, 2.0f, 10.0f};
    int k;
    int i;

    for (k = 0; k < 8; k += 4) {
        float got[4], ref[4], mref[4];

        /* sin_turns4 */
        fl_vstoreu4(got, fl_vsin_turns4(fl_vloadu4(&phases[k])));
        fl_ref_vsin_turns4(&phases[k], ref);
        for (i = 0; i < 4; ++i) { mref[i] = (float)sin((double)phases[k + i] * FL_TEST_TAU); }
        if (!check_vec4_abs("vsin_turns4(simd-vs-scalar)", got, ref, 1.0e-5f)) { return 0; }
        if (!check_vec4_abs("vsin_turns4(simd-vs-math)", got, mref, 1.0e-5f)) { return 0; }

        /* exp2_4 */
        fl_vstoreu4(got, fl_vexp2_4(fl_vloadu4(&exp2_in[k])));
        fl_ref_vexp2_4(&exp2_in[k], ref);
        for (i = 0; i < 4; ++i) {
            mref[i] = (exp2_in[k + i] < -126.0f) ? 0.0f : exp2f(exp2_in[k + i]);
        }
        if (!check_vec4_rel("vexp2_4(simd-vs-scalar)", got, ref, 1.0e-5f, 1.0e-12f)) { return 0; }
        if (!check_vec4_rel("vexp2_4(simd-vs-math)", got, mref, 1.0e-5f, 1.0e-12f)) { return 0; }

        /* exp_4 */
        fl_vstoreu4(got, fl_vexp_4(fl_vloadu4(&exp_in[k])));
        fl_ref_vexp_4(&exp_in[k], ref);
        for (i = 0; i < 4; ++i) {
            mref[i] = (exp_in[k + i] < -87.3f) ? 0.0f : expf(exp_in[k + i]);
        }
        if (!check_vec4_rel("vexp_4(simd-vs-scalar)", got, ref, 1.0e-5f, 1.0e-12f)) { return 0; }
        if (!check_vec4_rel("vexp_4(simd-vs-math)", got, mref, 1.0e-5f, 1.0e-12f)) { return 0; }

        /* rsqrt4 */
        fl_vstoreu4(got, fl_vrsqrt4(fl_vloadu4(&rsqrt_in[k])));
        fl_ref_vrsqrt4(&rsqrt_in[k], ref);
        for (i = 0; i < 4; ++i) { mref[i] = 1.0f / sqrtf(rsqrt_in[k + i]); }
        if (!check_vec4_rel("vrsqrt4(simd-vs-scalar)", got, ref, 1.0e-5f, 0.0f)) { return 0; }
        if (!check_vec4_rel("vrsqrt4(simd-vs-math)", got, mref, 1.0e-5f, 0.0f)) { return 0; }

        /* fast_tanh4 */
        fl_vstoreu4(got, fl_vfast_tanh4(fl_vloadu4(&tanh_in[k])));
        fl_ref_vfast_tanh4(&tanh_in[k], ref);
        for (i = 0; i < 4; ++i) { mref[i] = tanhf(tanh_in[k + i]); }
        if (!check_vec4_abs("vfast_tanh4(simd-vs-scalar)", got, ref, 1.0e-5f)) { return 0; }
        if (!check_vec4_abs("vfast_tanh4(simd-vs-math)", got, mref, 2.0e-3f)) { return 0; }
    }

    return 1;
}

static int test_ftz_guard(void)
{
    fl_audio_ftz_state_t st = fl_audio_ftz_enter();
    volatile float sub = 1.0e-40f;
    volatile float half = 0.5f;
    volatile float flushed = sub * half;
#if FL_SIMD_BACKEND_SSE2 || FL_SIMD_BACKEND_NEON
    if (flushed != 0.0f) {
        fprintf(stderr, "FAIL: FTZ/DAZ did not flush subnormal (%g)\n", (double)flushed);
        fl_audio_ftz_leave(st);
        return 0;
    }
#else
    (void)flushed;
#endif
    fl_audio_ftz_leave(st);

#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    {
        uint64_t fpcr_after = 0u;
        __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr_after));
        if (fpcr_after != st.saved) {
            fprintf(stderr, "FAIL: FPCR not restored by fl_audio_ftz_leave\n");
            return 0;
        }
    }
#elif FL_SIMD_BACKEND_SSE2
    if ((uint64_t)_mm_getcsr() != st.saved) {
        fprintf(stderr, "FAIL: MXCSR not restored by fl_audio_ftz_leave\n");
        return 0;
    }
#endif

    return 1;
}

int main(void)
{
    if (strcmp(fl_ref_backend_name(), "scalar") != 0) {
        fprintf(stderr, "FAIL: reference TU was not compiled as scalar (%s)\n", fl_ref_backend_name());
        return 1;
    }
    if (!test_basic_ops()) {
        return 1;
    }
    if (!test_transcendental_parity()) {
        return 1;
    }
    if (!test_ftz_guard()) {
        return 1;
    }

    printf("PASS: test_simd_parity (active=%s vs ref=%s)\n",
           fl_simd_backend_name(), fl_ref_backend_name());
    return 0;
}
