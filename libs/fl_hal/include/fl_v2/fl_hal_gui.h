/* SPDX-License-Identifier: Apache-2.0 */
/* Platform-neutral GUI child-window bridge (Law #3: zero OS headers in plugins). */

#ifndef FL_V2_HAL_GUI_H
#define FL_V2_HAL_GUI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_hal_gui_callbacks {
    void *user_ctx;
    void (*on_paint)(void *user_ctx, uint8_t *rgba_out, uint32_t w, uint32_t h);
    void (*on_touch)(void *user_ctx, uint32_t kind, float x_norm, float y_norm);
    void (*on_wheel)(void *user_ctx, int32_t detents, int fine);
} fl_hal_gui_callbacks_t;

typedef struct fl_hal_gui_win fl_hal_gui_win_t;

/** Allocate and initialize a new instance via `fl_hal_gui_create` (`NULL` on error). [Control thread] */
fl_hal_gui_win_t *fl_hal_gui_create(void *parent_native, uint32_t width, uint32_t height,
                                    uint32_t fb_w, uint32_t fb_h,
                                    const fl_hal_gui_callbacks_t *cbs);
/** Destroy an instance created by `fl_hal_gui_destroy` (`NULL` safe). [Control thread] */
void fl_hal_gui_destroy(fl_hal_gui_win_t *win);
void fl_hal_gui_resize(fl_hal_gui_win_t *win, uint32_t width, uint32_t height);
void fl_hal_gui_set_visible(fl_hal_gui_win_t *win, int visible);
/** Core API `fl_hal_gui_invalidate` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void fl_hal_gui_invalidate(fl_hal_gui_win_t *win);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_HAL_GUI_H */
