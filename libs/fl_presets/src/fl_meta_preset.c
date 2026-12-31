/* SPDX-License-Identifier: Apache-2.0 */
/* FLM2 Meta-Preset bundle serializer & 16 curated factory kits. */

#include "fl_v2/fl_meta_preset.h"
#include "fl_v2/fl_gen_lab.h"

#include <stdlib.h>
#include <string.h>

#define FLM2_HEADER_SIZE 56u /* 4 magic + 4 ver + 4 payload + 4 crc + 32 name + 1 cat + 1 flags + 2 rsv + 4 core_len + 4 seq_len */

static void m_w16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void m_w32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static uint16_t m_r16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u));
}

static uint32_t m_r32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

typedef struct fl_meta_factory_def {
    fl_meta_preset_info_t info;
    fl_gen_algo_t         algo;
    fl_gen_scale_t        scale;
    float                 bpm;
    uint8_t               root_note;
    uint8_t               track_len;
    fl_trig_cond_t        accent_cond;
    uint8_t               rsv;
} fl_meta_factory_def_t;

static const fl_meta_factory_def_t k_meta_factory[FL_META_FACTORY_COUNT] = {
    { { "Terrain Pulse Kit",     FL_CAT_BASS,  FL_META_FLAG_HAS_SEQ,  960u, 0x1011u }, FL_GEN_ALGO_AKSAK,           FL_GEN_SCALE_MINOR_NATURAL, 124.0f, 36u, 16u, FL_TRIG_2_2,   0u },
    { { "Supersaw Anthem Seq",   FL_CAT_LEAD,  FL_META_FLAG_HAS_SEQ,  982u, 0x1022u }, FL_GEN_ALGO_FL_PAT_V2,       FL_GEN_SCALE_MAJOR,         132.0f, 48u, 16u, FL_TRIG_1_2,   0u },
    { { "Modal Bell Polyrhythm", FL_CAT_PLUCK, FL_META_FLAG_HAS_SEQ, 1010u, 0x1033u }, FL_GEN_ALGO_POLYRHYTHM,      FL_GEN_SCALE_PENTATONIC_MINOR, 110.0f, 60u, 12u, FL_TRIG_1_3, 0u },
    { { "Vector Orbit Dreams",   FL_CAT_PAD,   FL_META_FLAG_HAS_SEQ, 1024u, 0x1044u }, FL_GEN_ALGO_TONNETZ_MACRO,   FL_GEN_SCALE_LYDIAN,         92.0f, 48u, 16u, FL_TRIG_4_4,   0u },
    { { "Membrane Tribal Groove",FL_CAT_PERC,  FL_META_FLAG_HAS_SEQ, 1051u, 0x1055u }, FL_GEN_ALGO_SYMBOLIC_GROOVE, FL_GEN_SCALE_PHRYGIAN,      128.0f, 36u, 16u, FL_TRIG_FILL,  0u },
    { { "Sitar Jawari Raga",     FL_CAT_PLUCK, FL_META_FLAG_HAS_SEQ, 1062u, 0x1066u }, FL_GEN_ALGO_ACAD_MARKOV,     FL_GEN_SCALE_HARMONIC_MINOR,104.0f, 48u, 16u, FL_TRIG_PRE,   0u },
    { { "FBM Wind Cathedral",    FL_CAT_PAD,   FL_META_FLAG_HAS_SEQ, 1084u, 0x1077u }, FL_GEN_ALGO_ACAD_LSYSTEM,    FL_GEN_SCALE_DORIAN,         78.0f, 48u, 16u, FL_TRIG_1_4,   0u },
    { { "ChordMem Deep House",   FL_CAT_KEYS,  FL_META_FLAG_HAS_SEQ, 1101u, 0x1088u }, FL_GEN_ALGO_CHORD_COND,      FL_GEN_SCALE_MINOR_NATURAL, 122.0f, 48u, 16u, FL_TRIG_2_4,   0u },
    { { "VA Pro Classic Acid",   FL_CAT_BASS,  FL_META_FLAG_HAS_SEQ,   20u, 0x1099u }, FL_GEN_ALGO_AKSAK,           FL_GEN_SCALE_PHRYGIAN,      134.0f, 36u, 16u, FL_TRIG_FILL,  0u },
    { { "Hyper8 FM Machine",     FL_CAT_LEAD,  FL_META_FLAG_HAS_SEQ,   80u, 0x10AAu }, FL_GEN_ALGO_FRONTIER_CHAOS,  FL_GEN_SCALE_MINOR_NATURAL, 126.0f, 48u, 16u, FL_TRIG_NOT_FIRST, 0u },
    { { "Vitalis PAD Drift",     FL_CAT_PAD,   FL_META_FLAG_HAS_SEQ,  100u, 0x10BBu }, FL_GEN_ALGO_TONNETZ_MACRO,   FL_GEN_SCALE_MIXOLYDIAN,     88.0f, 48u, 16u, FL_TRIG_3_3,   0u },
    { { "Vox Pro SATB Canon",    FL_CAT_VOCAL, FL_META_FLAG_HAS_SEQ,  180u, 0x10CCu }, FL_GEN_ALGO_CANON,           FL_GEN_SCALE_MAJOR,          96.0f, 55u, 16u, FL_TRIG_NEI,   0u },
    { { "Acid-303 Warehouse",    FL_CAT_BASS,  FL_META_FLAG_HAS_SEQ,  740u, 0x10DDu }, FL_GEN_ALGO_SYMBOLIC_GROOVE, FL_GEN_SCALE_OCTATONIC_HW,  138.0f, 33u, 16u, FL_TRIG_NOT_FILL, 0u },
    { { "Drum-Syn Breaks",       FL_CAT_PERC,  FL_META_FLAG_HAS_SEQ,  600u, 0x10EEu }, FL_GEN_ALGO_FL_PAT_V2,       FL_GEN_SCALE_CHROMATIC,     130.0f, 36u, 16u, FL_TRIG_2_3,   0u },
    { { "Frodhes Neo-Soul",      FL_CAT_KEYS,  FL_META_FLAG_HAS_SEQ,  880u, 0x10FFu }, FL_GEN_ALGO_CHORD_COND,      FL_GEN_SCALE_DORIAN,         94.0f, 48u, 16u, FL_TRIG_FIRST, 0u },
    { { "Wavefold Buchla Arp",   FL_CAT_FX,    FL_META_FLAG_HAS_SEQ,  940u, 0x1100u }, FL_GEN_ALGO_FRONTIER_CHAOS,  FL_GEN_SCALE_HEXATONIC_AUG, 118.0f, 48u, 16u, FL_TRIG_NOT_PRE, 0u }
};

size_t fl_meta_preset_save(const fl_core_t *core, const fl_seq_t *seq,
                           const fl_meta_preset_info_t *info,
                           uint8_t *buf, size_t capacity)
{
    uint8_t core_tmp[4096];
    uint8_t *seq_tmp = NULL;
    size_t core_len, seq_len = 0u, payload_len, total_len;
    uint8_t flags = 0u;
    uint8_t cat = 0u;
    const char *name = "Untitled";

    if (core == NULL || buf == NULL) {
        return 0u;
    }
    core_len = fl_core_save_state(core, core_tmp, sizeof(core_tmp));
    if (core_len == 0u) {
        return 0u;
    }
    if (seq != NULL) {
        size_t seq_cap = 16384u;
        seq_tmp = (uint8_t *)malloc(seq_cap);
        if (seq_tmp == NULL) {
            return 0u;
        }
        seq_len = fl_seq_save_tlv(seq, seq_tmp, seq_cap);
        if (seq_len == 0u) {
            free(seq_tmp);
            return 0u;
        }
        flags |= FL_META_FLAG_HAS_SEQ;
    }

    payload_len = (FLM2_HEADER_SIZE - 16u) + core_len + seq_len;
    total_len = FLM2_HEADER_SIZE + core_len + seq_len;
    if (capacity < total_len) {
        free(seq_tmp);
        return 0u;
    }

    if (info != NULL) {
        cat = info->category;
        if (info->name[0] != '\0') {
            name = info->name;
        }
    }

    memset(buf, 0, FLM2_HEADER_SIZE);
    buf[0] = 'F'; buf[1] = 'L'; buf[2] = 'M'; buf[3] = '2';
    m_w32(buf + 4u, FL_META_VERSION);
    m_w32(buf + 8u, (uint32_t)payload_len);
    {
        size_t name_len = strlen(name);
        if (name_len >= FL_META_NAME_LEN) { name_len = FL_META_NAME_LEN - 1u; }
        memcpy(buf + 16u, name, name_len);
    }
    buf[48u] = cat;
    buf[49u] = flags;
    m_w16(buf + 50u, info != NULL ? info->preset_id : 0u);
    m_w32(buf + 52u, (uint32_t)core_len);
    /* Store seq_len inside header? Let's reuse payload_len - 40 - core_len! Wait: explicit is better. */
    memcpy(buf + FLM2_HEADER_SIZE, core_tmp, core_len);
    if (seq_len > 0u && seq_tmp != NULL) {
        memcpy(buf + FLM2_HEADER_SIZE + core_len, seq_tmp, seq_len);
    }
    free(seq_tmp);
    m_w32(buf + 12u, fl_tlv_crc32(buf + 16u, payload_len));
    return total_len;
}

fl_tlv_status_t fl_meta_preset_load(fl_core_t *core, fl_seq_t *seq,
                                    const uint8_t *buf, size_t len,
                                    fl_meta_preset_info_t *out_info)
{
    uint32_t ver, payload_len, expected_crc, core_len;
    size_t seq_len;
    uint8_t flags;
    fl_tlv_status_t st;

    if (core == NULL || buf == NULL) {
        return FL_TLV_ERR_NULL;
    }
    if (len < FLM2_HEADER_SIZE) {
        return FL_TLV_ERR_TRUNCATED;
    }
    if (memcmp(buf, FL_META_MAGIC_BYTES, 4u) != 0) {
        return FL_TLV_ERR_BAD_MAGIC;
    }
    ver = m_r32(buf + 4u);
    if (ver != FL_META_VERSION) {
        return FL_TLV_ERR_UNSUPPORTED_VERSION;
    }
    payload_len = m_r32(buf + 8u);
    if ((size_t)payload_len != len - 16u || payload_len < (FLM2_HEADER_SIZE - 16u)) {
        return FL_TLV_ERR_TRUNCATED;
    }
    expected_crc = m_r32(buf + 12u);
    if (fl_tlv_crc32(buf + 16u, (size_t)payload_len) != expected_crc) {
        return FL_TLV_ERR_BAD_CRC;
    }
    flags = buf[49u];
    core_len = m_r32(buf + 52u);
    if ((size_t)core_len > len - FLM2_HEADER_SIZE) {
        return FL_TLV_ERR_BAD_RECORD_LEN;
    }
    seq_len = (len - FLM2_HEADER_SIZE) - (size_t)core_len;

    st = fl_core_load_state(core, buf + FLM2_HEADER_SIZE, (size_t)core_len);
    if (st != FL_TLV_OK) {
        return st;
    }
    if ((flags & FL_META_FLAG_HAS_SEQ) != 0u && seq != NULL && seq_len > 0u) {
        st = fl_seq_load_tlv(seq, buf + FLM2_HEADER_SIZE + core_len, seq_len);
        if (st != FL_TLV_OK) {
            return st;
        }
    }
    if (out_info != NULL) {
        memset(out_info, 0, sizeof(*out_info));
        memcpy(out_info->name, buf + 16u, FL_META_NAME_LEN - 1u);
        out_info->name[FL_META_NAME_LEN - 1u] = '\0';
        out_info->category = buf[48u];
        out_info->flags = flags;
        out_info->preset_id = m_r16(buf + 50u);
    }
    return FL_TLV_OK;
}

uint32_t fl_meta_preset_factory_count(void)
{
    return FL_META_FACTORY_COUNT;
}

const fl_meta_preset_info_t *fl_meta_preset_factory_info(uint32_t index)
{
    if (index >= FL_META_FACTORY_COUNT) {
        return NULL;
    }
    return &k_meta_factory[index].info;
}

int fl_meta_preset_apply_factory(fl_core_t *core, fl_seq_t *seq, uint32_t index)
{
    const fl_meta_factory_def_t *def;
    if (core == NULL || index >= FL_META_FACTORY_COUNT) {
        return 0;
    }
    def = &k_meta_factory[index];
    if (!fl_preset_apply(core, def->info.preset_id)) {
        return 0;
    }
    fl_core_set_param(core, FL_PARAM_BPM, def->bpm);

    if (seq != NULL) {
        fl_gen_config_t gcfg;
        uint32_t s;
        fl_seq_reset(seq, def->info.seed);
        fl_seq_set_bpm(seq, def->bpm);
        fl_gen_config_default(&gcfg, def->algo);
        gcfg.seed = def->info.seed;
        gcfg.length = def->track_len;
        gcfg.root_note = def->root_note;
        gcfg.scale = def->scale;
        (void)fl_gen_generate_ensemble(seq, &gcfg);

        /* Stamp characteristic trig condition on alternating active steps of track 0 */
        for (s = 1u; s < (uint32_t)def->track_len; s += 2u) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, 0u, s, &st) && st.active) {
                st.trig_cond = (uint8_t)def->accent_cond;
                (void)fl_seq_set_step(seq, 0u, s, &st);
            }
        }
    }
    return 1;
}
