/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room MIDI 2.0 Universal MIDI Packet (UMP 1.1, M2-104-UM) parser & encoder.
 * Zero mutable globals, zero heap allocation, zero UB, FTZ-safe float outputs. */

#include "fl_v2/fl_ump.h"

#include <string.h>

static uint32_t ump_scale_up(uint32_t src_val, uint32_t src_bits, uint32_t dst_bits)
{
    uint32_t scale_bits = dst_bits - src_bits;
    uint32_t dst_val = src_val << scale_bits;
    uint32_t center = 1u << (src_bits - 1u);
    uint32_t repeat_bits, repeat_mask, repeat_val;
    if (src_val <= center) {
        return dst_val;
    }
    repeat_bits = src_bits - 1u;
    repeat_mask = (1u << repeat_bits) - 1u;
    repeat_val = src_val & repeat_mask;
    while (scale_bits > 0u) {
        if (scale_bits >= repeat_bits) {
            dst_val |= repeat_val << (scale_bits - repeat_bits);
            scale_bits -= repeat_bits;
        } else {
            dst_val |= repeat_val >> (repeat_bits - scale_bits);
            scale_bits = 0u;
        }
    }
    return dst_val;
}

uint16_t fl_ump_scale_7_to_16(uint8_t val7)
{
    return (uint16_t)(ump_scale_up((uint32_t)(val7 & 0x7Fu), 7u, 16u) & 0xFFFFu);
}

uint32_t fl_ump_scale_7_to_32(uint8_t val7)
{
    return ump_scale_up((uint32_t)(val7 & 0x7Fu), 7u, 32u);
}

uint32_t fl_ump_scale_14_to_32(uint16_t val14)
{
    return ump_scale_up((uint32_t)(val14 & 0x3FFFu), 14u, 32u);
}

static float ump_u32_to_unit(uint32_t v)
{
    return (float)((double)v / 4294967295.0);
}

static float ump_u32_to_bipolar(uint32_t v)
{
    double delta = (double)v - 2147483648.0;
    float norm = (delta >= 0.0)
        ? (float)(delta / 2147483647.0)
        : (float)(delta / 2147483648.0);
    if (norm < -1.0f) { return -1.0f; }
    if (norm > 1.0f) { return 1.0f; }
    return norm;
}

uint32_t fl_ump_word_count(uint32_t word0)
{
    uint32_t mt = (word0 >> 28u) & 0x0Fu;
    switch (mt) {
    case 0x0u: /* Utility (32-bit) */
    case 0x1u: /* System Real Time / Common (32-bit) */
    case 0x2u: /* MIDI 1.0 Channel Voice (32-bit) */
    case 0x6u: /* Reserved 32-bit */
    case 0x7u: /* Reserved 32-bit */
        return 1u;
    case 0x3u: /* Data 64-bit / SysEx7 */
    case 0x4u: /* MIDI 2.0 Channel Voice (64-bit) */
    case 0x8u: /* Reserved 64-bit */
    case 0x9u: /* Reserved 64-bit */
    case 0xAu: /* Reserved 64-bit */
        return 2u;
    case 0xBu: /* Reserved 96-bit */
    case 0xCu: /* Reserved 96-bit */
        return 3u;
    case 0x5u: /* Data 128-bit / SysEx8 */
    case 0xDu: /* Flex Data (128-bit) */
    case 0xEu: /* Reserved 128-bit */
    case 0xFu: /* Stream Messages (128-bit) */
    default:
        return 4u;
    }
}

static int ump_decode_sys(uint32_t w0, fl_ump_event_t *ev)
{
    uint8_t status = (uint8_t)((w0 >> 16u) & 0xFFu);
    uint8_t d1 = (uint8_t)((w0 >> 8u) & 0x7Fu);
    uint8_t d2 = (uint8_t)(w0 & 0x7Fu);
    ev->message_type = FL_UMP_MT_SYSTEM;
    ev->group = (uint8_t)((w0 >> 24u) & 0x0Fu);
    ev->status = status;
    ev->index = d1;
    ev->data32 = ((uint32_t)d2 << 7u) | (uint32_t)d1;
    switch (status) {
    case FL_UMP_SYS_CLOCK:    ev->kind = FL_UMP_EV_SYS_CLOCK; break;
    case FL_UMP_SYS_START:    ev->kind = FL_UMP_EV_SYS_START; break;
    case FL_UMP_SYS_CONTINUE: ev->kind = FL_UMP_EV_SYS_CONTINUE; break;
    case FL_UMP_SYS_STOP:     ev->kind = FL_UMP_EV_SYS_STOP; break;
    default:                  ev->kind = FL_UMP_EV_SYS_COMMON; break;
    }
    return FL_UMP_DEC_OK;
}

static int ump_decode_m1_cv(uint32_t w0, fl_ump_event_t *ev)
{
    uint8_t opcode = (uint8_t)((w0 >> 20u) & 0x0Fu);
    uint8_t ch = (uint8_t)((w0 >> 16u) & 0x0Fu);
    uint8_t d1 = (uint8_t)((w0 >> 8u) & 0x7Fu);
    uint8_t d2 = (uint8_t)(w0 & 0x7Fu);
    ev->message_type = FL_UMP_MT_MIDI1_CV;
    ev->group = (uint8_t)((w0 >> 24u) & 0x0Fu);
    ev->channel = ch;
    ev->status = (uint8_t)((opcode << 4u) | ch);

    switch (opcode) {
    case 0x8u:
        ev->kind = FL_UMP_EV_NOTE_OFF;
        ev->note = d1;
        ev->velocity16 = fl_ump_scale_7_to_16(d2);
        ev->data32 = (uint32_t)ev->velocity16 << 16u;
        ev->value_norm = (float)d2 * (1.0f / 127.0f);
        return FL_UMP_DEC_OK;
    case 0x9u:
        if (d2 == 0u) {
            ev->kind = FL_UMP_EV_NOTE_OFF;
            ev->note = d1;
            ev->velocity16 = 0u;
            ev->data32 = 0u;
            ev->value_norm = 0.0f;
        } else {
            ev->kind = FL_UMP_EV_NOTE_ON;
            ev->note = d1;
            ev->velocity16 = fl_ump_scale_7_to_16(d2);
            ev->data32 = (uint32_t)ev->velocity16 << 16u;
            ev->value_norm = (float)d2 * (1.0f / 127.0f);
        }
        return FL_UMP_DEC_OK;
    case 0xAu:
        ev->kind = FL_UMP_EV_POLY_PRESSURE;
        ev->note = d1;
        ev->data32 = fl_ump_scale_7_to_32(d2);
        ev->value_norm = (float)d2 * (1.0f / 127.0f);
        return FL_UMP_DEC_OK;
    case 0xBu:
        ev->kind = FL_UMP_EV_CONTROL_CHANGE;
        ev->index = d1;
        ev->data32 = fl_ump_scale_7_to_32(d2);
        ev->value_norm = (float)d2 * (1.0f / 127.0f);
        return FL_UMP_DEC_OK;
    case 0xCu:
        ev->kind = FL_UMP_EV_PROGRAM_CHANGE;
        ev->index = d1;
        ev->data32 = (uint32_t)d1;
        ev->value_norm = (float)d1 * (1.0f / 127.0f);
        return FL_UMP_DEC_OK;
    case 0xDu:
        ev->kind = FL_UMP_EV_CHANNEL_PRESSURE;
        ev->data32 = fl_ump_scale_7_to_32(d1);
        ev->value_norm = (float)d1 * (1.0f / 127.0f);
        return FL_UMP_DEC_OK;
    case 0xEu: {
        uint16_t pb14 = (uint16_t)(((uint32_t)d2 << 7u) | (uint32_t)d1);
        ev->kind = FL_UMP_EV_PITCH_BEND;
        ev->data32 = fl_ump_scale_14_to_32(pb14);
        ev->value_norm = ump_u32_to_bipolar(ev->data32);
        return FL_UMP_DEC_OK;
    }
    default:
        return FL_UMP_DEC_IGNORED;
    }
}

static int ump_decode_m2_cv(uint32_t w0, uint32_t w1, fl_ump_event_t *ev)
{
    uint8_t opcode = (uint8_t)((w0 >> 20u) & 0x0Fu);
    uint8_t ch = (uint8_t)((w0 >> 16u) & 0x0Fu);
    uint8_t b2 = (uint8_t)((w0 >> 8u) & 0xFFu);
    uint8_t b3 = (uint8_t)(w0 & 0xFFu);
    ev->message_type = FL_UMP_MT_MIDI2_CV;
    ev->group = (uint8_t)((w0 >> 24u) & 0x0Fu);
    ev->channel = ch;
    ev->status = (uint8_t)((opcode << 4u) | ch);

    switch (opcode) {
    case 0x0u:
        ev->kind = FL_UMP_EV_PER_NOTE_REG_CTRL;
        ev->note = (uint8_t)(b2 & 0x7Fu);
        ev->index = b3;
        ev->data32 = w1;
        ev->value_norm = ump_u32_to_unit(w1);
        return FL_UMP_DEC_OK;
    case 0x1u:
        ev->kind = FL_UMP_EV_PER_NOTE_ASSIGN_CTRL;
        ev->note = (uint8_t)(b2 & 0x7Fu);
        ev->index = b3;
        ev->data32 = w1;
        ev->value_norm = ump_u32_to_unit(w1);
        return FL_UMP_DEC_OK;
    case 0x8u:
        ev->kind = FL_UMP_EV_NOTE_OFF;
        ev->note = (uint8_t)(b2 & 0x7Fu);
        ev->attr_type = b3;
        ev->velocity16 = (uint16_t)(w1 >> 16u);
        ev->attr_data = (uint16_t)(w1 & 0xFFFFu);
        ev->data32 = w1;
        ev->value_norm = (float)ev->velocity16 * (1.0f / 65535.0f);
        return FL_UMP_DEC_OK;
    case 0x9u:
        ev->kind = FL_UMP_EV_NOTE_ON;
        ev->note = (uint8_t)(b2 & 0x7Fu);
        ev->attr_type = b3;
        ev->velocity16 = (uint16_t)(w1 >> 16u);
        /* M2-104-UM 4.2.1: MIDI 2.0 Note On with velocity 0 plays as velocity 1. */
        if (ev->velocity16 == 0u) { ev->velocity16 = 1u; }
        ev->attr_data = (uint16_t)(w1 & 0xFFFFu);
        ev->data32 = w1;
        ev->value_norm = (float)ev->velocity16 * (1.0f / 65535.0f);
        return FL_UMP_DEC_OK;
    case 0xAu:
        ev->kind = FL_UMP_EV_POLY_PRESSURE;
        ev->note = (uint8_t)(b2 & 0x7Fu);
        ev->data32 = w1;
        ev->value_norm = ump_u32_to_unit(w1);
        return FL_UMP_DEC_OK;
    case 0xBu:
        ev->kind = FL_UMP_EV_CONTROL_CHANGE;
        ev->index = (uint8_t)(b2 & 0x7Fu);
        ev->data32 = w1;
        ev->value_norm = ump_u32_to_unit(w1);
        return FL_UMP_DEC_OK;
    case 0xCu:
        ev->kind = FL_UMP_EV_PROGRAM_CHANGE;
        ev->bank_valid = (uint8_t)(b3 & 0x01u);
        ev->index = (uint8_t)((w1 >> 24u) & 0x7Fu);
        ev->bank_msb = (uint8_t)((w1 >> 8u) & 0x7Fu);
        ev->bank_lsb = (uint8_t)(w1 & 0x7Fu);
        ev->data32 = w1;
        ev->value_norm = (float)ev->index * (1.0f / 127.0f);
        return FL_UMP_DEC_OK;
    case 0xDu:
        ev->kind = FL_UMP_EV_CHANNEL_PRESSURE;
        ev->data32 = w1;
        ev->value_norm = ump_u32_to_unit(w1);
        return FL_UMP_DEC_OK;
    case 0xEu:
        ev->kind = FL_UMP_EV_PITCH_BEND;
        ev->data32 = w1;
        ev->value_norm = ump_u32_to_bipolar(w1);
        return FL_UMP_DEC_OK;
    default:
        return FL_UMP_DEC_IGNORED;
    }
}

int fl_ump_decode(const uint32_t *words, size_t available_words,
                  fl_ump_event_t *out_ev, size_t *out_consumed)
{
    uint32_t need, mt;
    if (out_consumed != NULL) { *out_consumed = 0u; }
    if (words == NULL || out_ev == NULL) { return FL_UMP_DEC_ERR_NULL; }
    memset(out_ev, 0, sizeof(*out_ev));
    if (available_words == 0u) { return FL_UMP_DEC_ERR_SHORT; }

    need = fl_ump_word_count(words[0]);
    if (available_words < (size_t)need) { return FL_UMP_DEC_ERR_SHORT; }
    if (out_consumed != NULL) { *out_consumed = (size_t)need; }

    mt = (words[0] >> 28u) & 0x0Fu;
    switch (mt) {
    case FL_UMP_MT_SYSTEM:
        return ump_decode_sys(words[0], out_ev);
    case FL_UMP_MT_MIDI1_CV:
        return ump_decode_m1_cv(words[0], out_ev);
    case FL_UMP_MT_MIDI2_CV:
        return ump_decode_m2_cv(words[0], words[1], out_ev);
    default:
        return FL_UMP_DEC_IGNORED;
    }
}

uint32_t fl_ump_encode_sys_rt(uint8_t group, uint8_t status, uint8_t d1, uint8_t d2)
{
    return (FL_UMP_MT_SYSTEM << 28u) |
           ((uint32_t)(group & 0x0Fu) << 24u) |
           ((uint32_t)status << 16u) |
           ((uint32_t)(d1 & 0x7Fu) << 8u) |
           (uint32_t)(d2 & 0x7Fu);
}

uint32_t fl_ump_encode_m1_cv(uint8_t group, uint8_t status_hi, uint8_t ch,
                             uint8_t d1, uint8_t d2)
{
    uint32_t op = ((uint32_t)(status_hi & 0xF0u)) << 16u;
    return (FL_UMP_MT_MIDI1_CV << 28u) |
           ((uint32_t)(group & 0x0Fu) << 24u) |
           op |
           ((uint32_t)(ch & 0x0Fu) << 16u) |
           ((uint32_t)(d1 & 0x7Fu) << 8u) |
           (uint32_t)(d2 & 0x7Fu);
}

void fl_ump_encode_m2_note_on(uint8_t group, uint8_t ch, uint8_t note,
                              uint16_t vel16, uint8_t attr_type, uint16_t attr_data,
                              uint32_t out[2])
{
    if (out == NULL) { return; }
    out[0] = (FL_UMP_MT_MIDI2_CV << 28u) | ((uint32_t)(group & 0x0Fu) << 24u) |
             (0x9u << 20u) | ((uint32_t)(ch & 0x0Fu) << 16u) |
             ((uint32_t)(note & 0x7Fu) << 8u) | (uint32_t)attr_type;
    out[1] = ((uint32_t)vel16 << 16u) | (uint32_t)attr_data;
}

void fl_ump_encode_m2_note_off(uint8_t group, uint8_t ch, uint8_t note,
                               uint16_t vel16, uint8_t attr_type, uint16_t attr_data,
                               uint32_t out[2])
{
    if (out == NULL) { return; }
    out[0] = (FL_UMP_MT_MIDI2_CV << 28u) | ((uint32_t)(group & 0x0Fu) << 24u) |
             (0x8u << 20u) | ((uint32_t)(ch & 0x0Fu) << 16u) |
             ((uint32_t)(note & 0x7Fu) << 8u) | (uint32_t)attr_type;
    out[1] = ((uint32_t)vel16 << 16u) | (uint32_t)attr_data;
}

void fl_ump_encode_m2_poly_at(uint8_t group, uint8_t ch, uint8_t note,
                              uint32_t data32, uint32_t out[2])
{
    if (out == NULL) { return; }
    out[0] = (FL_UMP_MT_MIDI2_CV << 28u) | ((uint32_t)(group & 0x0Fu) << 24u) |
             (0xAu << 20u) | ((uint32_t)(ch & 0x0Fu) << 16u) |
             ((uint32_t)(note & 0x7Fu) << 8u);
    out[1] = data32;
}

void fl_ump_encode_m2_cc(uint8_t group, uint8_t ch, uint8_t cc_index,
                         uint32_t data32, uint32_t out[2])
{
    if (out == NULL) { return; }
    out[0] = (FL_UMP_MT_MIDI2_CV << 28u) | ((uint32_t)(group & 0x0Fu) << 24u) |
             (0xBu << 20u) | ((uint32_t)(ch & 0x0Fu) << 16u) |
             ((uint32_t)(cc_index & 0x7Fu) << 8u);
    out[1] = data32;
}

void fl_ump_encode_m2_program(uint8_t group, uint8_t ch, uint8_t prog,
                              int bank_valid, uint8_t bank_msb, uint8_t bank_lsb,
                              uint32_t out[2])
{
    if (out == NULL) { return; }
    out[0] = (FL_UMP_MT_MIDI2_CV << 28u) | ((uint32_t)(group & 0x0Fu) << 24u) |
             (0xCu << 20u) | ((uint32_t)(ch & 0x0Fu) << 16u) |
             (bank_valid ? 1u : 0u);
    out[1] = ((uint32_t)(prog & 0x7Fu) << 24u) |
             ((uint32_t)(bank_msb & 0x7Fu) << 8u) |
             (uint32_t)(bank_lsb & 0x7Fu);
}

void fl_ump_encode_m2_ch_pressure(uint8_t group, uint8_t ch,
                                  uint32_t data32, uint32_t out[2])
{
    if (out == NULL) { return; }
    out[0] = (FL_UMP_MT_MIDI2_CV << 28u) | ((uint32_t)(group & 0x0Fu) << 24u) |
             (0xDu << 20u) | ((uint32_t)(ch & 0x0Fu) << 16u);
    out[1] = data32;
}

void fl_ump_encode_m2_pitch_bend(uint8_t group, uint8_t ch,
                                 uint32_t data32, uint32_t out[2])
{
    if (out == NULL) { return; }
    out[0] = (FL_UMP_MT_MIDI2_CV << 28u) | ((uint32_t)(group & 0x0Fu) << 24u) |
             (0xEu << 20u) | ((uint32_t)(ch & 0x0Fu) << 16u);
    out[1] = data32;
}

void fl_ump_encode_m2_per_note_ctrl(uint8_t group, uint8_t ch, uint8_t note,
                                    int assignable, uint8_t index,
                                    uint32_t data32, uint32_t out[2])
{
    uint32_t op = assignable ? 0x1u : 0x0u;
    if (out == NULL) { return; }
    out[0] = (FL_UMP_MT_MIDI2_CV << 28u) | ((uint32_t)(group & 0x0Fu) << 24u) |
             (op << 20u) | ((uint32_t)(ch & 0x0Fu) << 16u) |
             ((uint32_t)(note & 0x7Fu) << 8u) | (uint32_t)index;
    out[1] = data32;
}
