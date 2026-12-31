/* SPDX-License-Identifier: Apache-2.0 */
/* Safe finite-guarded host math imports ("env" module) for UserDspWasm. */

#include "fl_wasm_internal.h"
#include "fl_v2/fl_orig_math.h"

#include <math.h>
#include <string.h>

static float fl_wm_san(float x)
{
    return isfinite(x) ? x : 0.0f;
}

m3ApiRawFunction(fl_wm_sinf)
{
    m3ApiReturnType(float);
    m3ApiGetArg(float, x);
    (void)runtime; (void)_ctx; (void)_mem;
    m3ApiReturn(fl_wm_san(flm_sinf(fl_wm_san(x))));
}

m3ApiRawFunction(fl_wm_cosf)
{
    m3ApiReturnType(float);
    m3ApiGetArg(float, x);
    (void)runtime; (void)_ctx; (void)_mem;
    m3ApiReturn(fl_wm_san(flm_cosf(fl_wm_san(x))));
}

m3ApiRawFunction(fl_wm_tanhf)
{
    m3ApiReturnType(float);
    m3ApiGetArg(float, x);
    (void)runtime; (void)_ctx; (void)_mem;
    m3ApiReturn(fl_wm_san(flm_tanhf(fl_wm_san(x))));
}

m3ApiRawFunction(fl_wm_exp2f)
{
    m3ApiReturnType(float);
    m3ApiGetArg(float, x);
    float cx;
    (void)runtime; (void)_ctx; (void)_mem;
    cx = flm_clampf(fl_wm_san(x), -40.0f, 40.0f);
    m3ApiReturn(fl_wm_san(flm_exp2f(cx)));
}

m3ApiRawFunction(fl_wm_log2f)
{
    m3ApiReturnType(float);
    m3ApiGetArg(float, x);
    float cx;
    (void)runtime; (void)_ctx; (void)_mem;
    cx = fl_wm_san(x);
    if (cx < 1e-12f) { cx = 1e-12f; }
    m3ApiReturn(fl_wm_san(flm_log2f(cx)));
}

m3ApiRawFunction(fl_wm_powf)
{
    m3ApiReturnType(float);
    m3ApiGetArg(float, b);
    m3ApiGetArg(float, e);
    float cb, ce;
    (void)runtime; (void)_ctx; (void)_mem;
    cb = fl_wm_san(b);
    ce = flm_clampf(fl_wm_san(e), -32.0f, 32.0f);
    if (cb < 0.0f) { cb = 0.0f; }
    m3ApiReturn(fl_wm_san(flm_powf(cb, ce)));
}

m3ApiRawFunction(fl_wm_sqrtf)
{
    m3ApiReturnType(float);
    m3ApiGetArg(float, x);
    float cx;
    (void)runtime; (void)_ctx; (void)_mem;
    cx = fl_wm_san(x);
    m3ApiReturn(cx > 0.0f ? fl_wm_san(flm_sqrtf(cx)) : 0.0f);
}

static M3Result link_optional(IM3Module mod, const char *name, const char *sig, M3RawCall fn)
{
    M3Result r = m3_LinkRawFunction(mod, "env", name, sig, fn);
    if (r == m3Err_functionLookupFailed) {
        return m3Err_none;
    }
    return r;
}

M3Result fl_wasm_link_host_math(IM3Module mod)
{
    M3Result r;
    if (mod == NULL) {
        return m3Err_none;
    }
    r = link_optional(mod, "fl_sinf",  "f(f)",  fl_wm_sinf);  if (r) { return r; }
    r = link_optional(mod, "fl_cosf",  "f(f)",  fl_wm_cosf);  if (r) { return r; }
    r = link_optional(mod, "fl_tanhf", "f(f)",  fl_wm_tanhf); if (r) { return r; }
    r = link_optional(mod, "fl_exp2f", "f(f)",  fl_wm_exp2f); if (r) { return r; }
    r = link_optional(mod, "fl_log2f", "f(f)",  fl_wm_log2f); if (r) { return r; }
    r = link_optional(mod, "fl_powf",  "f(ff)", fl_wm_powf);  if (r) { return r; }
    r = link_optional(mod, "fl_sqrtf", "f(f)",  fl_wm_sqrtf); if (r) { return r; }
    return m3Err_none;
}
