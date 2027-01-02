/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v3.0.0 Acyclic bridges connecting fl_core_t opaque engine_shared slots to
 * Labyrinth, Vitalis user wavetables, and Rompler-SF external sample banks. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_sf2_sfz.h"

#include <string.h>

#define FL_V30_ENG_VITALIS    5u
#define FL_V30_ENG_ROMPLER_SF 68u
#define FL_V30_ENG_LABYRINTH  78u
#define FL_V30_MAX_ZONES      128u

void fl_engines_sync_labyrinth(fl_core_t *core, uint16_t reg_a, uint16_t reg_b,
                               uint8_t bits_a, uint8_t bits_b,
                               uint8_t chained, uint8_t freeze, float corrupt)
{
    void *sh = fl_core_get_engine_shared(core, FL_V30_ENG_LABYRINTH);
    if (sh != NULL) {
        fl_labyrinth_set_ext(sh, reg_a, reg_b, bits_a, bits_b, chained, freeze, corrupt);
    }
}

int fl_engines_vitalis_set_user_wt(fl_core_t *core, uint32_t slot,
                                   const float *pcm, uint32_t len)
{
    void *sh = fl_core_get_engine_shared(core, FL_V30_ENG_VITALIS);
    if (sh == NULL || pcm == NULL || len == 0u) { return -1; }
    return fl_vitalis_set_user_wt(sh, slot, pcm, len);
}

void fl_engines_detach_rompler_bank(fl_core_t *core)
{
    void *sh = fl_core_get_engine_shared(core, FL_V30_ENG_ROMPLER_SF);
    if (sh != NULL) {
        fl_rompler_sf_set_bank(sh, NULL, 0u);
    }
}

static void fl_v30_bind_rompler_from_core(fl_core_t *core)
{
    void *sh = fl_core_get_engine_shared(core, FL_V30_ENG_ROMPLER_SF);
    const fl_sample_bank_t *bk = (const fl_sample_bank_t *)fl_core_get_rompler_bank_raw(core);
    fl_rompler_zone_view_t views[FL_V30_MAX_ZONES];
    uint32_t count = 0u, i;
    if (sh == NULL || bk == NULL || bk->zones == NULL) {
        if (sh != NULL) { fl_rompler_sf_set_bank(sh, NULL, 0u); }
        return;
    }
    count = (bk->zone_count > FL_V30_MAX_ZONES) ? FL_V30_MAX_ZONES : bk->zone_count;
    for (i = 0u; i < count; ++i) {
        const fl_sample_zone_t *z = &bk->zones[i];
        memset(&views[i], 0, sizeof(views[i]));
        views[i].pcm = z->pcm;
        views[i].frames = z->frames;
        views[i].sample_rate = z->sample_rate;
        views[i].lo_key = z->lo_key;
        views[i].hi_key = z->hi_key;
        views[i].root_key = z->root_key;
        views[i].lo_vel = z->lo_vel;
        views[i].hi_vel = z->hi_vel;
        views[i].loop_enable = z->loop_enable;
        views[i].loop_start = z->loop_start;
        views[i].loop_end = z->loop_end;
        views[i].tune_cents = z->tune_cents;
    }
    fl_rompler_sf_set_bank(sh, views, count);
}

int fl_engines_load_sf2_and_bind(fl_core_t *core, const uint8_t *data, size_t len)
{
    int n;
    if (core == NULL || data == NULL || len == 0u) { return 0; }
    fl_engines_detach_rompler_bank(core);
    n = fl_core_load_sf2_bank(core, data, len);
    if (n > 0) { fl_v30_bind_rompler_from_core(core); }
    return n;
}

int fl_engines_load_wav_and_bind(fl_core_t *core, const uint8_t *data, size_t len)
{
    int n;
    if (core == NULL || data == NULL || len == 0u) { return 0; }
    fl_engines_detach_rompler_bank(core);
    n = fl_core_load_rompler_wav(core, data, len);
    if (n > 0) { fl_v30_bind_rompler_from_core(core); }
    return n;
}
