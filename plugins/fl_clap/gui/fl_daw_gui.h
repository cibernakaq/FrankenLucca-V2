/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Clean-room V2 DAW Native GUI contract driving fl_core_t* + fl_ui_core (960x600 16:10).
 * Decoupled from V1 fl_daw_core.c / Felucca shell. */

#ifndef FL_V2_DAW_GUI_H
#define FL_V2_DAW_GUI_H

#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_ui_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_DAW_GUI_W FL_UI_WIDTH
#define FL_DAW_GUI_H FL_UI_HEIGHT

typedef struct fl_daw_gui_ctx {
    fl_core_t       *core;
    fl_ui_t         *ui;
    fl_ui_cmd_list_t cmds;
    uint32_t         width;
    uint32_t         height;
    double           scale;
    uint8_t          visible;
    uint8_t          deck_open;
    uint8_t          deck_tab;
    uint8_t          rsv;
} fl_daw_gui_ctx_t;

void fl_daw_gui_ctx_init(fl_daw_gui_ctx_t *g, fl_core_t *core, fl_ui_t *ui);
void fl_daw_gui_ctx_resize(fl_daw_gui_ctx_t *g, uint32_t w, uint32_t h, double scale);
void fl_daw_gui_ctx_render(fl_daw_gui_ctx_t *g, const fl_seq_t *seq);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_DAW_GUI_H */
