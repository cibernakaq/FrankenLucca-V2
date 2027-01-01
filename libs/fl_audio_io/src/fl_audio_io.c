/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Strict C11 public facade for multi-format audio I/O (control thread only). */

#include "fl_v2/fl_audio_io.h"
#include "fl_audio_decoders_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static void fl_io_put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void fl_io_put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

fl_audio_format_t fl_audio_detect_format(const uint8_t *data, size_t len)
{
    if (data == NULL || len < 4u) {
        return FL_AUDIO_FMT_UNKNOWN;
    }
    if (len >= 12u &&
        memcmp(data, "RIFF", 4u) == 0 &&
        memcmp(data + 8u, "WAVE", 4u) == 0) {
        return FL_AUDIO_FMT_WAV;
    }
    if (memcmp(data, "fLaC", 4u) == 0) {
        return FL_AUDIO_FMT_FLAC;
    }
    if (memcmp(data, "OggS", 4u) == 0) {
        return FL_AUDIO_FMT_OGG;
    }
    if (memcmp(data, "ID3", 3u) == 0) {
        return FL_AUDIO_FMT_MP3;
    }
    /* MPEG Layer I/II/III frame sync: 11 set bits + valid version (!= 01) + layer (!= 00). */
    if (data[0] == 0xFFu && (data[1] & 0xE0u) == 0xE0u &&
        (data[1] & 0x18u) != 0x08u && (data[1] & 0x06u) != 0x00u) {
        return FL_AUDIO_FMT_MP3;
    }
    return FL_AUDIO_FMT_UNKNOWN;
}

fl_audio_io_status_t fl_audio_decode_memory(const uint8_t *data, size_t len,
                                            fl_audio_buffer_t *out)
{
    fl_audio_format_t fmt;
    if (data == NULL || out == NULL) {
        return FL_AUDIO_IO_ERR_NULL;
    }
    memset(out, 0, sizeof(*out));
    if (len < 12u) {
        return FL_AUDIO_IO_ERR_TOO_SMALL;
    }
    fmt = fl_audio_detect_format(data, len);
    switch (fmt) {
    case FL_AUDIO_FMT_WAV:
        return fl_dec_wav_mem(data, len, out);
    case FL_AUDIO_FMT_MP3:
        return fl_dec_mp3_mem(data, len, out);
    case FL_AUDIO_FMT_FLAC:
        return fl_dec_flac_mem(data, len, out);
    case FL_AUDIO_FMT_OGG:
        return fl_dec_ogg_mem(data, len, out);
    case FL_AUDIO_FMT_UNKNOWN:
    default:
        return FL_AUDIO_IO_ERR_UNSUPPORTED;
    }
}

void fl_audio_buffer_free(fl_audio_buffer_t *buf)
{
    if (buf == NULL) {
        return;
    }
    free(buf->samples);
    memset(buf, 0, sizeof(*buf));
}

fl_audio_io_status_t fl_audio_encode_wav_pcm16(const float *samples,
                                               uint32_t frames,
                                               uint32_t channels,
                                               uint32_t sample_rate,
                                               uint8_t *out_buf,
                                               size_t cap,
                                               size_t *out_bytes)
{
    uint64_t total_samples;
    uint64_t data_bytes64;
    uint64_t total_bytes64;
    size_t total_bytes;
    size_t i;

    if (out_bytes == NULL) {
        return FL_AUDIO_IO_ERR_NULL;
    }
    *out_bytes = 0u;
    if (frames == 0u || frames > FL_AUDIO_IO_MAX_FRAMES ||
        channels == 0u || channels > FL_AUDIO_IO_MAX_CHANNELS ||
        sample_rate < FL_AUDIO_IO_MIN_SAMPLE_RATE ||
        sample_rate > FL_AUDIO_IO_MAX_SAMPLE_RATE) {
        return FL_AUDIO_IO_ERR_LIMITS;
    }

    total_samples = (uint64_t)frames * (uint64_t)channels;
    data_bytes64 = total_samples * 2u;
    total_bytes64 = 44u + data_bytes64;
    if (total_bytes64 > 0xFFFFFFFFu || total_bytes64 > (uint64_t)SIZE_MAX) {
        return FL_AUDIO_IO_ERR_LIMITS;
    }
    total_bytes = (size_t)total_bytes64;
    *out_bytes = total_bytes;

    if (out_buf == NULL) {
        return FL_AUDIO_IO_OK;
    }
    if (samples == NULL) {
        return FL_AUDIO_IO_ERR_NULL;
    }
    if (cap < total_bytes) {
        return FL_AUDIO_IO_ERR_BUF_CAP;
    }

    memcpy(out_buf, "RIFF", 4u);
    fl_io_put_le32(out_buf + 4u, (uint32_t)(36u + data_bytes64));
    memcpy(out_buf + 8u, "WAVE", 4u);
    memcpy(out_buf + 12u, "fmt ", 4u);
    fl_io_put_le32(out_buf + 16u, 16u);                          /* PCM chunk size */
    fl_io_put_le16(out_buf + 20u, 1u);                           /* PCM format = 1 */
    fl_io_put_le16(out_buf + 22u, (uint16_t)channels);
    fl_io_put_le32(out_buf + 24u, sample_rate);
    fl_io_put_le32(out_buf + 28u, sample_rate * channels * 2u);  /* byte rate */
    fl_io_put_le16(out_buf + 32u, (uint16_t)(channels * 2u));    /* block align */
    fl_io_put_le16(out_buf + 34u, 16u);                          /* bits/sample */
    memcpy(out_buf + 36u, "data", 4u);
    fl_io_put_le32(out_buf + 40u, (uint32_t)data_bytes64);

    for (i = 0u; i < (size_t)total_samples; ++i) {
        float s = samples[i];
        int32_t q;
        if (!isfinite(s)) {
            s = 0.0f;
        } else if (s > 1.0f) {
            s = 1.0f;
        } else if (s < -1.0f) {
            s = -1.0f;
        }
        q = (int32_t)lrintf(s * 32767.0f);
        if (q > 32767) { q = 32767; }
        if (q < -32768) { q = -32768; }
        fl_io_put_le16(out_buf + 44u + i * 2u, (uint16_t)(int16_t)q);
    }

    return FL_AUDIO_IO_OK;
}
