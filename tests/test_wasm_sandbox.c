/* SPDX-License-Identifier: Apache-2.0 */
/* Sprint 1.5 UserDspWasm Sandbox Security, Fuel-Metering & Fuzz Suite (Law #7). */

#include "fl_v2/fl_wasm.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Minimal binary WebAssembly emitter for self-contained tests (no wat2wasm needed). */
typedef struct wb {
    uint8_t buf[1024];
    size_t  len;
} wb_t;

static void wb_u8(wb_t *b, uint8_t v)
{
    if (b->len < sizeof(b->buf)) {
        b->buf[b->len++] = v;
    }
}

static void wb_bytes(wb_t *b, const void *data, size_t n)
{
    if (b->len + n <= sizeof(b->buf)) {
        memcpy(b->buf + b->len, data, n);
        b->len += n;
    }
}

static void wb_uleb(wb_t *b, uint32_t v)
{
    do {
        uint8_t byte = (uint8_t)(v & 0x7Fu);
        v >>= 7u;
        if (v != 0u) { byte |= 0x80u; }
        wb_u8(b, byte);
    } while (v != 0u);
}

static void wb_f32(wb_t *b, float f)
{
    uint8_t raw[4];
    memcpy(raw, &f, 4u);
    wb_bytes(b, raw, 4u);
}

static void wb_str(wb_t *b, const char *s)
{
    uint32_t n = (uint32_t)strlen(s);
    wb_uleb(b, n);
    wb_bytes(b, s, (size_t)n);
}

static void wb_header(wb_t *b)
{
    static const uint8_t hdr[8] = { 0x00, 0x61, 0x73, 0x6D, 0x01, 0x00, 0x00, 0x00 };
    b->len = 0u;
    wb_bytes(b, hdr, sizeof(hdr));
}

static void wb_section(wb_t *b, uint8_t id, const wb_t *sec)
{
    wb_u8(b, id);
    wb_uleb(b, (uint32_t)sec->len);
    wb_bytes(b, sec->buf, sec->len);
}

static void build_valid_osc_module(wb_t *out)
{
    /* Imports env.fl_sinf(f32)->f32; linear memory 1 page (addr 0=phase, 4=inc, 8=gain).
     * Exports: memory, fl_init(f32), fl_note_on(i32,f32), fl_set_param(i32,f32), fl_process(i32,i32,i32). */
    wb_t t, imp, fn, mem, exp, code, f0, f1, f2, f3;
    memset(&t, 0, sizeof(t)); memset(&imp, 0, sizeof(imp)); memset(&fn, 0, sizeof(fn));
    memset(&mem, 0, sizeof(mem)); memset(&exp, 0, sizeof(exp)); memset(&code, 0, sizeof(code));
    memset(&f0, 0, sizeof(f0)); memset(&f1, 0, sizeof(f1)); memset(&f2, 0, sizeof(f2)); memset(&f3, 0, sizeof(f3));

    wb_header(out);

    /* Type section (id=1): 5 types */
    wb_uleb(&t, 5u);
    wb_u8(&t, 0x60); wb_uleb(&t, 1u); wb_u8(&t, 0x7D); wb_uleb(&t, 1u); wb_u8(&t, 0x7D); /* 0: (f32)->(f32) */
    wb_u8(&t, 0x60); wb_uleb(&t, 1u); wb_u8(&t, 0x7D); wb_uleb(&t, 0u);                  /* 1: (f32)->() */
    wb_u8(&t, 0x60); wb_uleb(&t, 2u); wb_u8(&t, 0x7F); wb_u8(&t, 0x7D); wb_uleb(&t, 0u); /* 2: (i32,f32)->() */
    wb_u8(&t, 0x60); wb_uleb(&t, 3u); wb_u8(&t, 0x7F); wb_u8(&t, 0x7F); wb_u8(&t, 0x7F); wb_uleb(&t, 0u); /* 3: (i32,i32,i32)->() */
    wb_u8(&t, 0x60); wb_uleb(&t, 0u); wb_uleb(&t, 0u);                                    /* 4: ()->() */
    wb_section(out, 1u, &t);

    /* Import section (id=2): env.fl_sinf (func 0, type 0) */
    wb_uleb(&imp, 1u);
    wb_str(&imp, "env"); wb_str(&imp, "fl_sinf");
    wb_u8(&imp, 0x00); wb_uleb(&imp, 0u);
    wb_section(out, 2u, &imp);

    /* Function section (id=3): funcs 1..4 */
    wb_uleb(&fn, 4u);
    wb_uleb(&fn, 1u); /* func 1: fl_init */
    wb_uleb(&fn, 2u); /* func 2: fl_note_on */
    wb_uleb(&fn, 2u); /* func 3: fl_set_param */
    wb_uleb(&fn, 3u); /* func 4: fl_process */
    wb_section(out, 3u, &fn);

    /* Memory section (id=5): min=1, max=4 */
    wb_uleb(&mem, 1u);
    wb_u8(&mem, 0x01); wb_uleb(&mem, 1u); wb_uleb(&mem, 4u);
    wb_section(out, 5u, &mem);

    /* Export section (id=7) */
    wb_uleb(&exp, 5u);
    wb_str(&exp, "memory");       wb_u8(&exp, 0x02); wb_uleb(&exp, 0u);
    wb_str(&exp, "fl_init");      wb_u8(&exp, 0x00); wb_uleb(&exp, 1u);
    wb_str(&exp, "fl_note_on");   wb_u8(&exp, 0x00); wb_uleb(&exp, 2u);
    wb_str(&exp, "fl_set_param"); wb_u8(&exp, 0x00); wb_uleb(&exp, 3u);
    wb_str(&exp, "fl_process");   wb_u8(&exp, 0x00); wb_uleb(&exp, 4u);
    wb_section(out, 7u, &exp);

    /* f0 = fl_init(sr): mem[0]=0, mem[4]=0.05, mem[8]=0.5 */
    wb_uleb(&f0, 0u);
    wb_u8(&f0, 0x41); wb_u8(&f0, 0x00); wb_u8(&f0, 0x43); wb_f32(&f0, 0.0f);  wb_u8(&f0, 0x38); wb_u8(&f0, 0x02); wb_u8(&f0, 0x00);
    wb_u8(&f0, 0x41); wb_u8(&f0, 0x04); wb_u8(&f0, 0x43); wb_f32(&f0, 0.05f); wb_u8(&f0, 0x38); wb_u8(&f0, 0x02); wb_u8(&f0, 0x00);
    wb_u8(&f0, 0x41); wb_u8(&f0, 0x08); wb_u8(&f0, 0x43); wb_f32(&f0, 0.5f);  wb_u8(&f0, 0x38); wb_u8(&f0, 0x02); wb_u8(&f0, 0x00);
    wb_u8(&f0, 0x0B);

    /* f1 = fl_note_on(note, vel): mem[4] = 0.02 + 0.001 * (note & 0x3F) */
    wb_uleb(&f1, 0u);
    wb_u8(&f1, 0x41); wb_u8(&f1, 0x04);
    wb_u8(&f1, 0x43); wb_f32(&f1, 0.02f);
    wb_u8(&f1, 0x20); wb_u8(&f1, 0x00);
    wb_u8(&f1, 0x41); wb_u8(&f1, 0x3F);
    wb_u8(&f1, 0x71); /* i32.and */
    wb_u8(&f1, 0xB2); /* f32.convert_i32_s */
    wb_u8(&f1, 0x43); wb_f32(&f1, 0.001f);
    wb_u8(&f1, 0x94); /* f32.mul */
    wb_u8(&f1, 0x92); /* f32.add */
    wb_u8(&f1, 0x38); wb_u8(&f1, 0x02); wb_u8(&f1, 0x00);
    wb_u8(&f1, 0x0B);

    /* f2 = fl_set_param(idx, val): mem[8] = val */
    wb_uleb(&f2, 0u);
    wb_u8(&f2, 0x41); wb_u8(&f2, 0x08);
    wb_u8(&f2, 0x20); wb_u8(&f2, 0x01);
    wb_u8(&f2, 0x38); wb_u8(&f2, 0x02); wb_u8(&f2, 0x00);
    wb_u8(&f2, 0x0B);

    /* f3 = fl_process(out_l, out_r, frames): local 3=i32 i, local 4=f32 s */
    wb_uleb(&f3, 2u);
    wb_uleb(&f3, 1u); wb_u8(&f3, 0x7F);
    wb_uleb(&f3, 1u); wb_u8(&f3, 0x7D);
    wb_u8(&f3, 0x03); wb_u8(&f3, 0x40); /* loop */
    /* s = fl_sinf(mem[0]) * mem[8] */
    wb_u8(&f3, 0x41); wb_u8(&f3, 0x00); wb_u8(&f3, 0x2A); wb_u8(&f3, 0x02); wb_u8(&f3, 0x00);
    wb_u8(&f3, 0x10); wb_u8(&f3, 0x00); /* call fl_sinf */
    wb_u8(&f3, 0x41); wb_u8(&f3, 0x08); wb_u8(&f3, 0x2A); wb_u8(&f3, 0x02); wb_u8(&f3, 0x00);
    wb_u8(&f3, 0x94); /* f32.mul */
    wb_u8(&f3, 0x21); wb_u8(&f3, 0x04); /* local.set 4 */
    /* out_l[i] = s */
    wb_u8(&f3, 0x20); wb_u8(&f3, 0x00);
    wb_u8(&f3, 0x20); wb_u8(&f3, 0x03); wb_u8(&f3, 0x41); wb_u8(&f3, 0x02); wb_u8(&f3, 0x74); wb_u8(&f3, 0x6A);
    wb_u8(&f3, 0x20); wb_u8(&f3, 0x04); wb_u8(&f3, 0x38); wb_u8(&f3, 0x02); wb_u8(&f3, 0x00);
    /* out_r[i] = -s */
    wb_u8(&f3, 0x20); wb_u8(&f3, 0x01);
    wb_u8(&f3, 0x20); wb_u8(&f3, 0x03); wb_u8(&f3, 0x41); wb_u8(&f3, 0x02); wb_u8(&f3, 0x74); wb_u8(&f3, 0x6A);
    wb_u8(&f3, 0x20); wb_u8(&f3, 0x04); wb_u8(&f3, 0x8C); /* f32.neg */
    wb_u8(&f3, 0x38); wb_u8(&f3, 0x02); wb_u8(&f3, 0x00);
    /* mem[0] = mem[0] + mem[4] */
    wb_u8(&f3, 0x41); wb_u8(&f3, 0x00);
    wb_u8(&f3, 0x41); wb_u8(&f3, 0x00); wb_u8(&f3, 0x2A); wb_u8(&f3, 0x02); wb_u8(&f3, 0x00);
    wb_u8(&f3, 0x41); wb_u8(&f3, 0x04); wb_u8(&f3, 0x2A); wb_u8(&f3, 0x02); wb_u8(&f3, 0x00);
    wb_u8(&f3, 0x92); /* f32.add */
    wb_u8(&f3, 0x38); wb_u8(&f3, 0x02); wb_u8(&f3, 0x00);
    /* i++; if (i < frames) br 0 */
    wb_u8(&f3, 0x20); wb_u8(&f3, 0x03); wb_u8(&f3, 0x41); wb_u8(&f3, 0x01); wb_u8(&f3, 0x6A);
    wb_u8(&f3, 0x22); wb_u8(&f3, 0x03); /* local.tee 3 */
    wb_u8(&f3, 0x20); wb_u8(&f3, 0x02);
    wb_u8(&f3, 0x49); /* i32.lt_u */
    wb_u8(&f3, 0x0D); wb_u8(&f3, 0x00); /* br_if 0 */
    wb_u8(&f3, 0x0B); /* end loop */
    wb_u8(&f3, 0x0B); /* end func */

    /* Code section (id=10) */
    wb_uleb(&code, 4u);
    wb_uleb(&code, (uint32_t)f0.len); wb_bytes(&code, f0.buf, f0.len);
    wb_uleb(&code, (uint32_t)f1.len); wb_bytes(&code, f1.buf, f1.len);
    wb_uleb(&code, (uint32_t)f2.len); wb_bytes(&code, f2.buf, f2.len);
    wb_uleb(&code, (uint32_t)f3.len); wb_bytes(&code, f3.buf, f3.len);
    wb_section(out, 10u, &code);
}

static void build_simple_process_module(wb_t *out, uint32_t init_pages, const wb_t *body)
{
    wb_t t, fn, mem, exp, code;
    memset(&t, 0, sizeof(t)); memset(&fn, 0, sizeof(fn));
    memset(&mem, 0, sizeof(mem)); memset(&exp, 0, sizeof(exp)); memset(&code, 0, sizeof(code));
    wb_header(out);

    wb_uleb(&t, 1u);
    wb_u8(&t, 0x60); wb_uleb(&t, 3u); wb_u8(&t, 0x7F); wb_u8(&t, 0x7F); wb_u8(&t, 0x7F); wb_uleb(&t, 0u);
    wb_section(out, 1u, &t);

    wb_uleb(&fn, 1u); wb_uleb(&fn, 0u);
    wb_section(out, 3u, &fn);

    wb_uleb(&mem, 1u); wb_u8(&mem, 0x00); wb_uleb(&mem, init_pages);
    wb_section(out, 5u, &mem);

    wb_uleb(&exp, 2u);
    wb_str(&exp, "memory");     wb_u8(&exp, 0x02); wb_uleb(&exp, 0u);
    wb_str(&exp, "fl_process"); wb_u8(&exp, 0x00); wb_uleb(&exp, 0u);
    wb_section(out, 7u, &exp);

    wb_uleb(&code, 1u);
    wb_uleb(&code, (uint32_t)body->len);
    wb_bytes(&code, body->buf, body->len);
    wb_section(out, 10u, &code);
}

static int test_valid_multi_instance(const wb_t *valid)
{
    fl_wasm_config_t cfg = fl_wasm_default_config(48000.0, 256u);
    fl_wasm_dsp_t *a = fl_wasm_create(&cfg);
    fl_wasm_dsp_t *b = fl_wasm_create(&cfg);
    float la[256], ra[256], lb[256], rb[256];
    fl_wasm_telemetry_t ta, tb;
    double rms_a = 0.0, diff = 0.0;
    uint32_t i;

    if (a == NULL || b == NULL) {
        fl_wasm_destroy(a); fl_wasm_destroy(b);
        return 0;
    }
    if (fl_wasm_load(a, valid->buf, valid->len) != FL_WASM_OK ||
        fl_wasm_load(b, valid->buf, valid->len) != FL_WASM_OK) {
        fprintf(stderr, "FAIL: valid module load failed (%s)\n", fl_wasm_last_error(a));
        fl_wasm_destroy(a); fl_wasm_destroy(b);
        return 0;
    }
    if (fl_wasm_note_on(a, 60u, 1.0f) != FL_WASM_OK ||
        fl_wasm_note_on(b, 72u, 1.0f) != FL_WASM_OK ||
        fl_wasm_set_param(a, 0u, 0.70f) != FL_WASM_OK ||
        fl_wasm_set_param(b, 0u, 0.20f) != FL_WASM_OK) {
        fprintf(stderr, "FAIL: control calls failed\n");
        fl_wasm_destroy(a); fl_wasm_destroy(b);
        return 0;
    }
    if (fl_wasm_process(a, la, ra, 256u) != FL_WASM_OK ||
        fl_wasm_process(b, lb, rb, 256u) != FL_WASM_OK) {
        fprintf(stderr, "FAIL: process failed (%s / %s)\n", fl_wasm_last_error(a), fl_wasm_last_error(b));
        fl_wasm_destroy(a); fl_wasm_destroy(b);
        return 0;
    }

    for (i = 0u; i < 256u; ++i) {
        if (!isfinite(la[i]) || !isfinite(ra[i]) || fabsf(la[i]) > 1.0f || fabsf(ra[i]) > 1.0f) {
            fprintf(stderr, "FAIL: non-finite or un-clamped sample\n");
            fl_wasm_destroy(a); fl_wasm_destroy(b);
            return 0;
        }
        rms_a += (double)la[i] * la[i];
        diff += fabs((double)la[i] - (double)lb[i]);
    }
    rms_a = sqrt(rms_a / 256.0);
    fl_wasm_get_telemetry(a, &ta);
    fl_wasm_get_telemetry(b, &tb);
    printf("INFO: wasm valid rms=%.4f diff=%.2f fuel_a=%llu mem=%u B\n",
           rms_a, diff, (unsigned long long)ta.last_block_fuel_used, ta.memory_bytes);

    if (rms_a < 0.2 || diff < 10.0 || ta.last_block_fuel_used == 0u || tb.last_block_fuel_used == 0u) {
        fprintf(stderr, "FAIL: invalid oscillator or multi-instance isolation\n");
        fl_wasm_destroy(a); fl_wasm_destroy(b);
        return 0;
    }

    fl_wasm_destroy(a);
    fl_wasm_destroy(b);
    return 1;
}

static int test_infinite_loop_fuel_trap(void)
{
    wb_t body, mod;
    fl_wasm_config_t cfg = fl_wasm_default_config(48000.0, 128u);
    fl_wasm_dsp_t *dsp;
    float l[128], r[128];
    fl_wasm_telemetry_t tel;
    fl_wasm_status_t st;
    uint32_t i;

    memset(&body, 0, sizeof(body));
    wb_uleb(&body, 0u);
    wb_u8(&body, 0x03); wb_u8(&body, 0x40); /* loop */
    wb_u8(&body, 0x0C); wb_u8(&body, 0x00); /* br 0 */
    wb_u8(&body, 0x0B);                     /* end loop */
    wb_u8(&body, 0x0B);                     /* end func */
    build_simple_process_module(&mod, 1u, &body);

    cfg.fuel_per_block = 50000u;
    dsp = fl_wasm_create(&cfg);
    if (dsp == NULL || fl_wasm_load(dsp, mod.buf, mod.len) != FL_WASM_OK) {
        fl_wasm_destroy(dsp);
        return 0;
    }

    memset(l, 0x42, sizeof(l));
    memset(r, 0x42, sizeof(r));
    st = fl_wasm_process(dsp, l, r, 128u);
    fl_wasm_get_telemetry(dsp, &tel);
    printf("INFO: wasm DoS loop st=%d traps=%llu fuel_used=%llu\n",
           (int)st, (unsigned long long)tel.total_traps, (unsigned long long)tel.last_block_fuel_used);

    if (st != FL_WASM_ERR_OUT_OF_FUEL || tel.total_traps != 1u) {
        fprintf(stderr, "FAIL: infinite loop did not trap with FL_WASM_ERR_OUT_OF_FUEL\n");
        fl_wasm_destroy(dsp);
        return 0;
    }
    for (i = 0u; i < 128u; ++i) {
        if (l[i] != 0.0f || r[i] != 0.0f) {
            fprintf(stderr, "FAIL: trapped output was not zeroed\n");
            fl_wasm_destroy(dsp);
            return 0;
        }
    }
    fl_wasm_destroy(dsp);
    return 1;
}

static int test_memory_grow_and_initial_cap(void)
{
    wb_t body, mod_grow, mod_big;
    fl_wasm_config_t cfg = fl_wasm_default_config(48000.0, 64u);
    fl_wasm_dsp_t *dsp;
    float l[64], r[64];
    fl_wasm_telemetry_t tel;
    fl_wasm_status_t st_big;

    /* out_l[0] = f32(memory.grow(256)) -> must be -1.0f under max_memory_pages=4 */
    memset(&body, 0, sizeof(body));
    wb_uleb(&body, 0u);
    wb_u8(&body, 0x20); wb_u8(&body, 0x00); /* out_l ptr */
    wb_u8(&body, 0x41); wb_uleb(&body, 256u);
    wb_u8(&body, 0x40); wb_u8(&body, 0x00); /* memory.grow */
    wb_u8(&body, 0xB2);                     /* f32.convert_i32_s */
    wb_u8(&body, 0x38); wb_u8(&body, 0x02); wb_u8(&body, 0x00); /* f32.store */
    wb_u8(&body, 0x0B);
    build_simple_process_module(&mod_grow, 1u, &body);

    /* Module declaring 32 initial pages (> max_memory_pages=4) */
    memset(&body, 0, sizeof(body));
    wb_uleb(&body, 0u); wb_u8(&body, 0x0B);
    build_simple_process_module(&mod_big, 32u, &body);

    cfg.max_memory_pages = 4u;
    dsp = fl_wasm_create(&cfg);
    if (dsp == NULL) {
        return 0;
    }

    st_big = fl_wasm_load(dsp, mod_big.buf, mod_big.len);
    if (st_big != FL_WASM_ERR_MEMORY_LIMIT) {
        fprintf(stderr, "FAIL: oversized initial memory not rejected (st=%d)\n", (int)st_big);
        fl_wasm_destroy(dsp);
        return 0;
    }

    if (fl_wasm_load(dsp, mod_grow.buf, mod_grow.len) != FL_WASM_OK ||
        fl_wasm_process(dsp, l, r, 64u) != FL_WASM_OK) {
        fprintf(stderr, "FAIL: memory.grow test module failed (%s)\n", fl_wasm_last_error(dsp));
        fl_wasm_destroy(dsp);
        return 0;
    }
    fl_wasm_get_telemetry(dsp, &tel);
    printf("INFO: wasm mem.grow(256) result=%.1f mem_bytes=%u (cap=%u)\n",
           (double)l[0], tel.memory_bytes, 4u * 65536u);
    if (l[0] != -1.0f || tel.memory_bytes > 4u * 65536u) {
        fprintf(stderr, "FAIL: memory.grow cap bypassed\n");
        fl_wasm_destroy(dsp);
        return 0;
    }

    fl_wasm_destroy(dsp);
    return 1;
}

static int test_output_sanitization(void)
{
    wb_t body, mod;
    fl_wasm_config_t cfg = fl_wasm_default_config(48000.0, 64u);
    fl_wasm_dsp_t *dsp;
    float l[64], r[64];
    float nan_v = (float)NAN, inf_v = (float)INFINITY;

    memset(&body, 0, sizeof(body));
    wb_uleb(&body, 0u);
    /* out_l[0] = NaN, out_l[1] = +Inf, out_l[2] = 100.0f, out_r[0] = -100.0f */
    wb_u8(&body, 0x20); wb_u8(&body, 0x00); wb_u8(&body, 0x43); wb_f32(&body, nan_v);   wb_u8(&body, 0x38); wb_u8(&body, 0x02); wb_u8(&body, 0x00);
    wb_u8(&body, 0x20); wb_u8(&body, 0x00); wb_u8(&body, 0x43); wb_f32(&body, inf_v);   wb_u8(&body, 0x38); wb_u8(&body, 0x02); wb_u8(&body, 0x04);
    wb_u8(&body, 0x20); wb_u8(&body, 0x00); wb_u8(&body, 0x43); wb_f32(&body, 100.0f);  wb_u8(&body, 0x38); wb_u8(&body, 0x02); wb_u8(&body, 0x08);
    wb_u8(&body, 0x20); wb_u8(&body, 0x01); wb_u8(&body, 0x43); wb_f32(&body, -100.0f); wb_u8(&body, 0x38); wb_u8(&body, 0x02); wb_u8(&body, 0x00);
    wb_u8(&body, 0x0B);
    build_simple_process_module(&mod, 1u, &body);

    dsp = fl_wasm_create(&cfg);
    if (dsp == NULL || fl_wasm_load(dsp, mod.buf, mod.len) != FL_WASM_OK ||
        fl_wasm_process(dsp, l, r, 64u) != FL_WASM_OK) {
        fl_wasm_destroy(dsp);
        return 0;
    }
    if (l[0] != 0.0f || l[1] != 0.0f || l[2] != 1.0f || r[0] != -1.0f) {
        fprintf(stderr, "FAIL: output sanitization failed (%.2f, %.2f, %.2f, %.2f)\n",
                (double)l[0], (double)l[1], (double)l[2], (double)r[0]);
        fl_wasm_destroy(dsp);
        return 0;
    }
    fl_wasm_destroy(dsp);
    return 1;
}

static uint32_t fuzz_rng(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static int test_parser_fuzz(const wb_t *valid)
{
    fl_wasm_config_t cfg = fl_wasm_default_config(48000.0, 64u);
    fl_wasm_dsp_t *dsp = fl_wasm_create(&cfg);
    uint8_t mut[1024];
    float l[64], r[64];
    uint32_t rng = 0x5741534Du;
    uint32_t it, loaded_ok = 0u;

    if (dsp == NULL) {
        return 0;
    }
    cfg.fuel_per_block = 5000u;
    for (it = 0u; it < 2000u; ++it) {
        size_t len = valid->len;
        uint32_t mode = fuzz_rng(&rng) % 4u;
        memcpy(mut, valid->buf, len);
        if (mode == 0u) {
            len = (size_t)(fuzz_rng(&rng) % (uint32_t)(valid->len + 1u));
        } else if (mode == 1u) {
            uint32_t flips = 1u + (fuzz_rng(&rng) % 6u);
            uint32_t f;
            for (f = 0u; f < flips; ++f) {
                size_t idx = (size_t)(fuzz_rng(&rng) % (uint32_t)len);
                mut[idx] ^= (uint8_t)(fuzz_rng(&rng) & 0xFFu);
            }
        } else if (mode == 2u) {
            size_t idx = 8u + (size_t)(fuzz_rng(&rng) % (uint32_t)(len - 8u));
            mut[idx] = 0xFFu;
        } else {
            size_t k;
            len = 16u + (size_t)(fuzz_rng(&rng) % 128u);
            for (k = 0u; k < len; ++k) {
                mut[k] = (uint8_t)(fuzz_rng(&rng) & 0xFFu);
            }
        }

        if (fl_wasm_load(dsp, mut, len) == FL_WASM_OK) {
            loaded_ok++;
            (void)fl_wasm_process(dsp, l, r, 64u);
            fl_wasm_unload(dsp);
        }
    }
    printf("INFO: wasm fuzz 2000 iters completed (mutated_loaded=%u)\n", loaded_ok);
    fl_wasm_destroy(dsp);
    return 1;
}

int main(void)
{
    wb_t valid;
    build_valid_osc_module(&valid);

    if (!test_valid_multi_instance(&valid)) { return 1; }
    if (!test_infinite_loop_fuel_trap()) { return 1; }
    if (!test_memory_grow_and_initial_cap()) { return 1; }
    if (!test_output_sanitization()) { return 1; }
    if (!test_parser_fuzz(&valid)) { return 1; }
    printf("PASS: test_wasm_sandbox (multi-instance, fuel DoS, memory.grow cap, sanitize, 2k fuzz)\n");
    return 0;
}
