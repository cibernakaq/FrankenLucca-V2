/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 ul_seq_phrases.h by sole author cibernakaq) */
#include "fl_v2/fl_seq_phrases.h"

#include <string.h>

extern const fl_seq_phrase_ev_t fl_ph_ev_0_ARP32[];
extern const fl_seq_phrase_ev_t fl_ph_ev_1_ACID32[];
extern const fl_seq_phrase_ev_t fl_ph_ev_2_HOUSE32[];
extern const fl_seq_phrase_ev_t fl_ph_ev_3_BASS64[];
extern const fl_seq_phrase_ev_t fl_ph_ev_4_CHORDS64[];
extern const fl_seq_phrase_ev_t fl_ph_ev_5_FUNK64[];
extern const fl_seq_phrase_ev_t fl_ph_ev_6_LEAD64[];
extern const fl_seq_phrase_ev_t fl_ph_ev_7_OST96[];
extern const fl_seq_phrase_ev_t fl_ph_ev_8_AMB128[];
extern const fl_seq_phrase_ev_t fl_ph_ev_9_POLY128[];
extern const fl_seq_phrase_ev_t fl_ph_ev_10_BOOMBAP[];
extern const fl_seq_phrase_ev_t fl_ph_ev_11_TRAP[];
extern const fl_seq_phrase_ev_t fl_ph_ev_12_DRILL[];
extern const fl_seq_phrase_ev_t fl_ph_ev_13_LOFI[];
extern const fl_seq_phrase_ev_t fl_ph_ev_14_CITYPOP[];
extern const fl_seq_phrase_ev_t fl_ph_ev_15_NUMETAL[];
extern const fl_seq_phrase_ev_t fl_ph_ev_16[];
extern const fl_seq_phrase_ev_t fl_ph_ev_17[];
extern const fl_seq_phrase_ev_t fl_ph_ev_18[];
extern const fl_seq_phrase_ev_t fl_ph_ev_19[];
extern const fl_seq_phrase_ev_t fl_ph_ev_20[];
extern const fl_seq_phrase_ev_t fl_ph_ev_21[];
extern const fl_seq_phrase_ev_t fl_ph_ev_22[];
extern const fl_seq_phrase_ev_t fl_ph_ev_23[];
extern const fl_seq_phrase_ev_t fl_ph_ev_24[];
extern const fl_seq_phrase_ev_t fl_ph_ev_25[];
extern const fl_seq_phrase_ev_t fl_ph_ev_26[];
extern const fl_seq_phrase_ev_t fl_ph_ev_27[];
extern const fl_seq_phrase_ev_t fl_ph_ev_28[];
extern const fl_seq_phrase_ev_t fl_ph_ev_29[];
extern const fl_seq_phrase_ev_t fl_ph_ev_30[];
extern const fl_seq_phrase_ev_t fl_ph_ev_31[];
extern const fl_seq_phrase_ev_t fl_ph_ev_32[];
extern const fl_seq_phrase_ev_t fl_ph_ev_33[];
extern const fl_seq_phrase_ev_t fl_ph_ev_34[];
extern const fl_seq_phrase_ev_t fl_ph_ev_35[];
extern const fl_seq_phrase_ev_t fl_ph_ev_36[];
extern const fl_seq_phrase_ev_t fl_ph_ev_37[];
extern const fl_seq_phrase_ev_t fl_ph_ev_38[];
extern const fl_seq_phrase_ev_t fl_ph_ev_39[];
extern const fl_seq_phrase_ev_t fl_ph_ev_40[];
extern const fl_seq_phrase_ev_t fl_ph_ev_41[];
extern const fl_seq_phrase_ev_t fl_ph_ev_42[];
extern const fl_seq_phrase_ev_t fl_ph_ev_43[];
extern const fl_seq_phrase_ev_t fl_ph_ev_44[];
extern const fl_seq_phrase_ev_t fl_ph_ev_45[];
extern const fl_seq_phrase_ev_t fl_ph_ev_46[];
extern const fl_seq_phrase_ev_t fl_ph_ev_47[];
extern const fl_seq_phrase_ev_t fl_ph_ev_48[];
extern const fl_seq_phrase_ev_t fl_ph_ev_49[];
extern const fl_seq_phrase_ev_t fl_ph_ev_50[];
extern const fl_seq_phrase_ev_t fl_ph_ev_51[];
extern const fl_seq_phrase_ev_t fl_ph_ev_52[];
extern const fl_seq_phrase_ev_t fl_ph_ev_53[];
extern const fl_seq_phrase_ev_t fl_ph_ev_54[];
extern const fl_seq_phrase_ev_t fl_ph_ev_55[];
extern const fl_seq_phrase_ev_t fl_ph_ev_56[];
extern const fl_seq_phrase_ev_t fl_ph_ev_57[];
extern const fl_seq_phrase_ev_t fl_ph_ev_58[];
extern const fl_seq_phrase_ev_t fl_ph_ev_59[];
extern const fl_seq_phrase_ev_t fl_ph_ev_60[];
extern const fl_seq_phrase_ev_t fl_ph_ev_61[];
extern const fl_seq_phrase_ev_t fl_ph_ev_62[];
extern const fl_seq_phrase_ev_t fl_ph_ev_63[];
extern const fl_seq_phrase_ev_t fl_ph_ev_64[];
extern const fl_seq_phrase_ev_t fl_ph_ev_65[];
extern const fl_seq_phrase_ev_t fl_ph_ev_66[];
extern const fl_seq_phrase_ev_t fl_ph_ev_67[];
extern const fl_seq_phrase_ev_t fl_ph_ev_68[];
extern const fl_seq_phrase_ev_t fl_ph_ev_69[];
extern const fl_seq_phrase_ev_t fl_ph_ev_70[];
extern const fl_seq_phrase_ev_t fl_ph_ev_71[];

static const char *const k_genres[FL_SEQ_PHRASE_GENRE_COUNT] = {
    "ELECTRO", "HIP-HOP", "FUNK-POP", "ROCK-MTL", "JAZZ-DUB", "LATIN", "WORLD", "CLASSIC"
};

static const fl_seq_phrase_def_t k_phrases[FL_SEQ_PHRASE_COUNT] = {
{ "ARPEGGIO 32",  32u, 2u,  0u,  72u, 0u, 0u, fl_ph_ev_0_ARP32, 32u },
    { "ACID 303 32",  32u, 2u, 14u,  68u, 0u, 0u, fl_ph_ev_1_ACID32, 22u },
    { "STAB HOUSE 32",  32u, 2u, 22u,  60u, 1u, 0u, fl_ph_ev_2_HOUSE32, 10u },
    { "BASS GROOVE 64",  64u, 2u, 20u,  70u, 0u, 2u, fl_ph_ev_3_BASS64, 29u },
    { "POLY CHORDS 64",  64u, 2u,  8u,  98u, 1u, 4u, fl_ph_ev_4_CHORDS64, 8u },
    { "FUNK CLAV 64",  64u, 2u, 28u,  44u, 1u, 2u, fl_ph_ev_5_FUNK64, 28u },
    { "MELODIC LEAD 64",  64u, 2u, 10u,  86u, 0u, 0u, fl_ph_ev_6_LEAD64, 19u },
    { "OSTINATO 96",  96u, 2u,  0u,  74u, 0u, 7u, fl_ph_ev_7_OST96, 32u },
    { "AMBIENT EVO 128", 128u, 1u,  0u, 114u, 1u, 7u, fl_ph_ev_8_AMB128, 16u },
    { "POLYRHYTHM 128", 128u, 2u,  6u,  68u, 0u, 7u, fl_ph_ev_9_POLY128, 28u },
    { "BOOM-BAP 88",  32u, 2u, 36u,  54u, 1u, 1u, fl_ph_ev_10_BOOMBAP, 21u },
    { "TRAP 140",  32u, 2u, 36u,  50u, 1u, 1u, fl_ph_ev_11_TRAP, 21u },
    { "UK DRILL 142",  32u, 2u, 36u,  48u, 1u, 1u, fl_ph_ev_12_DRILL, 16u },
    { "LO-FI 76",  32u, 2u, 48u,  88u, 1u, 1u, fl_ph_ev_13_LOFI, 4u },
    { "CITY POP 116",  32u, 2u, 24u,  76u, 1u, 2u, fl_ph_ev_14_CITYPOP, 8u },
    { "NU METAL 96",  32u, 2u,  0u,  58u, 1u, 3u, fl_ph_ev_15_NUMETAL, 13u },
    { "TECHNO RMBL 32",  32u, 2u,  0u,  70u, 0u, 0u, fl_ph_ev_16, 18u },
    { "BERLIN SEQ 64",  64u, 2u,  0u,  62u, 0u, 0u, fl_ph_ev_17, 64u },
    { "TRANCE GATE 64",  64u, 2u,  0u,  52u, 1u, 0u, fl_ph_ev_18, 32u },
    { "DNB REESE 64",  64u, 2u,  0u,  96u, 0u, 0u, fl_ph_ev_19, 12u },
    { "JUNGLE BREAK 32",  32u, 2u,  8u,  56u, 1u, 0u, fl_ph_ev_20, 19u },
    { "DUB TECHNO 64",  64u, 2u, 16u,  78u, 1u, 0u, fl_ph_ev_21, 8u },
    { "GARAGE 2STP 32",  32u, 2u, 34u,  52u, 1u, 0u, fl_ph_ev_22, 18u },
    { "IDM GLITCH 64",  64u, 2u, 10u,  48u, 0u, 0u, fl_ph_ev_23, 64u },
    { "PSY ROLL 32",  32u, 2u,  0u,  56u, 0u, 0u, fl_ph_ev_24, 24u },
    { "HARDSTYLE 32",  32u, 2u,  0u,  74u, 0u, 0u, fl_ph_ev_25, 16u },
    { "WEST G-FUNK 64",  64u, 2u, 24u,  92u, 0u, 1u, fl_ph_ev_26, 19u },
    { "PHONK COWB 32",  32u, 2u, 16u,  62u, 0u, 1u, fl_ph_ev_27, 16u },
    { "808 SLIDE 64",  64u, 2u, 12u, 108u, 0u, 1u, fl_ph_ev_28, 16u },
    { "NEO BOOM 64",  64u, 2u, 42u,  54u, 1u, 1u, fl_ph_ev_29, 39u },
    { "REGGAETON 32",  32u, 2u,  0u,  56u, 1u, 1u, fl_ph_ev_30, 20u },
    { "GRIME 140 32",  32u, 2u,  8u,  52u, 0u, 1u, fl_ph_ev_31, 11u },
    { "DISCO OCT 32",  32u, 2u,  6u,  62u, 0u, 2u, fl_ph_ev_32, 32u },
    { "SYNTHWAVE 64",  64u, 2u,  0u,  68u, 0u, 2u, fl_ph_ev_33, 64u },
    { "ITALO BASS 32",  32u, 2u,  0u,  60u, 0u, 2u, fl_ph_ev_34, 32u },
    { "NEW JACK 32",  32u, 2u, 46u,  52u, 1u, 2u, fl_ph_ev_35, 18u },
    { "FRENCH HOS 64",  64u, 2u, 24u,  68u, 1u, 2u, fl_ph_ev_36, 11u },
    { "ELECTRO BOOG 64",  64u, 2u, 28u,  54u, 0u, 2u, fl_ph_ev_37, 25u },
    { "CLASSIC RCK 64",  64u, 2u,  8u,  72u, 1u, 3u, fl_ph_ev_38, 15u },
    { "POST PUNK 64",  64u, 2u,  0u,  62u, 0u, 3u, fl_ph_ev_39, 32u },
    { "THRASH GAL 32",  32u, 2u,  0u,  56u, 0u, 3u, fl_ph_ev_40, 22u },
    { "DJENT 7-8 56",  56u, 2u,  0u,  52u, 1u, 3u, fl_ph_ev_41, 23u },
    { "SHOEGAZE 64",  64u, 2u,  4u, 118u, 1u, 3u, fl_ph_ev_42, 4u },
    { "PROG 5-4 80",  80u, 2u,  0u,  68u, 0u, 3u, fl_ph_ev_43, 40u },
    { "STNR DOOM 64",  64u, 1u,  6u, 116u, 1u, 3u, fl_ph_ev_44, 8u },
    { "II-V-I JAZZ 64",  64u, 2u, 34u,  86u, 1u, 4u, fl_ph_ev_45, 8u },
    { "WALK BASS 64",  64u, 1u, 32u,  82u, 0u, 4u, fl_ph_ev_46, 32u },
    { "NEO SOUL 64",  64u, 2u, 40u, 102u, 1u, 4u, fl_ph_ev_47, 8u },
    { "BOSSA NOVA 64",  64u, 2u, 10u,  82u, 1u, 4u, fl_ph_ev_48, 12u },
    { "AFROBEAT 64",  64u, 2u, 18u,  56u, 1u, 4u, fl_ph_ev_49, 14u },
    { "REGGAE 1DRP 32",  32u, 2u, 28u,  48u, 1u, 4u, fl_ph_ev_50, 16u },
    { "DUB SKANK 32",  32u, 2u, 22u,  42u, 1u, 4u, fl_ph_ev_51, 4u },
    { "BLUES 12BAR 96",  96u, 1u, 36u,  76u, 1u, 4u, fl_ph_ev_52, 12u },
    { "HUAYNO AND 64",  64u, 2u,  6u,  68u, 0u, 5u, fl_ph_ev_53, 40u },
    { "CHARANGO RP 32",  32u, 2u,  4u,  52u, 1u, 5u, fl_ph_ev_54, 22u },
    { "MARINERA 6-8 48",  48u, 2u,  0u,  62u, 1u, 5u, fl_ph_ev_55, 24u },
    { "CUMBIA BJO 32",  32u, 2u,  8u,  72u, 0u, 5u, fl_ph_ev_56, 8u },
    { "SALSA MONT 64",  64u, 2u,  0u,  64u, 1u, 5u, fl_ph_ev_57, 20u },
    { "TANGO HABN 64",  64u, 2u,  0u,  74u, 0u, 5u, fl_ph_ev_58, 16u },
    { "SAMBA PART 32",  32u, 2u, 12u,  54u, 1u, 5u, fl_ph_ev_59, 12u },
    { "BOLERO 64",  64u, 2u, 16u,  98u, 1u, 5u, fl_ph_ev_60, 12u },
    { "BALKAN 7-8 56",  56u, 2u,  0u,  62u, 0u, 6u, fl_ph_ev_61, 28u },
    { "KOPANITSA 11 44",  44u, 2u,  0u,  60u, 0u, 6u, fl_ph_ev_62, 22u },
    { "HIJAZ MAQAM 64",  64u, 2u,  0u,  78u, 0u, 6u, fl_ph_ev_63, 32u },
    { "RAGA TALA 64",  64u, 2u,  0u,  76u, 0u, 6u, fl_ph_ev_64, 32u },
    { "GAMELAN KT 64",  64u, 2u,  0u,  72u, 0u, 6u, fl_ph_ev_65, 32u },
    { "CELTIC JIG 48",  48u, 2u,  0u,  58u, 0u, 6u, fl_ph_ev_66, 48u },
    { "FLAMENCO 12 48",  48u, 2u,  0u,  56u, 1u, 6u, fl_ph_ev_67, 24u },
    { "BAROQUE INV 64",  64u, 2u,  0u,  82u, 0u, 7u, fl_ph_ev_68, 32u },
    { "PASSACAGLIA 64",  64u, 1u,  0u, 114u, 0u, 7u, fl_ph_ev_69, 8u },
    { "MINIMAL PLS 64",  64u, 2u,  0u,  64u, 1u, 7u, fl_ph_ev_70, 64u },
    { "EUCLID 7-5 64",  64u, 2u,  4u,  62u, 0u, 7u, fl_ph_ev_71, 28u },
};

uint32_t fl_seq_phrase_count(void) { return FL_SEQ_PHRASE_COUNT; }
uint32_t fl_seq_phrase_genre_count(void) { return FL_SEQ_PHRASE_GENRE_COUNT; }
const char *fl_seq_phrase_genre_name(uint32_t g) { return (g < FL_SEQ_PHRASE_GENRE_COUNT) ? k_genres[g] : ""; }
const char *fl_seq_phrase_name(uint32_t idx) { return (idx < FL_SEQ_PHRASE_COUNT) ? k_phrases[idx].name : ""; }
uint32_t fl_seq_phrase_genre(uint32_t idx) { return (idx < FL_SEQ_PHRASE_COUNT) ? k_phrases[idx].genre : 0u; }
uint16_t fl_seq_phrase_length(uint32_t idx) { return (idx < FL_SEQ_PHRASE_COUNT) ? k_phrases[idx].len : 0u; }
uint8_t fl_seq_phrase_is_poly(uint32_t idx) { return (idx < FL_SEQ_PHRASE_COUNT) ? k_phrases[idx].is_poly : 0u; }

int fl_seq_load_phrase(fl_seq_t *seq, uint32_t track, uint32_t phrase_idx)
{
    const fl_seq_phrase_def_t *p;
    uint32_t i;
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS || phrase_idx >= FL_SEQ_PHRASE_COUNT) {
        return 0;
    }
    p = &k_phrases[phrase_idx];
    fl_seq_clear_track(seq, track);
    (void)fl_seq_set_track_length(seq, track, (uint32_t)p->len);
    for (i = 0u; i < (uint32_t)p->nev; ++i) {
        const fl_seq_phrase_ev_t *ev = &p->ev[i];
        fl_seq_step_t st;
        uint8_t ratch;
        if ((uint32_t)ev->step >= (uint32_t)p->len) { continue; }
        if (ev->n[0] == 0u) { continue; }
        memset(&st, 0, sizeof(st));
        st.active = 1u;
        st.note = (ev->n[0] <= 127u) ? ev->n[0] : 127u;
        st.velocity = (ev->vel > 0u && ev->vel <= 127u) ? ev->vel : 96u;
        if ((ev->flags & FL_PH_FLAG_ACCENT) != 0u && st.velocity < 118u) {
            st.velocity = (uint8_t)((st.velocity + 12u > 127u) ? 127u : st.velocity + 12u);
        }
        if (ev->dur > 1u) {
            st.gate_pct = 95u;
        } else if (p->gate > 0u && p->gate <= 127u) {
            st.gate_pct = (uint8_t)((p->gate * 100u) / 127u);
        } else {
            st.gate_pct = 65u;
        }
        if (st.gate_pct < 10u) { st.gate_pct = 10u; }
        if (st.gate_pct > 100u) { st.gate_pct = 100u; }
        ratch = (uint8_t)(((ev->flags >> FL_PH_RATCH_SHIFT) & 0x03u) + 1u);
        st.ratchet = (ratch >= 1u && ratch <= FL_SEQ_MAX_RATCHET) ? ratch : 1u;
        st.probability = 1.0f;
        (void)fl_seq_set_step(seq, track, (uint32_t)ev->step, &st);
    }
    return 1;
}
