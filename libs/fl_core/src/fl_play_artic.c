/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Expressive String & Percussion Playing Techniques implementation (zero globals). */

#include "fl_v2/fl_play_artic.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static const char *const k_artic_names[FL_PLAY_ARTIC_STR_COUNT] = {
    "NORMAL", "PALM MUTE", "HARMONIC", "SLIDE UP", "SLIDE DN",
    "HAMMER-ON", "PULL-OFF", "BEND +2", "VIBRATO", "DEAD NOTE",
    "STRUM DN", "STRUM UP", "RASGUEO", "REPIQUE"
};

static const char *const k_nr_names[FL_PLAY_ARTIC_NR_DIVS] = {
    "OFF", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64"
};

static const float k_nr_beats[FL_PLAY_ARTIC_NR_DIVS] = {
    0.0f, 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 0.5f / 3.0f, 0.125f, 0.0625f
};

void fl_play_artic_default(fl_play_artic_cfg_t *cfg)
{
    if (cfg == NULL) { return; }
    memset(cfg, 0, sizeof(*cfg));
    cfg->string_art = 0u;
    cfg->hh_choke_en = 1u;
    cfg->strike_pos = 0.35f;
}

void fl_play_artic_rt_reset(fl_play_artic_rt_t *rt)
{
    if (rt == NULL) { return; }
    memset(rt, 0, sizeof(*rt));
}

void fl_play_artic_sanitize(fl_play_artic_cfg_t *cfg)
{
    if (cfg == NULL) { return; }
    if (cfg->string_art >= FL_PLAY_ARTIC_STR_COUNT) { cfg->string_art = 0u; }
    cfg->keyswitch_en = cfg->keyswitch_en ? 1u : 0u;
    cfg->at_palm_mute = cfg->at_palm_mute ? 1u : 0u;
    cfg->mw_pinch_hrm = cfg->mw_pinch_hrm ? 1u : 0u;
    if (cfg->note_repeat_div >= FL_PLAY_ARTIC_NR_DIVS) { cfg->note_repeat_div = 0u; }
    cfg->flam_en = cfg->flam_en ? 1u : 0u;
    cfg->hh_choke_en = cfg->hh_choke_en ? 1u : 0u;
    cfg->pad_16lvl_en = cfg->pad_16lvl_en ? 1u : 0u;
    cfg->choke_group &= 3u;
    if (!isfinite(cfg->strike_pos)) { cfg->strike_pos = 0.35f; }
    if (cfg->strike_pos < 0.05f) { cfg->strike_pos = 0.05f; }
    else if (cfg->strike_pos > 0.95f) { cfg->strike_pos = 0.95f; }
}

void fl_play_artic_auto_for_engine(uint32_t engine_id, fl_play_artic_cfg_t *out)
{
    if (out == NULL) { return; }
    fl_play_artic_default(out);
    /* Keep string_art = 0 (NORMAL, unity-gain neutral) so factory preset loudness
     * never shifts; auto-enable expressive controllers by canonical engine ID. */
    switch (engine_id) {
    case 13u: /* PIANO-PM */
    case 15u: /* WIND-BOW */
    case 39u: /* WGUIDE-K */
    case 53u: /* SYMP-SITAR */
    case 64u: /* MI-RINGS */
    case 67u: /* MI-ELEMENTS */
    case 76u: /* STRING-BBD */
        out->at_palm_mute = 1u;
        out->mw_pinch_hrm = 1u;
        break;
    case 14u: /* PLATE-2D */
    case 22u: /* PHISEM */
    case 30u: /* DRUMSYN */
    case 50u: /* MODAL-BAR */
    case 52u: /* MEMBRANE-DR */
    case 70u: /* SLICE */
    case 74u: /* X0X-KIT */
        out->hh_choke_en = 1u;
        out->choke_group = 1u;
        out->strike_pos = 0.35f;
        break;
    default:
        break;
    }
}

const char *fl_play_artic_name(uint32_t art_idx)
{
    if (art_idx >= FL_PLAY_ARTIC_STR_COUNT) { return k_artic_names[0]; }
    return k_artic_names[art_idx];
}

const char *fl_note_repeat_name(uint32_t div_idx)
{
    if (div_idx >= FL_PLAY_ARTIC_NR_DIVS) { return k_nr_names[0]; }
    return k_nr_names[div_idx];
}

uint32_t fl_note_repeat_period_samples(uint32_t div_idx, float bpm, double sample_rate)
{
    double beats, sec, samp;
    if (div_idx == 0u || div_idx >= FL_PLAY_ARTIC_NR_DIVS) { return 0u; }
    if (!isfinite(bpm) || bpm < 20.0f) { bpm = 120.0f; }
    if (bpm > 300.0f) { bpm = 300.0f; }
    if (!isfinite(sample_rate) || sample_rate < 8000.0) { sample_rate = 48000.0; }
    beats = (double)k_nr_beats[div_idx];
    sec = beats * (60.0 / (double)bpm);
    samp = sec * sample_rate;
    if (samp < 64.0) { samp = 64.0; }
    if (samp > (double)(sample_rate * 4.0)) { samp = sample_rate * 4.0; }
    return (uint32_t)(samp + 0.5);
}
