/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Pure C11 user .FXP preset header parser (zero GPL presets, zero Surge packs). */

#ifndef FL_V2_FXP_H
#define FL_V2_FXP_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_FXP_NAME_CAP  32u
#define FL_FXP_MAX_PARMS 256u

typedef struct fl_fxp_patch {
    char     name[FL_FXP_NAME_CAP];
    char     plugin_id[5];
    uint32_t version;
    uint32_t param_count;
    float    params[FL_FXP_MAX_PARMS];
    uint8_t  is_chunk;
    uint8_t  rsv[3];
} fl_fxp_patch_t;

/** Parse a big-endian VST2 .fxp buffer (FBCh/FPCh/FxCk). Returns 1 on success. [Control thread] */
int fl_fxp_parse(const uint8_t *data, size_t len, fl_fxp_patch_t *out_patch);

/** Apply parsed user .fxp normalized parameters onto `core` active track. [Control thread] */
int fl_core_load_fxp_buffer(fl_core_t *core, const uint8_t *data, size_t len,
                            char *out_name, size_t name_cap);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_FXP_H */
