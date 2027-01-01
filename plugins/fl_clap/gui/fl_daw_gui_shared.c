/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Clean-room V2 DAW GUI shared helper implementation (zero Felucca shell). */

#include "fl_daw_gui.h"

#include <string.h>

void fl_daw_gui_ctx_init(fl_daw_gui_ctx_t *g, fl_core_t *core, fl_ui_t *ui)
{
    if (g == NULL) {
        return;
    }
    memset(g, 0, sizeof(*g));
    g->core = core;
    g->ui = ui;
    g->width = FL_DAW_GUI_W;
    g->height = FL_DAW_GUI_H;
    g->scale = 1.0;
}

void fl_daw_gui_ctx_resize(fl_daw_gui_ctx_t *g, uint32_t w, uint32_t h, double scale)
{
    if (g == NULL) {
        return;
    }
    g->width = (w >= 320u && w <= 3840u) ? w : FL_DAW_GUI_W;
    g->height = (h >= 200u && h <= 2400u) ? h : FL_DAW_GUI_H;
    g->scale = (scale >= 0.5 && scale <= 4.0) ? scale : 1.0;
}

void fl_daw_gui_ctx_render(fl_daw_gui_ctx_t *g, const fl_seq_t *seq)
{
    if (g == NULL || g->core == NULL || g->ui == NULL) {
        return;
    }
    fl_ui_build_frame(g->ui, g->core, seq, &g->cmds);
}
