/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Bounded fuel-safe float32 SYNTH-DSL live-coding audio graph VM (<= 32 nodes, zero heap). */

#ifndef FL_V2_SYNTH_DSL_H
#define FL_V2_SYNTH_DSL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_DSL_MAX_NODES 32u

typedef enum fl_dsl_op {
    FL_DSL_NOP   = 0,
    FL_DSL_CONST = 1,
    FL_DSL_SIN   = 2,
    FL_DSL_SAW   = 3,
    FL_DSL_TRI   = 4,
    FL_DSL_NOISE = 5,
    FL_DSL_ADD   = 6,
    FL_DSL_MUL   = 7,
    FL_DSL_LPF   = 8,
    FL_DSL_FOLD  = 9,
    FL_DSL_TANH  = 10,
    FL_DSL_OUT   = 11
} fl_dsl_op_t;

typedef struct fl_dsl_node {
    uint8_t op;
    uint8_t in_a;
    uint8_t in_b;
    uint8_t rsv;
    float   p0;
    float   p1;
} fl_dsl_node_t;

typedef struct fl_dsl_vm {
    fl_dsl_node_t nodes[FL_DSL_MAX_NODES];
    float         val[FL_DSL_MAX_NODES];
    float         phase[FL_DSL_MAX_NODES];
    float         state[FL_DSL_MAX_NODES];
    uint32_t      node_count;
    uint32_t      rng;
    float         sample_rate;
} fl_dsl_vm_t;

void  fl_dsl_init(fl_dsl_vm_t *vm, float sample_rate, uint32_t seed);
int   fl_dsl_add_node(fl_dsl_vm_t *vm, fl_dsl_op_t op, uint8_t in_a, uint8_t in_b, float p0, float p1);
int   fl_dsl_compile_text(fl_dsl_vm_t *vm, const char *src);
float fl_dsl_tick(fl_dsl_vm_t *vm, float freq_hz);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SYNTH_DSL_H */
