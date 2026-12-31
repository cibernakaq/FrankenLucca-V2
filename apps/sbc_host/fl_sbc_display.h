/* SPDX-License-Identifier: Apache-2.0 */
/* Portable 16:10 SBC Display Backend (DRM/KMS + GLES3 on Linux RPi5, RGBA8888 fallback). */

#ifndef FL_SBC_DISPLAY_H
#define FL_SBC_DISPLAY_H

#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_ui_core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_sbc_display fl_sbc_display_t;

fl_sbc_display_t *fl_sbc_display_create(uint32_t width, uint32_t height,
                                        const char *drm_card_or_null);
void              fl_sbc_display_destroy(fl_sbc_display_t *disp);

const char       *fl_sbc_display_backend_name(const fl_sbc_display_t *disp);
uint32_t          fl_sbc_display_width(const fl_sbc_display_t *disp);
uint32_t          fl_sbc_display_height(const fl_sbc_display_t *disp);
const uint8_t    *fl_sbc_display_rgba(const fl_sbc_display_t *disp);
uint32_t          fl_sbc_display_last_cmd_count(const fl_sbc_display_t *disp);

void fl_sbc_display_set_page(fl_sbc_display_t *disp, fl_ui_page_t page);
void fl_sbc_display_set_palette(fl_sbc_display_t *disp, fl_ui_palette_t pal);

int  fl_sbc_display_render_frame(fl_sbc_display_t *disp,
                                 const fl_core_t *core, const fl_seq_t *seq);
int  fl_sbc_display_inject_touch(fl_sbc_display_t *disp,
                                 fl_core_t *core, fl_seq_t *seq,
                                 fl_ui_touch_kind_t kind, float x960, float y600);
void fl_sbc_display_inject_encoder(fl_sbc_display_t *disp,
                                   fl_core_t *core, fl_seq_t *seq,
                                   uint32_t enc_idx, int32_t detents, int fine);

/* Write binary P6 PPM snapshot of the rendered RGBA buffer (for CI / visual audit). */
int  fl_sbc_display_write_ppm(const fl_sbc_display_t *disp, const char *path);

#ifdef __cplusplus
}
#endif

#endif /* FL_SBC_DISPLAY_H */
