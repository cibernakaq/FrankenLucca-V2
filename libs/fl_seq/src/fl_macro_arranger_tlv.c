/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Versioned little-endian FLA2 TLV encoder/decoder with IEEE CRC-32 & bounds validation. */

#include "fl_macro_arranger_internal.h"

#include <math.h>
#include <string.h>

#define FLA2_HEADER_SIZE  16u
#define FLA2_VERSION      1u
#define FLA2_SEC_REC_SIZE 72u

static uint32_t fla2_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int b;
    for (i = 0u; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static void fla2_w16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void fla2_w32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static void fla2_wf32(uint8_t *p, float v)
{
    uint32_t bits = 0u;
    memcpy(&bits, &v, sizeof(bits));
    fla2_w32(p, bits);
}

static uint16_t fla2_r16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u));
}

static uint32_t fla2_r32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

static float fla2_rf32(const uint8_t *p)
{
    uint32_t bits = fla2_r32(p);
    float v = 0.0f;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

size_t fl_macro_arranger_save_tlv(const fl_macro_arranger_t *arr, uint8_t *buf, size_t capacity)
{
    uint32_t i;
    size_t payload_len, total_len, off = FLA2_HEADER_SIZE;
    if (arr == NULL) { return 0u; }

    payload_len = 8u + (size_t)arr->section_count * FLA2_SEC_REC_SIZE;
    total_len = FLA2_HEADER_SIZE + payload_len;
    if (buf == NULL || capacity < total_len) { return 0u; }

    fla2_w32(buf + off, arr->seed); off += 4u;
    buf[off++] = arr->section_count;
    buf[off++] = (uint8_t)arr->form_preset;
    buf[off++] = 0u;
    buf[off++] = 0u;

    for (i = 0u; i < (uint32_t)arr->section_count; ++i) {
        const fl_arr_section_t *s = &arr->sections[i];
        memcpy(buf + off, s->name, FL_ARR_NAME_LEN); off += FL_ARR_NAME_LEN;
        buf[off++] = (uint8_t)s->speac;
        buf[off++] = s->time_num;
        buf[off++] = s->time_den;
        buf[off++] = s->aksak_mode;
        fla2_w16(buf + off, s->bars); off += 2u;
        buf[off++] = s->tempo_mode;
        buf[off++] = (uint8_t)s->tension_curve;
        fla2_wf32(buf + off, s->bpm); off += 4u;
        fla2_wf32(buf + off, s->bpm_end); off += 4u;
        fla2_wf32(buf + off, s->tension_start); off += 4u;
        fla2_wf32(buf + off, s->tension_peak); off += 4u;
        fla2_wf32(buf + off, s->tension_end); off += 4u;
        buf[off++] = s->root_pc;
        buf[off++] = (uint8_t)s->scale;
        buf[off++] = s->chords_per_bar;
        buf[off++] = s->use_tonnetz;
        buf[off++] = s->auto_fill;
        buf[off++] = s->track_mask;
        buf[off++] = 0u;
        buf[off++] = 0u;
        memcpy(buf + off, s->track_algos, FL_SEQ_MAX_TRACKS); off += FL_SEQ_MAX_TRACKS;
        memcpy(buf + off, s->track_octaves, FL_SEQ_MAX_TRACKS); off += FL_SEQ_MAX_TRACKS;
        fla2_w32(buf + off, s->seed); off += 4u;
    }

    buf[0] = 'F'; buf[1] = 'L'; buf[2] = 'A'; buf[3] = '2';
    fla2_w32(buf + 4u, FLA2_VERSION);
    fla2_w32(buf + 8u, (uint32_t)payload_len);
    fla2_w32(buf + 12u, fla2_crc32(buf + FLA2_HEADER_SIZE, payload_len));
    return total_len;
}

fl_tlv_status_t fl_macro_arranger_load_tlv(fl_macro_arranger_t *arr, const uint8_t *buf, size_t len)
{
    uint32_t ver, payload_len, exp_crc, act_crc, seed, i;
    uint8_t sc, fp;
    size_t off = FLA2_HEADER_SIZE;

    if (arr == NULL || buf == NULL) { return FL_TLV_ERR_NULL; }
    if (len < FLA2_HEADER_SIZE + 8u) { return FL_TLV_ERR_TRUNCATED; }
    if (buf[0] != 'F' || buf[1] != 'L' || buf[2] != 'A' || buf[3] != '2') {
        return FL_TLV_ERR_BAD_MAGIC;
    }
    ver = fla2_r32(buf + 4u);
    if (ver != FLA2_VERSION) { return FL_TLV_ERR_UNSUPPORTED_VERSION; }
    payload_len = fla2_r32(buf + 8u);
    if ((size_t)payload_len != len - FLA2_HEADER_SIZE) { return FL_TLV_ERR_TRUNCATED; }
    exp_crc = fla2_r32(buf + 12u);
    act_crc = fla2_crc32(buf + FLA2_HEADER_SIZE, (size_t)payload_len);
    if (exp_crc != act_crc) { return FL_TLV_ERR_BAD_CRC; }

    seed = fla2_r32(buf + off); off += 4u;
    sc = buf[off++];
    fp = buf[off++];
    off += 2u;
    if (sc == 0u || sc > FL_ARR_MAX_SECTIONS || fp >= (uint8_t)FL_ARR_FORM_COUNT) {
        return FL_TLV_ERR_OUT_OF_RANGE;
    }
    if (8u + (size_t)sc * FLA2_SEC_REC_SIZE != (size_t)payload_len) {
        return FL_TLV_ERR_BAD_RECORD_LEN;
    }

    arr->seed = seed;
    arr->section_count = sc;
    arr->form_preset = (fl_arr_form_preset_t)fp;
    for (i = 0u; i < (uint32_t)sc; ++i) {
        fl_arr_section_t s;
        memset(&s, 0, sizeof(s));
        memcpy(s.name, buf + off, FL_ARR_NAME_LEN); off += FL_ARR_NAME_LEN;
        s.name[FL_ARR_NAME_LEN - 1u] = '\0';
        s.speac = (fl_arr_speac_t)buf[off++];
        s.time_num = buf[off++];
        s.time_den = buf[off++];
        s.aksak_mode = buf[off++];
        s.bars = fla2_r16(buf + off); off += 2u;
        s.tempo_mode = buf[off++];
        s.tension_curve = (fl_arr_tension_curve_t)buf[off++];
        s.bpm = fla2_rf32(buf + off); off += 4u;
        s.bpm_end = fla2_rf32(buf + off); off += 4u;
        s.tension_start = fla2_rf32(buf + off); off += 4u;
        s.tension_peak = fla2_rf32(buf + off); off += 4u;
        s.tension_end = fla2_rf32(buf + off); off += 4u;
        s.root_pc = buf[off++];
        s.scale = (fl_gen_scale_t)buf[off++];
        s.chords_per_bar = buf[off++];
        s.use_tonnetz = buf[off++];
        s.auto_fill = buf[off++];
        s.track_mask = buf[off++];
        off += 2u;
        memcpy(s.track_algos, buf + off, FL_SEQ_MAX_TRACKS); off += FL_SEQ_MAX_TRACKS;
        memcpy(s.track_octaves, buf + off, FL_SEQ_MAX_TRACKS); off += FL_SEQ_MAX_TRACKS;
        s.seed = fla2_r32(buf + off); off += 4u;

        if ((uint32_t)s.speac >= (uint32_t)FL_ARR_SPEAC_COUNT ||
            s.bars < 1u || s.bars > FL_ARR_MAX_BARS_PER_SEC ||
            s.time_num < 1u || s.time_num > 16u ||
            (s.time_den != 2u && s.time_den != 4u && s.time_den != 8u && s.time_den != 16u) ||
            s.aksak_mode >= (uint8_t)FL_AKSAK_COUNT ||
            s.tempo_mode >= (uint8_t)FL_ARR_TEMPO_COUNT ||
            (uint32_t)s.tension_curve >= (uint32_t)FL_ARR_CURVE_COUNT ||
            !isfinite(s.bpm) || s.bpm < 20.0f || s.bpm > 300.0f ||
            !isfinite(s.bpm_end) || s.bpm_end < 20.0f || s.bpm_end > 300.0f ||
            !isfinite(s.tension_start) || s.tension_start < 0.0f || s.tension_start > 1.0f ||
            !isfinite(s.tension_peak) || s.tension_peak < 0.0f || s.tension_peak > 1.0f ||
            !isfinite(s.tension_end) || s.tension_end < 0.0f || s.tension_end > 1.0f ||
            s.root_pc >= 12u || (uint32_t)s.scale >= (uint32_t)FL_GEN_SCALE_COUNT ||
            s.chords_per_bar < 1u || s.chords_per_bar > 4u ||
            s.track_mask == 0u) {
            return FL_TLV_ERR_OUT_OF_RANGE;
        }
        arr->sections[i] = s;
    }
    arr->cur_section = 0u;
    arr->cur_bar_in_sec = 0u;
    arr->cur_step_in_bar = 0u;
    arr->total_bar_pos = 0u;
    (void)fl_macro_arranger_compose(arr);
    return FL_TLV_OK;
}
