/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Organic Modulation Bank:
 *  - TIDE 1..3: Sprott (1997/2000) chaotic jerk attractor integrated via RK4:
 *      x''' + 0.6 x'' + x' = |x| - 1,  bipolar output x / 1.85
 *  - SWARM 1..8: Anti-synchronous LFOs spaced by Hurwitz golden ratio phi = 1.61803399.
 * Zero globals, zero heap allocation. */

#ifndef FL_V2_ORGANIC_MOD_H
#define FL_V2_ORGANIC_MOD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_TIDE_COUNT  3u
#define FL_SWARM_COUNT 8u

typedef struct fl_tide_state {
    float x, y, z;
    float rate;
} fl_tide_state_t;

typedef struct fl_organic_mod {
    fl_tide_state_t tide[FL_TIDE_COUNT];
    float           swarm_ph[FL_SWARM_COUNT];
    float           tide_out[FL_TIDE_COUNT];
    float           swarm_out[FL_SWARM_COUNT];
} fl_organic_mod_t;

void fl_organic_mod_init(fl_organic_mod_t *om, uint32_t seed);
void fl_organic_mod_step(fl_organic_mod_t *om, float dt_sec);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ORGANIC_MOD_H */
