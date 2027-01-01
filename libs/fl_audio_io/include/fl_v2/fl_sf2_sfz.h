/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room SoundFont 2 (SF2 2.01/2.04) and SFZ text metadata parser.
 * Control-thread only (performs bounded heap allocation; NOT RT-safe). */

#ifndef FL_V2_SF2_SFZ_H
#define FL_V2_SF2_SFZ_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SF2_MAX_ZONES        128u
#define FL_SF2_MAX_TOTAL_FRAMES (16u * 1024u * 1024u)
#define FL_SFZ_MAX_PATH         128u
#define FL_SF2_NAME_LEN         24u
#define FL_SF2_BANK_NAME_LEN    32u

typedef enum fl_sf_status {
    FL_SF_OK              = 0,
    FL_SF_ERR_NULL        = -1,
    FL_SF_ERR_TOO_SMALL   = -2,
    FL_SF_ERR_FORMAT      = -3,
    FL_SF_ERR_LIMITS      = -4,
    FL_SF_ERR_NOMEM       = -5,
    FL_SF_ERR_NO_ZONES    = -6
} fl_sf_status_t;

typedef struct fl_sample_zone {
    float    *pcm;
    uint32_t  frames;
    uint32_t  sample_rate;
    uint8_t   lo_key;
    uint8_t   hi_key;
    uint8_t   root_key;
    uint8_t   lo_vel;
    uint8_t   hi_vel;
    uint8_t   loop_enable;
    uint32_t  loop_start;
    uint32_t  loop_end;
    float     tune_cents;
    char      name[FL_SF2_NAME_LEN];
} fl_sample_zone_t;

typedef struct fl_sample_bank {
    fl_sample_zone_t *zones;
    uint32_t          zone_count;
    char              bank_name[FL_SF2_BANK_NAME_LEN];
} fl_sample_bank_t;

typedef struct fl_sfz_region {
    char     sample_path[FL_SFZ_MAX_PATH];
    uint8_t  lo_key;
    uint8_t  hi_key;
    uint8_t  root_key;
    uint8_t  lo_vel;
    uint8_t  hi_vel;
    uint8_t  loop_enable;
    uint32_t loop_start;
    uint32_t loop_end;
    float    tune_cents;
} fl_sfz_region_t;

/* Parse an in-memory RIFF/sfbk SoundFont 2 file into normalized mono float32 zones.
 * On error, *out is safely zeroed and no memory is leaked. */
fl_sf_status_t fl_sf2_load_memory(const uint8_t *data, size_t len, fl_sample_bank_t *out);

/* Free all zone buffers owned by bank and zero the struct. */
void fl_sample_bank_free(fl_sample_bank_t *bank);

/* Parse an SFZ text manifest into an array of region descriptors.
 * Supports <global>, <group>, <region>, sample=, lokey=, hikey=, key=,
 * pitch_keycenter=, lovel=, hivel=, loop_mode=, loop_start=, loop_end=, tune=. */
fl_sf_status_t fl_sfz_parse_text(const char *sfz_text, size_t len,
                                 fl_sfz_region_t *out_regions,
                                 uint32_t max_regions,
                                 uint32_t *out_count);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SF2_SFZ_H */
