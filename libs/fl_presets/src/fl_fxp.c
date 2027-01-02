/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Pure C11 user .FXP parser & safe mapper (zero globals, zero heap, bounds-checked). */

#include "fl_v2/fl_fxp.h"

#include <math.h>
#include <string.h>

static uint32_t fxp_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24u) | ((uint32_t)p[1] << 16u) |
           ((uint32_t)p[2] << 8u)  | (uint32_t)p[3];
}

static float fxp_bef32(const uint8_t *p)
{
    uint32_t u = fxp_be32(p);
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

int fl_fxp_parse(const uint8_t *data, size_t len, fl_fxp_patch_t *out_patch)
{
    uint32_t magic, i, cnt;
    if (data == NULL || out_patch == NULL || len < 56u) { return 0; }
    memset(out_patch, 0, sizeof(*out_patch));
    if (memcmp(data, "CcnK", 4u) != 0) { return 0; }
    magic = fxp_be32(data + 8u);
    if (magic == 0x4678436Bu) { /* FxCk: regular float params */
        out_patch->is_chunk = 0u;
    } else if (magic == 0x46504368u) { /* FPCh: opaque chunk */
        out_patch->is_chunk = 1u;
    } else {
        return 0;
    }
    out_patch->version = fxp_be32(data + 12u);
    memcpy(out_patch->plugin_id, data + 16u, 4u);
    out_patch->plugin_id[4] = '\0';
    memcpy(out_patch->name, data + 28u, 28u);
    out_patch->name[28] = '\0';
    cnt = fxp_be32(data + 24u);
    if (out_patch->is_chunk) {
        out_patch->param_count = 0u;
        return 1;
    }
    if (cnt > FL_FXP_MAX_PARMS) { cnt = FL_FXP_MAX_PARMS; }
    if (56u + (size_t)cnt * 4u > len) {
        cnt = (uint32_t)((len - 56u) / 4u);
    }
    out_patch->param_count = cnt;
    for (i = 0u; i < cnt; ++i) {
        float v = fxp_bef32(data + 56u + (size_t)i * 4u);
        if (!isfinite(v)) { v = 0.0f; }
        if (v < 0.0f) { v = 0.0f; } else if (v > 1.0f) { v = 1.0f; }
        out_patch->params[i] = v;
    }
    return 1;
}

int fl_core_load_fxp_buffer(fl_core_t *core, const uint8_t *data, size_t len,
                            char *out_name, size_t name_cap)
{
    fl_fxp_patch_t patch;
    uint32_t m;
    if (core == NULL || !fl_fxp_parse(data, len, &patch)) { return 0; }
    if (out_name != NULL && name_cap > 0u) {
        size_t n = strlen(patch.name);
        if (n >= name_cap) { n = name_cap - 1u; }
        memcpy(out_name, patch.name, n);
        out_name[n] = '\0';
    }
    for (m = 0u; m < 8u && m < patch.param_count; ++m) {
        fl_core_set_param(core, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + m), patch.params[m]);
    }
    if (patch.param_count > 8u) {
        fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF,
                          fl_param_from_normalized(FL_PARAM_FILTER_CUTOFF, patch.params[8]));
    }
    if (patch.param_count > 9u) {
        fl_core_set_param(core, FL_PARAM_FILTER_RESO, patch.params[9]);
    }
    return 1;
}
