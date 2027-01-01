/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room Macro Arranger lifecycle, GTTM forms, PCFG/Tonnetz harmony,
 * SPEAC tension arcs, and Eigenfeldt-Pasquier 8-track role allocation. */

#include "fl_macro_arranger_internal.h"
#include "fl_gen_internal.h"
#include "fl_v2/fl_gen_editor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t arr_rng(uint32_t *s)
{
    uint32_t x = (*s != 0u) ? *s : 0x51A7BEEFu;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static float arr_clampf(float v, float lo, float hi, float fb)
{
    if (!isfinite(v)) { return fb; }
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static uint32_t arr_steps_per_bar(const fl_arr_section_t *sec)
{
    uint32_t num = (sec->time_num >= 1u && sec->time_num <= 16u) ? (uint32_t)sec->time_num : 4u;
    uint32_t den = (sec->time_den == 2u || sec->time_den == 4u ||
                    sec->time_den == 8u || sec->time_den == 16u) ? (uint32_t)sec->time_den : 4u;
    uint32_t steps = (num * 16u) / den;
    if (steps < 4u) { steps = 4u; }
    if (steps > FL_ARR_STEPS_PER_SEC) { steps = FL_ARR_STEPS_PER_SEC; }
    return steps;
}

const char *fl_arr_speac_name(fl_arr_speac_t speac)
{
    static const char *const k_names[FL_ARR_SPEAC_COUNT] = {
        "STMT", "EXT", "ANT", "CLMX", "CONS"
    };
    if ((int)speac < 0 || (uint32_t)speac >= (uint32_t)FL_ARR_SPEAC_COUNT) {
        return "STMT";
    }
    return k_names[(uint32_t)speac];
}

const char *fl_arr_form_name(fl_arr_form_preset_t form)
{
    static const char *const k_names[FL_ARR_FORM_COUNT] = {
        "AB", "ABA", "AABA", "ABAC", "RONDO", "SONATA", "BUILD", "CUSTOM"
    };
    if ((int)form < 0 || (uint32_t)form >= (uint32_t)FL_ARR_FORM_COUNT) {
        return "CUSTOM";
    }
    return k_names[(uint32_t)form];
}

float fl_arr_eval_tension(const fl_arr_section_t *sec, float u_01)
{
    float u = arr_clampf(u_01, 0.0f, 1.0f, 0.0f);
    float s, p, e, val;
    if (sec == NULL) { return 0.5f; }
    s = arr_clampf(sec->tension_start, 0.0f, 1.0f, 0.3f);
    p = arr_clampf(sec->tension_peak, 0.0f, 1.0f, 0.8f);
    e = arr_clampf(sec->tension_end, 0.0f, 1.0f, 0.5f);
    switch (sec->tension_curve) {
    case FL_ARR_CURVE_ARCH:
        val = (u < 0.5f) ? (s + (p - s) * (u * 2.0f))
                         : (p + (e - p) * ((u - 0.5f) * 2.0f));
        break;
    case FL_ARR_CURVE_RAMP_UP:
        val = s + (p - s) * (u * u);
        break;
    case FL_ARR_CURVE_RAMP_DOWN:
        val = p + (e - p) * u;
        break;
    case FL_ARR_CURVE_WAVE:
        val = 0.5f * (s + e) + 0.5f * (p - 0.5f * (s + e)) *
              sinf(u * 6.28318530718f);
        break;
    case FL_ARR_CURVE_LINEAR:
    default:
        val = s + (e - s) * u;
        break;
    }
    return arr_clampf(val, 0.0f, 1.0f, 0.5f);
}

float fl_arr_eval_bpm(const fl_arr_section_t *sec, float u_01)
{
    float u = arr_clampf(u_01, 0.0f, 1.0f, 0.0f);
    float b0, b1;
    if (sec == NULL) { return 120.0f; }
    b0 = arr_clampf(sec->bpm, 20.0f, 300.0f, 120.0f);
    if (sec->tempo_mode == (uint8_t)FL_ARR_TEMPO_LINEAR_RAMP) {
        b1 = arr_clampf(sec->bpm_end, 20.0f, 300.0f, b0);
        return b0 + (b1 - b0) * u;
    }
    return b0;
}

void fl_arr_section_default(fl_arr_section_t *sec, const char *name,
                            fl_arr_speac_t speac, uint16_t bars, uint32_t seed)
{
    static const uint8_t k_default_algos[8] = {
        (uint8_t)FL_GEN_ALGO_AKSAK,
        (uint8_t)FL_GEN_ALGO_WITEK,
        (uint8_t)FL_GEN_ALGO_CHORD_COND,
        (uint8_t)FL_GEN_ALGO_PCFG,
        (uint8_t)FL_GEN_ALGO_TONNETZ_MACRO,
        (uint8_t)FL_GEN_ALGO_VOSS1F,
        (uint8_t)FL_GEN_ALGO_HILBR,
        (uint8_t)FL_GEN_ALGO_ORACL
    };
    static const int8_t k_default_oct[8] = { -2, -1, 0, 0, 1, 1, 0, 2 };
    uint32_t t;
    if (sec == NULL) { return; }
    memset(sec, 0, sizeof(*sec));
    if (name != NULL) {
        (void)snprintf(sec->name, FL_ARR_NAME_LEN, "%s", name);
    } else {
        (void)snprintf(sec->name, FL_ARR_NAME_LEN, "SEC");
    }
    sec->speac = speac;
    sec->bars = (uint16_t)((bars >= 1u && bars <= FL_ARR_MAX_BARS_PER_SEC) ? bars : 4u);
    sec->time_num = 4u;
    sec->time_den = 4u;
    sec->aksak_mode = 0u;
    sec->tempo_mode = (uint8_t)FL_ARR_TEMPO_STEP;
    sec->bpm = 120.0f;
    sec->bpm_end = 120.0f;
    sec->chords_per_bar = 1u;
    sec->use_tonnetz = 1u;
    sec->auto_fill = 1u;
    sec->root_pc = 0u;
    sec->scale = FL_GEN_SCALE_MINOR_NATURAL;
    sec->seed = seed;

    /* Eigenfeldt-Pasquier role-aware density masks (invariant: >= 1 active track) */
    switch (speac) {
    case FL_ARR_SPEAC_STMT:
        sec->tension_start = 0.25f; sec->tension_peak = 0.45f; sec->tension_end = 0.40f;
        sec->tension_curve = FL_ARR_CURVE_LINEAR;
        sec->track_mask = 0x17u; /* T0, T1, T2, T4 */
        break;
    case FL_ARR_SPEAC_EXT:
        sec->tension_start = 0.40f; sec->tension_peak = 0.65f; sec->tension_end = 0.55f;
        sec->tension_curve = FL_ARR_CURVE_ARCH;
        sec->track_mask = 0x3Fu;
        break;
    case FL_ARR_SPEAC_ANT:
        sec->tension_start = 0.45f; sec->tension_peak = 0.85f; sec->tension_end = 0.82f;
        sec->tension_curve = FL_ARR_CURVE_RAMP_UP;
        sec->track_mask = 0x7Fu;
        break;
    case FL_ARR_SPEAC_CLMX:
        sec->tension_start = 0.82f; sec->tension_peak = 1.00f; sec->tension_end = 0.90f;
        sec->tension_curve = FL_ARR_CURVE_WAVE;
        sec->track_mask = 0xFFu;
        break;
    case FL_ARR_SPEAC_CONS:
    default:
        sec->tension_start = 0.70f; sec->tension_peak = 0.55f; sec->tension_end = 0.20f;
        sec->tension_curve = FL_ARR_CURVE_RAMP_DOWN;
        sec->track_mask = 0x1Fu;
        break;
    }
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        sec->track_algos[t] = k_default_algos[t];
        sec->track_octaves[t] = k_default_oct[t];
    }
}

fl_macro_arranger_t *fl_macro_arranger_create(double sample_rate, uint32_t seed)
{
    fl_macro_arranger_t *arr = (fl_macro_arranger_t *)calloc(1u, sizeof(*arr));
    if (arr == NULL) { return NULL; }
    arr->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    fl_macro_arranger_reset(arr, seed);
    return arr;
}

void fl_macro_arranger_destroy(fl_macro_arranger_t *arr)
{
    free(arr);
}

void fl_macro_arranger_reset(fl_macro_arranger_t *arr, uint32_t seed)
{
    if (arr == NULL) { return; }
    arr->seed = seed != 0u ? seed : 0xF1A20001u;
    arr->playing = 0u;
    arr->auto_fill_active = 0u;
    arr->cur_section = 0u;
    arr->cur_bar_in_sec = 0u;
    arr->cur_step_in_bar = 0u;
    arr->total_bar_pos = 0u;
    arr->step_accum_samples = 0.0;
    arr->sample_pos = 0u;
    arr->cur_bpm = 120.0f;
    arr->cur_tension = 0.3f;
    memset(arr->pending_offs, 0, sizeof(arr->pending_offs));
    (void)fl_macro_arranger_load_form_preset(arr, FL_ARR_FORM_AABA, 120.0f, 0u,
                                             FL_GEN_SCALE_MINOR_NATURAL, arr->seed);
}

int fl_macro_arranger_load_form_preset(fl_macro_arranger_t *arr,
                                       fl_arr_form_preset_t form,
                                       float base_bpm, uint8_t root_pc,
                                       fl_gen_scale_t scale, uint32_t seed)
{
    typedef struct sec_tmpl {
        const char *name;
        fl_arr_speac_t speac;
        uint16_t bars;
        uint8_t time_num;
        uint8_t time_den;
        float bpm_mul;
    } sec_tmpl_t;
    static const sec_tmpl_t k_ab[2] = {
        { "A:STMT", FL_ARR_SPEAC_STMT, 8u, 4u, 4u, 1.0f },
        { "B:CLMX", FL_ARR_SPEAC_CLMX, 8u, 4u, 4u, 1.0f }
    };
    static const sec_tmpl_t k_aba[3] = {
        { "A:INTRO", FL_ARR_SPEAC_STMT, 8u, 4u, 4u, 1.0f },
        { "B:DEV",   FL_ARR_SPEAC_CLMX, 8u, 4u, 4u, 1.0f },
        { "A':OUT",  FL_ARR_SPEAC_CONS, 8u, 4u, 4u, 1.0f }
    };
    static const sec_tmpl_t k_aaba[4] = {
        { "A1:STMT", FL_ARR_SPEAC_STMT, 4u, 4u, 4u, 1.0f },
        { "A2:EXT",  FL_ARR_SPEAC_EXT,  4u, 4u, 4u, 1.0f },
        { "B:BRDG",  FL_ARR_SPEAC_ANT,  4u, 4u, 4u, 1.05f },
        { "A3:CONS", FL_ARR_SPEAC_CONS, 4u, 4u, 4u, 1.0f }
    };
    static const sec_tmpl_t k_abac[4] = {
        { "A1", FL_ARR_SPEAC_STMT, 4u, 4u, 4u, 1.0f },
        { "B",  FL_ARR_SPEAC_EXT,  4u, 4u, 4u, 1.0f },
        { "A2", FL_ARR_SPEAC_ANT,  4u, 4u, 4u, 1.0f },
        { "C",  FL_ARR_SPEAC_CLMX, 8u, 7u, 8u, 1.0f }
    };
    static const sec_tmpl_t k_rondo[5] = {
        { "A1:THM", FL_ARR_SPEAC_STMT, 4u, 4u, 4u, 1.0f },
        { "B:EP1",  FL_ARR_SPEAC_EXT,  4u, 4u, 4u, 1.0f },
        { "A2:THM", FL_ARR_SPEAC_STMT, 4u, 4u, 4u, 1.0f },
        { "C:EP2",  FL_ARR_SPEAC_CLMX, 4u, 5u, 4u, 1.08f },
        { "A3:COD", FL_ARR_SPEAC_CONS, 4u, 4u, 4u, 1.0f }
    };
    static const sec_tmpl_t k_sonata[4] = {
        { "EXP",   FL_ARR_SPEAC_STMT, 8u, 4u, 4u, 1.0f },
        { "DEV",   FL_ARR_SPEAC_ANT,  8u, 3u, 4u, 1.06f },
        { "RECAP", FL_ARR_SPEAC_CLMX, 8u, 4u, 4u, 1.0f },
        { "CODA",  FL_ARR_SPEAC_CONS, 4u, 4u, 4u, 0.94f }
    };
    static const sec_tmpl_t k_build[6] = {
        { "INTRO", FL_ARR_SPEAC_STMT, 4u, 4u, 4u, 0.95f },
        { "PULSE", FL_ARR_SPEAC_EXT,  4u, 4u, 4u, 1.0f },
        { "RISE",  FL_ARR_SPEAC_ANT,  4u, 4u, 4u, 1.04f },
        { "PEAK",  FL_ARR_SPEAC_CLMX, 8u, 4u, 4u, 1.10f },
        { "BREAK", FL_ARR_SPEAC_ANT,  4u, 7u, 8u, 0.96f },
        { "OUTRO", FL_ARR_SPEAC_CONS, 4u, 4u, 4u, 0.90f }
    };
    const sec_tmpl_t *tbl = k_aaba;
    uint32_t cnt = 4u, i;
    float bpm = arr_clampf(base_bpm, 20.0f, 300.0f, 120.0f);

    if (arr == NULL) { return 0; }
    switch (form) {
    case FL_ARR_FORM_AB:          tbl = k_ab; cnt = 2u; break;
    case FL_ARR_FORM_ABA:         tbl = k_aba; cnt = 3u; break;
    case FL_ARR_FORM_AABA:        tbl = k_aaba; cnt = 4u; break;
    case FL_ARR_FORM_ABAC:        tbl = k_abac; cnt = 4u; break;
    case FL_ARR_FORM_RONDO_ABACA: tbl = k_rondo; cnt = 5u; break;
    case FL_ARR_FORM_SONATA:      tbl = k_sonata; cnt = 4u; break;
    case FL_ARR_FORM_PROG_BUILD:  tbl = k_build; cnt = 6u; break;
    default:                      tbl = k_aaba; cnt = 4u; break;
    }

    arr->form_preset = form;
    arr->section_count = (uint8_t)cnt;
    arr->seed = seed;
    for (i = 0u; i < cnt; ++i) {
        fl_arr_section_t *s = &arr->sections[i];
        fl_arr_section_default(s, tbl[i].name, tbl[i].speac, tbl[i].bars,
                               seed ^ (i * 0x9E3779B9u + 13u));
        s->time_num = tbl[i].time_num;
        s->time_den = tbl[i].time_den;
        s->bpm = arr_clampf(bpm * tbl[i].bpm_mul, 20.0f, 300.0f, bpm);
        s->bpm_end = (i + 1u < cnt)
            ? arr_clampf(bpm * tbl[i + 1u].bpm_mul, 20.0f, 300.0f, s->bpm) : s->bpm;
        s->tempo_mode = (fabsf(s->bpm_end - s->bpm) > 0.5f)
            ? (uint8_t)FL_ARR_TEMPO_LINEAR_RAMP : (uint8_t)FL_ARR_TEMPO_STEP;
        s->root_pc = (uint8_t)((root_pc + (tbl[i].speac == FL_ARR_SPEAC_ANT ? 5u : 0u)) % 12u);
        s->scale = scale;
    }
    arr->cur_section = 0u;
    arr->cur_bar_in_sec = 0u;
    arr->cur_step_in_bar = 0u;
    arr->total_bar_pos = 0u;
    arr->cur_bpm = arr->sections[0].bpm;
    arr->cur_tension = arr->sections[0].tension_start;
    return fl_macro_arranger_compose(arr);
}

int fl_macro_arranger_parse_blueprint(fl_macro_arranger_t *arr,
                                      const char *blueprint,
                                      float base_bpm, uint8_t root_pc,
                                      fl_gen_scale_t scale, uint32_t seed)
{
    fl_form_token_t toks[FL_ARR_MAX_SECTIONS];
    uint32_t n, i;
    uint8_t fid = 0u;
    if (arr == NULL || blueprint == NULL || blueprint[0] == '\0') {
        return 0;
    }
    n = fl_gedit_parse_form_ext(blueprint, (uint32_t)strlen(blueprint),
                                toks, FL_ARR_MAX_SECTIONS, &fid);
    if (n == 0u) {
        return 0;
    }
    arr->form_preset = FL_ARR_FORM_CUSTOM;
    arr->section_count = (uint8_t)n;
    arr->seed = seed;
    for (i = 0u; i < n; ++i) {
        char label[FL_ARR_NAME_LEN];
        fl_arr_speac_t sp;
        fl_arr_section_t *s = &arr->sections[i];
        (void)snprintf(label, sizeof(label), "%c%s:%u",
                       toks[i].letter, toks[i].prime ? "'" : "", (unsigned)toks[i].bars);
        if (i == 0u) { sp = FL_ARR_SPEAC_STMT; }
        else if (i + 1u == n) { sp = FL_ARR_SPEAC_CONS; }
        else if (toks[i].letter == 'B') { sp = FL_ARR_SPEAC_EXT; }
        else if (toks[i].letter == 'C') { sp = FL_ARR_SPEAC_CLMX; }
        else { sp = FL_ARR_SPEAC_ANT; }
        fl_arr_section_default(s, label, sp, (uint16_t)toks[i].bars,
                               seed ^ ((uint32_t)toks[i].letter * 131u + i * 17u));
        s->bpm = arr_clampf(base_bpm, 20.0f, 300.0f, 120.0f);
        s->bpm_end = s->bpm;
        s->root_pc = (uint8_t)(root_pc % 12u);
        s->scale = scale;
    }
    arr->cur_section = 0u;
    arr->cur_bar_in_sec = 0u;
    arr->cur_step_in_bar = 0u;
    arr->total_bar_pos = 0u;
    return fl_macro_arranger_compose(arr);
}

int fl_macro_arranger_set_section(fl_macro_arranger_t *arr, uint32_t idx,
                                  const fl_arr_section_t *sec)
{
    fl_arr_section_t clean;
    if (arr == NULL || sec == NULL || idx >= FL_ARR_MAX_SECTIONS) { return 0; }
    clean = *sec;
    clean.name[FL_ARR_NAME_LEN - 1u] = '\0';
    if (clean.bars < 1u || clean.bars > FL_ARR_MAX_BARS_PER_SEC) { clean.bars = 4u; }
    if (clean.time_num < 1u || clean.time_num > 16u) { clean.time_num = 4u; }
    if (clean.time_den != 2u && clean.time_den != 4u &&
        clean.time_den != 8u && clean.time_den != 16u) { clean.time_den = 4u; }
    if (clean.aksak_mode >= (uint8_t)FL_AKSAK_COUNT) { clean.aksak_mode = 0u; }
    clean.bpm = arr_clampf(clean.bpm, 20.0f, 300.0f, 120.0f);
    clean.bpm_end = arr_clampf(clean.bpm_end, 20.0f, 300.0f, clean.bpm);
    clean.tension_start = arr_clampf(clean.tension_start, 0.0f, 1.0f, 0.3f);
    clean.tension_peak = arr_clampf(clean.tension_peak, 0.0f, 1.0f, 0.8f);
    clean.tension_end = arr_clampf(clean.tension_end, 0.0f, 1.0f, 0.5f);
    if (clean.chords_per_bar < 1u || clean.chords_per_bar > 4u) { clean.chords_per_bar = 1u; }
    if (clean.track_mask == 0u) { clean.track_mask = 0x01u; } /* Eigenfeldt-Pasquier invariant */
    arr->sections[idx] = clean;
    if (idx + 1u > (uint32_t)arr->section_count) {
        arr->section_count = (uint8_t)(idx + 1u);
    }
    return 1;
}

int fl_macro_arranger_get_section(const fl_macro_arranger_t *arr, uint32_t idx,
                                  fl_arr_section_t *out_sec)
{
    if (arr == NULL || out_sec == NULL || idx >= (uint32_t)arr->section_count) { return 0; }
    *out_sec = arr->sections[idx];
    return 1;
}

uint32_t fl_macro_arranger_section_count(const fl_macro_arranger_t *arr)
{
    return (arr != NULL) ? (uint32_t)arr->section_count : 0u;
}

uint32_t fl_macro_arranger_total_bars(const fl_macro_arranger_t *arr)
{
    uint32_t i, total = 0u;
    if (arr == NULL) { return 0u; }
    for (i = 0u; i < (uint32_t)arr->section_count; ++i) {
        total += (uint32_t)arr->sections[i].bars;
    }
    return total;
}

int fl_macro_arranger_compose(fl_macro_arranger_t *arr)
{
    uint32_t s, t, step, ci;
    if (arr == NULL || arr->section_count == 0u) { return 0; }
    for (s = 0u; s < (uint32_t)arr->section_count; ++s) {
        const fl_arr_section_t *sec = &arr->sections[s];
        fl_arr_compiled_sec_t *cs = &arr->compiled[s];
        uint32_t rng = sec->seed ^ (s * 0x27D4EB2Du + 0x99u);
        uint32_t spb = arr_steps_per_bar(sec);
        uint32_t chord_n = 0u;
        fl_triad_t triad;

        memset(cs, 0, sizeof(*cs));
        cs->step_count = (uint8_t)spb;
        /* PCFG harmonic function expansion (Rohrmeier 2011) */
        fl_pcfg_expand(0u, 3u, 28u, &rng, cs->chord_funcs, &chord_n, FL_ARR_MAX_CHORDS);
        if (chord_n == 0u) { cs->chord_funcs[0] = 7u; chord_n = 1u; }
        cs->chord_count = (uint8_t)chord_n;

        /* Realize chords via Neo-Riemannian P/L/R Tonnetz walk (Cohn 1998; Tymoczko 2011) */
        triad.root_pc = (uint8_t)(sec->root_pc % 12u);
        triad.quality = (sec->scale == FL_GEN_SCALE_MAJOR) ? FL_TRIAD_MAJOR : FL_TRIAD_MINOR;
        for (ci = 0u; ci < chord_n; ++ci) {
            static const fl_nr_op_t k_ops[3] = { FL_NR_OP_R, FL_NR_OP_L, FL_NR_OP_P };
            cs->chords[ci] = triad;
            if (sec->use_tonnetz) {
                triad = fl_gen_nr_apply(triad, k_ops[(arr_rng(&rng) + cs->chord_funcs[ci]) % 3u]);
            } else {
                static const uint8_t k_deg_shift[9] = { 0u, 2u, 4u, 2u, 9u, 5u, 7u, 0u, 2u };
                triad.root_pc = (uint8_t)((sec->root_pc + k_deg_shift[cs->chord_funcs[ci] % 9u]) % 12u);
            }
        }

        /* Guarantee >= 1 active track (Eigenfeldt-Pasquier invariant) */
        {
            uint8_t mask = (sec->track_mask != 0u) ? sec->track_mask : 0x01u;
            for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
                uint8_t triad_notes[3];
                if (((mask >> t) & 1u) == 0u) { continue; }
                fl_gen_triad_pitches(cs->chords[0], (uint8_t)(60 + sec->track_octaves[t] * 12), triad_notes);
                for (step = 0u; step < spb; ++step) {
                    float u = (spb > 1u) ? ((float)step / (float)(spb - 1u)) : 0.0f;
                    float ten = fl_arr_eval_tension(sec, u);
                    uint32_t hit_thr = (uint32_t)(28.0f + ten * 62.0f);
                    int fire = 0;
                    if (t == 0u) {
                        fire = (step % 4u == 0u) || (ten > 0.72f && step % 4u == 2u);
                    } else if (t == 1u) {
                        fire = (step % 4u == 2u) || (arr_rng(&rng) % 100u < hit_thr / 2u);
                    } else {
                        fire = ((arr_rng(&rng) % 100u) < hit_thr) &&
                               ((step + t) % (t >= 5u ? 2u : 3u) != 0u || ten > 0.65f);
                    }
                    if (fire) {
                        uint8_t base_n = triad_notes[step % 3u];
                        int32_t pitch = (int32_t)base_n + (int32_t)((step % 4u) == 3u ? 2 : 0);
                        cs->cells[t][step].active = 1u;
                        cs->cells[t][step].note = fl_gen_quantize_note(pitch, (uint8_t)(60u + sec->root_pc), sec->scale);
                        cs->cells[t][step].vel = (uint8_t)(62u + (uint32_t)(ten * 54.0f) + ((step % 4u == 0u) ? 10u : 0u));
                        if (cs->cells[t][step].vel > 127u) { cs->cells[t][step].vel = 127u; }
                        cs->cells[t][step].gate_pct = (uint8_t)(t == 2u ? 82u : 52u);
                    }
                }
            }
        }
    }
    arr->composed = 1u;
    return 1;
}
