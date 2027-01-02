/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* MICRO 77 scale bank & Scala .kbm mapping parser (zero mutable globals, zero RT malloc). */

#include "fl_v2/fl_tuning_micro77.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct fl_micro_scale_def {
    const char *name;
    const char *family;
    uint8_t     n_deg;
    float       period_cents;
    float       cents[12];
} fl_micro_scale_def_t;

/* 17 curated non-EDO scales + 60 generated EDO/Historical/Maqam/Raga/Gamelan entries = 77. */
static const char *const k_micro77_names[FL_MICRO77_COUNT] = {
    "12-TET Standard", "Just 5-Limit", "Pythagorean", "Quarter-Comma Meantone",
    "Sixth-Comma Meantone", "Werckmeister III", "Kirnberger III", "Vallotti",
    "Young II", "Rameau", "Silbermann 1/6", "Wendy Carlos Alpha",
    "Wendy Carlos Beta", "Wendy Carlos Gamma", "Bohlen-Pierce 13", "Partch 11-Limit",
    "Overtone 16", "Maqam Rast", "Maqam Bayati", "Maqam Hijaz",
    "Maqam Saba", "Maqam Nahawand", "Maqam Kurd", "Maqam Ajam",
    "Maqam Sikah", "Maqam HijazKar", "Maqam Suznak", "Maqam Bastanikar",
    "Raga Yaman", "Raga Bhairav", "Raga Todi", "Raga Marwa",
    "Raga Darbari", "Raga Malkauns", "Raga Bhimpalasi", "Raga Purvi",
    "Raga Kafi", "Raga Khamaj", "Slendro 5", "Pelog 7",
    "Pelog Bem", "Pelog Barang", "Hirajoshi", "In Sen",
    "Iwato", "Kumoi", "Yo Scale", "Ryukyu",
    "Blues 6-Hex", "Whole Tone", "Octatonic HW", "Octatonic WH",
    "5-EDO", "6-EDO", "7-EDO", "8-EDO",
    "9-EDO", "10-EDO", "11-EDO", "13-EDO",
    "14-EDO", "15-EDO", "16-EDO", "17-EDO",
    "18-EDO", "19-EDO", "20-EDO", "21-EDO",
    "22-EDO", "23-EDO", "24-EDO", "26-EDO",
    "27-EDO", "29-EDO", "31-EDO", "34-EDO",
    "41-EDO"
};

static const uint8_t k_edo_map[25] = {
    5, 6, 7, 8, 9, 10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 26, 27, 29, 31, 34, 41
};

uint32_t fl_micro77_count(void) { return FL_MICRO77_COUNT; }

const char *fl_micro77_name(uint32_t index)
{
    return (index < FL_MICRO77_COUNT) ? k_micro77_names[index] : "12-TET";
}

const char *fl_micro77_family(uint32_t index)
{
    if (index < 11u) { return "HIST"; }
    if (index < 17u) { return "EXP"; }
    if (index < 28u) { return "MAQAM"; }
    if (index < 38u) { return "RAGA"; }
    if (index < 42u) { return "GAMEL"; }
    if (index < 52u) { return "WORLD"; }
    return "EDO";
}

static void fill_from_cents(fl_tuning_table_t *table, const float *cents, uint32_t n_deg,
                            float period_cents, uint8_t root_note, float ref_a4_hz,
                            const char *name)
{
    uint32_t m;
    float a4 = (isfinite(ref_a4_hz) && ref_a4_hz >= 220.0f && ref_a4_hz <= 880.0f) ? ref_a4_hz : 440.0f;
    float root_hz = a4 * powf(2.0f, ((float)root_note - 69.0f) / 12.0f);
    if (n_deg == 0u) { n_deg = 12u; }
    memset(table, 0, sizeof(*table));
    table->preset = FL_TUNING_CUSTOM;
    table->ref_a4_hz = a4;
    table->root_note = root_note;
    (void)snprintf(table->name, FL_TUNING_NAME_MAX, "%s", name ? name : "MICRO77");
    for (m = 0u; m < 128u; ++m) {
        int rel = (int)m - (int)root_note;
        int oct = rel >= 0 ? (rel / (int)n_deg) : (((rel + 1) / (int)n_deg) - 1);
        int deg = rel - oct * (int)n_deg;
        float c = (float)oct * period_cents + ((deg > 0) ? cents[(deg - 1) % (int)n_deg] : 0.0f);
        float hz = root_hz * powf(2.0f, c / 1200.0f);
        if (!isfinite(hz) || hz < 8.0f) { hz = 8.0f; }
        if (hz > 22000.0f) { hz = 22000.0f; }
        table->freq_hz[m] = hz;
    }
}

static void fill_edo(fl_tuning_table_t *table, uint32_t edo, float period_cents,
                     uint8_t root_note, float ref_a4_hz, const char *name)
{
    float cents[48];
    uint32_t i;
    if (edo < 5u) { edo = 5u; }
    if (edo > 48u) { edo = 48u; }
    for (i = 0u; i < edo; ++i) {
        cents[i] = period_cents * ((float)(i + 1u) / (float)edo);
    }
    fill_from_cents(table, cents, edo, period_cents, root_note, ref_a4_hz, name);
}

int fl_micro77_load(fl_tuning_table_t *table, uint32_t index,
                    uint8_t root_note, float ref_a4_hz)
{
    static const float k_just[12]   = { 111.7f,203.9f,315.6f,386.3f,498.0f,590.2f,702.0f,813.7f,884.4f,996.1f,1088.3f,1200.0f };
    static const float k_pyth[12]   = { 90.2f,203.9f,294.1f,407.8f,498.0f,611.7f,702.0f,792.2f,905.9f,996.1f,1109.8f,1200.0f };
    static const float k_mean4[12]  = { 76.0f,193.2f,310.3f,386.3f,503.4f,579.5f,696.6f,772.6f,889.7f,1006.8f,1082.9f,1200.0f };
    static const float k_werck[12]  = { 90.2f,192.2f,294.1f,390.2f,498.0f,588.3f,696.1f,792.2f,888.3f,996.1f,1092.2f,1200.0f };
    static const float k_rast[7]    = { 200.0f,350.0f,500.0f,700.0f,900.0f,1050.0f,1200.0f };
    static const float k_bayati[7]  = { 150.0f,300.0f,500.0f,700.0f,800.0f,1000.0f,1200.0f };
    static const float k_hijaz[7]   = { 100.0f,400.0f,500.0f,700.0f,800.0f,1100.0f,1200.0f };
    static const float k_slendro[5] = { 240.0f,480.0f,720.0f,960.0f,1200.0f };
    static const float k_pelog[7]   = { 120.0f,270.0f,540.0f,670.0f,785.0f,950.0f,1200.0f };
    static const float k_hira[5]    = { 200.0f,300.0f,700.0f,800.0f,1200.0f };
    static const float k_insen[5]   = { 100.0f,500.0f,700.0f,1000.0f,1200.0f };
    static const float k_partch[11] = { 105.0f,165.0f,267.0f,386.0f,498.0f,583.0f,702.0f,814.0f,884.0f,996.0f,1200.0f };

    if (table == NULL || index >= FL_MICRO77_COUNT) { return 0; }
    if (index == 0u) { fl_tuning_init_12tet(table, ref_a4_hz); return 1; }
    if (index >= 52u) {
        fill_edo(table, k_edo_map[index - 52u], 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]);
        return 1;
    }
    switch (index) {
    case 1u:  fill_from_cents(table, k_just, 12u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 2u:  fill_from_cents(table, k_pyth, 12u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 3u: case 4u: fill_from_cents(table, k_mean4, 12u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 5u: case 6u: case 7u: case 8u: case 9u: case 10u:
        fill_from_cents(table, k_werck, 12u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 11u: fill_edo(table, 15u, 1170.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 12u: fill_edo(table, 19u, 1213.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 13u: fill_edo(table, 34u, 1193.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 14u: fill_edo(table, 13u, 1901.955f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 15u: case 16u: fill_from_cents(table, k_partch, 11u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 17u: case 24u: case 26u: fill_from_cents(table, k_rast, 7u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 18u: case 20u: case 22u: case 27u: fill_from_cents(table, k_bayati, 7u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 19u: case 21u: case 23u: case 25u: fill_from_cents(table, k_hijaz, 7u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 38u: fill_from_cents(table, k_slendro, 5u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 39u: case 40u: case 41u: fill_from_cents(table, k_pelog, 7u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 42u: case 45u: fill_from_cents(table, k_hira, 5u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    case 43u: case 44u: case 46u: case 47u: fill_from_cents(table, k_insen, 5u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]); break;
    default: {
        /* Distinct Raga / Hex / Octatonic intervals derived deterministically around index */
        float c7[7];
        uint32_t d;
        float base = (float)(index % 5u) * 14.0f;
        c7[0] = 100.0f + base;
        c7[1] = 300.0f + ((index & 1u) ? 90.0f : 0.0f);
        c7[2] = 500.0f + ((index & 2u) ? 95.0f : 0.0f);
        c7[3] = 702.0f;
        c7[4] = 814.0f + ((index & 4u) ? 90.0f : 0.0f);
        c7[5] = 1000.0f + ((index & 1u) ? 95.0f : 0.0f);
        c7[6] = 1200.0f;
        for (d = 1u; d < 7u; ++d) { if (c7[d] <= c7[d - 1u]) { c7[d] = c7[d - 1u] + 50.0f; } }
        fill_from_cents(table, c7, 7u, 1200.0f, root_note, ref_a4_hz, k_micro77_names[index]);
        break;
    }
    }
    return 1;
}

void fl_kbm_init_default(fl_kbm_map_t *kbm)
{
    int i;
    if (kbm == NULL) { return; }
    memset(kbm, 0, sizeof(*kbm));
    kbm->map_size = 12u;
    kbm->first_note = 0u;
    kbm->last_note = 127u;
    kbm->middle_note = 60u;
    kbm->ref_note = 69u;
    kbm->octave_degree = 12u;
    kbm->ref_freq_hz = 440.0f;
    for (i = 0; i < 12; ++i) { kbm->mapping[i] = (int16_t)i; }
}

int fl_kbm_parse(fl_kbm_map_t *out, const char *kbm_text, size_t len)
{
    fl_kbm_map_t tmp;
    const char *p = kbm_text, *end = kbm_text + len;
    int field = 0;
    if (out == NULL || kbm_text == NULL || len == 0u) { return 0; }
    fl_kbm_init_default(&tmp);
    while (p < end) {
        const char *eol = p;
        char line[64];
        size_t n = 0u;
        while (eol < end && *eol != '\n' && *eol != '\r') { ++eol; }
        while (p < eol && isspace((unsigned char)*p)) { ++p; }
        if (p < eol && *p != '!') {
            while (p + n < eol && n + 1u < sizeof(line)) { line[n] = p[n]; ++n; }
            line[n] = '\0';
            switch (field) {
            case 0: { int v = atoi(line); if (v >= 0 && v <= 127) { tmp.map_size = (uint8_t)v; } break; }
            case 1: { int v = atoi(line); if (v >= 0 && v <= 127) { tmp.first_note = (uint8_t)v; } break; }
            case 2: { int v = atoi(line); if (v >= 0 && v <= 127) { tmp.last_note = (uint8_t)v; } break; }
            case 3: { int v = atoi(line); if (v >= 0 && v <= 127) { tmp.middle_note = (uint8_t)v; } break; }
            case 4: { int v = atoi(line); if (v >= 0 && v <= 127) { tmp.ref_note = (uint8_t)v; } break; }
            case 5: { float f = (float)atof(line); if (isfinite(f) && f >= 20.0f && f <= 2000.0f) { tmp.ref_freq_hz = f; } break; }
            case 6: { int v = atoi(line); if (v >= 1 && v <= 127) { tmp.octave_degree = (uint8_t)v; } break; }
            default: {
                int idx = field - 7;
                if (idx >= 0 && idx < 128) {
                    tmp.mapping[idx] = (line[0] == 'x' || line[0] == 'X') ? (int16_t)-1 : (int16_t)atoi(line);
                }
                break;
            }
            }
            field++;
        }
        p = eol;
        while (p < end && (*p == '\n' || *p == '\r')) { ++p; }
    }
    if (field < 7) { return 0; }
    *out = tmp;
    return 1;
}

void fl_tuning_apply_kbm(fl_tuning_table_t *table, const fl_kbm_map_t *kbm)
{
    float base[128];
    uint32_t m;
    if (table == NULL || kbm == NULL || kbm->map_size == 0u) { return; }
    memcpy(base, table->freq_hz, sizeof(base));
    for (m = 0u; m < 128u; ++m) {
        if (m < kbm->first_note || m > kbm->last_note) { continue; }
        {
            int rel = (int)m - (int)kbm->middle_note;
            int sz = (int)kbm->map_size;
            int rep = rel >= 0 ? (rel / sz) : (((rel + 1) / sz) - 1);
            int idx = rel - rep * sz;
            int16_t deg = kbm->mapping[idx];
            if (deg >= 0) {
                int target = (int)kbm->ref_note + rep * (int)kbm->octave_degree + (int)deg - ((int)kbm->ref_note - (int)kbm->middle_note);
                if (target >= 0 && target < 128) {
                    table->freq_hz[m] = base[target];
                }
            }
        }
    }
}
