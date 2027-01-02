/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Per-engine BS.1770-4 loudness normalization lookup (79 engines, .rodata). */

#ifndef FL_V2_ENGINE_LOUDNESS_TRIM_H
#define FL_V2_ENGINE_LOUDNESS_TRIM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_ENGINE_TRIM_COUNT 79u

/** Return linear gain trim centering engine `engine_id` around -16 LUFS at MASTER = 66%. [Thread-safe] */
float fl_engine_loudness_trim(uint32_t engine_id);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ENGINE_LOUDNESS_TRIM_H */
