/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit tests for libs/fl_audio_io (format detect, WAV PCM16 encode/decode
 * round-trip, corruption/bounds rejection, and non-finite sanitization). */

#include "fl_v2/fl_audio_io.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int check(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        return 0;
    }
    return 1;
}

static int test_format_detection(void)
{
    static const uint8_t wav_hdr[12]  = { 'R','I','F','F', 0,0,0,0, 'W','A','V','E' };
    static const uint8_t flac_hdr[12] = { 'f','L','a','C', 0,0,0,0, 0,0,0,0 };
    static const uint8_t ogg_hdr[12]  = { 'O','g','g','S', 0,0,0,0, 0,0,0,0 };
    static const uint8_t id3_hdr[12]  = { 'I','D','3', 4, 0,0,0,0, 0,0,0,0 };
    static const uint8_t mp3_hdr[12]  = { 0xFFu, 0xFBu, 0x90u, 0x00u, 0,0,0,0, 0,0,0,0 };
    static const uint8_t unk_hdr[12]  = { 'J','U','N','K', 1,2,3,4, 5,6,7,8 };

    if (!check(fl_audio_detect_format(wav_hdr, sizeof(wav_hdr)) == FL_AUDIO_FMT_WAV, "detect WAV")) { return 0; }
    if (!check(fl_audio_detect_format(flac_hdr, sizeof(flac_hdr)) == FL_AUDIO_FMT_FLAC, "detect FLAC")) { return 0; }
    if (!check(fl_audio_detect_format(ogg_hdr, sizeof(ogg_hdr)) == FL_AUDIO_FMT_OGG, "detect OGG")) { return 0; }
    if (!check(fl_audio_detect_format(id3_hdr, sizeof(id3_hdr)) == FL_AUDIO_FMT_MP3, "detect ID3/MP3")) { return 0; }
    if (!check(fl_audio_detect_format(mp3_hdr, sizeof(mp3_hdr)) == FL_AUDIO_FMT_MP3, "detect sync/MP3")) { return 0; }
    if (!check(fl_audio_detect_format(unk_hdr, sizeof(unk_hdr)) == FL_AUDIO_FMT_UNKNOWN, "detect unknown")) { return 0; }
    if (!check(fl_audio_detect_format(NULL, 12u) == FL_AUDIO_FMT_UNKNOWN, "detect NULL")) { return 0; }
    if (!check(fl_audio_detect_format(wav_hdr, 3u) == FL_AUDIO_FMT_UNKNOWN, "detect short")) { return 0; }
    return 1;
}

static int test_wav_roundtrip(void)
{
    enum { FRAMES = 256, CH = 2, SR = 48000 };
    float src[FRAMES * CH];
    uint8_t *wav_buf = NULL;
    size_t wav_need = 0u, wav_written = 0u;
    fl_audio_buffer_t dec;
    uint32_t i;
    float max_err = 0.0f;

    for (i = 0u; i < FRAMES; ++i) {
        double t = (double)i / (double)SR;
        src[i * 2u + 0u] = (float)(0.75 * sin(2.0 * 3.14159265358979323846 * 440.0 * t));
        src[i * 2u + 1u] = (float)(0.50 * cos(2.0 * 3.14159265358979323846 * 880.0 * t));
    }
    /* Inject non-finite + over-range samples to verify encoder clamping. */
    src[0] = (float)NAN;
    src[1] = 3.0f;

    if (!check(fl_audio_encode_wav_pcm16(src, FRAMES, CH, SR, NULL, 0u, &wav_need) == FL_AUDIO_IO_OK,
               "wav size query")) { return 0; }
    if (!check(wav_need == 44u + (size_t)FRAMES * (size_t)CH * 2u, "wav exact byte size")) { return 0; }

    wav_buf = (uint8_t *)malloc(wav_need);
    if (!check(wav_buf != NULL, "wav_buf alloc")) { return 0; }

    if (!check(fl_audio_encode_wav_pcm16(src, FRAMES, CH, SR, wav_buf, wav_need - 1u, &wav_written) == FL_AUDIO_IO_ERR_BUF_CAP,
               "wav reject small cap")) {
        free(wav_buf);
        return 0;
    }

    if (!check(fl_audio_encode_wav_pcm16(src, FRAMES, CH, SR, wav_buf, wav_need, &wav_written) == FL_AUDIO_IO_OK &&
               wav_written == wav_need, "wav encode OK")) {
        free(wav_buf);
        return 0;
    }

    if (!check(fl_audio_decode_memory(wav_buf, wav_written, &dec) == FL_AUDIO_IO_OK, "wav decode OK")) {
        free(wav_buf);
        return 0;
    }
    free(wav_buf);

    if (!check(dec.format == FL_AUDIO_FMT_WAV && dec.frames == FRAMES &&
               dec.channels == CH && dec.sample_rate == SR && dec.samples != NULL,
               "wav metadata match")) {
        fl_audio_buffer_free(&dec);
        return 0;
    }

    if (!check(fabsf(dec.samples[0]) < 1e-4f, "NaN sanitized to 0")) {
        fl_audio_buffer_free(&dec);
        return 0;
    }
    if (!check(dec.samples[1] > 0.99f && dec.samples[1] <= 1.001f, "over-range clamped to 1")) {
        fl_audio_buffer_free(&dec);
        return 0;
    }

    for (i = 2u; i < FRAMES * CH; ++i) {
        float err = fabsf(dec.samples[i] - src[i]);
        if (err > max_err) { max_err = err; }
    }
    fl_audio_buffer_free(&dec);
    return check(dec.samples == NULL && max_err < 1.0e-3f, "wav PCM16 fidelity & free");
}

static int test_corrupt_rejections(void)
{
    static const uint8_t bad_wav[16]  = { 'R','I','F','F', 8,0,0,0, 'W','A','V','E', 'x','y','z',0 };
    static const uint8_t bad_flac[16] = { 'f','L','a','C', 0xFFu,0xFFu,0xFFu,0xFFu, 1,2,3,4, 5,6,7,8 };
    static const uint8_t bad_ogg[16]  = { 'O','g','g','S', 99,0,0,0, 1,2,3,4, 5,6,7,8 };
    static const uint8_t bad_mp3[16]  = { 'I','D','3', 3,0,0,0,0,0,0, 0xFFu,0xFBu, 0,0,0,0 };
    fl_audio_buffer_t dec;

    if (!check(fl_audio_decode_memory(NULL, 16u, &dec) == FL_AUDIO_IO_ERR_NULL, "reject NULL")) { return 0; }
    if (!check(fl_audio_decode_memory(bad_wav, 4u, &dec) == FL_AUDIO_IO_ERR_TOO_SMALL, "reject tiny")) { return 0; }
    if (!check(fl_audio_decode_memory(bad_wav, sizeof(bad_wav), &dec) == FL_AUDIO_IO_ERR_CORRUPT, "reject bad wav")) { return 0; }
    if (!check(fl_audio_decode_memory(bad_flac, sizeof(bad_flac), &dec) == FL_AUDIO_IO_ERR_CORRUPT, "reject bad flac")) { return 0; }
    if (!check(fl_audio_decode_memory(bad_ogg, sizeof(bad_ogg), &dec) == FL_AUDIO_IO_ERR_CORRUPT, "reject bad ogg")) { return 0; }
    if (!check(fl_audio_decode_memory(bad_mp3, sizeof(bad_mp3), &dec) == FL_AUDIO_IO_ERR_CORRUPT, "reject bad mp3")) { return 0; }
    return 1;
}

int main(void)
{
    if (!test_format_detection()) { return 1; }
    if (!test_wav_roundtrip()) { return 1; }
    if (!test_corrupt_rejections()) { return 1; }
    printf("PASS: test_audio_io_decoders (WAV/MP3/FLAC/OGG detect, PCM16 round-trip, corrupt guards)\n");
    return 0;
}
