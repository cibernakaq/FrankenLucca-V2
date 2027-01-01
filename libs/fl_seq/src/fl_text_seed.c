/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
#include "fl_v2/fl_text_seed.h"

#include <ctype.h>
#include <string.h>

static uint32_t xorshift32(uint32_t *s)
{
    uint32_t x = (*s != 0u) ? *s : 0x6D2B79F5u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static int is_vowel_char(char c)
{
    char lc = (char)tolower((unsigned char)c);
    return (lc == 'a' || lc == 'e' || lc == 'i' || lc == 'o' || lc == 'u' || lc == 'y');
}

static int vowel_degree(char c)
{
    switch ((char)tolower((unsigned char)c)) {
    case 'a': return 0;
    case 'e': return 2;
    case 'i': return 4;
    case 'o': return 7;
    case 'u': return 9;
    case 'y': return 12;
    default:  return -1;
    }
}

int fl_text_seed_generate(const char *text, const fl_gen_rules_t *rules,
                          int cutup_mode, uint32_t seed,
                          fl_seq_t *seq, uint32_t track)
{
    char buf[FL_TEXT_SEED_MAX_LEN + 1u];
    char words[32][32];
    uint32_t wcount = 0u, i, step_idx = 0u, len;
    int active_written = 0;
    uint32_t rng;
    char mapped[FL_TEXT_SEED_MAX_LEN + 1u];
    uint32_t mlen = 0u;
    fl_gen_rules_t def_rules;
    const fl_gen_rules_t *r = rules;

    if (text == NULL || seq == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return -1;
    }
    if (r == NULL) {
        fl_gen_rules_default(&def_rules, seed);
        r = &def_rules;
    }

    len = (uint32_t)strlen(text);
    if (len > FL_TEXT_SEED_MAX_LEN) len = FL_TEXT_SEED_MAX_LEN;
    memcpy(buf, text, len);
    buf[len] = '\0';

    rng = seed ^ 0xA341316Cu;
    for (i = 0u; i < len; ++i) {
        rng = rng * 1664525u + 1013904223u + (uint8_t)buf[i];
    }

    if (cutup_mode) {
        uint32_t pos = 0u;
        while (pos < len && wcount < 32u) {
            uint32_t wl = 0u;
            while (pos < len && isspace((unsigned char)buf[pos])) pos++;
            while (pos < len && !isspace((unsigned char)buf[pos]) && wl < 31u) {
                words[wcount][wl++] = buf[pos++];
            }
            if (wl > 0u) {
                words[wcount][wl] = '\0';
                wcount++;
            }
        }
        /* Fisher-Yates cut-up shuffle */
        for (i = wcount; i > 1u; --i) {
            uint32_t j = xorshift32(&rng) % i;
            char tmp[32];
            memcpy(tmp, words[i - 1u], sizeof(tmp));
            memcpy(words[i - 1u], words[j], sizeof(tmp));
            memcpy(words[j], tmp, sizeof(tmp));
        }
        for (i = 0u; i < wcount && mlen < FL_TEXT_SEED_MAX_LEN; ++i) {
            uint32_t wl = (uint32_t)strlen(words[i]);
            if (mlen + wl + 1u > FL_TEXT_SEED_MAX_LEN) break;
            memcpy(mapped + mlen, words[i], wl);
            mlen += wl;
            mapped[mlen++] = ' ';
        }
        mapped[mlen] = '\0';
    } else {
        memcpy(mapped, buf, len + 1u);
        mlen = len;
    }

    fl_seq_clear_track(seq, track);
    {
        uint32_t tlen = 16u;
        if (mlen > 32u) tlen = 64u;
        else if (mlen > 16u) tlen = 32u;
        (void)fl_seq_set_track_length(seq, track, tlen);

        for (i = 0u; i < mlen && step_idx < tlen; ++i) {
            char ch = mapped[i];
            if (isspace((unsigned char)ch) || ch == ',' || ch == '.') {
                step_idx++;
                continue;
            }
            if (is_vowel_char(ch)) {
                fl_seq_step_t st;
                int base = (int)r->oct_min[track] * 12 + (int)r->root_pc + 12;
                int deg = vowel_degree(ch);
                uint32_t vel = 82u;
                memset(&st, 0, sizeof(st));
                if (i > 0u && !is_vowel_char(mapped[i - 1u]) && isalpha((unsigned char)mapped[i - 1u])) {
                    vel = 104u; /* Consonant onset accent */
                }
                if (isupper((unsigned char)ch)) {
                    deg += 12;
                    vel = (vel + 14u > 127u) ? 127u : vel + 14u;
                }
                st.active = 1u;
                st.note = fl_gen_rules_quantize_note(r, (uint8_t)(base + deg), track);
                st.velocity = (uint8_t)vel;
                st.gate_pct = (i + 1u < mlen && is_vowel_char(mapped[i + 1u])) ? 92u : 64u;
                st.ratchet = 1u;
                st.probability = 1.0f;
                (void)fl_seq_set_step(seq, track, step_idx, &st);
                active_written++;
                step_idx++;
            } else if ((xorshift32(&rng) & 3u) == 0u) {
                step_idx++; /* Rhythmic breath from consonants */
            }
        }
    }
    return active_written;
}
