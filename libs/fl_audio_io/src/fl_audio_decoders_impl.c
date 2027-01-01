/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Isolated translation unit hosting permissive single-header audio decoders
 * (dr_wav, dr_mp3, dr_flac — PD/MIT-0; stb_vorbis linked separately). */

#include "fl_audio_decoders_internal.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define DR_WAV_NO_STDIO
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"

#define DR_MP3_NO_STDIO
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"

#define DR_FLAC_NO_STDIO
#define DR_FLAC_IMPLEMENTATION
#include "dr_flac.h"

/* Forward declaration of stb_vorbis.c (compiled as a separate TU, zero #include "*.c"). */
extern int stb_vorbis_decode_memory(const unsigned char *mem, int len,
                                    int *channels, int *sample_rate,
                                    short **output);

static int fl_dec_check_limits(uint64_t frames, uint32_t channels, uint32_t sr)
{
    if (frames == 0u || frames > (uint64_t)FL_AUDIO_IO_MAX_FRAMES) {
        return 0;
    }
    if (channels == 0u || channels > FL_AUDIO_IO_MAX_CHANNELS) {
        return 0;
    }
    if (sr < FL_AUDIO_IO_MIN_SAMPLE_RATE || sr > FL_AUDIO_IO_MAX_SAMPLE_RATE) {
        return 0;
    }
    if (frames > (uint64_t)(SIZE_MAX / (sizeof(float) * (size_t)channels))) {
        return 0;
    }
    return 1;
}

static void fl_dec_sanitize_samples(float *samples, size_t count)
{
    size_t i;
    for (i = 0u; i < count; ++i) {
        float v = samples[i];
        if (!isfinite(v)) {
            samples[i] = 0.0f;
        } else if (v > 4.0f) {
            samples[i] = 4.0f;
        } else if (v < -4.0f) {
            samples[i] = -4.0f;
        }
    }
}

fl_audio_io_status_t fl_dec_wav_mem(const uint8_t *data, size_t len, fl_audio_buffer_t *out)
{
    unsigned int ch = 0u;
    unsigned int sr = 0u;
    drwav_uint64 frames = 0u;
    float *pcm;
    float *copy;
    size_t total_samples;

    pcm = drwav_open_memory_and_read_pcm_frames_f32(data, len, &ch, &sr, &frames, NULL);
    if (pcm == NULL) {
        return FL_AUDIO_IO_ERR_CORRUPT;
    }
    if (!fl_dec_check_limits((uint64_t)frames, (uint32_t)ch, (uint32_t)sr)) {
        drwav_free(pcm, NULL);
        return FL_AUDIO_IO_ERR_LIMITS;
    }
    total_samples = (size_t)frames * (size_t)ch;
    copy = (float *)malloc(total_samples * sizeof(float));
    if (copy == NULL) {
        drwav_free(pcm, NULL);
        return FL_AUDIO_IO_ERR_NOMEM;
    }
    memcpy(copy, pcm, total_samples * sizeof(float));
    drwav_free(pcm, NULL);
    fl_dec_sanitize_samples(copy, total_samples);

    out->samples = copy;
    out->frames = (uint32_t)frames;
    out->channels = (uint32_t)ch;
    out->sample_rate = (uint32_t)sr;
    out->format = FL_AUDIO_FMT_WAV;
    return FL_AUDIO_IO_OK;
}

fl_audio_io_status_t fl_dec_mp3_mem(const uint8_t *data, size_t len, fl_audio_buffer_t *out)
{
    drmp3_config cfg;
    drmp3_uint64 frames = 0u;
    float *pcm;
    float *copy;
    size_t total_samples;

    memset(&cfg, 0, sizeof(cfg));
    pcm = drmp3_open_memory_and_read_pcm_frames_f32(data, len, &cfg, &frames, NULL);
    if (pcm == NULL) {
        return FL_AUDIO_IO_ERR_CORRUPT;
    }
    if (!fl_dec_check_limits((uint64_t)frames, (uint32_t)cfg.channels, (uint32_t)cfg.sampleRate)) {
        drmp3_free(pcm, NULL);
        return FL_AUDIO_IO_ERR_LIMITS;
    }
    total_samples = (size_t)frames * (size_t)cfg.channels;
    copy = (float *)malloc(total_samples * sizeof(float));
    if (copy == NULL) {
        drmp3_free(pcm, NULL);
        return FL_AUDIO_IO_ERR_NOMEM;
    }
    memcpy(copy, pcm, total_samples * sizeof(float));
    drmp3_free(pcm, NULL);
    fl_dec_sanitize_samples(copy, total_samples);

    out->samples = copy;
    out->frames = (uint32_t)frames;
    out->channels = (uint32_t)cfg.channels;
    out->sample_rate = (uint32_t)cfg.sampleRate;
    out->format = FL_AUDIO_FMT_MP3;
    return FL_AUDIO_IO_OK;
}

fl_audio_io_status_t fl_dec_flac_mem(const uint8_t *data, size_t len, fl_audio_buffer_t *out)
{
    unsigned int ch = 0u;
    unsigned int sr = 0u;
    drflac_uint64 frames = 0u;
    float *pcm;
    float *copy;
    size_t total_samples;

    pcm = drflac_open_memory_and_read_pcm_frames_f32(data, len, &ch, &sr, &frames, NULL);
    if (pcm == NULL) {
        return FL_AUDIO_IO_ERR_CORRUPT;
    }
    if (!fl_dec_check_limits((uint64_t)frames, (uint32_t)ch, (uint32_t)sr)) {
        drflac_free(pcm, NULL);
        return FL_AUDIO_IO_ERR_LIMITS;
    }
    total_samples = (size_t)frames * (size_t)ch;
    copy = (float *)malloc(total_samples * sizeof(float));
    if (copy == NULL) {
        drflac_free(pcm, NULL);
        return FL_AUDIO_IO_ERR_NOMEM;
    }
    memcpy(copy, pcm, total_samples * sizeof(float));
    drflac_free(pcm, NULL);
    fl_dec_sanitize_samples(copy, total_samples);

    out->samples = copy;
    out->frames = (uint32_t)frames;
    out->channels = (uint32_t)ch;
    out->sample_rate = (uint32_t)sr;
    out->format = FL_AUDIO_FMT_FLAC;
    return FL_AUDIO_IO_OK;
}

fl_audio_io_status_t fl_dec_ogg_mem(const uint8_t *data, size_t len, fl_audio_buffer_t *out)
{
    int ch = 0;
    int sr = 0;
    int frames;
    short *pcm16 = NULL;
    float *fbuf;
    size_t total_samples;
    size_t i;

    if (len > (size_t)INT_MAX) {
        return FL_AUDIO_IO_ERR_LIMITS;
    }
    frames = stb_vorbis_decode_memory((const unsigned char *)data, (int)len, &ch, &sr, &pcm16);
    if (frames <= 0 || pcm16 == NULL || ch <= 0 || sr <= 0) {
        free(pcm16);
        return FL_AUDIO_IO_ERR_CORRUPT;
    }
    if (!fl_dec_check_limits((uint64_t)frames, (uint32_t)ch, (uint32_t)sr)) {
        free(pcm16);
        return FL_AUDIO_IO_ERR_LIMITS;
    }
    total_samples = (size_t)frames * (size_t)ch;
    fbuf = (float *)malloc(total_samples * sizeof(float));
    if (fbuf == NULL) {
        free(pcm16);
        return FL_AUDIO_IO_ERR_NOMEM;
    }
    for (i = 0u; i < total_samples; ++i) {
        fbuf[i] = (float)pcm16[i] * (1.0f / 32768.0f);
    }
    free(pcm16);

    out->samples = fbuf;
    out->frames = (uint32_t)frames;
    out->channels = (uint32_t)ch;
    out->sample_rate = (uint32_t)sr;
    out->format = FL_AUDIO_FMT_OGG;
    return FL_AUDIO_IO_OK;
}
