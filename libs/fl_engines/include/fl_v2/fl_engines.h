/* SPDX-License-Identifier: Apache-2.0 */
/* FrankenLucca V2 flagship synthesis engine registry (Apache-2.0). */

#ifndef FL_V2_ENGINES_H
#define FL_V2_ENGINES_H

#include "fl_v2/fl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_engine_index {
    FL_ENGINE_POLYBLEP   = 0,
    FL_ENGINE_VAPRO      = 1,
    FL_ENGINE_COLLIDE_NL = 2,
    FL_ENGINE_SEEDS      = 3,
    FL_ENGINE_HYPER8     = 4,
    FL_ENGINE_REGISTRY_COUNT
} fl_engine_index_t;

extern const fl_engine_vtable_t fl_vtable_vapro;
extern const fl_engine_vtable_t fl_vtable_collide_nl;
extern const fl_engine_vtable_t fl_vtable_seeds;
extern const fl_engine_vtable_t fl_vtable_hyper8;

const fl_engine_vtable_t *fl_engine_vapro_vtable(void);
const fl_engine_vtable_t *fl_engine_collide_nl_vtable(void);
const fl_engine_vtable_t *fl_engine_seeds_vtable(void);
const fl_engine_vtable_t *fl_engine_hyper8_vtable(void);

uint32_t fl_engines_get_registry(const fl_engine_vtable_t *const **out_list);
void     fl_engines_attach_config(fl_core_config_t *cfg);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ENGINES_H */
