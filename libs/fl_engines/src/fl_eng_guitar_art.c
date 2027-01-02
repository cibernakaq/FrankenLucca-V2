/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Table-driven 10 guitar/plucked-string articulation descriptors. */

#include "fl_v2/fl_eng_guitar_art.h"

static const fl_guitar_art_params_t k_gtr_arts[FL_GTR_ART_COUNT] = {
    { 0.995f, 0.25f, 1.00f,  0.0f,  0.0f,  0.0f, 0.0f, "NORMAL"    },
    { 0.925f, 0.14f, 0.78f,  0.0f,  0.0f,  0.0f, 0.0f, "PALM MUTE" },
    { 0.998f, 0.50f, 0.65f, 12.0f,  0.0f,  0.0f, 0.0f, "HARMONIC"  },
    { 0.994f, 0.28f, 0.95f,  2.0f, 65.0f,  0.0f, 0.0f, "SLIDE UP"  },
    { 0.994f, 0.28f, 0.95f, -2.0f, 65.0f,  0.0f, 0.0f, "SLIDE DN"  },
    { 0.993f, 0.35f, 0.58f,  0.0f, 18.0f,  0.0f, 0.0f, "HAMMER-ON" },
    { 0.992f, 0.32f, 0.52f,  0.0f, 16.0f,  0.0f, 0.0f, "PULL-OFF"  },
    { 0.995f, 0.22f, 1.05f,  2.0f, 110.0f, 0.0f, 0.0f, "BEND +2"   },
    { 0.995f, 0.26f, 0.95f,  0.0f,  0.0f, 22.0f, 5.4f, "VIBRATO"   },
    { 0.855f, 0.12f, 0.70f,  0.0f,  0.0f,  0.0f, 0.0f, "DEAD NOTE" },
    { 0.995f, 0.24f, 1.02f,  0.0f,  0.0f,  0.0f, 0.0f, "STRUM DN"  },
    { 0.996f, 0.34f, 0.92f,  0.0f,  0.0f,  0.0f, 0.0f, "STRUM UP"  },
    { 0.997f, 0.20f, 1.12f,  0.0f,  0.0f,  8.0f, 7.2f, "RASGUEO"   },
    { 0.999f, 0.42f, 1.18f,  0.0f,  0.0f, 14.0f, 6.1f, "REPIQUE"   }
};

const fl_guitar_art_params_t *fl_guitar_art_get(fl_guitar_art_t art)
{
    int idx = (int)art;
    if (idx < 0 || idx >= (int)FL_GTR_ART_COUNT) { idx = 0; }
    return &k_gtr_arts[idx];
}

const char *fl_guitar_art_name(fl_guitar_art_t art)
{
    return fl_guitar_art_get(art)->label;
}
