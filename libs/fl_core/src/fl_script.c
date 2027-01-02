/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room declarative FL-SCRIPT parser applying safe commands to fl_core_t*. */

#include "fl_v2/fl_script.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int tok_eq_ci(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) { return 0; }
        ++a; ++b;
    }
    return (*a == '\0' && *b == '\0');
}

int fl_script_apply(fl_core_t *core, const char *script_text, size_t len,
                    fl_script_report_t *out_report)
{
    fl_script_report_t rep;
    const char *p = script_text, *end = script_text + len;
    memset(&rep, 0, sizeof(rep));
    if (core == NULL || script_text == NULL || len == 0u) {
        if (out_report != NULL) { *out_report = rep; }
        return 0;
    }
    while (p < end) {
        char line[160], cmd[32];
        size_t n = 0u;
        const char *eol = p;
        float v0 = 0.0f, v1 = 0.0f, v2 = 0.0f, v3 = 0.0f;
        int ntok;
        while (eol < end && *eol != '\n' && *eol != '\r') { ++eol; }
        rep.lines_total++;
        while (p < eol && isspace((unsigned char)*p)) { ++p; }
        while (p + n < eol && n + 1u < sizeof(line)) { line[n] = p[n]; ++n; }
        line[n] = '\0';
        p = eol;
        while (p < end && (*p == '\n' || *p == '\r')) { ++p; }
        if (line[0] == '\0' || line[0] == '#' || (line[0] == '/' && line[1] == '/')) {
            continue;
        }
        cmd[0] = '\0';
        ntok = sscanf(line, "%31s %f %f %f %f", cmd, &v0, &v1, &v2, &v3);
        if (ntok < 2 || !isfinite(v0)) { rep.commands_err++; continue; }

        if (tok_eq_ci(cmd, "ENGINE")) {
            fl_core_set_param(core, FL_PARAM_ENGINE_ID, v0);
            rep.commands_ok++;
        } else if (tok_eq_ci(cmd, "PARAM") && ntok >= 3 && isfinite(v1)) {
            int pid = (int)v0;
            if (pid >= 0 && pid < (int)FL_PARAM_COUNT) {
                fl_core_set_param(core, (fl_param_id_t)pid, v1);
                rep.commands_ok++;
            } else { rep.commands_err++; }
        } else if (tok_eq_ci(cmd, "MACRO") && ntok >= 3 && isfinite(v1)) {
            int m = (int)v0;
            if (m >= 0 && m < 8) {
                fl_core_set_param(core, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + (uint32_t)m), v1);
                rep.commands_ok++;
            } else { rep.commands_err++; }
        } else if (tok_eq_ci(cmd, "FILTER") && ntok >= 3 && isfinite(v1)) {
            fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 1.0f);
            fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, v0);
            fl_core_set_param(core, FL_PARAM_FILTER_RESO, v1);
            rep.commands_ok++;
        } else if (tok_eq_ci(cmd, "FX") && ntok >= 3 && isfinite(v1)) {
            fl_core_set_param(core, FL_PARAM_FX_TYPE, v0);
            fl_core_set_param(core, FL_PARAM_FX_MIX, v1);
            rep.commands_ok++;
        } else if (tok_eq_ci(cmd, "SMAT") && ntok >= 5 && isfinite(v1) && isfinite(v2) && isfinite(v3)) {
            (void)fl_core_set_smat_slot(core, (uint32_t)v0, (fl_mod_src_t)(int)v1,
                                        (fl_mod_dst_t)(int)v2, FL_MOD_SRC_NONE, v3);
            rep.commands_ok++;
        } else if (tok_eq_ci(cmd, "PARTS")) {
            float sp = (ntok >= 3 && isfinite(v1)) ? v1 : 60.0f;
            fl_core_parts_set_mode(core, (fl_parts_mode_t)((int)v0 % (int)FL_PARTS_COUNT), (uint8_t)sp);
            rep.commands_ok++;
        } else if (tok_eq_ci(cmd, "MUTATE")) {
            fl_mutate_config_t mc;
            fl_mutate_config_default(&mc);
            mc.intensity = v0;
            fl_core_set_mutate_config(core, &mc);
            fl_core_mutate(core, fl_core_get_active_track(core), &mc);
            rep.commands_ok++;
        } else {
            rep.commands_err++;
        }
    }
    if (out_report != NULL) { *out_report = rep; }
    return (rep.commands_ok > 0u && rep.commands_err == 0u) ? 1 : 0;
}
