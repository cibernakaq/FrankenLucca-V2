/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Clean-room DAW GUI & multi-instance host integration test (zero Felucca shell). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_ui_core.h"
#include "../plugins/fl_clap/gui/fl_daw_gui.h"

#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core;
    fl_ui_t *ui;
    fl_daw_gui_ctx_t *gui;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    ui = fl_ui_create();
    gui = (fl_daw_gui_ctx_t *)calloc(1u, sizeof(*gui));
    if (core == NULL || ui == NULL || gui == NULL) {
        free(gui);
        fl_ui_destroy(ui);
        fl_core_destroy(core);
        return 1;
    }

    fl_daw_gui_ctx_init(gui, core, ui);
    fl_daw_gui_ctx_resize(gui, 1440u, 900u, 1.5);
    fl_daw_gui_ctx_render(gui, NULL);
    if (gui->cmds.cmd_count < 20u || gui->width != 1440u || gui->height != 900u) {
        fprintf(stderr, "FAIL: test_daw_plugins GUI render cmds=%u\n", gui->cmds.cmd_count);
        free(gui);
        fl_ui_destroy(ui);
        fl_core_destroy(core);
        return 1;
    }

    free(gui);
    fl_ui_destroy(ui);
    fl_core_destroy(core);
    printf("PASS: test_daw_plugins (fl_daw_gui_ctx + 16:10 fl_ui_core frame)\n");
    return 0;
}
