/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room MIDI 2.0 Universal MIDI Packet (UMP 1.1, M2-104-UM) parser & encoder.
 * Supports MT=0x1 System Real Time / Common, MT=0x2 MIDI 1.0 Channel Voice,
 * and MT=0x4 MIDI 2.0 Channel Voice (64-bit). Zero globals, zero heap, zero UB. */

#ifndef FL_V2_UMP_H
#define FL_V2_UMP_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* M2-104-UM Message Types */
#define FL_UMP_MT_UTILITY       0x0u
#define FL_UMP_MT_SYSTEM        0x1u
#define FL_UMP_MT_MIDI1_CV      0x2u
#define FL_UMP_MT_DATA_64       0x3u
#define FL_UMP_MT_MIDI2_CV      0x4u
#define FL_UMP_MT_DATA_128      0x5u
#define FL_UMP_MT_FLEX_DATA     0xDu
#define FL_UMP_MT_STREAM        0xFu

/* M2-104-UM System Real Time status bytes */
#define FL_UMP_SYS_CLOCK        0xF8u
#define FL_UMP_SYS_START        0xFAu
#define FL_UMP_SYS_CONTINUE     0xFBu
#define FL_UMP_SYS_STOP         0xFCu

/* Decode return status codes */
#define FL_UMP_DEC_OK           1
#define FL_UMP_DEC_IGNORED      0
#define FL_UMP_DEC_ERR_NULL    -1
#define FL_UMP_DEC_ERR_SHORT   -2

typedef enum fl_ump_event_kind {
    FL_UMP_EV_NONE                = 0,
    FL_UMP_EV_SYS_CLOCK           = 1,
    FL_UMP_EV_SYS_START           = 2,
    FL_UMP_EV_SYS_CONTINUE        = 3,
    FL_UMP_EV_SYS_STOP            = 4,
    FL_UMP_EV_SYS_COMMON          = 5,
    FL_UMP_EV_NOTE_OFF            = 6,
    FL_UMP_EV_NOTE_ON             = 7,
    FL_UMP_EV_POLY_PRESSURE       = 8,
    FL_UMP_EV_CONTROL_CHANGE      = 9,
    FL_UMP_EV_PROGRAM_CHANGE      = 10,
    FL_UMP_EV_CHANNEL_PRESSURE    = 11,
    FL_UMP_EV_PITCH_BEND          = 12,
    FL_UMP_EV_PER_NOTE_REG_CTRL   = 13,
    FL_UMP_EV_PER_NOTE_ASSIGN_CTRL = 14
} fl_ump_event_kind_t;

typedef struct fl_ump_event {
    fl_ump_event_kind_t kind;
    uint8_t             message_type; /* 0x1, 0x2, 0x4 */
    uint8_t             group;        /* 0..15 */
    uint8_t             channel;      /* 0..15 */
    uint8_t             status;       /* raw status byte */
    uint8_t             note;         /* 0..127 */
    uint8_t             index;        /* CC#, program#, or per-note controller index */
    uint8_t             bank_valid;   /* MT=0x4 Program Change option flag bit 0 */
    uint8_t             bank_msb;     /* 0..127 */
    uint8_t             bank_lsb;     /* 0..127 */
    uint8_t             attr_type;    /* MT=0x4 Note On/Off attribute type */
    uint16_t            attr_data;    /* MT=0x4 Note On/Off 16-bit attribute data */
    uint16_t            velocity16;   /* 0..65535 (MIDI 1.0 scaled up per M2-104-UM D.3) */
    uint32_t            data32;       /* Native 32-bit value or scaled-up MIDI 1.0 value */
    float               value_norm;   /* [0..1] for vel/CC/pressure, [-1..+1] for pitch bend */
} fl_ump_event_t;

/** Exact M2-104-UM packet length in 32-bit words (1..4) from `word0`. */
uint32_t fl_ump_word_count(uint32_t word0);

/** Bounds-checked bit-exact UMP 1.1 decoder.
 * Returns FL_UMP_DEC_OK (1) on supported event, FL_UMP_DEC_IGNORED (0) on
 * unsupported/utility packet (still advances *out_consumed), or negative error. */
int fl_ump_decode(const uint32_t *words, size_t available_words,
                  fl_ump_event_t *out_ev, size_t *out_consumed);

/** Exact M2-104-UM Appendix D.3 bit-replication scale-up helpers. */
uint16_t fl_ump_scale_7_to_16(uint8_t val7);
uint32_t fl_ump_scale_7_to_32(uint8_t val7);
uint32_t fl_ump_scale_14_to_32(uint16_t val14);

/* Clean-room UMP 1.1 encoders (zero globals, zero UB). */
uint32_t fl_ump_encode_sys_rt(uint8_t group, uint8_t status, uint8_t d1, uint8_t d2);
uint32_t fl_ump_encode_m1_cv(uint8_t group, uint8_t status_hi, uint8_t ch,
                             uint8_t d1, uint8_t d2);
void     fl_ump_encode_m2_note_on(uint8_t group, uint8_t ch, uint8_t note,
                                  uint16_t vel16, uint8_t attr_type, uint16_t attr_data,
                                  uint32_t out[2]);
void     fl_ump_encode_m2_note_off(uint8_t group, uint8_t ch, uint8_t note,
                                   uint16_t vel16, uint8_t attr_type, uint16_t attr_data,
                                   uint32_t out[2]);
void     fl_ump_encode_m2_poly_at(uint8_t group, uint8_t ch, uint8_t note,
                                  uint32_t data32, uint32_t out[2]);
void     fl_ump_encode_m2_cc(uint8_t group, uint8_t ch, uint8_t cc_index,
                             uint32_t data32, uint32_t out[2]);
void     fl_ump_encode_m2_program(uint8_t group, uint8_t ch, uint8_t prog,
                                  int bank_valid, uint8_t bank_msb, uint8_t bank_lsb,
                                  uint32_t out[2]);
void     fl_ump_encode_m2_ch_pressure(uint8_t group, uint8_t ch,
                                      uint32_t data32, uint32_t out[2]);
void     fl_ump_encode_m2_pitch_bend(uint8_t group, uint8_t ch,
                                     uint32_t data32, uint32_t out[2]);
void     fl_ump_encode_m2_per_note_ctrl(uint8_t group, uint8_t ch, uint8_t note,
                                        int assignable, uint8_t index,
                                        uint32_t data32, uint32_t out[2]);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_UMP_H */
