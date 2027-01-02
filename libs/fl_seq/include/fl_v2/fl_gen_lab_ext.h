/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.4.0 GEN LAB extension: 6 additional algorithms (25 -> 31 total). */

#ifndef FL_V2_GEN_LAB_EXT_H
#define FL_V2_GEN_LAB_EXT_H

#include <stdint.h>

#include "fl_v2/fl_gen_lab.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_gen_ext_algo {
    FL_GEN_EXT_ISORHYTHM_TALEA  = 25,
    FL_GEN_EXT_TINTINNABULI     = 26,
    FL_GEN_EXT_MARKOV_2ND       = 27,
    FL_GEN_EXT_EUCLID_CANON     = 28,
    FL_GEN_EXT_LSYSTEM_MELODY   = 29,
    FL_GEN_EXT_GOLDEN_FIB       = 30,
    FL_GEN_TOTAL_ALGO_COUNT     = 31
} fl_gen_ext_algo_t;

uint32_t    fl_gen_lab_total_algo_count(void);
const char *fl_gen_ext_algo_name(uint32_t algo_id);
int         fl_gen_ext_generate_track(fl_seq_t *seq, uint32_t track,
                                      uint32_t algo_id, const fl_gen_config_t *cfg);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_GEN_LAB_EXT_H */
