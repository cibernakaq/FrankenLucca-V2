/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Bounded float32 SYNTH-DSL live-coding audio graph VM (zero RT malloc, zero globals). */

#include "fl_v2/fl_synth_dsl.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef FL_DSL_TAU
#define FL_DSL_TAU 6.28318530717958647692f
#endif

void fl_dsl_init(fl_dsl_vm_t *vm, float sample_rate, uint32_t seed)
{
    if (vm == NULL) { return; }
    memset(vm, 0, sizeof(*vm));
    vm->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0f) ? sample_rate : 48000.0f;
    vm->rng = seed ? seed : 0x51A7C0DEu;
}

int fl_dsl_add_node(fl_dsl_vm_t *vm, fl_dsl_op_t op, uint8_t in_a, uint8_t in_b, float p0, float p1)
{
    uint32_t idx;
    if (vm == NULL || vm->node_count >= FL_DSL_MAX_NODES) { return -1; }
    idx = vm->node_count++;
    vm->nodes[idx].op = (uint8_t)op;
    vm->nodes[idx].in_a = (uint8_t)(in_a & 31u);
    vm->nodes[idx].in_b = (uint8_t)(in_b & 31u);
    vm->nodes[idx].p0 = isfinite(p0) ? p0 : 0.0f;
    vm->nodes[idx].p1 = isfinite(p1) ? p1 : 0.0f;
    return (int)idx;
}

static fl_dsl_op_t dsl_parse_op(const char *tok)
{
    if (strcmp(tok, "CONST") == 0) { return FL_DSL_CONST; }
    if (strcmp(tok, "SIN") == 0) { return FL_DSL_SIN; }
    if (strcmp(tok, "SAW") == 0) { return FL_DSL_SAW; }
    if (strcmp(tok, "TRI") == 0) { return FL_DSL_TRI; }
    if (strcmp(tok, "NOISE") == 0) { return FL_DSL_NOISE; }
    if (strcmp(tok, "ADD") == 0) { return FL_DSL_ADD; }
    if (strcmp(tok, "MUL") == 0) { return FL_DSL_MUL; }
    if (strcmp(tok, "LPF") == 0) { return FL_DSL_LPF; }
    if (strcmp(tok, "FOLD") == 0) { return FL_DSL_FOLD; }
    if (strcmp(tok, "TANH") == 0) { return FL_DSL_TANH; }
    if (strcmp(tok, "OUT") == 0) { return FL_DSL_OUT; }
    return FL_DSL_NOP;
}

int fl_dsl_compile_text(fl_dsl_vm_t *vm, const char *src)
{
    const char *p = src;
    if (vm == NULL || src == NULL) { return 0; }
    fl_dsl_init(vm, vm->sample_rate, vm->rng);
    while (*p != '\0' && vm->node_count < FL_DSL_MAX_NODES) {
        char line[96], opname[16];
        size_t n = 0u;
        int a = 0, b = 0;
        float p0 = 1.0f, p1 = 0.0f;
        fl_dsl_op_t op;
        while (*p != '\0' && *p != '\n' && *p != '\r' && n + 1u < sizeof(line)) {
            line[n++] = *p++;
        }
        line[n] = '\0';
        while (*p == '\n' || *p == '\r') { ++p; }
        if (line[0] == '\0' || line[0] == '#') { continue; }
        opname[0] = '\0';
        if (sscanf(line, "%15s %d %d %f %f", opname, &a, &b, &p0, &p1) < 1) { continue; }
        op = dsl_parse_op(opname);
        if (op == FL_DSL_NOP) { continue; }
        (void)fl_dsl_add_node(vm, op, (uint8_t)a, (uint8_t)b, p0, p1);
    }
    return (int)vm->node_count;
}

float fl_dsl_tick(fl_dsl_vm_t *vm, float freq_hz)
{
    uint32_t i, count;
    float out = 0.0f;
    float fs, f_safe;
    if (vm == NULL || vm->node_count == 0u) { return 0.0f; }
    fs = (isfinite(vm->sample_rate) && vm->sample_rate >= 8000.0f) ? vm->sample_rate : 48000.0f;
    f_safe = isfinite(freq_hz) ? freq_hz : 0.0f;
    if (f_safe > 24000.0f) { f_safe = 24000.0f; }
    else if (f_safe < -24000.0f) { f_safe = -24000.0f; }
    count = (vm->node_count > FL_DSL_MAX_NODES) ? FL_DSL_MAX_NODES : vm->node_count;

    for (i = 0u; i < count; ++i) {
        const fl_dsl_node_t *nd = &vm->nodes[i];
        float va = (nd->in_a < i) ? vm->val[nd->in_a] : 0.0f;
        float vb = (nd->in_b < i) ? vm->val[nd->in_b] : 0.0f;
        float y = 0.0f;
        switch ((fl_dsl_op_t)nd->op) {
        case FL_DSL_CONST: y = nd->p0; break;
        case FL_DSL_SIN:
        case FL_DSL_SAW:
        case FL_DSL_TRI: {
            float mult = (nd->p0 > 0.01f && nd->p0 < 32.0f) ? nd->p0 : 1.0f;
            float ph = vm->phase[i] + (f_safe * mult + va * nd->p1) / fs;
            if (!isfinite(ph)) { ph = 0.0f; }
            ph -= floorf(ph);
            vm->phase[i] = ph;
            if (nd->op == FL_DSL_SIN) { y = sinf(FL_DSL_TAU * ph); }
            else if (nd->op == FL_DSL_SAW) { y = 2.0f * ph - 1.0f; }
            else { y = 1.0f - 4.0f * fabsf(ph - 0.5f); }
            break;
        }
        case FL_DSL_NOISE:
            if (vm->rng == 0u) { vm->rng = 0x51A7C0DEu; }
            vm->rng ^= vm->rng << 13u;
            vm->rng ^= vm->rng >> 17u;
            vm->rng ^= vm->rng << 5u;
            y = ((float)(vm->rng & 0xFFFFu) / 32767.5f) - 1.0f;
            break;
        case FL_DSL_ADD: y = va + vb; break;
        case FL_DSL_MUL: y = va * (nd->in_b < i ? vb : nd->p0); break;
        case FL_DSL_LPF: {
            float c = (nd->p0 > 0.001f && nd->p0 < 0.99f) ? nd->p0 : 0.15f;
            float st = vm->state[i] + c * (va - vm->state[i]);
            if (!isfinite(st) || fabsf(st) < 1e-24f) { st = 0.0f; }
            vm->state[i] = st;
            y = st;
            break;
        }
        case FL_DSL_FOLD: {
            float g = (nd->p0 > 0.1f && nd->p0 < 12.0f) ? nd->p0 : 2.0f;
            y = sinf(va * g);
            break;
        }
        case FL_DSL_TANH: {
            float g = (nd->p0 > 0.1f && nd->p0 < 16.0f) ? nd->p0 : 1.0f;
            y = tanhf(va * g);
            break;
        }
        case FL_DSL_OUT: y = va; out = va; break;
        default: break;
        }
        if (!isfinite(y)) { y = 0.0f; }
        vm->val[i] = y;
    }
    return isfinite(out) ? (out > 1.5f ? 1.5f : (out < -1.5f ? -1.5f : out)) : 0.0f;
}
