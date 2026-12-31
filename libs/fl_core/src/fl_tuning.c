/* SPDX-License-Identifier: Apache-2.0 */
/* Per-instance microtuning table, built-in temperaments & zero-malloc Scala .scl parser. */

#include "fl_v2/fl_tuning.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FL_TUNING_MIN_HZ 1.0
#define FL_TUNING_MAX_HZ 24000.0
#define FL_TUNING_MIN_A4 220.0f
#define FL_TUNING_MAX_A4 880.0f

static const char *const k_preset_names[FL_TUNING_PRESET_COUNT] = {
    "12-TET",
    "Just Intonation (5-Limit)",
    "Pythagorean",
    "19-TET",
    "24-TET (Quarter-Tone)",
    "31-TET",
    "Bohlen-Pierce",
    "Custom"
};

static const double k_just_5limit_ratios[12] = {
    1.0,
    16.0 / 15.0,
    9.0 / 8.0,
    6.0 / 5.0,
    5.0 / 4.0,
    4.0 / 3.0,
    45.0 / 32.0,
    3.0 / 2.0,
    8.0 / 5.0,
    5.0 / 3.0,
    9.0 / 5.0,
    15.0 / 8.0
};

static const double k_pythagorean_ratios[12] = {
    1.0,
    256.0 / 243.0,
    9.0 / 8.0,
    32.0 / 27.0,
    81.0 / 64.0,
    4.0 / 3.0,
    729.0 / 512.0,
    3.0 / 2.0,
    128.0 / 81.0,
    27.0 / 16.0,
    16.0 / 9.0,
    243.0 / 128.0
};

static float fl_sanitize_a4(float ref_a4_hz)
{
    if (!isfinite(ref_a4_hz) || ref_a4_hz < FL_TUNING_MIN_A4 || ref_a4_hz > FL_TUNING_MAX_A4) {
        return 440.0f;
    }
    return ref_a4_hz;
}

static float fl_clamp_hz(double hz)
{
    if (!isfinite(hz) || hz < FL_TUNING_MIN_HZ) {
        return (float)FL_TUNING_MIN_HZ;
    }
    if (hz > FL_TUNING_MAX_HZ) {
        return (float)FL_TUNING_MAX_HZ;
    }
    return (float)hz;
}

static void fl_copy_name(char dst[FL_TUNING_NAME_MAX], const char *src)
{
    size_t i = 0u;
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while (i + 1u < FL_TUNING_NAME_MAX && src[i] != '\0') {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

static void fl_fill_from_ratios(fl_tuning_table_t *table, const double *ratios,
                                uint32_t degree_count, double period_ratio,
                                uint8_t root_note, float ref_a4_hz)
{
    double a4 = (double)fl_sanitize_a4(ref_a4_hz);
    double root_hz = a4 * pow(2.0, ((double)root_note - 69.0) / 12.0);
    int n;

    if (degree_count == 0u || !isfinite(period_ratio) || period_ratio <= 0.0) {
        fl_tuning_init_12tet(table, ref_a4_hz);
        return;
    }
    for (n = 0; n < 128; ++n) {
        int diff = n - (int)root_note;
        int deg = diff % (int)degree_count;
        int periods = diff / (int)degree_count;
        double ratio;
        if (deg < 0) {
            deg += (int)degree_count;
            periods -= 1;
        }
        ratio = (deg == 0) ? 1.0 : ratios[deg - 1];
        table->freq_hz[n] = fl_clamp_hz(root_hz * pow(period_ratio, (double)periods) * ratio);
    }
}

const char *fl_tuning_preset_name(fl_tuning_preset_t preset)
{
    if ((int)preset < 0 || preset >= FL_TUNING_PRESET_COUNT) {
        return "Unknown";
    }
    return k_preset_names[preset];
}

void fl_tuning_init_12tet(fl_tuning_table_t *table, float ref_a4_hz)
{
    float a4 = fl_sanitize_a4(ref_a4_hz);
    int n;
    if (table == NULL) {
        return;
    }
    memset(table, 0, sizeof(*table));
    table->preset = FL_TUNING_12TET;
    table->ref_a4_hz = a4;
    table->root_note = 60u;
    for (n = 0; n < 128; ++n) {
        table->freq_hz[n] = fl_clamp_hz((double)a4 * pow(2.0, ((double)n - 69.0) / 12.0));
    }
    fl_copy_name(table->name, k_preset_names[FL_TUNING_12TET]);
}

void fl_tuning_load_preset(fl_tuning_table_t *table, fl_tuning_preset_t preset,
                           uint8_t root_note, float ref_a4_hz)
{
    float a4 = fl_sanitize_a4(ref_a4_hz);
    uint8_t root = (uint8_t)(root_note & 0x7Fu);
    double ratios[32];
    double root_hz = (double)a4 * pow(2.0, ((double)root - 69.0) / 12.0);
    int n;

    if (table == NULL) {
        return;
    }
    memset(table, 0, sizeof(*table));
    table->preset = preset;
    table->ref_a4_hz = a4;
    table->root_note = root;

    switch (preset) {
    case FL_TUNING_JUST_5LIMIT:
        for (n = 0; n < 11; ++n) {
            ratios[n] = k_just_5limit_ratios[n + 1];
        }
        fl_fill_from_ratios(table, ratios, 12u, 2.0, root, a4);
        break;
    case FL_TUNING_PYTHAGOREAN:
        for (n = 0; n < 11; ++n) {
            ratios[n] = k_pythagorean_ratios[n + 1];
        }
        fl_fill_from_ratios(table, ratios, 12u, 2.0, root, a4);
        break;
    case FL_TUNING_19TET:
        for (n = 0; n < 128; ++n) {
            table->freq_hz[n] = fl_clamp_hz(root_hz * pow(2.0, (double)(n - (int)root) / 19.0));
        }
        break;
    case FL_TUNING_24TET:
        for (n = 0; n < 128; ++n) {
            table->freq_hz[n] = fl_clamp_hz(root_hz * pow(2.0, (double)(n - (int)root) / 24.0));
        }
        break;
    case FL_TUNING_31TET:
        for (n = 0; n < 128; ++n) {
            table->freq_hz[n] = fl_clamp_hz(root_hz * pow(2.0, (double)(n - (int)root) / 31.0));
        }
        break;
    case FL_TUNING_BOHLEN_PIERCE:
        /* Equal-tempered Bohlen-Pierce: 13 steps per tritave (3:1). */
        for (n = 0; n < 128; ++n) {
            table->freq_hz[n] = fl_clamp_hz(root_hz * pow(3.0, (double)(n - (int)root) / 13.0));
        }
        break;
    case FL_TUNING_12TET:
    case FL_TUNING_CUSTOM:
    default:
        fl_tuning_init_12tet(table, a4);
        table->root_note = root;
        return;
    }
    fl_copy_name(table->name, fl_tuning_preset_name(preset));
}

static size_t fl_read_next_line(const char *text, size_t len, size_t *pos,
                                char *out, size_t out_cap)
{
    size_t i = *pos;
    size_t w = 0u;
    if (i >= len) {
        out[0] = '\0';
        return 0u;
    }
    while (i < len && text[i] != '\n' && text[i] != '\r') {
        if (w + 1u < out_cap) {
            out[w++] = text[i];
        }
        ++i;
    }
    while (i < len && (text[i] == '\n' || text[i] == '\r')) {
        ++i;
    }
    *pos = i;
    out[w] = '\0';
    return w + 1u;
}

static const char *fl_trim_left(const char *s)
{
    while (*s != '\0' && isspace((unsigned char)*s)) {
        ++s;
    }
    return s;
}

static int fl_parse_scl_degree(const char *line, double *out_ratio)
{
    const char *p = fl_trim_left(line);
    char token[64];
    size_t w = 0u;
    const char *slash;
    char *endp = NULL;

    if (*p == '\0') {
        return 0;
    }
    while (*p != '\0' && !isspace((unsigned char)*p) && w + 1u < sizeof(token)) {
        token[w++] = *p++;
    }
    token[w] = '\0';

    if (strchr(token, '.') != NULL) {
        double cents = strtod(token, &endp);
        if (endp == token || *endp != '\0' || !isfinite(cents) || cents < -4800.0 || cents > 14400.0) {
            return 0;
        }
        *out_ratio = pow(2.0, cents / 1200.0);
        return isfinite(*out_ratio) && *out_ratio > 0.0;
    }

    slash = strchr(token, '/');
    if (slash != NULL) {
        double num = strtod(token, &endp);
        char *endd = NULL;
        double den;
        if (endp != slash || !isfinite(num) || num <= 0.0) {
            return 0;
        }
        den = strtod(slash + 1, &endd);
        if (endd == slash + 1 || *endd != '\0' || !isfinite(den) || den <= 0.0) {
            return 0;
        }
        *out_ratio = num / den;
        return isfinite(*out_ratio) && *out_ratio > 0.0;
    }

    {
        double whole = strtod(token, &endp);
        if (endp == token || *endp != '\0' || !isfinite(whole) || whole <= 0.0) {
            return 0;
        }
        *out_ratio = whole;
        return 1;
    }
}

int fl_tuning_parse_scl(fl_tuning_table_t *table, const char *scl_text, size_t len,
                        uint8_t root_note, float ref_a4_hz)
{
    size_t pos = 0u;
    char line[160];
    int got_desc = 0;
    int got_count = 0;
    uint32_t expected_count = 0u;
    uint32_t parsed = 0u;
    double ratios[128];
    char desc[FL_TUNING_NAME_MAX];

    if (table == NULL || scl_text == NULL || len == 0u) {
        return 0;
    }
    desc[0] = '\0';

    while (fl_read_next_line(scl_text, len, &pos, line, sizeof(line)) > 0u) {
        const char *t = fl_trim_left(line);
        if (*t == '!') {
            continue;
        }
        if (!got_desc) {
            fl_copy_name(desc, t);
            got_desc = 1;
            continue;
        }
        if (*t == '\0') {
            continue;
        }
        if (!got_count) {
            char *endp = NULL;
            long count = strtol(t, &endp, 10);
            if (endp == t || count <= 0 || count > 128) {
                return 0;
            }
            expected_count = (uint32_t)count;
            got_count = 1;
            continue;
        }
        if (parsed < expected_count) {
            double r = 0.0;
            if (!fl_parse_scl_degree(t, &r)) {
                return 0;
            }
            ratios[parsed++] = r;
            if (parsed == expected_count) {
                break;
            }
        }
    }

    if (!got_count || parsed != expected_count || expected_count == 0u) {
        return 0;
    }

    memset(table, 0, sizeof(*table));
    table->preset = FL_TUNING_CUSTOM;
    table->ref_a4_hz = fl_sanitize_a4(ref_a4_hz);
    table->root_note = (uint8_t)(root_note & 0x7Fu);
    fl_fill_from_ratios(table, ratios, expected_count, ratios[expected_count - 1u],
                        table->root_note, table->ref_a4_hz);
    fl_copy_name(table->name, desc[0] != '\0' ? desc : "Custom SCL");
    return 1;
}

float fl_tuning_midi_to_hz(const fl_tuning_table_t *table, float midi_note)
{
    float clamped;
    int lo;
    float frac;
    double f0;
    double f1;

    if (!isfinite(midi_note)) {
        return 440.0f;
    }
    clamped = midi_note < 0.0f ? 0.0f : (midi_note > 127.0f ? 127.0f : midi_note);
    if (table == NULL) {
        return fl_clamp_hz(440.0 * pow(2.0, ((double)clamped - 69.0) / 12.0));
    }

    lo = (int)floorf(clamped);
    frac = clamped - (float)lo;
    if (lo >= 127 || frac <= 1.0e-6f) {
        return table->freq_hz[lo > 127 ? 127 : lo];
    }
    f0 = (double)table->freq_hz[lo];
    f1 = (double)table->freq_hz[lo + 1];
    if (f0 <= 0.0 || f1 <= 0.0 || !isfinite(f0) || !isfinite(f1)) {
        return fl_clamp_hz(440.0 * pow(2.0, ((double)clamped - 69.0) / 12.0));
    }
    return fl_clamp_hz(f0 * pow(f1 / f0, (double)frac));
}
