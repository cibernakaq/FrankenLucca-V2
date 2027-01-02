/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Portable C11 MIDI Controller Profiles & JOIN Soft Pickup (zero globals, zero malloc). */

#include "fl_v2/fl_midi_profiles.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

static const char *const k_prof_names[FL_MPROF_COUNT] = {
    "Generic CC", "Launchkey MK4", "Launchpad X", "Arturia MiniLab",
    "Arturia KeyLab", "Akai MPK", "M-Audio Oxygen", "Nektar Impact"
};

static const uint8_t k_knob_ccs[FL_MPROF_COUNT][8] = {
    { 56, 57, 58, 59, 60, 61, 62, 63 }, /* Generic */
    { 21, 22, 23, 24, 25, 26, 27, 28 }, /* Launchkey MK4 */
    { 21, 22, 23, 24, 25, 26, 27, 28 }, /* Launchpad X */
    { 74, 71, 76, 77, 93, 18, 19, 16 }, /* MiniLab */
    { 14, 15, 16, 17, 18, 19, 20, 21 }, /* KeyLab */
    { 70, 71, 72, 73, 74, 75, 76, 77 }, /* Akai MPK */
    { 71, 72, 73, 74, 75, 76, 77, 78 }, /* Oxygen */
    { 71, 72, 73, 74, 75, 76, 77, 78 }  /* Nektar */
};

static int str_contains_ci(const char *hay, const char *needle)
{
    size_t i, j;
    if (hay == NULL || needle == NULL) { return 0; }
    for (i = 0u; hay[i] != '\0'; ++i) {
        for (j = 0u; needle[j] != '\0'; ++j) {
            if (hay[i + j] == '\0') { return 0; }
            if (tolower((unsigned char)hay[i + j]) != tolower((unsigned char)needle[j])) { break; }
        }
        if (needle[j] == '\0') { return 1; }
    }
    return 0;
}

void fl_midi_profile_init(fl_midi_profile_state_t *st, fl_midi_profile_id_t prof, int join_enabled)
{
    if (st == NULL) { return; }
    memset(st, 0, sizeof(*st));
    st->active_profile = (uint8_t)((uint32_t)prof % (uint32_t)FL_MPROF_COUNT);
    st->join_enabled = join_enabled ? 1u : 0u;
}

fl_midi_profile_id_t fl_midi_profile_detect(const char *device_name)
{
    if (str_contains_ci(device_name, "launchkey")) { return FL_MPROF_LAUNCHKY; }
    if (str_contains_ci(device_name, "launchpad")) { return FL_MPROF_LAUNCHPD; }
    if (str_contains_ci(device_name, "minilab"))   { return FL_MPROF_MINILAB; }
    if (str_contains_ci(device_name, "keylab") || str_contains_ci(device_name, "keystep")) { return FL_MPROF_KEYLAB; }
    if (str_contains_ci(device_name, "mpk"))       { return FL_MPROF_AKAI_MPK; }
    if (str_contains_ci(device_name, "oxygen"))    { return FL_MPROF_OXYGEN; }
    if (str_contains_ci(device_name, "impact") || str_contains_ci(device_name, "nektar")) { return FL_MPROF_NEKTAR; }
    return FL_MPROF_GENERIC;
}

const char *fl_midi_profile_name(fl_midi_profile_id_t prof)
{
    return k_prof_names[(uint32_t)prof % (uint32_t)FL_MPROF_COUNT];
}

void fl_midi_profile_reset_join(fl_midi_profile_state_t *st)
{
    if (st != NULL) { memset(st->latched, 0, sizeof(st->latched)); }
}

int fl_midi_profile_apply_cc(fl_midi_profile_state_t *st, fl_core_t *core, uint8_t cc, uint8_t val)
{
    uint32_t i, p;
    float norm = (float)(val & 0x7Fu) / 127.0f;
    if (st == NULL || core == NULL) { return 0; }
    p = st->active_profile % (uint32_t)FL_MPROF_COUNT;
    for (i = 0u; i < 8u; ++i) {
        if (k_knob_ccs[p][i] == cc) {
            fl_param_id_t pid = (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + i);
            if (st->join_enabled && !st->latched[i]) {
                float cur = fl_core_get_param(core, pid);
                if (fabsf(norm - cur) > 0.06f) { return 1; } /* Wait for pickup */
                st->latched[i] = 1u;
            }
            fl_core_set_param(core, pid, norm);
            return 1;
        }
    }
    if (cc == 7u) { fl_core_set_param(core, FL_PARAM_MASTER_GAIN, norm); return 1; }
    if (cc == 74u) {
        fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, fl_param_from_normalized(FL_PARAM_FILTER_CUTOFF, norm));
        return 1;
    }
    if (cc == 71u) { fl_core_set_param(core, FL_PARAM_FILTER_RESO, norm); return 1; }
    return 0;
}
