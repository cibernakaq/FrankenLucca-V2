/* SPDX-License-Identifier: Apache-2.0 */
/* Internal shared instance state for FrankenLucca V2 CLAP plugin & GUI. */

#ifndef FL_CLAP_INTERNAL_H
#define FL_CLAP_INTERNAL_H

#include <clap/clap.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_seq.h"

typedef struct fl_clap_gui fl_clap_gui_t;

typedef struct fl_clap_inst {
    clap_plugin_t      plugin;
    const clap_host_t *host;
    fl_core_t         *core;
    fl_seq_t          *seq;
    fl_clap_gui_t     *gui;
    double             sample_rate;
    uint32_t           max_frames;
    int                active;
} fl_clap_inst_t;

extern const clap_plugin_gui_t k_fl_clap_gui;
void fl_clap_gui_cleanup(fl_clap_inst_t *inst);

#endif /* FL_CLAP_INTERNAL_H */
