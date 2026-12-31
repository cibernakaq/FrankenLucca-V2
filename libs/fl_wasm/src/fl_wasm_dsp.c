/* SPDX-License-Identifier: Apache-2.0 */
/* Multi-instance fuel-metered UserDspWasm sandbox runtime (zero globals). */

#include "fl_v2/fl_wasm.h"
#include "fl_wasm_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FL_WASM_DEFAULT_IO_OFFSET 4096u
#define FL_WASM_MIN_PAGES         1u
#define FL_WASM_MAX_PAGES_HARD    64u
#define FL_WASM_MIN_STACK         4096u
#define FL_WASM_MAX_STACK         262144u
#define FL_WASM_ERR_CAP           160u

struct fl_wasm_dsp {
    fl_wasm_config_t cfg;
    IM3Environment   env;
    IM3Runtime       rt;
    uint8_t         *owned_bytes;
    size_t           owned_len;
    IM3Function      fn_init;
    IM3Function      fn_note_on;
    IM3Function      fn_set_param;
    IM3Function      fn_process;
    IM3Function      fn_get_io;
    uint32_t         io_offset_l;
    uint32_t         io_offset_r;
    uint32_t         memory_bytes;
    uint64_t         last_block_fuel_used;
    uint64_t         total_traps;
    fl_wasm_status_t last_status;
    int              loaded;
    char             last_error[FL_WASM_ERR_CAP];
};

static void set_err(fl_wasm_dsp_t *dsp, fl_wasm_status_t st, const char *msg)
{
    dsp->last_status = st;
    if (msg != NULL) {
        (void)snprintf(dsp->last_error, sizeof(dsp->last_error), "%s", msg);
    } else {
        dsp->last_error[0] = '\0';
    }
}

static fl_wasm_status_t map_trap(fl_wasm_dsp_t *dsp, M3Result r, const char *ctx)
{
    dsp->total_traps++;
    if (r == m3Err_trapOutOfFuel) {
        set_err(dsp, FL_WASM_ERR_OUT_OF_FUEL, "out of fuel");
        return FL_WASM_ERR_OUT_OF_FUEL;
    }
    if (r == m3Err_wasmMemoryOverflow) {
        set_err(dsp, FL_WASM_ERR_MEMORY_LIMIT, "memory limit exceeded");
        return FL_WASM_ERR_MEMORY_LIMIT;
    }
    set_err(dsp, FL_WASM_ERR_TRAP, r != NULL ? r : ctx);
    return FL_WASM_ERR_TRAP;
}

static int validate_io_bounds(uint32_t mem_bytes, uint32_t off_l, uint32_t frames, uint32_t *out_off_r)
{
    uint64_t ch_bytes = (uint64_t)frames * (uint64_t)sizeof(float);
    uint64_t end_l = (uint64_t)off_l + ch_bytes;
    uint64_t end_r = end_l + ch_bytes;
    if ((off_l & 3u) != 0u || end_r > (uint64_t)mem_bytes) {
        return 0;
    }
    if (out_off_r != NULL) {
        *out_off_r = (uint32_t)end_l;
    }
    return 1;
}

fl_wasm_config_t fl_wasm_default_config(double sample_rate, uint32_t max_block_frames)
{
    fl_wasm_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0) ? sample_rate : 48000.0;
    cfg.max_block_frames = (max_block_frames > 0u) ? max_block_frames : 512u;
    cfg.stack_bytes = 16384u;
    cfg.max_memory_pages = 16u; /* 1 MiB */
    cfg.fuel_per_block = 250000u;
    cfg.fuel_per_control = 50000u;
    return cfg;
}

fl_wasm_dsp_t *fl_wasm_create(const fl_wasm_config_t *cfg)
{
    fl_wasm_dsp_t *dsp = (fl_wasm_dsp_t *)calloc(1u, sizeof(*dsp));
    if (dsp == NULL) {
        return NULL;
    }
    dsp->cfg = (cfg != NULL) ? *cfg : fl_wasm_default_config(48000.0, 512u);
    if (!isfinite(dsp->cfg.sample_rate) || dsp->cfg.sample_rate < 8000.0) {
        dsp->cfg.sample_rate = 48000.0;
    }
    if (dsp->cfg.max_block_frames == 0u || dsp->cfg.max_block_frames > 4096u) {
        dsp->cfg.max_block_frames = 512u;
    }
    if (dsp->cfg.stack_bytes < FL_WASM_MIN_STACK) {
        dsp->cfg.stack_bytes = FL_WASM_MIN_STACK;
    } else if (dsp->cfg.stack_bytes > FL_WASM_MAX_STACK) {
        dsp->cfg.stack_bytes = FL_WASM_MAX_STACK;
    }
    if (dsp->cfg.max_memory_pages < FL_WASM_MIN_PAGES) {
        dsp->cfg.max_memory_pages = FL_WASM_MIN_PAGES;
    } else if (dsp->cfg.max_memory_pages > FL_WASM_MAX_PAGES_HARD) {
        dsp->cfg.max_memory_pages = FL_WASM_MAX_PAGES_HARD;
    }
    if (dsp->cfg.fuel_per_block == 0u) {
        dsp->cfg.fuel_per_block = 250000u;
    }
    if (dsp->cfg.fuel_per_control == 0u) {
        dsp->cfg.fuel_per_control = 50000u;
    }

    dsp->env = m3_NewEnvironment();
    if (dsp->env == NULL) {
        free(dsp);
        return NULL;
    }
    set_err(dsp, FL_WASM_OK, "");
    return dsp;
}

void fl_wasm_unload(fl_wasm_dsp_t *dsp)
{
    if (dsp == NULL) {
        return;
    }
    if (dsp->rt != NULL) {
        m3_FreeRuntime(dsp->rt);
        dsp->rt = NULL;
    }
    free(dsp->owned_bytes);
    dsp->owned_bytes = NULL;
    dsp->owned_len = 0u;
    dsp->fn_init = NULL;
    dsp->fn_note_on = NULL;
    dsp->fn_set_param = NULL;
    dsp->fn_process = NULL;
    dsp->fn_get_io = NULL;
    dsp->io_offset_l = 0u;
    dsp->io_offset_r = 0u;
    dsp->memory_bytes = 0u;
    dsp->loaded = 0;
}

void fl_wasm_destroy(fl_wasm_dsp_t *dsp)
{
    if (dsp == NULL) {
        return;
    }
    fl_wasm_unload(dsp);
    if (dsp->env != NULL) {
        m3_FreeEnvironment(dsp->env);
        dsp->env = NULL;
    }
    free(dsp);
}

int fl_wasm_is_loaded(const fl_wasm_dsp_t *dsp)
{
    return (dsp != NULL && dsp->loaded) ? 1 : 0;
}

fl_wasm_status_t fl_wasm_load(fl_wasm_dsp_t *dsp, const uint8_t *wasm_bytes, size_t wasm_len)
{
    IM3Runtime rt = NULL;
    IM3Module mod = NULL;
    uint8_t *copy = NULL;
    M3Result r;
    uint32_t mem_bytes = 0u;
    uint32_t io_off = FL_WASM_DEFAULT_IO_OFFSET;
    uint32_t io_off_r = 0u;
    IM3Function fn_proc = NULL;
    IM3Function fn_init = NULL;
    IM3Function fn_note = NULL;
    IM3Function fn_param = NULL;
    IM3Function fn_io = NULL;

    if (dsp == NULL || wasm_bytes == NULL || wasm_len < 8u || wasm_len > (size_t)UINT32_MAX) {
        if (dsp != NULL) { set_err(dsp, FL_WASM_ERR_NULL, "invalid wasm buffer"); }
        return FL_WASM_ERR_NULL;
    }

    fl_wasm_unload(dsp);

    copy = (uint8_t *)malloc(wasm_len);
    if (copy == NULL) {
        set_err(dsp, FL_WASM_ERR_LOAD, "out of host memory");
        return FL_WASM_ERR_LOAD;
    }
    memcpy(copy, wasm_bytes, wasm_len);

    rt = m3_NewRuntime(dsp->env, dsp->cfg.stack_bytes, dsp);
    if (rt == NULL) {
        free(copy);
        set_err(dsp, FL_WASM_ERR_LOAD, "m3_NewRuntime failed");
        return FL_WASM_ERR_LOAD;
    }
    m3_SetMaxMemoryPages(rt, dsp->cfg.max_memory_pages);
    m3_SetFuel(rt, dsp->cfg.fuel_per_control);

    r = m3_ParseModule(dsp->env, &mod, copy, (uint32_t)wasm_len);
    if (r != m3Err_none) {
        m3_FreeRuntime(rt);
        free(copy);
        set_err(dsp, FL_WASM_ERR_PARSE, r);
        return FL_WASM_ERR_PARSE;
    }

    r = m3_LoadModule(rt, mod);
    if (r != m3Err_none) {
        fl_wasm_status_t st = (r == m3Err_wasmMemoryOverflow) ? FL_WASM_ERR_MEMORY_LIMIT : FL_WASM_ERR_LOAD;
        m3_FreeModule(mod);
        m3_FreeRuntime(rt);
        free(copy);
        set_err(dsp, st, r);
        return st;
    }
    /* Runtime now owns `mod`. */

    r = fl_wasm_link_host_math(mod);
    if (r != m3Err_none) {
        m3_FreeRuntime(rt);
        free(copy);
        set_err(dsp, FL_WASM_ERR_LINK, r);
        return FL_WASM_ERR_LINK;
    }

    (void)m3_GetMemory(rt, &mem_bytes, 0u);
    if (mem_bytes == 0u) {
        m3_FreeRuntime(rt);
        free(copy);
        set_err(dsp, FL_WASM_ERR_MISSING_EXPORT, "module has no linear memory");
        return FL_WASM_ERR_MISSING_EXPORT;
    }

    r = m3_FindFunction(&fn_proc, rt, "fl_process");
    if (r != m3Err_none || fn_proc == NULL ||
        m3_GetArgCount(fn_proc) != 3u || m3_GetRetCount(fn_proc) != 0u ||
        m3_GetArgType(fn_proc, 0u) != c_m3Type_i32 ||
        m3_GetArgType(fn_proc, 1u) != c_m3Type_i32 ||
        m3_GetArgType(fn_proc, 2u) != c_m3Type_i32) {
        m3_FreeRuntime(rt);
        free(copy);
        set_err(dsp, FL_WASM_ERR_MISSING_EXPORT, "missing or invalid fl_process(i32,i32,i32)");
        return FL_WASM_ERR_MISSING_EXPORT;
    }

    (void)m3_FindFunction(&fn_init, rt, "fl_init");
    if (fn_init != NULL && (m3_GetArgCount(fn_init) != 1u || m3_GetRetCount(fn_init) != 0u ||
                            m3_GetArgType(fn_init, 0u) != c_m3Type_f32)) {
        fn_init = NULL;
    }
    (void)m3_FindFunction(&fn_note, rt, "fl_note_on");
    if (fn_note != NULL && (m3_GetArgCount(fn_note) != 2u || m3_GetRetCount(fn_note) != 0u ||
                            m3_GetArgType(fn_note, 0u) != c_m3Type_i32 ||
                            m3_GetArgType(fn_note, 1u) != c_m3Type_f32)) {
        fn_note = NULL;
    }
    (void)m3_FindFunction(&fn_param, rt, "fl_set_param");
    if (fn_param != NULL && (m3_GetArgCount(fn_param) != 2u || m3_GetRetCount(fn_param) != 0u ||
                             m3_GetArgType(fn_param, 0u) != c_m3Type_i32 ||
                             m3_GetArgType(fn_param, 1u) != c_m3Type_f32)) {
        fn_param = NULL;
    }
    (void)m3_FindFunction(&fn_io, rt, "fl_get_io_offset");
    if (fn_io != NULL && (m3_GetArgCount(fn_io) != 0u || m3_GetRetCount(fn_io) != 1u ||
                          m3_GetRetType(fn_io, 0u) != c_m3Type_i32)) {
        fn_io = NULL;
    }

    if (fn_io != NULL) {
        int32_t ret = 0;
        const void *retp[1];
        retp[0] = &ret;
        m3_SetFuel(rt, dsp->cfg.fuel_per_control);
        r = m3_Call(fn_io, 0u, NULL);
        if (r == m3Err_none) {
            r = m3_GetResults(fn_io, 1u, retp);
        }
        if (r != m3Err_none || ret < 0) {
            m3_FreeRuntime(rt);
            free(copy);
            set_err(dsp, FL_WASM_ERR_BOUNDS, "invalid fl_get_io_offset result");
            return FL_WASM_ERR_BOUNDS;
        }
        io_off = (uint32_t)ret;
    }

    if (!validate_io_bounds(mem_bytes, io_off, dsp->cfg.max_block_frames, &io_off_r)) {
        m3_FreeRuntime(rt);
        free(copy);
        set_err(dsp, FL_WASM_ERR_BOUNDS, "audio IO region exceeds linear memory");
        return FL_WASM_ERR_BOUNDS;
    }

    if (fn_init != NULL) {
        float sr_f = (float)dsp->cfg.sample_rate;
        const void *args[1];
        args[0] = &sr_f;
        m3_SetFuel(rt, dsp->cfg.fuel_per_control);
        r = m3_Call(fn_init, 1u, args);
        if (r != m3Err_none) {
            fl_wasm_status_t st = (r == m3Err_trapOutOfFuel) ? FL_WASM_ERR_OUT_OF_FUEL : FL_WASM_ERR_TRAP;
            m3_FreeRuntime(rt);
            free(copy);
            set_err(dsp, st, r);
            return st;
        }
    }

    dsp->rt = rt;
    dsp->owned_bytes = copy;
    dsp->owned_len = wasm_len;
    dsp->fn_init = fn_init;
    dsp->fn_note_on = fn_note;
    dsp->fn_set_param = fn_param;
    dsp->fn_process = fn_proc;
    dsp->fn_get_io = fn_io;
    dsp->io_offset_l = io_off;
    dsp->io_offset_r = io_off_r;
    dsp->memory_bytes = mem_bytes;
    dsp->loaded = 1;
    set_err(dsp, FL_WASM_OK, "");
    return FL_WASM_OK;
}

fl_wasm_status_t fl_wasm_note_on(fl_wasm_dsp_t *dsp, uint8_t note, float velocity_01)
{
    int32_t n_i32 = (int32_t)note;
    float vel = isfinite(velocity_01) ? velocity_01 : 0.0f;
    const void *args[2];
    M3Result r;

    if (dsp == NULL || !dsp->loaded) {
        return FL_WASM_ERR_NULL;
    }
    if (dsp->fn_note_on == NULL) {
        return FL_WASM_OK;
    }
    if (vel < 0.0f) { vel = 0.0f; }
    if (vel > 1.0f) { vel = 1.0f; }
    args[0] = &n_i32;
    args[1] = &vel;
    m3_SetFuel(dsp->rt, dsp->cfg.fuel_per_control);
    r = m3_Call(dsp->fn_note_on, 2u, args);
    if (r != m3Err_none) {
        return map_trap(dsp, r, "fl_note_on trap");
    }
    set_err(dsp, FL_WASM_OK, "");
    return FL_WASM_OK;
}

fl_wasm_status_t fl_wasm_set_param(fl_wasm_dsp_t *dsp, uint32_t index, float value)
{
    int32_t idx = (int32_t)index;
    float val = isfinite(value) ? value : 0.0f;
    const void *args[2];
    M3Result r;

    if (dsp == NULL || !dsp->loaded) {
        return FL_WASM_ERR_NULL;
    }
    if (dsp->fn_set_param == NULL) {
        return FL_WASM_OK;
    }
    args[0] = &idx;
    args[1] = &val;
    m3_SetFuel(dsp->rt, dsp->cfg.fuel_per_control);
    r = m3_Call(dsp->fn_set_param, 2u, args);
    if (r != m3Err_none) {
        return map_trap(dsp, r, "fl_set_param trap");
    }
    set_err(dsp, FL_WASM_OK, "");
    return FL_WASM_OK;
}

fl_wasm_status_t fl_wasm_process(fl_wasm_dsp_t *dsp, float *out_l, float *out_r, uint32_t frames)
{
    uint32_t done = 0u;
    uint64_t fuel_used_total = 0u;

    if (out_l == NULL || out_r == NULL || frames == 0u) {
        return FL_WASM_ERR_NULL;
    }
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    if (dsp == NULL || !dsp->loaded || dsp->fn_process == NULL) {
        return FL_WASM_ERR_NULL;
    }

    while (done < frames) {
        uint32_t chunk = frames - done;
        int32_t p_l = (int32_t)dsp->io_offset_l;
        int32_t p_r = (int32_t)dsp->io_offset_r;
        int32_t n_i32;
        const void *args[3];
        M3Result r;
        uint8_t *mem;
        uint32_t mem_bytes = 0u;
        uint32_t i;

        if (chunk > dsp->cfg.max_block_frames) {
            chunk = dsp->cfg.max_block_frames;
        }
        n_i32 = (int32_t)chunk;
        args[0] = &p_l;
        args[1] = &p_r;
        args[2] = &n_i32;

        m3_SetFuel(dsp->rt, dsp->cfg.fuel_per_block);
        r = m3_Call(dsp->fn_process, 3u, args);
        fuel_used_total += (dsp->cfg.fuel_per_block - m3_GetFuel(dsp->rt));
        mem = m3_GetMemory(dsp->rt, &mem_bytes, 0u);
        dsp->memory_bytes = mem_bytes;
        dsp->last_block_fuel_used = fuel_used_total;

        if (r != m3Err_none) {
            memset(out_l, 0, frames * sizeof(float));
            memset(out_r, 0, frames * sizeof(float));
            return map_trap(dsp, r, "fl_process trap");
        }
        if (mem == NULL || !validate_io_bounds(mem_bytes, dsp->io_offset_l, chunk, NULL)) {
            memset(out_l, 0, frames * sizeof(float));
            memset(out_r, 0, frames * sizeof(float));
            dsp->total_traps++;
            set_err(dsp, FL_WASM_ERR_BOUNDS, "linear memory shrunk below IO bounds");
            return FL_WASM_ERR_BOUNDS;
        }

        for (i = 0u; i < chunk; ++i) {
            float sl = 0.0f, sr = 0.0f;
            memcpy(&sl, mem + dsp->io_offset_l + (size_t)i * sizeof(float), sizeof(float));
            memcpy(&sr, mem + dsp->io_offset_r + (size_t)i * sizeof(float), sizeof(float));
            if (!isfinite(sl)) { sl = 0.0f; }
            else if (sl > 1.0f) { sl = 1.0f; }
            else if (sl < -1.0f) { sl = -1.0f; }
            if (!isfinite(sr)) { sr = 0.0f; }
            else if (sr > 1.0f) { sr = 1.0f; }
            else if (sr < -1.0f) { sr = -1.0f; }
            out_l[done + i] = sl;
            out_r[done + i] = sr;
        }
        done += chunk;
    }

    set_err(dsp, FL_WASM_OK, "");
    return FL_WASM_OK;
}

void fl_wasm_get_telemetry(const fl_wasm_dsp_t *dsp, fl_wasm_telemetry_t *out)
{
    if (out == NULL) {
        return;
    }
    if (dsp == NULL) {
        memset(out, 0, sizeof(*out));
        return;
    }
    out->last_block_fuel_used = dsp->last_block_fuel_used;
    out->total_traps = dsp->total_traps;
    out->memory_bytes = dsp->memory_bytes;
    out->last_status = dsp->last_status;
}

const char *fl_wasm_last_error(const fl_wasm_dsp_t *dsp)
{
    return (dsp != NULL) ? dsp->last_error : "null wasm handle";
}
