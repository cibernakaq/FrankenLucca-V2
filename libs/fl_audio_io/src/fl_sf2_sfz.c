/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room bounds-checked RIFF/sfbk SoundFont 2 and SFZ region parser. */

#include "fl_v2/fl_sf2_sfz.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd_u16_le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u));
}

static int16_t rd_i16_le(const uint8_t *p)
{
    return (int16_t)rd_u16_le(p);
}

static uint32_t rd_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8u)
         | ((uint32_t)p[2] << 16u)
         | ((uint32_t)p[3] << 24u);
}

static int fourcc_eq(const uint8_t *p, const char id[4])
{
    return p[0] == (uint8_t)id[0] && p[1] == (uint8_t)id[1]
        && p[2] == (uint8_t)id[2] && p[3] == (uint8_t)id[3];
}

static void copy_zstr(char *dst, size_t dst_cap, const uint8_t *src, size_t src_len)
{
    size_t i = 0u;
    if (dst_cap == 0u) {
        return;
    }
    while (i + 1u < dst_cap && i < src_len && src[i] != 0u) {
        uint8_t c = src[i];
        dst[i] = (c >= 32u && c < 127u) ? (char)c : ' ';
        i++;
    }
    dst[i] = '\0';
}

typedef struct sf2_igen_map {
    uint8_t  lo_key;
    uint8_t  hi_key;
    uint8_t  lo_vel;
    uint8_t  hi_vel;
    int32_t  root_override;
    uint8_t  loop_mode;
    float    tune_cents;
    uint8_t  has_map;
} sf2_igen_map_t;

static void sf2_apply_igen_maps(const uint8_t *ibag_ptr, size_t ibag_sz,
                                const uint8_t *igen_ptr, size_t igen_sz,
                                sf2_igen_map_t *maps, uint32_t num_shdr)
{
    uint32_t n_bags = (ibag_ptr != NULL && ibag_sz >= 8u) ? (uint32_t)(ibag_sz / 4u) : 0u;
    uint32_t n_gens = (igen_ptr != NULL && igen_sz >= 4u) ? (uint32_t)(igen_sz / 4u) : 0u;
    uint32_t b;
    if (n_bags < 2u || n_gens == 0u) {
        return;
    }
    for (b = 0u; b + 1u < n_bags; b++) {
        uint16_t g0 = rd_u16_le(ibag_ptr + (size_t)b * 4u);
        uint16_t g1 = rd_u16_le(ibag_ptr + (size_t)(b + 1u) * 4u);
        sf2_igen_map_t cur;
        uint32_t g;
        int32_t sample_id = -1;

        if (g1 <= g0 || g1 > n_gens) {
            continue;
        }
        cur.lo_key = 0u;
        cur.hi_key = 127u;
        cur.lo_vel = 0u;
        cur.hi_vel = 127u;
        cur.root_override = -1;
        cur.loop_mode = 0u;
        cur.tune_cents = 0.0f;
        cur.has_map = 1u;

        for (g = g0; g < g1; g++) {
            const uint8_t *gp = igen_ptr + (size_t)g * 4u;
            uint16_t oper = rd_u16_le(gp);
            uint16_t amt_u = rd_u16_le(gp + 2u);
            int16_t  amt_s = (int16_t)amt_u;
            switch (oper) {
                case 43u: /* keyRange */
                    cur.lo_key = (uint8_t)(gp[2] & 0x7Fu);
                    cur.hi_key = (uint8_t)(gp[3] & 0x7Fu);
                    if (cur.hi_key < cur.lo_key) {
                        uint8_t tmp = cur.lo_key;
                        cur.lo_key = cur.hi_key;
                        cur.hi_key = tmp;
                    }
                    break;
                case 44u: /* velRange */
                    cur.lo_vel = (uint8_t)(gp[2] & 0x7Fu);
                    cur.hi_vel = (uint8_t)(gp[3] & 0x7Fu);
                    if (cur.hi_vel < cur.lo_vel) {
                        uint8_t tmp = cur.lo_vel;
                        cur.lo_vel = cur.hi_vel;
                        cur.hi_vel = tmp;
                    }
                    break;
                case 51u: /* coarseTune (semitones) */
                    cur.tune_cents += (float)amt_s * 100.0f;
                    break;
                case 52u: /* fineTune (cents) */
                    cur.tune_cents += (float)amt_s;
                    break;
                case 53u: /* sampleID */
                    sample_id = (int32_t)amt_u;
                    break;
                case 54u: /* sampleModes */
                    cur.loop_mode = (uint8_t)((amt_u & 3u) == 1u || (amt_u & 3u) == 3u);
                    break;
                case 58u: /* overridingRootKey */
                    if (amt_s >= 0 && amt_s <= 127) {
                        cur.root_override = (int32_t)amt_s;
                    }
                    break;
                default:
                    break;
            }
        }
        if (sample_id >= 0 && (uint32_t)sample_id < num_shdr && !maps[sample_id].has_map) {
            maps[sample_id] = cur;
        }
    }
}

void fl_sample_bank_free(fl_sample_bank_t *bank)
{
    uint32_t i;
    if (bank == NULL) {
        return;
    }
    if (bank->zones != NULL) {
        for (i = 0u; i < bank->zone_count; i++) {
            free(bank->zones[i].pcm);
        }
        free(bank->zones);
    }
    memset(bank, 0, sizeof(*bank));
}

fl_sf_status_t fl_sf2_load_memory(const uint8_t *data, size_t len, fl_sample_bank_t *out)
{
    size_t pos = 12u;
    size_t end_riff;
    const uint8_t *smpl_ptr = NULL;
    size_t smpl_sz = 0u;
    const uint8_t *shdr_ptr = NULL;
    size_t shdr_sz = 0u;
    const uint8_t *ibag_ptr = NULL;
    size_t ibag_sz = 0u;
    const uint8_t *igen_ptr = NULL;
    size_t igen_sz = 0u;
    uint32_t smpl_frames;
    uint32_t num_shdr;
    uint32_t zone_cap = 0u;
    uint32_t total_frames = 0u;
    uint32_t i;
    sf2_igen_map_t *maps = NULL;

    if (data == NULL || out == NULL) {
        return FL_SF_ERR_NULL;
    }
    memset(out, 0, sizeof(*out));
    if (len < 12u) {
        return FL_SF_ERR_TOO_SMALL;
    }
    if (!fourcc_eq(data, "RIFF") || !fourcc_eq(data + 8u, "sfbk")) {
        return FL_SF_ERR_FORMAT;
    }

    end_riff = (size_t)rd_u32_le(data + 4u) + 8u;
    if (end_riff > len || end_riff < 12u) {
        end_riff = len;
    }

    while (pos + 8u <= end_riff) {
        const uint8_t *ck = data + pos;
        uint32_t ck_sz = rd_u32_le(ck + 4u);
        size_t payload = pos + 8u;
        size_t padded = (size_t)ck_sz + ((ck_sz & 1u) ? 1u : 0u);
        if (payload > end_riff || ck_sz > end_riff - payload) {
            break;
        }
        if (fourcc_eq(ck, "LIST") && ck_sz >= 4u) {
            const uint8_t *ltype = data + payload;
            size_t sub = payload + 4u;
            size_t sub_end = payload + (size_t)ck_sz;
            while (sub + 8u <= sub_end) {
                const uint8_t *sck = data + sub;
                uint32_t sck_sz = rd_u32_le(sck + 4u);
                size_t spay = sub + 8u;
                size_t spad = (size_t)sck_sz + ((sck_sz & 1u) ? 1u : 0u);
                if (spay > sub_end || sck_sz > sub_end - spay) {
                    break;
                }
                if (fourcc_eq(ltype, "INFO") && fourcc_eq(sck, "INAM")) {
                    copy_zstr(out->bank_name, sizeof(out->bank_name), data + spay, (size_t)sck_sz);
                } else if (fourcc_eq(ltype, "sdta") && fourcc_eq(sck, "smpl")) {
                    smpl_ptr = data + spay;
                    smpl_sz = (size_t)sck_sz;
                } else if (fourcc_eq(ltype, "pdta")) {
                    if (fourcc_eq(sck, "shdr")) {
                        shdr_ptr = data + spay;
                        shdr_sz = (size_t)sck_sz;
                    } else if (fourcc_eq(sck, "ibag")) {
                        ibag_ptr = data + spay;
                        ibag_sz = (size_t)sck_sz;
                    } else if (fourcc_eq(sck, "igen")) {
                        igen_ptr = data + spay;
                        igen_sz = (size_t)sck_sz;
                    }
                }
                if (spad > sub_end - spay) {
                    break;
                }
                sub = spay + spad;
            }
        }
        if (padded > end_riff - payload) {
            break;
        }
        pos = payload + padded;
    }

    if (smpl_ptr == NULL || shdr_ptr == NULL || shdr_sz < 46u || smpl_sz < 2u) {
        return FL_SF_ERR_FORMAT;
    }
    smpl_frames = (uint32_t)(smpl_sz / 2u);
    num_shdr = (uint32_t)(shdr_sz / 46u);
    if (num_shdr == 0u) {
        return FL_SF_ERR_NO_ZONES;
    }
    if (num_shdr > FL_SF2_MAX_ZONES) {
        num_shdr = FL_SF2_MAX_ZONES;
    }

    maps = (sf2_igen_map_t *)calloc(num_shdr, sizeof(sf2_igen_map_t));
    if (maps == NULL) {
        return FL_SF_ERR_NOMEM;
    }
    sf2_apply_igen_maps(ibag_ptr, ibag_sz, igen_ptr, igen_sz, maps, num_shdr);

    for (i = 0u; i < num_shdr; i++) {
        const uint8_t *sh = shdr_ptr + (size_t)i * 46u;
        uint32_t s_start = rd_u32_le(sh + 20u);
        uint32_t s_end = rd_u32_le(sh + 24u);
        if (sh[0] == 'E' && sh[1] == 'O' && sh[2] == 'S' && sh[3] == '\0') {
            break;
        }
        if (s_end > s_start && s_end <= smpl_frames) {
            zone_cap++;
        }
    }
    if (zone_cap == 0u) {
        free(maps);
        return FL_SF_ERR_NO_ZONES;
    }

    out->zones = (fl_sample_zone_t *)calloc(zone_cap, sizeof(fl_sample_zone_t));
    if (out->zones == NULL) {
        free(maps);
        return FL_SF_ERR_NOMEM;
    }

    for (i = 0u; i < num_shdr && out->zone_count < zone_cap; i++) {
        const uint8_t *sh = shdr_ptr + (size_t)i * 46u;
        uint32_t s_start = rd_u32_le(sh + 20u);
        uint32_t s_end = rd_u32_le(sh + 24u);
        uint32_t l_start = rd_u32_le(sh + 28u);
        uint32_t l_end = rd_u32_le(sh + 32u);
        uint32_t srate = rd_u32_le(sh + 36u);
        uint8_t  orig_pitch = sh[40];
        int8_t   pitch_corr = (int8_t)sh[41];
        uint32_t frames;
        uint32_t f;
        fl_sample_zone_t *z;

        if (sh[0] == 'E' && sh[1] == 'O' && sh[2] == 'S' && sh[3] == '\0') {
            break;
        }
        if (s_end <= s_start || s_end > smpl_frames) {
            continue;
        }
        frames = s_end - s_start;
        if (frames > FL_SF2_MAX_TOTAL_FRAMES - total_frames) {
            free(maps);
            fl_sample_bank_free(out);
            return FL_SF_ERR_LIMITS;
        }

        z = &out->zones[out->zone_count];
        z->pcm = (float *)malloc((size_t)frames * sizeof(float));
        if (z->pcm == NULL) {
            free(maps);
            fl_sample_bank_free(out);
            return FL_SF_ERR_NOMEM;
        }
        for (f = 0u; f < frames; f++) {
            int16_t s = rd_i16_le(smpl_ptr + (size_t)(s_start + f) * 2u);
            z->pcm[f] = (float)s * (1.0f / 32768.0f);
        }
        z->frames = frames;
        z->sample_rate = (srate >= 4000u && srate <= 384000u) ? srate : 44100u;
        z->lo_key = maps[i].has_map ? maps[i].lo_key : 0u;
        z->hi_key = maps[i].has_map ? maps[i].hi_key : 127u;
        z->lo_vel = maps[i].has_map ? maps[i].lo_vel : 0u;
        z->hi_vel = maps[i].has_map ? maps[i].hi_vel : 127u;
        if (maps[i].has_map && maps[i].root_override >= 0) {
            z->root_key = (uint8_t)maps[i].root_override;
        } else {
            z->root_key = (orig_pitch <= 127u) ? orig_pitch : 60u;
        }
        z->tune_cents = (float)pitch_corr + (maps[i].has_map ? maps[i].tune_cents : 0.0f);
        if (l_start >= s_start && l_end > l_start + 8u && l_end <= s_end) {
            z->loop_start = l_start - s_start;
            z->loop_end = l_end - s_start;
            z->loop_enable = maps[i].has_map ? maps[i].loop_mode : 1u;
        } else {
            z->loop_start = 0u;
            z->loop_end = 0u;
            z->loop_enable = 0u;
        }
        copy_zstr(z->name, sizeof(z->name), sh, 20u);
        total_frames += frames;
        out->zone_count++;
    }

    free(maps);
    if (out->zone_count == 0u) {
        fl_sample_bank_free(out);
        return FL_SF_ERR_NO_ZONES;
    }
    return FL_SF_OK;
}

static int parse_midi_note(const char *s, uint8_t *out_note)
{
    static const int8_t k_semi[7] = { 9, 11, 0, 2, 4, 5, 7 }; /* A..G */
    int c0;
    int semi;
    int oct = 0;
    int neg = 0;
    const char *p = s;

    if (s == NULL || s[0] == '\0') {
        return 0;
    }
    if (isdigit((unsigned char)s[0]) || s[0] == '-') {
        char *ep = NULL;
        long v = strtol(s, &ep, 10);
        if (ep != s && v >= 0 && v <= 127) {
            *out_note = (uint8_t)v;
            return 1;
        }
        return 0;
    }
    c0 = tolower((unsigned char)*p);
    if (c0 < 'a' || c0 > 'g') {
        return 0;
    }
    semi = k_semi[c0 - 'a'];
    p++;
    if (*p == '#') {
        semi++;
        p++;
    } else if (*p == 'b' || *p == 'B') {
        semi--;
        p++;
    }
    if (*p == '-') {
        neg = 1;
        p++;
    }
    if (!isdigit((unsigned char)*p)) {
        return 0;
    }
    while (isdigit((unsigned char)*p)) {
        oct = oct * 10 + (*p - '0');
        p++;
    }
    if (neg) {
        oct = -oct;
    }
    semi += (oct + 1) * 12;
    if (semi < 0 || semi > 127) {
        return 0;
    }
    *out_note = (uint8_t)semi;
    return 1;
}

static void sfz_apply_kv(fl_sfz_region_t *r, const char *key, const char *val)
{
    uint8_t note = 0u;
    if (strcmp(key, "sample") == 0) {
        size_t vl = strlen(val);
        if (vl >= FL_SFZ_MAX_PATH) {
            vl = FL_SFZ_MAX_PATH - 1u;
        }
        memcpy(r->sample_path, val, vl);
        r->sample_path[vl] = '\0';
    } else if (strcmp(key, "lokey") == 0 && parse_midi_note(val, &note)) {
        r->lo_key = note;
    } else if (strcmp(key, "hikey") == 0 && parse_midi_note(val, &note)) {
        r->hi_key = note;
    } else if (strcmp(key, "key") == 0 && parse_midi_note(val, &note)) {
        r->lo_key = note;
        r->hi_key = note;
        r->root_key = note;
    } else if (strcmp(key, "pitch_keycenter") == 0 && parse_midi_note(val, &note)) {
        r->root_key = note;
    } else if (strcmp(key, "lovel") == 0) {
        long v = strtol(val, NULL, 10);
        if (v >= 0 && v <= 127) {
            r->lo_vel = (uint8_t)v;
        }
    } else if (strcmp(key, "hivel") == 0) {
        long v = strtol(val, NULL, 10);
        if (v >= 0 && v <= 127) {
            r->hi_vel = (uint8_t)v;
        }
    } else if (strcmp(key, "loop_mode") == 0) {
        r->loop_enable = (strcmp(val, "loop_continuous") == 0 || strcmp(val, "loop_sustain") == 0) ? 1u : 0u;
    } else if (strcmp(key, "loop_start") == 0) {
        long v = strtol(val, NULL, 10);
        if (v >= 0) {
            r->loop_start = (uint32_t)v;
        }
    } else if (strcmp(key, "loop_end") == 0) {
        long v = strtol(val, NULL, 10);
        if (v >= 0) {
            r->loop_end = (uint32_t)v;
        }
    } else if (strcmp(key, "tune") == 0) {
        r->tune_cents = (float)strtod(val, NULL);
    }
}

static void sfz_default_region(fl_sfz_region_t *r)
{
    memset(r, 0, sizeof(*r));
    r->lo_key = 0u;
    r->hi_key = 127u;
    r->root_key = 60u;
    r->lo_vel = 0u;
    r->hi_vel = 127u;
}

fl_sf_status_t fl_sfz_parse_text(const char *sfz_text, size_t len,
                                 fl_sfz_region_t *out_regions,
                                 uint32_t max_regions,
                                 uint32_t *out_count)
{
    fl_sfz_region_t global_r;
    fl_sfz_region_t group_r;
    fl_sfz_region_t cur_r;
    int section = 0; /* 0=none, 1=global, 2=group, 3=region */
    uint32_t count = 0u;
    size_t i = 0u;

    if (sfz_text == NULL || out_regions == NULL || out_count == NULL) {
        return FL_SF_ERR_NULL;
    }
    *out_count = 0u;
    if (max_regions == 0u) {
        return FL_SF_ERR_LIMITS;
    }
    sfz_default_region(&global_r);
    group_r = global_r;
    cur_r = global_r;

    while (i < len) {
        char key[32];
        char val[FL_SFZ_MAX_PATH];
        size_t kl = 0u, vl = 0u;

        while (i < len && isspace((unsigned char)sfz_text[i])) {
            i++;
        }
        if (i >= len) {
            break;
        }
        if (i + 1u < len && sfz_text[i] == '/' && sfz_text[i + 1u] == '/') {
            while (i < len && sfz_text[i] != '\n') {
                i++;
            }
            continue;
        }
        if (sfz_text[i] == '<') {
            char tag[24];
            size_t tl = 0u;
            i++;
            while (i < len && sfz_text[i] != '>' && tl + 1u < sizeof(tag)) {
                tag[tl++] = (char)tolower((unsigned char)sfz_text[i++]);
            }
            tag[tl] = '\0';
            while (i < len && sfz_text[i] != '>') {
                i++;
            }
            if (i < len) {
                i++;
            }
            if (section == 3 && cur_r.sample_path[0] != '\0' && count < max_regions) {
                out_regions[count++] = cur_r;
            }
            if (strcmp(tag, "global") == 0) {
                section = 1;
            } else if (strcmp(tag, "group") == 0) {
                group_r = global_r;
                section = 2;
            } else if (strcmp(tag, "region") == 0) {
                cur_r = group_r;
                section = 3;
            } else {
                section = 0;
            }
            continue;
        }

        while (i < len && sfz_text[i] != '=' && !isspace((unsigned char)sfz_text[i])
               && kl + 1u < sizeof(key)) {
            key[kl++] = (char)tolower((unsigned char)sfz_text[i++]);
        }
        key[kl] = '\0';
        if (i >= len || sfz_text[i] != '=') {
            while (i < len && !isspace((unsigned char)sfz_text[i])) {
                i++;
            }
            continue;
        }
        i++; /* skip '=' */
        if (strcmp(key, "sample") == 0) {
            while (i < len && sfz_text[i] != '\r' && sfz_text[i] != '\n'
                   && sfz_text[i] != '<' && vl + 1u < sizeof(val)) {
                if (i + 1u < len && sfz_text[i] == '/' && sfz_text[i + 1u] == '/') {
                    break;
                }
                val[vl++] = sfz_text[i++];
            }
            while (vl > 0u && isspace((unsigned char)val[vl - 1u])) {
                vl--;
            }
        } else {
            while (i < len && !isspace((unsigned char)sfz_text[i])
                   && sfz_text[i] != '<' && vl + 1u < sizeof(val)) {
                val[vl++] = sfz_text[i++];
            }
        }
        val[vl] = '\0';
        if (section == 1) {
            sfz_apply_kv(&global_r, key, val);
        } else if (section == 2) {
            sfz_apply_kv(&group_r, key, val);
        } else if (section == 3) {
            sfz_apply_kv(&cur_r, key, val);
        }
    }

    if (section == 3 && cur_r.sample_path[0] != '\0' && count < max_regions) {
        out_regions[count++] = cur_r;
    }
    *out_count = count;
    return (count > 0u) ? FL_SF_OK : FL_SF_ERR_NO_ZONES;
}
