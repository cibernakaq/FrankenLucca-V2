/* SPDX-License-Identifier: Apache-2.0 */
/* Versioned little-endian FLS2 TLV encoder/decoder with IEEE CRC-32 & bounds guards. */

#include "fl_v2/fl_gen_pro.h"

#include <math.h>
#include <string.h>

#define FLS2_HEADER_SIZE   16u
#define FLS2_VERSION_V1    1u
#define FLS2_VERSION_V2    2u
#define FLS2_VERSION_V3    3u
#define FLS2_VERSION_V4    4u
#define FLS2_VERSION       5u
#define FLS2_TRACK_META    8u
#define FLS2_TRACK_META4   16u
#define FLS2_STEP_REC_V1   20u
#define FLS2_STEP_REC      21u
#define FLS2_V12_TRACKS    4u
#define FLS2_GEN_ARCH_LEN  104u
#define FLS2_SCENE_MAT_LEN 564u

static uint32_t fls2_crc32(const uint8_t *data, size_t len)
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

static void fls2_w16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void fls2_w32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static void fls2_wf32(uint8_t *p, float v)
{
    uint32_t bits = 0u;
    memcpy(&bits, &v, sizeof(bits));
    fls2_w32(p, bits);
}

static uint16_t fls2_r16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u));
}

static uint32_t fls2_r32(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) |
           ((uint32_t)p[3] << 24u);
}

static float fls2_rf32(const uint8_t *p)
{
    uint32_t bits = fls2_r32(p);
    float v = 0.0f;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

static int fls2_step_is_default(const fl_seq_step_t *s)
{
    return s->active == 0u && s->note == 0u && s->velocity == 0u &&
           s->gate_pct == 0u && s->ratchet == 0u && s->flags == 0u &&
           s->micro_ticks == 0 && s->p_lock_param == 0u &&
           s->trig_cond == 0u &&
           s->probability == 0.0f && s->p_lock_value == 0.0f;
}

size_t fl_seq_save_tlv(const fl_seq_t *seq, uint8_t *buf, size_t capacity)
{
    uint32_t t, s;
    uint32_t active_records = 0u;
    size_t payload_len;
    size_t total_len;
    size_t off = FLS2_HEADER_SIZE;

    if (seq == NULL) {
        return 0u;
    }
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        for (s = 0u; s < FL_SEQ_MAX_STEPS; ++s) {
            if (!fls2_step_is_default(&seq->tracks[t].steps[s])) {
                active_records++;
            }
        }
    }

    payload_len = 16u + (size_t)FL_SEQ_MAX_TRACKS * FLS2_TRACK_META4 +
                  (size_t)active_records * FLS2_STEP_REC;
    payload_len += (4u + FLS2_GEN_ARCH_LEN);
    payload_len += (4u + FLS2_SCENE_MAT_LEN);
    total_len = FLS2_HEADER_SIZE + payload_len;
    if (buf == NULL || capacity < total_len) {
        return 0u;
    }

    /* Global block (16 B) */
    fls2_wf32(buf + off, seq->bpm); off += 4u;
    fls2_wf32(buf + off, seq->swing); off += 4u;
    fls2_w32(buf + off, seq->rng_seed); off += 4u;
    fls2_w32(buf + off, active_records); off += 4u;

    /* Track metadata (8 x 16 B in FLS2 v4) */
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        const fl_seq_track_t *tr = &seq->tracks[t];
        fls2_w16(buf + off, (uint16_t)tr->length); off += 2u;
        buf[off++] = tr->midi_channel;
        buf[off++] = tr->clock_mul;
        buf[off++] = tr->clock_div;
        buf[off++] = tr->muted;
        buf[off++] = (uint8_t)tr->transpose;
        buf[off++] = tr->direction;
        buf[off++] = tr->aksak_mode;
        buf[off++] = (uint8_t)tr->vel_bias;
        fls2_w16(buf + off, tr->loop_start); off += 2u;
        fls2_w16(buf + off, tr->loop_len); off += 2u;
        buf[off++] = 0u;
        buf[off++] = 0u;
    }

    /* Sparse non-default step records (20 B each) */
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        for (s = 0u; s < FL_SEQ_MAX_STEPS; ++s) {
            const fl_seq_step_t *st = &seq->tracks[t].steps[s];
            if (fls2_step_is_default(st)) {
                continue;
            }
            fls2_w16(buf + off, (uint16_t)t); off += 2u;
            fls2_w16(buf + off, (uint16_t)s); off += 2u;
            buf[off++] = st->active;
            buf[off++] = st->note;
            buf[off++] = st->velocity;
            buf[off++] = st->gate_pct;
            buf[off++] = st->ratchet;
            buf[off++] = st->flags;
            buf[off++] = (uint8_t)st->micro_ticks;
            buf[off++] = st->p_lock_param;
            fls2_wf32(buf + off, st->probability); off += 4u;
            fls2_wf32(buf + off, st->p_lock_value); off += 4u;
            buf[off++] = st->trig_cond;
        }
    }

    /* Trailing v2.8.0 TLV record: FL_TLV_TAG_GEN_PRO_ARCH (0x001Au) */
    {
        uint32_t k;
        fls2_w16(buf + off, FL_TLV_TAG_GEN_PRO_ARCH); off += 2u;
        fls2_w16(buf + off, FLS2_GEN_ARCH_LEN); off += 2u;
        for (k = 0u; k < FL_SEQ_MAX_TRACKS; ++k) { buf[off++] = seq->gen_algo[k]; }
        for (k = 0u; k < FL_SEQ_MAX_TRACKS; ++k) { buf[off++] = seq->gen_run_mode[k]; }
        for (k = 0u; k < FL_SEQ_MAX_TRACKS; ++k) { fls2_wf32(buf + off, seq->gen_chaos[k]); off += 4u; }
        if (seq->architect != NULL) {
            const fl_architect_t *ar = seq->architect;
            buf[off++] = ar->style_id;
            buf[off++] = ar->meter_mode;
            buf[off++] = ar->duration_bars;
            buf[off++] = ar->speac_en;
            buf[off++] = ar->speac_state;
            buf[off++] = ar->auto_fill;
            buf[off++] = ar->has_swap;
            buf[off++] = 0u;
            fls2_w32(buf + off, ar->seed); off += 4u;
            fls2_w32(buf + off, ar->bar_idx); off += 4u;
            for (k = 0u; k < 8u; ++k) {
                buf[off++] = ar->tracks[k].algo;
                buf[off++] = ar->tracks[k].run_mode;
                buf[off++] = ar->tracks[k].density_pct;
                buf[off++] = ar->tracks[k].length_steps;
                buf[off++] = ar->tracks[k].mute;
            }
        } else {
            memset(buf + off, 0, 16u + 40u);
            off += 16u + 40u;
        }
    }

    /* Trailing v2.8.0 TLV record: FL_TLV_TAG_SCENE_MATRIX (0x001Bu) */
    {
        uint32_t r, c;
        fls2_w16(buf + off, FL_TLV_TAG_SCENE_MATRIX); off += 2u;
        fls2_w16(buf + off, FLS2_SCENE_MAT_LEN); off += 2u;
        fls2_w32(buf + off, seq->scene_matrix.rng); off += 4u;
        for (r = 0u; r < FL_SCENE_MAT_ROWS; ++r) { buf[off++] = (uint8_t)seq->scene_matrix.active_col[r]; }
        for (r = 0u; r < FL_SCENE_MAT_ROWS; ++r) { buf[off++] = (uint8_t)seq->scene_matrix.queued_col[r]; }
        for (r = 0u; r < FL_SCENE_MAT_ROWS; ++r) { fls2_w32(buf + off, seq->scene_matrix.bar_in_clip[r]); off += 4u; }
        for (r = 0u; r < FL_SCENE_MAT_ROWS; ++r) {
            for (c = 0u; c < FL_SCENE_MAT_COLS; ++c) {
                const fl_scene_clip_t *cl = &seq->scene_matrix.clips[r][c];
                buf[off++] = cl->populated;
                buf[off++] = cl->mute_mask;
                buf[off++] = cl->follow_action;
                buf[off++] = cl->bars;
                fls2_w32(buf + off, cl->pattern_seed); off += 4u;
            }
        }
    }

    /* Header: 'FLS2', version(u32), payload_len(u32), crc32(u32) */
    buf[0] = 'F'; buf[1] = 'L'; buf[2] = 'S'; buf[3] = '2';
    fls2_w32(buf + 4u, FLS2_VERSION);
    fls2_w32(buf + 8u, (uint32_t)payload_len);
    fls2_w32(buf + 12u, fls2_crc32(buf + FLS2_HEADER_SIZE, payload_len));
    return total_len;
}

fl_tlv_status_t fl_seq_load_tlv(fl_seq_t *seq, const uint8_t *buf, size_t len)
{
    uint32_t ver, payload_len, expected_crc, actual_crc;
    size_t off = FLS2_HEADER_SIZE;
    float bpm, swing;
    uint32_t seed, rec_count, t, r;
    size_t min_payload;

    if (seq == NULL || buf == NULL) {
        return FL_TLV_ERR_NULL;
    }
    if (len < FLS2_HEADER_SIZE) {
        return FL_TLV_ERR_TRUNCATED;
    }
    if (buf[0] != 'F' || buf[1] != 'L' || buf[2] != 'S' || buf[3] != '2') {
        return FL_TLV_ERR_BAD_MAGIC;
    }
    ver = fls2_r32(buf + 4u);
    if (ver != FLS2_VERSION_V1 && ver != FLS2_VERSION_V2 &&
        ver != FLS2_VERSION_V3 && ver != FLS2_VERSION_V4 &&
        ver != FLS2_VERSION) {
        return FL_TLV_ERR_UNSUPPORTED_VERSION;
    }
    payload_len = fls2_r32(buf + 8u);
    if ((size_t)payload_len != len - FLS2_HEADER_SIZE) {
        return FL_TLV_ERR_TRUNCATED;
    }
    expected_crc = fls2_r32(buf + 12u);
    actual_crc = fls2_crc32(buf + FLS2_HEADER_SIZE, (size_t)payload_len);
    if (expected_crc != actual_crc) {
        return FL_TLV_ERR_BAD_CRC;
    }

    {
        uint32_t file_tracks = (ver >= FLS2_VERSION_V3) ? FL_SEQ_MAX_TRACKS : FLS2_V12_TRACKS;
        size_t trk_meta_sz = (ver >= FLS2_VERSION_V4) ? FLS2_TRACK_META4 : FLS2_TRACK_META;
        min_payload = 16u + (size_t)file_tracks * trk_meta_sz;
        if ((size_t)payload_len < min_payload) {
            return FL_TLV_ERR_TRUNCATED;
        }

        bpm = fls2_rf32(buf + off); off += 4u;
        swing = fls2_rf32(buf + off); off += 4u;
        seed = fls2_r32(buf + off); off += 4u;
        rec_count = fls2_r32(buf + off); off += 4u;
        if (!isfinite(bpm) || bpm < 20.0f || bpm > 300.0f ||
            !isfinite(swing) || swing < 0.0f || swing > 0.45f) {
            return FL_TLV_ERR_OUT_OF_RANGE;
        }
        {
            size_t rec_sz = (ver == FLS2_VERSION_V1) ? FLS2_STEP_REC_V1 : FLS2_STEP_REC;
            size_t fixed_end = min_payload + (size_t)rec_count * rec_sz;
            if (rec_count > file_tracks * FL_SEQ_MAX_STEPS) {
                return FL_TLV_ERR_BAD_RECORD_LEN;
            }
            if (ver < FLS2_VERSION) {
                if (fixed_end != (size_t)payload_len) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            } else {
                if (fixed_end > (size_t)payload_len) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            }
        }

        fl_seq_reset(seq, seed);
        seq->bpm = bpm;
        seq->swing = swing;
        for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
            fl_seq_clear_track(seq, t);
        }

        for (t = 0u; t < file_tracks; ++t) {
            uint16_t tlen = fls2_r16(buf + off);
            uint8_t ch = buf[off + 2u];
            uint8_t mul = buf[off + 3u];
            uint8_t div = buf[off + 4u];
            uint8_t muted = buf[off + 5u];
            int8_t trans = (int8_t)buf[off + 6u];
            uint8_t dir = 0u, aksak = 0u;
            int8_t vbias = 0;
            uint16_t lstart = 0u, llen = 0u;
            if (ver >= FLS2_VERSION_V4) {
                dir = buf[off + 7u];
                aksak = buf[off + 8u];
                vbias = (int8_t)buf[off + 9u];
                lstart = fls2_r16(buf + off + 10u);
                llen = fls2_r16(buf + off + 12u);
                off += FLS2_TRACK_META4;
            } else {
                off += FLS2_TRACK_META;
            }
            if (tlen == 0u || tlen > FL_SEQ_MAX_STEPS || ch >= 16u ||
                mul == 0u || mul > 16u || div == 0u || div > 16u ||
                trans < -48 || trans > 48 ||
                dir >= (uint8_t)FL_SEQ_DIR_COUNT ||
                aksak >= (uint8_t)FL_AKSAK_COUNT ||
                vbias < -64 || vbias > 64 ||
                lstart >= FL_SEQ_MAX_STEPS || llen > FL_SEQ_MAX_STEPS) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            seq->tracks[t].length = (uint32_t)tlen;
            seq->tracks[t].midi_channel = ch;
            seq->tracks[t].clock_mul = mul;
            seq->tracks[t].clock_div = div;
            seq->tracks[t].muted = muted ? 1u : 0u;
            seq->tracks[t].transpose = trans;
            seq->tracks[t].direction = dir;
            seq->tracks[t].aksak_mode = aksak;
            seq->tracks[t].vel_bias = vbias;
            seq->tracks[t].loop_start = lstart;
            seq->tracks[t].loop_len = llen;
        }

        for (r = 0u; r < rec_count; ++r) {
            uint16_t tr_idx = fls2_r16(buf + off);
            uint16_t st_idx = fls2_r16(buf + off + 2u);
            fl_seq_step_t st;
            memset(&st, 0, sizeof(st));
            st.active = buf[off + 4u] ? 1u : 0u;
            st.note = buf[off + 5u];
            st.velocity = buf[off + 6u];
            st.gate_pct = buf[off + 7u];
            st.ratchet = buf[off + 8u];
            st.flags = buf[off + 9u];
            st.micro_ticks = (int8_t)buf[off + 10u];
            st.p_lock_param = buf[off + 11u];
            st.probability = fls2_rf32(buf + off + 12u);
            st.p_lock_value = fls2_rf32(buf + off + 16u);
            if (ver == FLS2_VERSION_V1) {
                st.trig_cond = 0u;
                off += FLS2_STEP_REC_V1;
            } else {
                st.trig_cond = buf[off + 20u];
                off += FLS2_STEP_REC;
            }

            if (tr_idx >= file_tracks || st_idx >= FL_SEQ_MAX_STEPS ||
                st.note > 127u || st.velocity > 127u ||
                st.gate_pct < 1u || st.gate_pct > 100u ||
                st.ratchet < 1u || st.ratchet > FL_SEQ_MAX_RATCHET ||
                st.micro_ticks < -48 || st.micro_ticks > 48 ||
                st.trig_cond >= (uint8_t)FL_TRIG_COND_COUNT ||
                !isfinite(st.probability) || st.probability < 0.0f || st.probability > 1.0f ||
                !isfinite(st.p_lock_value)) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            seq->tracks[tr_idx].steps[st_idx] = st;
        }

        /* Trailing v2.8.0 TLV records (FLS2 v5+) */
        while (off < len) {
            uint16_t tag, rlen;
            const uint8_t *rec;
            if (len - off < 4u) { return FL_TLV_ERR_TRUNCATED; }
            tag = fls2_r16(buf + off);
            rlen = fls2_r16(buf + off + 2u);
            off += 4u;
            if ((size_t)rlen > len - off) { return FL_TLV_ERR_TRUNCATED; }
            rec = buf + off;
            off += (size_t)rlen;

            if (tag == FL_TLV_TAG_GEN_PRO_ARCH) {
                uint32_t k;
                size_t p = 0u;
                if (rlen != FLS2_GEN_ARCH_LEN) { return FL_TLV_ERR_BAD_RECORD_LEN; }
                for (k = 0u; k < FL_SEQ_MAX_TRACKS; ++k) {
                    uint8_t a = rec[p++];
                    if (a >= (uint8_t)FL_GEN_PRO_TOTAL) { return FL_TLV_ERR_INVALID_ENUM; }
                    seq->gen_algo[k] = a;
                }
                for (k = 0u; k < FL_SEQ_MAX_TRACKS; ++k) {
                    uint8_t m = rec[p++];
                    if (m > (uint8_t)FL_GEN_RUN_AUTO_S) { return FL_TLV_ERR_INVALID_ENUM; }
                    seq->gen_run_mode[k] = m;
                }
                for (k = 0u; k < FL_SEQ_MAX_TRACKS; ++k) {
                    float ch = fls2_rf32(rec + p); p += 4u;
                    if (!isfinite(ch)) { return FL_TLV_ERR_NON_FINITE; }
                    if (ch < 0.0f || ch > 1.0f) { return FL_TLV_ERR_OUT_OF_RANGE; }
                    seq->gen_chaos[k] = ch;
                }
                if (seq->architect != NULL) {
                    fl_architect_t *ar = seq->architect;
                    uint8_t st_id = rec[p++];
                    uint8_t meter = rec[p++];
                    uint8_t dbars = rec[p++];
                    ar->style_id = (st_id < 15u) ? st_id : 0u;
                    ar->meter_mode = (meter <= 3u) ? meter : 0u;
                    ar->duration_bars = (dbars >= 4u && dbars <= 64u) ? dbars : 16u;
                    ar->speac_en = rec[p++] ? 1u : 0u;
                    ar->speac_state = (rec[p] <= 4u) ? rec[p] : 0u; p++;
                    ar->auto_fill = rec[p++] ? 1u : 0u;
                    ar->has_swap = rec[p++] ? 1u : 0u;
                    p++; /* rsv */
                    ar->seed = fls2_r32(rec + p); p += 4u;
                    ar->bar_idx = fls2_r32(rec + p); p += 4u;
                    for (k = 0u; k < 8u; ++k) {
                        uint8_t ta = rec[p++];
                        uint8_t tm = rec[p++];
                        ar->tracks[k].algo = (ta < (uint8_t)FL_GEN_PRO_TOTAL) ? ta : 0u;
                        ar->tracks[k].run_mode = (tm <= (uint8_t)FL_GEN_RUN_AUTO_S) ? tm : 0u;
                        ar->tracks[k].density_pct = rec[p++];
                        ar->tracks[k].length_steps = rec[p++];
                        ar->tracks[k].mute = rec[p++] ? 1u : 0u;
                    }
                }
            } else if (tag == FL_TLV_TAG_SCENE_MATRIX) {
                uint32_t row, col;
                size_t p = 0u;
                if (rlen != FLS2_SCENE_MAT_LEN) { return FL_TLV_ERR_BAD_RECORD_LEN; }
                seq->scene_matrix.rng = fls2_r32(rec + p); p += 4u;
                for (row = 0u; row < FL_SCENE_MAT_ROWS; ++row) {
                    int8_t ac = (int8_t)rec[p++];
                    if (ac < -1 || ac >= (int8_t)FL_SCENE_MAT_COLS) { return FL_TLV_ERR_OUT_OF_RANGE; }
                    seq->scene_matrix.active_col[row] = ac;
                }
                for (row = 0u; row < FL_SCENE_MAT_ROWS; ++row) {
                    int8_t qc = (int8_t)rec[p++];
                    if (qc < -1 || qc >= (int8_t)FL_SCENE_MAT_COLS) { return FL_TLV_ERR_OUT_OF_RANGE; }
                    seq->scene_matrix.queued_col[row] = qc;
                }
                for (row = 0u; row < FL_SCENE_MAT_ROWS; ++row) {
                    seq->scene_matrix.bar_in_clip[row] = fls2_r32(rec + p); p += 4u;
                }
                for (row = 0u; row < FL_SCENE_MAT_ROWS; ++row) {
                    for (col = 0u; col < FL_SCENE_MAT_COLS; ++col) {
                        fl_scene_clip_t *cl = &seq->scene_matrix.clips[row][col];
                        cl->populated = rec[p++] ? 1u : 0u;
                        cl->mute_mask = rec[p++];
                        cl->follow_action = rec[p++];
                        if (cl->follow_action > (uint8_t)FL_CLIP_FOLLOW_STOP) {
                            return FL_TLV_ERR_INVALID_ENUM;
                        }
                        cl->bars = rec[p++];
                        if (cl->populated && (cl->bars < 1u || cl->bars > 16u)) {
                            return FL_TLV_ERR_OUT_OF_RANGE;
                        }
                        cl->pattern_seed = fls2_r32(rec + p); p += 4u;
                    }
                }
            }
        }
    }
    return FL_TLV_OK;
}
