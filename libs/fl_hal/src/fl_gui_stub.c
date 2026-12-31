/* SPDX-License-Identifier: Apache-2.0 */
/* Non-Win32 GUI child-window stub (Linux/macOS/WASM hosts attach native surfaces). */

#include "fl_v2/fl_hal_gui.h"

#include <stddef.h>

fl_hal_gui_win_t *fl_hal_gui_create(void *parent_native, uint32_t width, uint32_t height,
                                    uint32_t fb_w, uint32_t fb_h,
                                    const fl_hal_gui_callbacks_t *cbs)
{
    (void)parent_native; (void)width; (void)height; (void)fb_w; (void)fb_h; (void)cbs;
    return NULL;
}

void fl_hal_gui_destroy(fl_hal_gui_win_t *win) { (void)win; }
void fl_hal_gui_resize(fl_hal_gui_win_t *win, uint32_t width, uint32_t height) { (void)win; (void)width; (void)height; }
void fl_hal_gui_set_visible(fl_hal_gui_win_t *win, int visible) { (void)win; (void)visible; }
void fl_hal_gui_invalidate(fl_hal_gui_win_t *win) { (void)win; }
