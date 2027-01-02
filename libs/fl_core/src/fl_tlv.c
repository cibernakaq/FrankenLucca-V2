/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_tlv.h"

#include <math.h>
#include <string.h>

static void fl_put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void fl_put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static void fl_put_f32_le(uint8_t *p, float v)
{
    uint32_t bits = 0u;
    memcpy(&bits, &v, sizeof(bits));
    fl_put_le32(p, bits);
}

static uint16_t fl_get_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u));
}

static uint32_t fl_get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) |
           ((uint32_t)p[3] << 24u);
}

static float fl_get_f32_le(const uint8_t *p)
{
    uint32_t bits = fl_get_le32(p);
    float v = 0.0f;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

/* IEEE 802.3 CRC-32 (reflected polynomial 0xEDB88320, zero global state). */
uint32_t fl_tlv_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int bit;

    if (data == NULL && len > 0u) {
        return 0u;
    }
    for (i = 0u; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (bit = 0; bit < 8; ++bit) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

size_t fl_tlv_encode_snapshot(const fl_tlv_snapshot_t *snap, uint8_t *buf, size_t capacity)
{
    size_t payload_bytes = 0u;
    size_t total_bytes;
    size_t off;
    uint32_t i;
    uint32_t mseg_cnt;
    uint32_t crc;
    uint8_t  dp_tmp[600];
    size_t   dp_len = 0u;

    if (snap == NULL) {
        return 0u;
    }

    payload_bytes += (size_t)FL_PARAM_COUNT * (4u + 8u);
    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        const fl_smat_slot_t *sl = &snap->smat.slots[i];
        if (sl->enabled) {
            int is_ex = (sl->curve != 0u || sl->polarity != 0u || sl->bypass != 0u);
            payload_bytes += is_ex ? (4u + 12u) : (4u + 8u);
        }
    }

    mseg_cnt = snap->mseg_node_count;
    if (mseg_cnt > FL_MSEG_MAX_NODES) {
        mseg_cnt = FL_MSEG_MAX_NODES;
    }
    payload_bytes += (size_t)mseg_cnt * (4u + 16u);
    if (snap->has_ext) {
        payload_bytes += (4u + 12u); /* SEND_CFG */
        payload_bytes += (4u + 20u); /* ARP_CFG */
        payload_bytes += (4u + 24u); /* SLOPE_CFG */
    }
    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        const fl_smat_slot_t *sl = &snap->smat.slots[i];
        if (sl->enabled && (sl->slew_rise_ms > 0.0f || sl->slew_fall_ms > 0.0f)) {
            payload_bytes += (4u + 12u); /* SMAT_SLEW */
        }
    }
    if (snap->has_motion) {
        payload_bytes += 2u * (4u + 76u); /* MOTION_LANE x2: 4B hdr + 2*4B f32 + 16*4B f32 */
    }
    if (snap->has_auto_lane) {
        payload_bytes += (4u + 8u + (size_t)FL_AUTO_LANE_POINTS * 4u); /* AUTO_LANE */
    }
    if (snap->has_play_artic) {
        payload_bytes += (4u + 16u); /* PLAY_ARTIC: 12B flags + 4B strike_pos */
    }
    if (snap->flav_lock_count > 0u) {
        uint32_t fln = snap->flav_lock_count > 16u ? 16u : snap->flav_lock_count;
        payload_bytes += (size_t)fln * (4u + 24u); /* 4B hdr + 1B note + 3B pad + 5*4B f32 */
    }
    if (snap->has_deep_parity) {
        dp_len = fl_deep_parity_save_tlv(&snap->deep_parity, dp_tmp, sizeof(dp_tmp));
        if (dp_len > 0u) {
            payload_bytes += (4u + dp_len);
        }
    }
    if (snap->has_organic_mod) {
        payload_bytes += (4u + (size_t)FL_TIDE_COUNT * 4u);
    }
    total_bytes = FL_TLV_HEADER_BYTES + payload_bytes;

    if (buf == NULL || capacity < total_bytes) {
        return total_bytes;
    }

    off = FL_TLV_HEADER_BYTES;

    /* Parameters */
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)i);
        float val = fl_param_sanitize((fl_param_id_t)i, snap->params[i]);
        fl_put_le16(buf + off, FL_TLV_TAG_PARAM_F32);
        fl_put_le16(buf + off + 2u, 8u);
        fl_put_le32(buf + off + 4u, desc != NULL ? desc->stable_tag : 0u);
        fl_put_f32_le(buf + off + 8u, val);
        off += 12u;
    }

    /* Enabled SMAT slots */
    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        const fl_smat_slot_t *sl = &snap->smat.slots[i];
        if (!sl->enabled) {
            continue;
        }
        if (sl->curve != 0u || sl->polarity != 0u || sl->bypass != 0u) {
            fl_put_le16(buf + off, FL_TLV_TAG_SMAT_SLOT_EX);
            fl_put_le16(buf + off + 2u, 12u);
            buf[off + 4u] = (uint8_t)i;
            buf[off + 5u] = sl->src;
            buf[off + 6u] = sl->dst;
            buf[off + 7u] = sl->via_src;
            buf[off + 8u] = sl->curve;
            buf[off + 9u] = sl->polarity;
            buf[off + 10u] = sl->bypass;
            buf[off + 11u] = 0u;
            fl_put_f32_le(buf + off + 12u, sl->amount);
            off += 16u;
        } else {
            fl_put_le16(buf + off, FL_TLV_TAG_SMAT_SLOT);
            fl_put_le16(buf + off + 2u, 8u);
            buf[off + 4u] = (uint8_t)i;
            buf[off + 5u] = sl->src;
            buf[off + 6u] = sl->dst;
            buf[off + 7u] = sl->via_src;
            fl_put_f32_le(buf + off + 8u, sl->amount);
            off += 12u;
        }
    }

    /* MSEG nodes */
    for (i = 0u; i < mseg_cnt; ++i) {
        const fl_mseg_node_t *n = &snap->mseg_nodes[i];
        fl_put_le16(buf + off, FL_TLV_TAG_MSEG_NODE);
        fl_put_le16(buf + off + 2u, 16u);
        buf[off + 4u] = (uint8_t)i;
        buf[off + 5u] = (uint8_t)(n->flags & 0x07u);
        fl_put_le16(buf + off + 6u, 0u);
        fl_put_f32_le(buf + off + 8u, n->time_s);
        fl_put_f32_le(buf + off + 12u, n->level);
        fl_put_f32_le(buf + off + 16u, n->curve);
        off += 20u;
    }

    if (snap->has_ext) {
        fl_put_le16(buf + off, FL_TLV_TAG_SEND_CFG);
        fl_put_le16(buf + off + 2u, 12u);
        fl_put_f32_le(buf + off + 4u, snap->send_lvl[0]);
        fl_put_f32_le(buf + off + 8u, snap->send_lvl[1]);
        fl_put_f32_le(buf + off + 12u, snap->send_lvl[2]);
        off += 16u;

        fl_put_le16(buf + off, FL_TLV_TAG_ARP_CFG);
        fl_put_le16(buf + off + 2u, 20u);
        buf[off + 4u] = snap->arp_enabled;
        buf[off + 5u] = snap->arp_mode;
        buf[off + 6u] = snap->arp_octaves;
        buf[off + 7u] = snap->arp_latch;
        buf[off + 8u] = snap->arp_div_idx;
        buf[off + 9u] = snap->arp_ratchet;
        buf[off + 10u] = snap->arp_euclid_k;
        buf[off + 11u] = snap->arp_euclid_n;
        fl_put_f32_le(buf + off + 12u, snap->arp_bpm);
        fl_put_f32_le(buf + off + 16u, snap->arp_gate_pct);
        fl_put_f32_le(buf + off + 20u, snap->arp_swing);
        off += 24u;

        fl_put_le16(buf + off, FL_TLV_TAG_SLOPE_CFG);
        fl_put_le16(buf + off + 2u, 24u);
        buf[off + 4u] = snap->slope_mode;
        buf[off + 5u] = 0u;
        fl_put_le16(buf + off + 6u, 0u);
        fl_put_f32_le(buf + off + 8u, snap->slope_rate_hz);
        fl_put_f32_le(buf + off + 12u, snap->slope_shape);
        fl_put_f32_le(buf + off + 16u, snap->slope_curve);
        fl_put_f32_le(buf + off + 20u, snap->slope_smooth);
        fl_put_f32_le(buf + off + 24u, snap->slope_shift);
        off += 28u;
    }

    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        const fl_smat_slot_t *sl = &snap->smat.slots[i];
        if (!sl->enabled || (sl->slew_rise_ms <= 0.0f && sl->slew_fall_ms <= 0.0f)) {
            continue;
        }
        fl_put_le16(buf + off, FL_TLV_TAG_SMAT_SLEW);
        fl_put_le16(buf + off + 2u, 12u);
        buf[off + 4u] = (uint8_t)i;
        buf[off + 5u] = 0u;
        fl_put_le16(buf + off + 6u, 0u);
        fl_put_f32_le(buf + off + 8u, sl->slew_rise_ms);
        fl_put_f32_le(buf + off + 12u, sl->slew_fall_ms);
        off += 16u;
    }

    if (snap->has_motion) {
        uint32_t ml, s;
        for (ml = 0u; ml < 2u; ++ml) {
            fl_put_le16(buf + off, FL_TLV_TAG_MOTION_LANE);
            fl_put_le16(buf + off + 2u, 76u);
            buf[off + 4u] = (uint8_t)ml;
            buf[off + 5u] = snap->motion_enabled[ml] ? 1u : 0u;
            buf[off + 6u] = (snap->motion_length[ml] >= 1u && snap->motion_length[ml] <= 16u)
                ? snap->motion_length[ml] : 16u;
            buf[off + 7u] = 0u;
            fl_put_f32_le(buf + off + 8u, snap->motion_div_beats[ml]);
            fl_put_f32_le(buf + off + 12u, snap->motion_smooth[ml]);
            for (s = 0u; s < 16u; ++s) {
                fl_put_f32_le(buf + off + 16u + s * 4u, snap->motion_steps[ml][s]);
            }
            off += 80u;
        }
    }

    if (snap->has_auto_lane) {
        uint32_t p;
        const uint16_t al_len = (uint16_t)(8u + FL_AUTO_LANE_POINTS * 4u);
        fl_put_le16(buf + off, FL_TLV_TAG_AUTO_LANE);
        fl_put_le16(buf + off + 2u, al_len);
        buf[off + 4u] = snap->auto_enabled ? 1u : 0u;
        buf[off + 5u] = snap->auto_target_param_id;
        fl_put_le16(buf + off + 6u, 0u);
        fl_put_f32_le(buf + off + 8u, snap->auto_rate_bars);
        for (p = 0u; p < FL_AUTO_LANE_POINTS; ++p) {
            fl_put_f32_le(buf + off + 12u + p * 4u, snap->auto_points[p]);
        }
        off += (size_t)(4u + al_len);
    }
    if (snap->has_play_artic) {
        fl_put_le16(buf + off, FL_TLV_TAG_PLAY_ARTIC);
        fl_put_le16(buf + off + 2u, 16u);
        memcpy(buf + off + 4u, snap->pa_bytes, 12u);
        fl_put_f32_le(buf + off + 16u, snap->pa_strike_pos);
        off += 20u;
    }
    {
        uint32_t fln = snap->flav_lock_count > 16u ? 16u : snap->flav_lock_count;
        uint32_t fi, fk;
        for (fi = 0u; fi < fln; ++fi) {
            fl_put_le16(buf + off, FL_TLV_TAG_FLAV_LOCK);
            fl_put_le16(buf + off + 2u, 24u);
            buf[off + 4u] = (uint8_t)(snap->flav_lock_notes[fi] & 0x7Fu);
            buf[off + 5u] = 0u; buf[off + 6u] = 0u; buf[off + 7u] = 0u;
            for (fk = 0u; fk < 5u; ++fk) {
                fl_put_f32_le(buf + off + 8u + fk * 4u, snap->flav_lock_vals[fi][fk]);
            }
            off += 28u;
        }
    }
    if (snap->has_deep_parity && dp_len > 0u) {
        fl_put_le16(buf + off, FL_TLV_TAG_DEEP_PARITY);
        fl_put_le16(buf + off + 2u, (uint16_t)dp_len);
        memcpy(buf + off + 4u, dp_tmp, dp_len);
        off += 4u + dp_len;
    }
    if (snap->has_organic_mod) {
        uint32_t ok;
        fl_put_le16(buf + off, FL_TLV_TAG_ORGANIC_MOD);
        fl_put_le16(buf + off + 2u, (uint16_t)(FL_TIDE_COUNT * 4u));
        for (ok = 0u; ok < FL_TIDE_COUNT; ++ok) {
            float rv = snap->organic_tide_rates[ok];
            if (!isfinite(rv) || rv < 0.01f) { rv = 0.01f; }
            if (rv > 10.0f) { rv = 10.0f; }
            fl_put_f32_le(buf + off + 4u + ok * 4u, rv);
        }
        off += 4u + (size_t)FL_TIDE_COUNT * 4u;
    }

    crc = fl_tlv_crc32(buf + FL_TLV_HEADER_BYTES, payload_bytes);
    memcpy(buf, FL_TLV_MAGIC_BYTES, 4u);
    fl_put_le16(buf + 4u, FL_TLV_VERSION);
    fl_put_le16(buf + 6u, 0u);
    fl_put_le32(buf + 8u, (uint32_t)payload_bytes);
    fl_put_le32(buf + 12u, crc);

    return total_bytes;
}

fl_tlv_status_t fl_tlv_decode_snapshot(const uint8_t *buf, size_t len, fl_tlv_snapshot_t *out_snap)
{
    uint16_t version;
    uint32_t payload_bytes;
    uint32_t expected_crc;
    uint32_t actual_crc;
    size_t off;
    size_t payload_end;
    uint32_t i;
    fl_tlv_snapshot_t tmp;

    if (buf == NULL || out_snap == NULL) {
        return FL_TLV_ERR_NULL;
    }
    if (len < FL_TLV_HEADER_BYTES) {
        return FL_TLV_ERR_BUFFER_TOO_SMALL;
    }
    if (memcmp(buf, FL_TLV_MAGIC_BYTES, 4u) != 0) {
        return FL_TLV_ERR_BAD_MAGIC;
    }

    version = fl_get_le16(buf + 4u);
    if (version != FL_TLV_VERSION) {
        return FL_TLV_ERR_UNSUPPORTED_VERSION;
    }

    payload_bytes = fl_get_le32(buf + 8u);
    if ((size_t)payload_bytes > len - FL_TLV_HEADER_BYTES) {
        return FL_TLV_ERR_TRUNCATED;
    }

    expected_crc = fl_get_le32(buf + 12u);
    actual_crc = fl_tlv_crc32(buf + FL_TLV_HEADER_BYTES, (size_t)payload_bytes);
    if (actual_crc != expected_crc) {
        return FL_TLV_ERR_BAD_CRC;
    }

    /* Decode into a clean temporary snapshot so errors never partially mutate output. */
    memset(&tmp, 0, sizeof(tmp));
    fl_smat_init(&tmp.smat);
    for (i = 0u; i < (uint32_t)FL_PARAM_COUNT; ++i) {
        const fl_param_desc_t *desc = fl_param_get_desc((fl_param_id_t)i);
        tmp.params[i] = (desc != NULL) ? desc->default_val : 0.0f;
    }

    off = FL_TLV_HEADER_BYTES;
    payload_end = FL_TLV_HEADER_BYTES + (size_t)payload_bytes;

    while (off < payload_end) {
        uint16_t tag;
        uint16_t rec_len;
        const uint8_t *rec;

        if (payload_end - off < 4u) {
            return FL_TLV_ERR_TRUNCATED;
        }
        tag = fl_get_le16(buf + off);
        rec_len = fl_get_le16(buf + off + 2u);
        off += 4u;

        if ((size_t)rec_len > payload_end - off) {
            return FL_TLV_ERR_TRUNCATED;
        }
        rec = buf + off;
        off += (size_t)rec_len;

        switch (tag) {
        case FL_TLV_TAG_PARAM_F32: {
            uint32_t stable_tag;
            float val;
            fl_param_id_t pid;
            const fl_param_desc_t *desc;
            if (rec_len != 8u) {
                return FL_TLV_ERR_BAD_RECORD_LEN;
            }
            stable_tag = fl_get_le32(rec);
            val = fl_get_f32_le(rec + 4u);
            if (!isfinite(val)) {
                return FL_TLV_ERR_NON_FINITE;
            }
            if (fl_param_find_by_tag(stable_tag, &pid)) {
                desc = fl_param_get_desc(pid);
                if (desc == NULL || val < desc->min_val || val > desc->max_val) {
                    return FL_TLV_ERR_OUT_OF_RANGE;
                }
                tmp.params[pid] = fl_param_sanitize(pid, val);
            }
            break;
        }
        case FL_TLV_TAG_SMAT_SLOT: {
            uint8_t slot;
            uint8_t src;
            uint8_t dst;
            uint8_t via;
            float amt;
            if (rec_len != 8u) {
                return FL_TLV_ERR_BAD_RECORD_LEN;
            }
            slot = rec[0];
            src = rec[1];
            dst = rec[2];
            via = rec[3];
            amt = fl_get_f32_le(rec + 4u);
            if (!isfinite(amt)) {
                return FL_TLV_ERR_NON_FINITE;
            }
            if (slot >= FL_SMAT_MAX_SLOTS) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            if (src >= (uint8_t)FL_MOD_SRC_COUNT ||
                dst >= (uint8_t)FL_MOD_DST_COUNT ||
                via >= (uint8_t)FL_MOD_SRC_COUNT) {
                return FL_TLV_ERR_INVALID_ENUM;
            }
            if (amt < -1.0f || amt > 1.0f) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            (void)fl_smat_set_slot(&tmp.smat, slot,
                                   (fl_mod_src_t)src, (fl_mod_dst_t)dst,
                                   (fl_mod_src_t)via, amt);
            break;
        }
        case FL_TLV_TAG_SMAT_SLOT_EX: {
            uint8_t slot, src, dst, via, curve, pol, byp;
            float amt;
            if (rec_len != 12u) {
                return FL_TLV_ERR_BAD_RECORD_LEN;
            }
            slot = rec[0];
            src = rec[1];
            dst = rec[2];
            via = rec[3];
            curve = rec[4];
            pol = rec[5];
            byp = rec[6];
            amt = fl_get_f32_le(rec + 8u);
            if (!isfinite(amt)) {
                return FL_TLV_ERR_NON_FINITE;
            }
            if (slot >= FL_SMAT_MAX_SLOTS) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            if (src >= (uint8_t)FL_MOD_SRC_COUNT ||
                dst >= (uint8_t)FL_MOD_DST_COUNT ||
                via >= (uint8_t)FL_MOD_SRC_COUNT ||
                curve >= (uint8_t)FL_MOD_CURVE_COUNT ||
                pol >= (uint8_t)FL_MOD_POL_COUNT) {
                return FL_TLV_ERR_INVALID_ENUM;
            }
            if (amt < -1.0f || amt > 1.0f) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            (void)fl_smat_set_slot_ex(&tmp.smat, slot,
                                      (fl_mod_src_t)src, (fl_mod_dst_t)dst,
                                      (fl_mod_src_t)via, amt,
                                      (fl_mod_curve_t)curve,
                                      (fl_mod_polarity_t)pol,
                                      byp ? 1u : 0u);
            break;
        }
        case FL_TLV_TAG_MSEG_NODE: {
            uint8_t idx;
            uint8_t flags;
            float t_s;
            float lvl;
            float crv;
            if (rec_len != 16u) {
                return FL_TLV_ERR_BAD_RECORD_LEN;
            }
            idx = rec[0];
            flags = rec[1];
            t_s = fl_get_f32_le(rec + 4u);
            lvl = fl_get_f32_le(rec + 8u);
            crv = fl_get_f32_le(rec + 12u);
            if (!isfinite(t_s) || !isfinite(lvl) || !isfinite(crv)) {
                return FL_TLV_ERR_NON_FINITE;
            }
            if (idx >= FL_MSEG_MAX_NODES) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            if (t_s < 0.001f || t_s > 30.0f || lvl < 0.0f || lvl > 1.0f || crv < -4.0f || crv > 4.0f) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            tmp.mseg_nodes[idx].time_s = t_s;
            tmp.mseg_nodes[idx].level = lvl;
            tmp.mseg_nodes[idx].curve = crv;
            tmp.mseg_nodes[idx].flags = (uint8_t)(flags & 0x07u);
            if ((uint32_t)idx + 1u > tmp.mseg_node_count) {
                tmp.mseg_node_count = (uint32_t)idx + 1u;
            }
            break;
        }
        case FL_TLV_TAG_SEND_CFG: {
            uint32_t sb;
            if (rec_len != 12u) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            for (sb = 0u; sb < 3u; ++sb) {
                float sv = fl_get_f32_le(rec + sb * 4u);
                if (!isfinite(sv)) { return FL_TLV_ERR_NON_FINITE; }
                if (sv < 0.0f || sv > 1.0f) { return FL_TLV_ERR_OUT_OF_RANGE; }
                tmp.send_lvl[sb] = sv;
            }
            tmp.has_ext = 1u;
            break;
        }
        case FL_TLV_TAG_ARP_CFG: {
            float bpm, gate, swg;
            if (rec_len != 20u) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            bpm = fl_get_f32_le(rec + 8u);
            gate = fl_get_f32_le(rec + 12u);
            swg = fl_get_f32_le(rec + 16u);
            if (!isfinite(bpm) || !isfinite(gate) || !isfinite(swg)) { return FL_TLV_ERR_NON_FINITE; }
            if (bpm < 20.0f || bpm > 300.0f || gate < 1.0f || gate > 100.0f || swg < 0.0f || swg > 0.5f) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            tmp.arp_enabled = rec[0] ? 1u : 0u;
            tmp.arp_mode = rec[1];
            tmp.arp_octaves = rec[2];
            tmp.arp_latch = rec[3] ? 1u : 0u;
            tmp.arp_div_idx = rec[4];
            tmp.arp_ratchet = rec[5];
            tmp.arp_euclid_k = rec[6];
            tmp.arp_euclid_n = rec[7];
            tmp.arp_bpm = bpm;
            tmp.arp_gate_pct = gate;
            tmp.arp_swing = swg;
            tmp.has_ext = 1u;
            break;
        }
        case FL_TLV_TAG_SLOPE_CFG: {
            float rt, sh, cr, sm, sf;
            if (rec_len != 24u) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            rt = fl_get_f32_le(rec + 4u);
            sh = fl_get_f32_le(rec + 8u);
            cr = fl_get_f32_le(rec + 12u);
            sm = fl_get_f32_le(rec + 16u);
            sf = fl_get_f32_le(rec + 20u);
            if (!isfinite(rt) || !isfinite(sh) || !isfinite(cr) || !isfinite(sm) || !isfinite(sf)) {
                return FL_TLV_ERR_NON_FINITE;
            }
            tmp.slope_mode = rec[0];
            tmp.slope_rate_hz = rt;
            tmp.slope_shape = sh;
            tmp.slope_curve = cr;
            tmp.slope_smooth = sm;
            tmp.slope_shift = sf;
            tmp.has_ext = 1u;
            break;
        }
        case FL_TLV_TAG_SMAT_SLEW: {
            uint8_t slot;
            float rise, fall;
            if (rec_len != 12u) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            slot = rec[0];
            rise = fl_get_f32_le(rec + 4u);
            fall = fl_get_f32_le(rec + 8u);
            if (!isfinite(rise) || !isfinite(fall)) { return FL_TLV_ERR_NON_FINITE; }
            if (slot >= FL_SMAT_MAX_SLOTS || rise < 0.0f || fall < 0.0f) { return FL_TLV_ERR_OUT_OF_RANGE; }
            (void)fl_smat_set_slot_slew(&tmp.smat, slot, rise, fall);
            break;
        }
        case FL_TLV_TAG_MOTION_LANE: {
            uint8_t ml, en, len_s;
            float div_b, sm;
            uint32_t s;
            if (rec_len != 76u) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            ml = rec[0];
            en = rec[1];
            len_s = rec[2];
            if (ml >= 2u || len_s < 1u || len_s > 16u) { return FL_TLV_ERR_OUT_OF_RANGE; }
            div_b = fl_get_f32_le(rec + 4u);
            sm = fl_get_f32_le(rec + 8u);
            if (!isfinite(div_b) || !isfinite(sm)) { return FL_TLV_ERR_NON_FINITE; }
            if (div_b < 0.0625f || div_b > 8.0f || sm < 0.0f || sm > 0.96f) {
                return FL_TLV_ERR_OUT_OF_RANGE;
            }
            for (s = 0u; s < 16u; ++s) {
                float sv = fl_get_f32_le(rec + 12u + s * 4u);
                if (!isfinite(sv)) { return FL_TLV_ERR_NON_FINITE; }
                if (sv < -1.0f || sv > 1.0f) { return FL_TLV_ERR_OUT_OF_RANGE; }
                tmp.motion_steps[ml][s] = sv;
            }
            tmp.motion_enabled[ml] = en ? 1u : 0u;
            tmp.motion_length[ml] = len_s;
            tmp.motion_div_beats[ml] = div_b;
            tmp.motion_smooth[ml] = sm;
            tmp.has_motion = 1u;
            break;
        }
        case FL_TLV_TAG_AUTO_LANE: {
            uint8_t en, pid;
            float rb;
            uint32_t p;
            if (rec_len != (uint16_t)(8u + FL_AUTO_LANE_POINTS * 4u)) {
                return FL_TLV_ERR_BAD_RECORD_LEN;
            }
            en = rec[0];
            pid = rec[1];
            if (pid >= (uint8_t)FL_PARAM_COUNT) { return FL_TLV_ERR_INVALID_ENUM; }
            rb = fl_get_f32_le(rec + 4u);
            if (!isfinite(rb)) { return FL_TLV_ERR_NON_FINITE; }
            if (rb < 0.25f || rb > 16.0f) { return FL_TLV_ERR_OUT_OF_RANGE; }
            for (p = 0u; p < FL_AUTO_LANE_POINTS; ++p) {
                float pv = fl_get_f32_le(rec + 8u + p * 4u);
                if (!isfinite(pv)) { return FL_TLV_ERR_NON_FINITE; }
                if (pv < 0.0f || pv > 1.0f) { return FL_TLV_ERR_OUT_OF_RANGE; }
                tmp.auto_points[p] = pv;
            }
            tmp.auto_enabled = en ? 1u : 0u;
            tmp.auto_target_param_id = pid;
            tmp.auto_rate_bars = rb;
            tmp.has_auto_lane = 1u;
            break;
        }
        case FL_TLV_TAG_PLAY_ARTIC: {
            float sp;
            if (rec_len != 16u) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            sp = fl_get_f32_le(rec + 12u);
            if (!isfinite(sp)) { return FL_TLV_ERR_NON_FINITE; }
            if (sp < 0.05f || sp > 0.95f) { return FL_TLV_ERR_OUT_OF_RANGE; }
            memcpy(tmp.pa_bytes, rec, 12u);
            tmp.pa_strike_pos = sp;
            tmp.has_play_artic = 1u;
            break;
        }
        case FL_TLV_TAG_FLAV_LOCK: {
            uint32_t fk;
            if (rec_len != 24u) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            if (tmp.flav_lock_count < 16u) {
                uint32_t slot = tmp.flav_lock_count;
                tmp.flav_lock_notes[slot] = (uint8_t)(rec[0] & 0x7Fu);
                for (fk = 0u; fk < 5u; ++fk) {
                    float fv = fl_get_f32_le(rec + 4u + fk * 4u);
                    if (!isfinite(fv)) { return FL_TLV_ERR_NON_FINITE; }
                    tmp.flav_lock_vals[slot][fk] = fv;
                }
                tmp.flav_lock_count++;
            }
            break;
        }
        case FL_TLV_TAG_DEEP_PARITY: {
            int rc;
            if (rec_len < 540u || rec_len > 1024u) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            fl_deep_parity_init(&tmp.deep_parity);
            rc = fl_deep_parity_load_tlv(&tmp.deep_parity, rec, (size_t)rec_len);
            if (rc != 0) {
                return (rc == -3) ? FL_TLV_ERR_UNSUPPORTED_VERSION : FL_TLV_ERR_OUT_OF_RANGE;
            }
            tmp.has_deep_parity = 1u;
            break;
        }
        case FL_TLV_TAG_ORGANIC_MOD: {
            uint32_t ok;
            if (rec_len != (uint16_t)(FL_TIDE_COUNT * 4u)) { return FL_TLV_ERR_BAD_RECORD_LEN; }
            for (ok = 0u; ok < FL_TIDE_COUNT; ++ok) {
                float rv = fl_get_f32_le(rec + ok * 4u);
                if (!isfinite(rv)) { return FL_TLV_ERR_NON_FINITE; }
                if (rv < 0.01f || rv > 10.0f) { return FL_TLV_ERR_OUT_OF_RANGE; }
                tmp.organic_tide_rates[ok] = rv;
            }
            tmp.has_organic_mod = 1u;
            break;
        }
        default:
            /* Unknown tag safely skipped (bounds already verified). */
            break;
        }
    }

    *out_snap = tmp;
    return FL_TLV_OK;
}
