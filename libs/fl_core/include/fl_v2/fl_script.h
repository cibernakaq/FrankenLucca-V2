/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room declarative FL-SCRIPT patch parser (zero RT malloc, zero globals). */

#ifndef FL_V2_SCRIPT_H
#define FL_V2_SCRIPT_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_script_report {
    uint32_t commands_ok;
    uint32_t commands_err;
    uint32_t lines_total;
} fl_script_report_t;

int fl_script_apply(fl_core_t *core, const char *script_text, size_t len,
                    fl_script_report_t *out_report);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SCRIPT_H */
