/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave INT-5 Performance Layer:
 *  - PARTS play mode (MONO / LAYER / SPLIT / ROUND-ROBIN)
 *  - RST 1-tap baseline track reset + Undo
 *  - WAYPNTS 4-corner bilinear morph + Orbit LFO
 *  - HOLD=FX 16 momentary Punch-In performance FX (zero RT malloc, zero globals). */

#include "fl_core_internal.h"

#include <math.h>
#include <string.h>

#define FL_PF_TAU 6.28318530717958647692f

static const char *const k_punch_names[FL_PUNCH_FX_COUNT] = {
    "STUT 1/8", "STUT 1/16", "TAPE STOP", "HP SWEEP",
    "LP DIVE",  "FREEZE",    "BITCRUSH",  "COMB RING",
    "REV GRN",  "OCT UP",    "SUB DROP",  "PAN TREM",
    "DLY THRW", "CHOR WSH",  "DRIVE PSH", "VINYL BRK"
};

static float pf_clamp01(float v)
{
    if (!isfinite(v)) { return 0.0f; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

void fl_perf_init(fl_core_t *core)
{
    uint32_t t;
    memset(&core->perf, 0, sizeof(core->perf));
    core->perf.parts_mode = (uint8_t)FL_PARTS_LAYER;
    core->perf.split_note = 60u;
    core->perf.parts_layer_mask = 0x01u;
    core->perf.wp_x = 0.0f;
    core->perf.wp_y = 0.0f;
    fl_mutate_config_default(&core->perf.active_mutate_cfg);
    fl_flav_lock_init(&core->perf.flav_lock);
    core->perf.scale_lock_en = 0u;
    core->perf.scale_lock_root = 0u;
    core->perf.scale_lock_id = 0u;
    FL_ATOMIC_INIT(&core->perf.punch_mask, 0u);
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        core->perf.part_split_zone[t] = (t == 0u) ? FL_SPLIT_ZONE_LOW : FL_SPLIT_ZONE_HI;
        core->perf.part_enabled[t] = (t == 0u) ? 1u : 0u;
        core->perf.part_midi_ch[t] = FL_CH_MODE_FOLW;
        core->perf.part_transpose[t] = 0;
        core->perf.part_key_lo[t] = 0u;
        core->perf.part_key_hi[t] = 127u;
        core->perf.draweq_enabled[t] = 1u;
        core->perf.draweq_q[t] = 1.8f;
        FL_ATOMIC_INIT(&core->perf.draweq_dirty[t], 0u);
        fl_core_track_capture_baseline(core, t);
    }
}

/* --------------------------------- v2.3.0 Core-First UX State Extensions -- */
static float pf_clampf(float v, float lo, float hi)
{
    if (!isfinite(v)) { return lo; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

void fl_core_set_mutate_config(fl_core_t *core, const fl_mutate_config_t *cfg)
{
    if (core == NULL || cfg == NULL) { return; }
    core->perf.active_mutate_cfg.group_mask = cfg->group_mask;
    core->perf.active_mutate_cfg.intensity = pf_clampf(cfg->intensity, 0.05f, 1.0f);
    core->perf.active_mutate_cfg.guardrails = cfg->guardrails;
    core->perf.active_mutate_cfg.seed = cfg->seed;
}

void fl_core_get_mutate_config(const fl_core_t *core, fl_mutate_config_t *out_cfg)
{
    if (out_cfg == NULL) { return; }
    if (core == NULL) { fl_mutate_config_default(out_cfg); return; }
    *out_cfg = core->perf.active_mutate_cfg;
}

void fl_core_set_scale_lock(fl_core_t *core, int enabled, uint8_t root_pc, uint8_t scale_id)
{
    if (core == NULL) { return; }
    core->perf.scale_lock_en = enabled ? 1u : 0u;
    core->perf.scale_lock_root = (uint8_t)(root_pc % 12u);
    core->perf.scale_lock_id = scale_id;
}

void fl_core_get_scale_lock(const fl_core_t *core, int *out_en, uint8_t *out_root, uint8_t *out_scale)
{
    if (core == NULL) {
        if (out_en != NULL) { *out_en = 0; }
        if (out_root != NULL) { *out_root = 0u; }
        if (out_scale != NULL) { *out_scale = 0u; }
        return;
    }
    if (out_en != NULL) { *out_en = (int)core->perf.scale_lock_en; }
    if (out_root != NULL) { *out_root = core->perf.scale_lock_root; }
    if (out_scale != NULL) { *out_scale = core->perf.scale_lock_id; }
}

void fl_core_set_draweq_band(fl_core_t *core, uint32_t track_idx, uint32_t band, float gain_db)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || band >= FL_DRAWEQ_BANDS) { return; }
    core->perf.draweq_db[track_idx][band] = pf_clampf(gain_db, -12.0f, 12.0f);
    FL_ATOMIC_STORE(&core->perf.draweq_dirty[track_idx], 1u, FL_MO_RELEASE);
}

float fl_core_get_draweq_band(const fl_core_t *core, uint32_t track_idx, uint32_t band)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS || band >= FL_DRAWEQ_BANDS) { return 0.0f; }
    return core->perf.draweq_db[track_idx][band];
}

void fl_core_set_draweq_q(fl_core_t *core, uint32_t track_idx, float q)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->perf.draweq_q[track_idx] = pf_clampf(q, 0.5f, 8.0f);
    FL_ATOMIC_STORE(&core->perf.draweq_dirty[track_idx], 1u, FL_MO_RELEASE);
}

float fl_core_get_draweq_q(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 1.8f; }
    return core->perf.draweq_q[track_idx];
}

void fl_core_set_draweq_enabled(fl_core_t *core, uint32_t track_idx, int enabled)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->perf.draweq_enabled[track_idx] = enabled ? 1u : 0u;
    FL_ATOMIC_STORE(&core->perf.draweq_dirty[track_idx], 1u, FL_MO_RELEASE);
}

int fl_core_get_draweq_enabled(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    return (int)core->perf.draweq_enabled[track_idx];
}

void fl_core_set_draweq_preset(fl_core_t *core, uint32_t track_idx, uint32_t preset_id)
{
    static const float k_presets[4][FL_DRAWEQ_BANDS] = {
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { -4.0f,-3.5f,-3.0f,-2.5f,-2.0f,-1.5f,-1.0f,-0.5f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f },
        { 3.0f, 2.5f, 2.0f, 1.0f, 0.0f,-1.5f,-3.0f,-4.0f,-4.0f,-2.5f,-1.0f, 0.5f, 1.5f, 2.5f, 3.0f, 3.5f },
        { -6.0f,-5.0f,-3.0f,-1.0f, 0.5f, 1.5f, 2.5f, 3.0f, 3.5f, 3.5f, 2.5f, 1.5f, 0.5f, 0.0f,-1.0f,-2.0f }
    };
    uint32_t b, p = (preset_id < 4u) ? preset_id : 0u;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    for (b = 0u; b < FL_DRAWEQ_BANDS; ++b) {
        core->perf.draweq_db[track_idx][b] = k_presets[p][b];
    }
    FL_ATOMIC_STORE(&core->perf.draweq_dirty[track_idx], 1u, FL_MO_RELEASE);
}

void fl_core_set_preset_fav(fl_core_t *core, uint32_t preset_id, int fav)
{
    uint32_t w, bit;
    if (core == NULL || preset_id >= (FL_FAV_WORDS * 32u)) { return; }
    w = preset_id >> 5u;
    bit = 1u << (preset_id & 31u);
    if (fav) { core->perf.fav_bits[w] |= bit; }
    else { core->perf.fav_bits[w] &= ~bit; }
}

int fl_core_get_preset_fav(const fl_core_t *core, uint32_t preset_id)
{
    if (core == NULL || preset_id >= (FL_FAV_WORDS * 32u)) { return 0; }
    return (core->perf.fav_bits[preset_id >> 5u] & (1u << (preset_id & 31u))) != 0u ? 1 : 0;
}

int fl_core_set_tuning_micro77(fl_core_t *core, uint32_t scale_idx,
                               uint8_t root_note, float ref_a4_hz)
{
    fl_tuning_table_t tbl;
    uint32_t seq;
    if (core == NULL || !fl_micro77_load(&tbl, scale_idx, root_note, ref_a4_hz)) { return 0; }
    seq = FL_ATOMIC_LOAD(&core->tuning_seq, FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->tuning_seq, seq + 1u, FL_MO_RELEASE);
    core->shadow_tuning = tbl;
    FL_ATOMIC_STORE(&core->tuning_seq, seq + 2u, FL_MO_RELEASE);
    return 1;
}

int fl_core_load_tuning_kbm(fl_core_t *core, const char *kbm_text, size_t len)
{
    fl_kbm_map_t kbm;
    uint32_t seq;
    if (core == NULL || !fl_kbm_parse(&kbm, kbm_text, len)) { return 0; }
    seq = FL_ATOMIC_LOAD(&core->tuning_seq, FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->tuning_seq, seq + 1u, FL_MO_RELEASE);
    fl_tuning_apply_kbm(&core->shadow_tuning, &kbm);
    FL_ATOMIC_STORE(&core->tuning_seq, seq + 2u, FL_MO_RELEASE);
    return 1;
}

void fl_core_flav_lock_set_note(fl_core_t *core, uint8_t midi_note, float cutoff_oct,
                                float detune_ct, float pan_off, float gain_db)
{
    fl_flav_lock_entry_t e;
    if (core == NULL) { return; }
    memset(&e, 0, sizeof(e));
    e.cutoff_off_oct = cutoff_oct;
    e.detune_cents = detune_ct;
    e.pan_off = pan_off;
    e.gain_db = gain_db;
    fl_flav_lock_set(&core->perf.flav_lock, midi_note, &e);
    {
        uint32_t t;
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            fl_flav_lock_set(&core->voice_mgr.tracks[t].flav_lock, midi_note, &e);
        }
    }
}

void fl_core_flav_lock_clear_note(fl_core_t *core, uint8_t midi_note)
{
    if (core == NULL) { return; }
    fl_flav_lock_clear(&core->perf.flav_lock, midi_note);
    {
        uint32_t t;
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            fl_flav_lock_clear(&core->voice_mgr.tracks[t].flav_lock, midi_note);
        }
    }
}

static void fl_draweq_update_coeffs_rt(fl_core_t *core)
{
    fl_perf_state_t *pf = &core->perf;
    uint32_t at = core->voice_mgr.active_track;
    float fs = (float)core->sample_rate;
    float q = pf_clampf(pf->draweq_q[at], 0.5f, 8.0f);
    uint32_t b, any = 0u;

    if (pf->draweq_enabled[at] == 0u) {
        pf->draweq_rt_active = 0u;
        return;
    }
    for (b = 0u; b < FL_DRAWEQ_BANDS; ++b) {
        float gdb = pf_clampf(pf->draweq_db[at][b], -12.0f, 12.0f);
        float fc = 31.25f * powf(512.0f, (float)b / (float)(FL_DRAWEQ_BANDS - 1u));
        float A, w0, cs, alpha, a0, inv_a0;
        if (fabsf(gdb) < 0.05f) {
            pf->draweq_b0[b] = 1.0f; pf->draweq_b1[b] = 0.0f; pf->draweq_b2[b] = 0.0f;
            pf->draweq_a1[b] = 0.0f; pf->draweq_a2[b] = 0.0f;
            continue;
        }
        if (fc > fs * 0.45f) { fc = fs * 0.45f; }
        any = 1u;
        A = powf(10.0f, gdb / 40.0f);
        w0 = FL_PF_TAU * fc / fs;
        cs = cosf(w0);
        alpha = sinf(w0) / (2.0f * q);
        a0 = 1.0f + alpha / A;
        inv_a0 = 1.0f / a0;
        pf->draweq_b0[b] = (1.0f + alpha * A) * inv_a0;
        pf->draweq_b1[b] = (-2.0f * cs) * inv_a0;
        pf->draweq_b2[b] = (1.0f - alpha * A) * inv_a0;
        pf->draweq_a1[b] = (-2.0f * cs) * inv_a0;
        pf->draweq_a2[b] = (1.0f - alpha / A) * inv_a0;
    }
    pf->draweq_rt_active = (uint8_t)any;
}

static void fl_draweq_rt_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames)
{
    fl_perf_state_t *pf = &core->perf;
    uint32_t at = core->voice_mgr.active_track;
    uint32_t b, i;
    if (FL_ATOMIC_LOAD(&pf->draweq_dirty[at], FL_MO_ACQUIRE) != 0u) {
        FL_ATOMIC_STORE(&pf->draweq_dirty[at], 0u, FL_MO_RELEASE);
        fl_draweq_update_coeffs_rt(core);
    }
    if (!pf->draweq_rt_active) { return; }
    for (b = 0u; b < FL_DRAWEQ_BANDS; ++b) {
        float b0 = pf->draweq_b0[b], b1 = pf->draweq_b1[b], b2 = pf->draweq_b2[b];
        float a1 = pf->draweq_a1[b], a2 = pf->draweq_a2[b];
        float z1l, z2l, z1r, z2r;
        if (b0 == 1.0f && b1 == 0.0f && b2 == 0.0f) { continue; }
        z1l = pf->draweq_z1[b][0]; z2l = pf->draweq_z2[b][0];
        z1r = pf->draweq_z1[b][1]; z2r = pf->draweq_z2[b][1];
        for (i = 0u; i < frames; ++i) {
            float xl = out_l[i], yl = b0 * xl + z1l;
            float xr = out_r[i], yr = b0 * xr + z1r;
            z1l = b1 * xl - a1 * yl + z2l;
            z2l = b2 * xl - a2 * yl;
            z1r = b1 * xr - a1 * yr + z2r;
            z2r = b2 * xr - a2 * yr;
            out_l[i] = yl; out_r[i] = yr;
        }
        pf->draweq_z1[b][0] = z1l; pf->draweq_z2[b][0] = z2l;
        pf->draweq_z1[b][1] = z1r; pf->draweq_z2[b][1] = z2r;
    }
}

/* ----------------------------------------------------------- PARTS Mode -- */
static void fl_perf_apply_part_bounds(fl_core_t *core, uint32_t t)
{
    uint8_t sp = core->perf.split_note;
    uint8_t lo = core->perf.part_key_lo[t];
    uint8_t hi = core->perf.part_key_hi[t];
    fl_parts_mode_t mode = (fl_parts_mode_t)core->perf.parts_mode;
    uint8_t pm = (uint8_t)mode;
    if (mode == FL_PARTS_SPLIT) {
        uint8_t z = core->perf.part_split_zone[t];
        if (z == FL_SPLIT_ZONE_LOW) {
            lo = 0u;
            hi = (uint8_t)(sp > 0u ? sp - 1u : 0u);
        } else if (z == FL_SPLIT_ZONE_HI) {
            lo = sp;
            hi = 127u;
        } else if (z == FL_SPLIT_ZONE_FULL) {
            lo = 0u;
            hi = 127u;
        } else {
            lo = 127u;
            hi = 0u; /* OFF sentinel inside split */
        }
    }
    core->voice_mgr.tracks[t].part_mode = pm;
    core->voice_mgr.tracks[t].split_zone = core->perf.part_split_zone[t];
    core->voice_mgr.tracks[t].ch_mode = core->perf.part_midi_ch[t];
    core->voice_mgr.tracks[t].transpose = core->perf.part_transpose[t];
    core->voice_mgr.tracks[t].layer_member = (uint8_t)((core->perf.parts_layer_mask >> t) & 1u);
    core->voice_mgr.tracks[t].midi_channel = (core->perf.part_midi_ch[t] >= 1u && core->perf.part_midi_ch[t] <= 16u)
        ? (uint8_t)(core->perf.part_midi_ch[t] - 1u) : (uint8_t)t;
    core->voice_mgr.tracks[t].key_lo = lo;
    core->voice_mgr.tracks[t].key_hi = hi;
}

void fl_core_parts_set_mode(fl_core_t *core, fl_parts_mode_t mode, uint8_t split_note)
{
    uint32_t t;
    if (core == NULL) { return; }
    core->perf.parts_mode = (uint8_t)((uint32_t)mode % (uint32_t)FL_PARTS_COUNT);
    core->perf.split_note = (uint8_t)(split_note & 0x7Fu);
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_perf_apply_part_bounds(core, t);
    }
}

fl_parts_mode_t fl_core_parts_get_mode(const fl_core_t *core)
{
    return core ? (fl_parts_mode_t)core->perf.parts_mode : FL_PARTS_LAYER;
}

uint8_t fl_core_parts_get_split_note(const fl_core_t *core)
{
    return core ? core->perf.split_note : 60u;
}

void fl_core_parts_set_layer_mask(fl_core_t *core, uint8_t mask)
{
    uint32_t t;
    if (core == NULL) { return; }
    if (mask == 0u) { mask = 0x01u; }
    core->perf.parts_layer_mask = mask;
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        fl_perf_apply_part_bounds(core, t);
    }
}

uint8_t fl_core_parts_get_layer_mask(const fl_core_t *core)
{
    return core ? core->perf.parts_layer_mask : 0x01u;
}

void fl_core_parts_set_track_zone(fl_core_t *core, uint32_t track_idx, uint8_t zone)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->perf.part_split_zone[track_idx] = (uint8_t)(zone & 3u);
    fl_perf_apply_part_bounds(core, track_idx);
}

uint8_t fl_core_parts_get_track_zone(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return FL_SPLIT_ZONE_OFF; }
    return core->perf.part_split_zone[track_idx];
}

int fl_core_parts_set_track_enabled(fl_core_t *core, uint32_t track_idx, int enabled)
{
    uint32_t t, on_cnt = 0u, i;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    if (!enabled) {
        for (t = 0u; t < FL_MAX_TRACKS; ++t) {
            if (core->perf.part_enabled[t] != 0u) { on_cnt++; }
        }
        if (on_cnt <= 1u && core->perf.part_enabled[track_idx] != 0u) {
            return 0; /* Enforce MIN 1 PART ON */
        }
        for (i = 0u; i < FL_MAX_VOICES; ++i) {
            fl_voice_t *v = &core->voice_mgr.voices[i];
            if (v->track_idx == (uint8_t)track_idx && v->state == FL_VOICE_ACTIVE) {
                v->state = FL_VOICE_RELEASING;
                fl_env_dadsr_gate_off(&v->env_amp);
                fl_env_dadsr_gate_off(&v->env_mod);
                fl_env_dadsr_gate_off(&v->env_aux);
                fl_env_mseg_gate_off(&v->mseg);
                fl_slope_gen_gate_off(&v->slope_gen);
            }
        }
    }
    core->perf.part_enabled[track_idx] = enabled ? 1u : 0u;
    fl_core_set_track_enabled(core, track_idx, enabled ? 1 : 0);
    return 1;
}

int fl_core_parts_get_track_enabled(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    return (int)core->perf.part_enabled[track_idx];
}

void fl_core_parts_set_track_ch_mode(fl_core_t *core, uint32_t track_idx, uint8_t ch_mode)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    if (ch_mode > FL_CH_MODE_OMNI) { ch_mode = FL_CH_MODE_FOLW; }
    core->perf.part_midi_ch[track_idx] = ch_mode;
    fl_perf_apply_part_bounds(core, track_idx);
}

uint8_t fl_core_parts_get_track_ch_mode(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return FL_CH_MODE_FOLW; }
    return core->perf.part_midi_ch[track_idx];
}

void fl_core_parts_set_track_transpose(fl_core_t *core, uint32_t track_idx, int8_t semis)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    if (semis < -24) { semis = -24; }
    if (semis > 24) { semis = 24; }
    core->perf.part_transpose[track_idx] = semis;
    fl_perf_apply_part_bounds(core, track_idx);
}

int8_t fl_core_parts_get_track_transpose(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0; }
    return core->perf.part_transpose[track_idx];
}

void fl_core_parts_set_track_key_range(fl_core_t *core, uint32_t track_idx, uint8_t lo, uint8_t hi)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    lo &= 0x7Fu;
    hi &= 0x7Fu;
    if (hi < lo) { uint8_t tmp = lo; lo = hi; hi = tmp; }
    core->perf.part_key_lo[track_idx] = lo;
    core->perf.part_key_hi[track_idx] = hi;
    fl_perf_apply_part_bounds(core, track_idx);
}

void fl_core_parts_get_track_key_range(const fl_core_t *core, uint32_t track_idx, uint8_t *out_lo, uint8_t *out_hi)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) {
        if (out_lo != NULL) { *out_lo = 0u; }
        if (out_hi != NULL) { *out_hi = 127u; }
        return;
    }
    if (out_lo != NULL) { *out_lo = core->perf.part_key_lo[track_idx]; }
    if (out_hi != NULL) { *out_hi = core->perf.part_key_hi[track_idx]; }
}

/* ------------------------------------------------- RST 1-Tap + Undo API -- */
void fl_core_set_track_preset_id(fl_core_t *core, uint32_t track_idx, uint32_t preset_id)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->perf.active_preset_id[track_idx] = preset_id;
}

uint32_t fl_core_get_track_preset_id(const fl_core_t *core, uint32_t track_idx)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 0u; }
    return core->perf.active_preset_id[track_idx];
}

void fl_core_track_capture_baseline(fl_core_t *core, uint32_t track_idx)
{
    uint32_t p, sb;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    for (p = 0u; p < (uint32_t)FL_PARAM_COUNT; ++p) {
        core->perf.baseline[track_idx][p] = fl_core_get_track_param(core, track_idx, (fl_param_id_t)p);
    }
    core->perf.baseline_smat[track_idx] = core->trk_shadow[track_idx].smat;
    for (sb = 0u; sb < FL_SEND_BUS_COUNT; ++sb) {
        core->perf.baseline_send[track_idx][sb] = fl_core_get_track_send(core, track_idx, sb);
    }
    core->perf.baseline_preset_id[track_idx] = core->perf.active_preset_id[track_idx];
    core->perf.has_baseline[track_idx] = 1u;
}

int fl_core_track_reset(fl_core_t *core, uint32_t track_idx)
{
    uint32_t p, sb, s;
    if (core == NULL || track_idx >= FL_MAX_TRACKS || !core->perf.has_baseline[track_idx]) { return 0; }
    for (p = 0u; p < (uint32_t)FL_PARAM_COUNT; ++p) {
        core->perf.rst_undo[track_idx][p] = fl_core_get_track_param(core, track_idx, (fl_param_id_t)p);
        fl_core_set_track_param(core, track_idx, (fl_param_id_t)p, core->perf.baseline[track_idx][p]);
    }
    core->perf.rst_undo_smat[track_idx] = core->trk_shadow[track_idx].smat;
    for (s = 0u; s < FL_SMAT_MAX_SLOTS; ++s) {
        const fl_smat_slot_t *sl = &core->perf.baseline_smat[track_idx].slots[s];
        (void)fl_core_set_smat_slot_ex(core, track_idx, s, (fl_mod_src_t)sl->src,
            (fl_mod_dst_t)sl->dst, (fl_mod_src_t)sl->via_src, sl->amount,
            (fl_mod_curve_t)sl->curve, (fl_mod_polarity_t)sl->polarity, sl->bypass);
    }
    for (sb = 0u; sb < FL_SEND_BUS_COUNT; ++sb) {
        core->perf.rst_undo_send[track_idx][sb] = fl_core_get_track_send(core, track_idx, sb);
        fl_core_set_track_send(core, track_idx, sb, core->perf.baseline_send[track_idx][sb]);
    }
    core->perf.rst_undo_preset_id[track_idx] = core->perf.active_preset_id[track_idx];
    core->perf.active_preset_id[track_idx] = core->perf.baseline_preset_id[track_idx];
    core->perf.has_rst_undo[track_idx] = 1u;
    return 1;
}

int fl_core_track_reset_undo(fl_core_t *core, uint32_t track_idx)
{
    uint32_t p, sb, s;
    if (core == NULL || track_idx >= FL_MAX_TRACKS || !core->perf.has_rst_undo[track_idx]) { return 0; }
    for (p = 0u; p < (uint32_t)FL_PARAM_COUNT; ++p) {
        fl_core_set_track_param(core, track_idx, (fl_param_id_t)p, core->perf.rst_undo[track_idx][p]);
    }
    for (s = 0u; s < FL_SMAT_MAX_SLOTS; ++s) {
        const fl_smat_slot_t *sl = &core->perf.rst_undo_smat[track_idx].slots[s];
        (void)fl_core_set_smat_slot_ex(core, track_idx, s, (fl_mod_src_t)sl->src,
            (fl_mod_dst_t)sl->dst, (fl_mod_src_t)sl->via_src, sl->amount,
            (fl_mod_curve_t)sl->curve, (fl_mod_polarity_t)sl->polarity, sl->bypass);
    }
    for (sb = 0u; sb < FL_SEND_BUS_COUNT; ++sb) {
        fl_core_set_track_send(core, track_idx, sb, core->perf.rst_undo_send[track_idx][sb]);
    }
    core->perf.active_preset_id[track_idx] = core->perf.rst_undo_preset_id[track_idx];
    core->perf.has_rst_undo[track_idx] = 0u;
    return 1;
}

/* ------------------------------------------- WAYPNTS 4-Corner Morph API -- */
static void fl_perf_apply_waypnts(fl_core_t *core, uint32_t track_idx, float x, float y)
{
    const fl_waypnt_corner_t *c = core->perf.corners[track_idx];
    float w00 = (1.0f - x) * (1.0f - y);
    float w10 = x * (1.0f - y);
    float w01 = (1.0f - x) * y;
    float w11 = x * y;
    uint32_t m;
    if (!c[0].valid || !c[1].valid || !c[2].valid || !c[3].valid) { return; }
    for (m = 0u; m < FL_ENGINE_MACRO_COUNT; ++m) {
        float v = w00 * c[0].macros[m] + w10 * c[1].macros[m] + w01 * c[2].macros[m] + w11 * c[3].macros[m];
        fl_core_set_track_param(core, track_idx, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + m), v);
    }
    fl_core_set_track_param(core, track_idx, FL_PARAM_FILTER_CUTOFF,
        w00 * c[0].cutoff_hz + w10 * c[1].cutoff_hz + w01 * c[2].cutoff_hz + w11 * c[3].cutoff_hz);
    fl_core_set_track_param(core, track_idx, FL_PARAM_FILTER_RESO,
        w00 * c[0].reso + w10 * c[1].reso + w01 * c[2].reso + w11 * c[3].reso);
    fl_core_set_track_param(core, track_idx, FL_PARAM_FX_MIX,
        w00 * c[0].fx_mix + w10 * c[1].fx_mix + w01 * c[2].fx_mix + w11 * c[3].fx_mix);
}

void fl_core_waypnts_capture(fl_core_t *core, uint32_t track_idx, uint32_t corner_idx)
{
    fl_waypnt_corner_t *dst;
    uint32_t m;
    if (core == NULL || track_idx >= FL_MAX_TRACKS || corner_idx >= FL_WAYPNT_CORNERS) { return; }
    dst = &core->perf.corners[track_idx][corner_idx];
    for (m = 0u; m < FL_ENGINE_MACRO_COUNT; ++m) {
        dst->macros[m] = fl_core_get_track_param(core, track_idx, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + m));
    }
    dst->cutoff_hz = fl_core_get_track_param(core, track_idx, FL_PARAM_FILTER_CUTOFF);
    dst->reso = fl_core_get_track_param(core, track_idx, FL_PARAM_FILTER_RESO);
    dst->fx_mix = fl_core_get_track_param(core, track_idx, FL_PARAM_FX_MIX);
    dst->valid = 1u;
}

void fl_core_waypnts_set_xy(fl_core_t *core, uint32_t track_idx, float x_01, float y_01)
{
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    core->perf.wp_x = pf_clamp01(x_01);
    core->perf.wp_y = pf_clamp01(y_01);
    fl_perf_apply_waypnts(core, track_idx, core->perf.wp_x, core->perf.wp_y);
}

void fl_core_waypnts_set_orbit(fl_core_t *core, uint32_t track_idx, float rate_hz, float depth_01)
{
    (void)track_idx;
    if (core == NULL) { return; }
    core->perf.orbit_rate_hz = isfinite(rate_hz) ? (rate_hz < 0.0f ? 0.0f : (rate_hz > 10.0f ? 10.0f : rate_hz)) : 0.0f;
    core->perf.orbit_depth = pf_clamp01(depth_01);
}

void fl_core_waypnts_get_xy(const fl_core_t *core, float *out_x, float *out_y)
{
    if (core == NULL) { return; }
    if (out_x != NULL) { *out_x = core->perf.wp_x; }
    if (out_y != NULL) { *out_y = core->perf.wp_y; }
}

/* ------------------------------------------- HOLD=FX 16 Punch-In FX API -- */
void fl_core_punch_fx_press(fl_core_t *core, uint32_t slot)
{
    uint32_t cur;
    if (core == NULL || slot >= FL_PUNCH_FX_COUNT) { return; }
    cur = FL_ATOMIC_LOAD(&core->perf.punch_mask, FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->perf.punch_mask, cur | (1u << slot), FL_MO_RELEASE);
}

void fl_core_punch_fx_release(fl_core_t *core, uint32_t slot)
{
    uint32_t cur;
    if (core == NULL || slot >= FL_PUNCH_FX_COUNT) { return; }
    cur = FL_ATOMIC_LOAD(&core->perf.punch_mask, FL_MO_RELAXED);
    FL_ATOMIC_STORE(&core->perf.punch_mask, cur & ~(1u << slot), FL_MO_RELEASE);
}

uint32_t fl_core_punch_fx_mask(const fl_core_t *core)
{
    if (core == NULL) { return 0u; }
    return FL_ATOMIC_LOAD(&((fl_core_t *)core)->perf.punch_mask, FL_MO_ACQUIRE);
}

const char *fl_core_punch_fx_name(uint32_t slot)
{
    return (slot < FL_PUNCH_FX_COUNT) ? k_punch_names[slot] : "FX";
}

/* ----------------------------------------- RT Punch-In FX Audio Process -- */
void fl_perf_rt_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames)
{
    fl_perf_state_t *pf = &core->perf;
    uint32_t mask = FL_ATOMIC_LOAD(&pf->punch_mask, FL_MO_ACQUIRE);
    float target = (mask != 0u) ? 1.0f : 0.0f;
    float fs = (float)core->sample_rate;
    uint32_t i;

    if (pf->orbit_depth > 0.001f && pf->orbit_rate_hz > 0.001f) {
        pf->orbit_phase += ((double)pf->orbit_rate_hz * (double)frames) / core->sample_rate;
        if (pf->orbit_phase >= 1.0) { pf->orbit_phase -= floor(pf->orbit_phase); }
    }

    fl_draweq_rt_process(core, out_l, out_r, frames);

    if (mask == 0u && pf->punch_mix < 0.001f) {
        pf->stutter_captured = 0u;
        return;
    }

    for (i = 0u; i < frames; ++i) {
        float l = out_l[i];
        float r = out_r[i];
        float wl = l, wr = r;
        pf->punch_mix += (target - pf->punch_mix) * 0.015f;
        pf->punch_phase += 1.0f / fs;
        if (pf->punch_phase > 100.0f) { pf->punch_phase -= 100.0f; }

        pf->stutter_buf[0][pf->stutter_wp] = l;
        pf->stutter_buf[1][pf->stutter_wp] = r;
        pf->stutter_wp = (pf->stutter_wp + 1u) & 8191u;

        if ((mask & (1u << 0)) || (mask & (1u << 1))) {
            uint32_t loop_len = (mask & (1u << 1)) ? 2048u : 4096u;
            uint32_t rp = (pf->stutter_wp + 8192u - (pf->stutter_rp % loop_len) - 1u) & 8191u;
            wl = pf->stutter_buf[0][rp];
            wr = pf->stutter_buf[1][rp];
            pf->stutter_rp = (pf->stutter_rp + 1u) % loop_len;
        }
        if (mask & (1u << 2)) { /* Tape stop drop */
            float g = pf_clamp01(1.0f - pf->punch_mix * 0.92f);
            wl *= g; wr *= g;
        }
        if (mask & (1u << 3)) { /* HP sweep */
            pf->punch_hp[0] += 0.25f * (wl - pf->punch_hp[0]);
            pf->punch_hp[1] += 0.25f * (wr - pf->punch_hp[1]);
            wl -= pf->punch_hp[0]; wr -= pf->punch_hp[1];
        }
        if (mask & (1u << 4)) { /* LP dive */
            pf->punch_lp[0] += 0.06f * (wl - pf->punch_lp[0]);
            pf->punch_lp[1] += 0.06f * (wr - pf->punch_lp[1]);
            wl = pf->punch_lp[0]; wr = pf->punch_lp[1];
        }
        if (mask & (1u << 6)) { /* Bitcrush */
            wl = floorf(wl * 6.0f + 0.5f) / 6.0f;
            wr = floorf(wr * 6.0f + 0.5f) / 6.0f;
        }
        if (mask & (1u << 7)) { /* Comb ring */
            float rm = sinf(FL_PF_TAU * 220.0f * pf->punch_phase);
            wl *= rm; wr *= rm;
        }
        if (mask & (1u << 11)) { /* Pan trem */
            float p = 0.5f + 0.5f * sinf(FL_PF_TAU * 8.0f * pf->punch_phase);
            wl *= p; wr *= (1.0f - p);
        }
        if (mask & (1u << 14)) { /* Drive push */
            wl = tanhf(wl * 3.5f);
            wr = tanhf(wr * 3.5f);
        }
        if (mask & (1u << 5) || mask & (1u << 8) || mask & (1u << 9) || mask & (1u << 10) ||
            mask & (1u << 12) || mask & (1u << 13) || mask & (1u << 15)) {
            uint32_t dly = (mask & (1u << 12)) ? 4096u : ((mask & (1u << 13)) ? 640u : 1536u);
            uint32_t rp = (pf->stutter_wp + 8192u - dly) & 8191u;
            wl = 0.55f * wl + 0.55f * pf->stutter_buf[0][rp];
            wr = 0.55f * wr + 0.55f * pf->stutter_buf[1][rp];
        }
        out_l[i] = l + pf->punch_mix * (wl - l);
        out_r[i] = r + pf->punch_mix * (wr - r);
    }
}

void fl_core_set_track_preset_trim(fl_core_t *core, uint32_t track_idx, float trim_gain)
{
    float g;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return; }
    g = isfinite(trim_gain) ? trim_gain : 1.0f;
    if (g < 0.10f) { g = 0.10f; }
    if (g > 4.00f) { g = 4.00f; }
    FL_ATOMIC_STORE(&core->voice_mgr.tracks[track_idx].preset_trim_bits, fl_f2u(g), FL_MO_RELEASE);
}

float fl_core_get_track_preset_trim(const fl_core_t *core, uint32_t track_idx)
{
    uint32_t bits;
    if (core == NULL || track_idx >= FL_MAX_TRACKS) { return 1.0f; }
    bits = FL_ATOMIC_LOAD(&core->voice_mgr.tracks[track_idx].preset_trim_bits, FL_MO_ACQUIRE);
    return (bits != 0u) ? fl_u2f(bits) : 1.0f;
}

void fl_core_control_all_capture(fl_core_t *core)
{
    uint32_t t, p;
    if (core == NULL) { return; }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        for (p = 0u; p < (uint32_t)FL_PARAM_COUNT; ++p) {
            core->perf.ctrl_all_snap[t][p] = fl_core_get_track_param(core, t, (fl_param_id_t)p);
        }
    }
    core->perf.ctrl_all_valid = 1u;
}

void fl_core_control_all_apply_offset(fl_core_t *core, fl_param_id_t id, float delta_norm)
{
    const fl_param_desc_t *desc = fl_param_get_desc(id);
    uint32_t t;
    float span;
    if (core == NULL || desc == NULL || !isfinite(delta_norm)) { return; }
    span = desc->max_val - desc->min_val;
    if (span <= 0.0f) { return; }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        float base = core->perf.ctrl_all_valid ? core->perf.ctrl_all_snap[t][id]
                                               : fl_core_get_track_param(core, t, id);
        float next = fl_param_sanitize(id, base + delta_norm * span);
        fl_core_set_track_param(core, t, id, next);
    }
}

void fl_core_control_all_restore(fl_core_t *core)
{
    uint32_t t, p;
    if (core == NULL || !core->perf.ctrl_all_valid) { return; }
    for (t = 0u; t < FL_MAX_TRACKS; ++t) {
        for (p = 0u; p < (uint32_t)FL_PARAM_COUNT; ++p) {
            if ((fl_param_id_t)p == FL_PARAM_MASTER_GAIN) { continue; }
            fl_core_set_track_param(core, t, (fl_param_id_t)p, core->perf.ctrl_all_snap[t][p]);
        }
    }
}
