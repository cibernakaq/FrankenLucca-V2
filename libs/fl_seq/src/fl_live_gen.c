/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
#include "fl_v2/fl_live_gen.h"

#include <stdio.h>
#include <string.h>

const char *fl_live_gen_role_name(fl_gen_role_t role)
{
    static const char *const k_names[FL_GEN_ROLE_COUNT] = {
        "FREE", "FOL-PITCH", "FOL-CHORD", "FOL-RHYTH"
    };
    return ((uint32_t)role < (uint32_t)FL_GEN_ROLE_COUNT) ? k_names[role] : "FREE";
}

const char *fl_live_gen_archetype_name(fl_gen_archetype_t arch)
{
    static const char *const k_names[FL_GEN_ARCH_COUNT] = {
        "PATTERN", "AMBIENT", "DRONE", "RHYTHMIC", "REPEATER"
    };
    return ((uint32_t)arch < (uint32_t)FL_GEN_ARCH_COUNT) ? k_names[arch] : "PATTERN";
}

void fl_live_gen_init(fl_live_gen_t *lg, uint64_t seed)
{
    static const char *const k_scene_names[FL_LIVE_GEN_SCENES] = {
        "INTRO", "DRIFT", "PULSE", "BLOOM", "TENSION", "PEAK", "BREAK", "OUTRO"
    };
    uint32_t i;
    if (lg == NULL) {
        return;
    }
    memset(lg, 0, sizeof(*lg));
    fl_gen_rules_default(&lg->rules, seed);
    for (i = 0u; i < FL_LIVE_GEN_TRACKS; ++i) {
        fl_live_track_cfg_t *tc = &lg->tracks[i];
        tc->role = (i == 0u) ? (uint8_t)FL_GEN_ROLE_FREE
                 : (i == 1u) ? (uint8_t)FL_GEN_ROLE_FOLLOW_CHORD
                 : (i == 2u) ? (uint8_t)FL_GEN_ROLE_FOLLOW_PITCH
                 : (i == 3u) ? (uint8_t)FL_GEN_ROLE_FOLLOW_RHYTHM
                             : (uint8_t)FL_GEN_ROLE_FREE;
        tc->archetype = (i == 0u) ? (uint8_t)FL_GEN_ARCH_REPEATER
                      : (i == 1u) ? (uint8_t)FL_GEN_ARCH_AMBIENT
                      : (i == 2u) ? (uint8_t)FL_GEN_ARCH_DRONE
                                  : (uint8_t)FL_GEN_ARCH_RHYTHMIC;
        tc->source_track = 0u;
        tc->step_delay = (i == 2u) ? 2u : 0u;
        tc->harmonic_offset = (i == 1u) ? 4 : (i == 2u) ? 7 : 0;
        tc->repeat_bars = 4u;
        tc->mutate_pct = 25u;
        tc->density_pct = (tc->archetype == (uint8_t)FL_GEN_ARCH_DRONE) ? 15u
                        : (tc->archetype == (uint8_t)FL_GEN_ARCH_AMBIENT) ? 25u
                        : (tc->archetype == (uint8_t)FL_GEN_ARCH_RHYTHMIC) ? 55u : 45u;
        tc->last_note = (uint8_t)(48u + (i * 5u) % 24u);
    }
    for (i = 0u; i < FL_LIVE_GEN_SCENES; ++i) {
        fl_live_scene_t *sc = &lg->scenes[i];
        sc->mute_mask = (i == 0u) ? 0xFCu : (i == 7u) ? 0xF8u : 0xF0u;
        sc->density_override = (i == 5u) ? 70u : 0u;
        sc->root_pc = (uint8_t)((i * 5u) % 12u);
        sc->scale_id = (uint8_t)(i == 3u ? 5u : 2u); /* Lydian on BLOOM, Minor otherwise */
        sc->evolve_drift = 0.12f + 0.08f * (float)i;
        (void)snprintf(sc->label, sizeof(sc->label), "%s", k_scene_names[i]);
    }
    lg->active_scene = 0u;
    lg->queued_scene = -1;
}

static uint8_t shift_in_scale(const fl_gen_rules_t *rules, uint8_t base_note, int degree_off, uint32_t track)
{
    int semitones = degree_off + (degree_off > 0 ? 1 : (degree_off < 0 ? -1 : 0));
    int raw = (int)base_note + semitones;
    if (raw < 0) raw = 0;
    if (raw > 127) raw = 127;
    return fl_gen_rules_quantize_note(rules, (uint8_t)raw, track);
}

static void generate_free_track(fl_live_gen_t *lg, fl_seq_t *seq, uint32_t trk, uint32_t len)
{
    fl_live_track_cfg_t *tc = &lg->tracks[trk];
    uint32_t s;
    uint8_t pitch = fl_gen_rules_quantize_note(&lg->rules, tc->last_note, trk);
    fl_seq_clear_track(seq, trk);
    (void)fl_seq_set_track_length(seq, trk, len);

    for (s = 0u; s < len; ++s) {
        fl_seq_step_t st;
        uint32_t r = (uint32_t)(fl_gen_rules_rand(&lg->rules) % 100u);
        int fire = 0;
        memset(&st, 0, sizeof(st));
        st.ratchet = 1u;
        st.probability = 1.0f;

        if (tc->archetype == (uint8_t)FL_GEN_ARCH_DRONE) {
            fire = (s == 0u || (s % 16u == 0u && r < tc->density_pct));
            st.gate_pct = 98u;
            st.velocity = 74u;
            pitch = fl_gen_rules_quantize_note(&lg->rules, (uint8_t)(lg->rules.oct_min[trk] * 12u + lg->rules.root_pc), trk);
        } else if (tc->archetype == (uint8_t)FL_GEN_ARCH_AMBIENT) {
            fire = (r < tc->density_pct);
            st.gate_pct = 90u;
            st.velocity = (uint8_t)(62u + (fl_gen_rules_rand(&lg->rules) % 34u));
            if (fire) pitch = fl_gen_rules_next_pitch(&lg->rules, pitch, trk);
        } else if (tc->archetype == (uint8_t)FL_GEN_ARCH_RHYTHMIC) {
            uint32_t accent = ((s % 4u) == 0u) ? 20u : 0u;
            fire = (r < (tc->density_pct + accent));
            st.gate_pct = 45u;
            st.velocity = (uint8_t)(accent > 0u ? 108u : 78u);
            if (fire) pitch = fl_gen_rules_next_pitch(&lg->rules, pitch, trk);
        } else {
            fire = (r < tc->density_pct);
            st.gate_pct = 65u;
            st.velocity = (uint8_t)(72u + (fl_gen_rules_rand(&lg->rules) % 40u));
            if (fire) pitch = fl_gen_rules_next_pitch(&lg->rules, pitch, trk);
        }

        if (fire) {
            st.active = 1u;
            st.note = pitch;
            (void)fl_seq_set_step(seq, trk, s, &st);
        }
    }
    tc->last_note = pitch;
}

static void generate_follow_track(fl_live_gen_t *lg, fl_seq_t *seq, uint32_t trk, uint32_t len)
{
    fl_live_track_cfg_t *tc = &lg->tracks[trk];
    uint32_t leader = (tc->source_track < FL_SEQ_MAX_TRACKS && tc->source_track != trk) ? tc->source_track : 0u;
    uint32_t s;
    fl_seq_clear_track(seq, trk);
    (void)fl_seq_set_track_length(seq, trk, len);

    for (s = 0u; s < len; ++s) {
        uint32_t src_idx = (s + len - (tc->step_delay % len)) % len;
        fl_seq_step_t lstep;
        fl_seq_step_t dst;
        if (fl_seq_get_step(seq, leader, src_idx, &lstep) == 0 || !lstep.active) {
            continue;
        }
        memset(&dst, 0, sizeof(dst));
        dst.active = 1u;
        dst.ratchet = 1u;
        dst.probability = 1.0f;
        dst.gate_pct = (tc->role == (uint8_t)FL_GEN_ROLE_FOLLOW_CHORD) ? 88u : lstep.gate_pct;
        dst.velocity = (uint8_t)((lstep.velocity * 85u) / 100u);
        if (dst.velocity < 32u) dst.velocity = 32u;

        if (tc->role == (uint8_t)FL_GEN_ROLE_FOLLOW_PITCH) {
            dst.note = shift_in_scale(&lg->rules, lstep.note, tc->harmonic_offset, trk);
        } else if (tc->role == (uint8_t)FL_GEN_ROLE_FOLLOW_CHORD) {
            int tri = (s % 3u == 0u) ? 0 : (s % 3u == 1u) ? 3 : 7;
            dst.note = fl_gen_rules_quantize_note(&lg->rules, (uint8_t)((lstep.note + tri) & 0x7Fu), trk);
        } else {
            /* FOLLOW_RHYTHM: lock triggers to leader, pick own rule-valid bass/pulse pitch. */
            dst.note = fl_gen_rules_next_pitch(&lg->rules, tc->last_note, trk);
            tc->last_note = dst.note;
        }
        (void)fl_seq_set_step(seq, trk, s, &dst);
    }
}

void fl_live_gen_apply_to_seq(fl_live_gen_t *lg, fl_seq_t *seq, uint32_t length_steps)
{
    uint32_t t, len;
    if (lg == NULL || seq == NULL) {
        return;
    }
    len = (length_steps >= 4u && length_steps <= FL_SEQ_MAX_STEPS) ? length_steps : 16u;
    /* Pass 1: FREE leaders */
    for (t = 0u; t < FL_LIVE_GEN_TRACKS; ++t) {
        if (lg->tracks[t].role == (uint8_t)FL_GEN_ROLE_FREE) {
            generate_free_track(lg, seq, t, len);
        }
    }
    /* Pass 2: FOLLOW_* voices react to their leaders */
    for (t = 0u; t < FL_LIVE_GEN_TRACKS; ++t) {
        if (lg->tracks[t].role != (uint8_t)FL_GEN_ROLE_FREE) {
            generate_follow_track(lg, seq, t, len);
        }
    }
}

int fl_live_gen_queue_scene(fl_live_gen_t *lg, uint32_t scene_idx)
{
    if (lg == NULL || scene_idx >= FL_LIVE_GEN_SCENES) {
        return -1;
    }
    lg->queued_scene = (int8_t)scene_idx;
    return 0;
}

static void mutate_repeater_track(fl_live_gen_t *lg, fl_seq_t *seq, uint32_t trk)
{
    fl_live_track_cfg_t *tc = &lg->tracks[trk];
    uint32_t len = seq->tracks[trk].length;
    uint32_t s;
    float eff_pct = (float)tc->mutate_pct * (0.25f + 0.75f * lg->rules.evolve_drift);
    uint32_t threshold = (uint32_t)(eff_pct > 100.0f ? 100.0f : eff_pct);
    if (len == 0u || lg->rules.seed_lock) {
        return;
    }
    for (s = 0u; s < len; ++s) {
        if ((fl_gen_rules_rand(&lg->rules) % 100u) >= threshold) {
            continue;
        }
        fl_seq_step_t st;
        if (fl_seq_get_step(seq, trk, s, &st) != 0 && st.active) {
            st.note = fl_gen_rules_next_pitch(&lg->rules, st.note, trk);
            (void)fl_seq_set_step(seq, trk, s, &st);
        }
    }
}

void fl_live_gen_on_bar(fl_live_gen_t *lg, fl_seq_t *seq)
{
    uint32_t t;
    if (lg == NULL || seq == NULL) {
        return;
    }
    lg->bar_counter++;
    if (lg->queued_scene >= 0 && lg->queued_scene < (int8_t)FL_LIVE_GEN_SCENES) {
        const fl_live_scene_t *sc = &lg->scenes[lg->queued_scene];
        lg->active_scene = (uint8_t)lg->queued_scene;
        lg->queued_scene = -1;
        lg->rules.root_pc = sc->root_pc;
        lg->rules.scale_id = sc->scale_id;
        lg->rules.evolve_drift = sc->evolve_drift;
        for (t = 0u; t < FL_LIVE_GEN_TRACKS; ++t) {
            (void)fl_seq_set_track_mute(seq, t, (sc->mute_mask >> t) & 1u);
            if (sc->density_override > 0u) {
                lg->tracks[t].density_pct = sc->density_override;
            }
        }
    }
    for (t = 0u; t < FL_LIVE_GEN_TRACKS; ++t) {
        fl_live_track_cfg_t *tc = &lg->tracks[t];
        if (tc->archetype == (uint8_t)FL_GEN_ARCH_REPEATER) {
            tc->bars_elapsed++;
            if (tc->repeat_bars > 0u && tc->bars_elapsed >= tc->repeat_bars) {
                tc->bars_elapsed = 0u;
                mutate_repeater_track(lg, seq, t);
            }
        }
    }
}
