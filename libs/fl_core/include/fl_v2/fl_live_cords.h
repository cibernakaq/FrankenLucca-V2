/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 32 organic RK4/golden-ratio live generative modulation cords (zero globals, zero malloc). */

#ifndef FL_V2_LIVE_CORDS_H
#define FL_V2_LIVE_CORDS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_LIVE_CORDS_COUNT 32u

typedef struct fl_live_cord {
    float x;
    float y;
    float rate;
    float depth;
} fl_live_cord_t;

typedef struct fl_live_cords_bank {
    fl_live_cord_t cords[FL_LIVE_CORDS_COUNT];
    float          out[FL_LIVE_CORDS_COUNT];
} fl_live_cords_bank_t;

void fl_live_cords_init(fl_live_cords_bank_t *bank, uint32_t seed);
void fl_live_cords_step(fl_live_cords_bank_t *bank, float dt_sec);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_LIVE_CORDS_H */
