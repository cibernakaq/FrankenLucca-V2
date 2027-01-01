/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Control-thread multi-format audio decoder/encoder (WAV/MP3/FLAC/OGG).
 * NOT real-time safe (performs heap allocation); load on control/worker thread. */

#ifndef FL_V2_AUDIO_IO_H
#define FL_V2_AUDIO_IO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_AUDIO_IO_MAX_CHANNELS    8u
#define FL_AUDIO_IO_MAX_FRAMES      (64u * 1024u * 1024u)
#define FL_AUDIO_IO_MIN_SAMPLE_RATE 4000u
#define FL_AUDIO_IO_MAX_SAMPLE_RATE 384000u

typedef enum fl_audio_format {
    FL_AUDIO_FMT_UNKNOWN = 0,
    FL_AUDIO_FMT_WAV     = 1,
    FL_AUDIO_FMT_MP3     = 2,
    FL_AUDIO_FMT_FLAC    = 3,
    FL_AUDIO_FMT_OGG     = 4
} fl_audio_format_t;

typedef enum fl_audio_io_status {
    FL_AUDIO_IO_OK              = 0,
    FL_AUDIO_IO_ERR_NULL        = -1,
    FL_AUDIO_IO_ERR_TOO_SMALL   = -2,
    FL_AUDIO_IO_ERR_UNSUPPORTED = -3,
    FL_AUDIO_IO_ERR_CORRUPT     = -4,
    FL_AUDIO_IO_ERR_LIMITS      = -5,
    FL_AUDIO_IO_ERR_NOMEM       = -6,
    FL_AUDIO_IO_ERR_BUF_CAP     = -7
} fl_audio_io_status_t;

typedef struct fl_audio_buffer {
    float            *samples;     /* Interleaved float32 PCM [-1, 1] */
    uint32_t          frames;
    uint32_t          channels;
    uint32_t          sample_rate;
    fl_audio_format_t format;
} fl_audio_buffer_t;

/* Inspect leading header bytes to detect container format without allocation. */
fl_audio_format_t fl_audio_detect_format(const uint8_t *data, size_t len);

/* Decode a complete WAV, MP3, FLAC, or Ogg Vorbis file from memory.
 * On error, *out is zeroed safely and no memory is leaked. */
fl_audio_io_status_t fl_audio_decode_memory(const uint8_t *data, size_t len,
                                            fl_audio_buffer_t *out);

/* Release memory owned by an fl_audio_buffer_t and zero the struct. */
void fl_audio_buffer_free(fl_audio_buffer_t *buf);

/* Clean-room RIFF/WAVE PCM16 little-endian encoder.
 * If out_buf is NULL, sets *out_bytes to the required size and returns OK. */
fl_audio_io_status_t fl_audio_encode_wav_pcm16(const float *samples,
                                               uint32_t frames,
                                               uint32_t channels,
                                               uint32_t sample_rate,
                                               uint8_t *out_buf,
                                               size_t cap,
                                               size_t *out_bytes);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_AUDIO_IO_H */
