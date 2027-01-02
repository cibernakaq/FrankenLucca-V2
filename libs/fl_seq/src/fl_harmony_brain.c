/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room global Harmony Brain chord/transposer director (OP-XY inspired; zero globals). */

#include "fl_v2/fl_harmony_brain.h"

#include <stddef.h>

static const uint16_t k_hb_masks[FL_HB_QUALITY_COUNT] = {
    0x0091u, /* MAJ:  0, 4, 7 */
    0x0089u, /* MIN:  0, 3, 7 */
    0x0891u, /* MAJ7: 0, 4, 7, 11 */
    0x0489u, /* MIN7: 0, 3, 7, 10 */
    0x0491u, /* DOM7: 0, 4, 7, 10 */
    0x0085u, /* SUS2: 0, 2, 7 */
    0x00A1u, /* SUS4: 0, 5, 7 */
    0x0049u, /* DIM:  0, 3, 6 */
    0x0111u, /* AUG:  0, 4, 8 */
    0x0095u, /* ADD9: 0, 2, 4, 7 */
    0x048Du, /* MIN9: 0, 2, 3, 7, 10 */
    0x0081u  /* POW5: 0, 7 */
};

static const char *const k_hb_names[FL_HB_QUALITY_COUNT] = {
    "MAJ", "MIN", "MAJ7", "MIN7", "DOM7", "SUS2",
    "SUS4", "DIM", "AUG", "ADD9", "MIN9", "5TH"
};

void fl_harmony_brain_init(fl_harmony_brain_t *hb)
{
    if (hb == NULL) {
        return;
    }
    hb->enabled = 0u;
    hb->root_pc = 0u;
    hb->quality = (uint8_t)FL_HB_MAJ;
    hb->track_mask = 0x7Fu; /* T1..T7 follow by default; T8 often drums */
}

void fl_harmony_brain_set_chord(fl_harmony_brain_t *hb, uint8_t root_pc, fl_hb_quality_t quality)
{
    if (hb == NULL) {
        return;
    }
    hb->root_pc = (uint8_t)(root_pc % 12u);
    hb->quality = (uint8_t)((uint32_t)quality < (uint32_t)FL_HB_QUALITY_COUNT ? quality : FL_HB_MAJ);
}

void fl_harmony_brain_set_track_mask(fl_harmony_brain_t *hb, uint8_t mask)
{
    if (hb != NULL) {
        hb->track_mask = mask;
    }
}

uint8_t fl_harmony_brain_quantize_note(const fl_harmony_brain_t *hb, uint32_t track_idx, uint8_t midi_note)
{
    uint16_t mask;
    int rel, best_d = 99, best_note = (int)midi_note;
    int d;

    if (hb == NULL || !hb->enabled || track_idx >= 8u) {
        return midi_note;
    }
    if ((hb->track_mask & (uint8_t)(1u << track_idx)) == 0u) {
        return midi_note;
    }
    mask = k_hb_masks[hb->quality % (uint32_t)FL_HB_QUALITY_COUNT];
    for (d = -6; d <= 6; ++d) {
        int cand = (int)midi_note + d;
        if (cand < 0 || cand > 127) {
            continue;
        }
        rel = (cand - (int)hb->root_pc) % 12;
        if (rel < 0) {
            rel += 12;
        }
        if ((mask & (uint16_t)(1u << rel)) != 0u) {
            int ad = (d < 0) ? -d : d;
            if (ad < best_d) {
                best_d = ad;
                best_note = cand;
                if (ad == 0) {
                    break;
                }
            }
        }
    }
    return (uint8_t)best_note;
}

const char *fl_harmony_brain_quality_name(fl_hb_quality_t quality)
{
    if ((uint32_t)quality >= (uint32_t)FL_HB_QUALITY_COUNT) {
        return "MAJ";
    }
    return k_hb_names[quality];
}
