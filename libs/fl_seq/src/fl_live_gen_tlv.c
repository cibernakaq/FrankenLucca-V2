/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
#include "fl_v2/fl_live_gen.h"

#include <string.h>

static uint32_t crc32_ieee(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i, b;
    for (i = 0u; i < len; ++i) {
        crc ^= data[i];
        for (b = 0u; b < 8u; ++b) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static void put_u32_le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static uint32_t get_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

size_t fl_live_gen_save_tlv(const fl_live_gen_t *lg, uint8_t *buf, size_t capacity)
{
    size_t pos = 0u;
    uint32_t i, crc;
    /* Header: magic(4) + ver(1) + active_scene(1) + rsv(2) = 8 B */
    /* Rules: root(1)+scale(1)+deg(1)+tonnetz(1)+seed_lock(1)+drift_u8(1)+avoid(2)+weights(12)+seed_lo(4)+seed_hi(4) = 28 B */
    /* Tracks: 8 * 8 = 64 B */
    /* Scenes: 8 * 5 = 40 B (compact mute, dens, root, scale, drift_u8) */
    /* Total = 8 + 28 + 64 + 40 + 4(CRC) = 144 B (< 1 KB!) */
    const size_t total = 144u;
    if (lg == NULL || buf == NULL || capacity < total) {
        return 0u;
    }
    memcpy(buf + pos, FL_LIVE_GEN_MAGIC, 4u); pos += 4u;
    buf[pos++] = (uint8_t)FL_LIVE_GEN_VERSION;
    buf[pos++] = lg->active_scene;
    buf[pos++] = 0u;
    buf[pos++] = 0u;

    buf[pos++] = lg->rules.root_pc;
    buf[pos++] = lg->rules.scale_id;
    buf[pos++] = lg->rules.chord_degree;
    buf[pos++] = lg->rules.tonnetz_op;
    buf[pos++] = lg->rules.seed_lock;
    buf[pos++] = (uint8_t)(lg->rules.evolve_drift * 255.0f + 0.5f);
    buf[pos++] = (uint8_t)(lg->rules.avoid_pc_mask & 0xFFu);
    buf[pos++] = (uint8_t)((lg->rules.avoid_pc_mask >> 8u) & 0xFFu);
    memcpy(buf + pos, lg->rules.next_note_weights, 12u); pos += 12u;
    put_u32_le(buf + pos, (uint32_t)(lg->rules.rng_state & 0xFFFFFFFFu)); pos += 4u;
    put_u32_le(buf + pos, (uint32_t)((lg->rules.rng_state >> 32u) & 0xFFFFFFFFu)); pos += 4u;

    for (i = 0u; i < FL_LIVE_GEN_TRACKS; ++i) {
        const fl_live_track_cfg_t *tc = &lg->tracks[i];
        buf[pos++] = tc->role;
        buf[pos++] = tc->archetype;
        buf[pos++] = tc->source_track;
        buf[pos++] = tc->step_delay;
        buf[pos++] = (uint8_t)tc->harmonic_offset;
        buf[pos++] = tc->repeat_bars;
        buf[pos++] = tc->mutate_pct;
        buf[pos++] = tc->density_pct;
    }
    for (i = 0u; i < FL_LIVE_GEN_SCENES; ++i) {
        const fl_live_scene_t *sc = &lg->scenes[i];
        buf[pos++] = sc->mute_mask;
        buf[pos++] = sc->density_override;
        buf[pos++] = sc->root_pc;
        buf[pos++] = sc->scale_id;
        buf[pos++] = (uint8_t)(sc->evolve_drift * 255.0f + 0.5f);
    }
    crc = crc32_ieee(buf, pos);
    put_u32_le(buf + pos, crc);
    pos += 4u;
    return pos;
}

int fl_live_gen_load_tlv(fl_live_gen_t *lg, const uint8_t *buf, size_t len)
{
    size_t pos = 0u;
    uint32_t i, expected_crc, actual_crc, s_lo, s_hi;
    if (lg == NULL || buf == NULL || len != 144u) {
        return -1;
    }
    if (memcmp(buf, FL_LIVE_GEN_MAGIC, 4u) != 0) {
        return -2;
    }
    if (buf[4] != (uint8_t)FL_LIVE_GEN_VERSION) {
        return -3;
    }
    expected_crc = get_u32_le(buf + 140u);
    actual_crc = crc32_ieee(buf, 140u);
    if (expected_crc != actual_crc) {
        return -4;
    }
    pos = 5u;
    lg->active_scene = (uint8_t)(buf[pos++] % FL_LIVE_GEN_SCENES);
    lg->queued_scene = -1;
    pos += 2u;

    lg->rules.root_pc = (uint8_t)(buf[pos++] % 12u);
    lg->rules.scale_id = (uint8_t)(buf[pos++] % 12u);
    lg->rules.chord_degree = (uint8_t)(buf[pos++] % 7u);
    lg->rules.tonnetz_op = (uint8_t)(buf[pos++] % 4u);
    lg->rules.seed_lock = buf[pos++] ? 1u : 0u;
    lg->rules.evolve_drift = (float)buf[pos++] / 255.0f;
    lg->rules.avoid_pc_mask = (uint16_t)(buf[pos] | ((uint16_t)buf[pos + 1] << 8u)) & 0x0FFFu;
    pos += 2u;
    memcpy(lg->rules.next_note_weights, buf + pos, 12u); pos += 12u;
    s_lo = get_u32_le(buf + pos); pos += 4u;
    s_hi = get_u32_le(buf + pos); pos += 4u;
    lg->rules.rng_state = ((uint64_t)s_hi << 32u) | (uint64_t)s_lo;

    for (i = 0u; i < FL_LIVE_GEN_TRACKS; ++i) {
        fl_live_track_cfg_t *tc = &lg->tracks[i];
        tc->role = (uint8_t)(buf[pos++] % (uint8_t)FL_GEN_ROLE_COUNT);
        tc->archetype = (uint8_t)(buf[pos++] % (uint8_t)FL_GEN_ARCH_COUNT);
        tc->source_track = (uint8_t)(buf[pos++] % FL_LIVE_GEN_TRACKS);
        tc->step_delay = (uint8_t)(buf[pos++] % 9u);
        tc->harmonic_offset = (int8_t)buf[pos++];
        tc->repeat_bars = buf[pos++];
        if (tc->repeat_bars == 0u) tc->repeat_bars = 1u;
        tc->mutate_pct = buf[pos++];
        if (tc->mutate_pct > 100u) tc->mutate_pct = 100u;
        tc->density_pct = buf[pos++];
        if (tc->density_pct > 100u) tc->density_pct = 100u;
    }
    for (i = 0u; i < FL_LIVE_GEN_SCENES; ++i) {
        fl_live_scene_t *sc = &lg->scenes[i];
        sc->mute_mask = buf[pos++];
        sc->density_override = buf[pos++];
        if (sc->density_override > 100u) sc->density_override = 100u;
        sc->root_pc = (uint8_t)(buf[pos++] % 12u);
        sc->scale_id = (uint8_t)(buf[pos++] % 12u);
        sc->evolve_drift = (float)buf[pos++] / 255.0f;
    }
    return 0;
}

static const char k_b64url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static int b64url_val(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return 26 + (c - 'a');
    if (c >= '0' && c <= '9') return 52 + (c - '0');
    if (c == '-') return 62;
    if (c == '_') return 63;
    return -1;
}

size_t fl_live_gen_export_uri(const fl_live_gen_t *lg, char *out_uri, size_t capacity)
{
    static const char k_prefix[] = "flmix://";
    uint8_t raw[144];
    size_t n = fl_live_gen_save_tlv(lg, raw, sizeof(raw));
    size_t pos = 8u, i;
    if (n != 144u || out_uri == NULL || capacity < 208u) {
        return 0u;
    }
    memcpy(out_uri, k_prefix, 8u);
    for (i = 0u; i < n; i += 3u) {
        uint32_t v = ((uint32_t)raw[i] << 16u) | ((uint32_t)raw[i + 1u] << 8u) | (uint32_t)raw[i + 2u];
        out_uri[pos++] = k_b64url[(v >> 18u) & 63u];
        out_uri[pos++] = k_b64url[(v >> 12u) & 63u];
        out_uri[pos++] = k_b64url[(v >> 6u) & 63u];
        out_uri[pos++] = k_b64url[v & 63u];
    }
    out_uri[pos] = '\0';
    return pos;
}

int fl_live_gen_import_uri(fl_live_gen_t *lg, const char *uri)
{
    uint8_t raw[144];
    size_t i, o = 0u;
    if (lg == NULL || uri == NULL || strncmp(uri, "flmix://", 8u) != 0) {
        return -1;
    }
    if (strlen(uri + 8u) != 192u) {
        return -2;
    }
    for (i = 8u; i < 200u; i += 4u) {
        int a = b64url_val(uri[i]);
        int b = b64url_val(uri[i + 1u]);
        int c = b64url_val(uri[i + 2u]);
        int d = b64url_val(uri[i + 3u]);
        uint32_t v;
        if (a < 0 || b < 0 || c < 0 || d < 0) return -3;
        v = ((uint32_t)a << 18u) | ((uint32_t)b << 12u) | ((uint32_t)c << 6u) | (uint32_t)d;
        raw[o++] = (uint8_t)((v >> 16u) & 0xFFu);
        raw[o++] = (uint8_t)((v >> 8u) & 0xFFu);
        raw[o++] = (uint8_t)(v & 0xFFu);
    }
    return fl_live_gen_load_tlv(lg, raw, sizeof(raw));
}
