/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Portable C11 MIDI Controller Profiles (8 hardware controllers + JOIN soft pickup). */

#ifndef FL_V2_MIDI_PROFILES_H
#define FL_V2_MIDI_PROFILES_H

#include <stdint.h>

#include "fl_v2/fl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_midi_profile_id {
    FL_MPROF_GENERIC  = 0,
    FL_MPROF_LAUNCHKY = 1,
    FL_MPROF_LAUNCHPD = 2,
    FL_MPROF_MINILAB  = 3,
    FL_MPROF_KEYLAB   = 4,
    FL_MPROF_AKAI_MPK = 5,
    FL_MPROF_OXYGEN   = 6,
    FL_MPROF_NEKTAR   = 7,
    FL_MPROF_COUNT    = 8
} fl_midi_profile_id_t;

typedef struct fl_midi_profile_state {
    uint8_t active_profile;
    uint8_t join_enabled;
    uint8_t latched[8];
    uint8_t rsv[6];
} fl_midi_profile_state_t;

/** Initialize controller translation state with optional JOIN soft pickup. */
void fl_midi_profile_init(fl_midi_profile_state_t *st, fl_midi_profile_id_t prof, int join_enabled);
/** Auto-detect hardware controller profile from USB/BLE device name substring. */
fl_midi_profile_id_t fl_midi_profile_detect(const char *device_name);
/** Static display name of controller profile `0..7`. */
const char *fl_midi_profile_name(fl_midi_profile_id_t prof);
/** Reset JOIN soft-pickup latches (call on preset/bank switch). */
void fl_midi_profile_reset_join(fl_midi_profile_state_t *st);
/** Translate an incoming MIDI CC `(cc, val)` onto `core` macros/cutoff/reso/vol. Returns 1 if consumed. */
int fl_midi_profile_apply_cc(fl_midi_profile_state_t *st, fl_core_t *core, uint8_t cc, uint8_t val);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_MIDI_PROFILES_H */
