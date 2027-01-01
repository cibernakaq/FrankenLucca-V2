/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Internal ABI separating strict C11 fl_audio_io from vendored decoders. */

#ifndef FL_V2_AUDIO_DECODERS_INTERNAL_H
#define FL_V2_AUDIO_DECODERS_INTERNAL_H

#include "fl_v2/fl_audio_io.h"

#ifdef __cplusplus
extern "C" {
#endif

fl_audio_io_status_t fl_dec_wav_mem(const uint8_t *data, size_t len, fl_audio_buffer_t *out);
fl_audio_io_status_t fl_dec_mp3_mem(const uint8_t *data, size_t len, fl_audio_buffer_t *out);
fl_audio_io_status_t fl_dec_flac_mem(const uint8_t *data, size_t len, fl_audio_buffer_t *out);
fl_audio_io_status_t fl_dec_ogg_mem(const uint8_t *data, size_t len, fl_audio_buffer_t *out);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_AUDIO_DECODERS_INTERNAL_H */
