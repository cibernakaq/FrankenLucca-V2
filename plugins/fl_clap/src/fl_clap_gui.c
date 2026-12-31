/* SPDX-License-Identifier: Apache-2.0 */
/* Multi-instance CLAP_EXT_GUI hosting clean-room 16:10 libs/fl_ui_core (0 OS headers). */

#include "fl_clap_internal.h"
#include "fl_v2/fl_hal_gui.h"
#include "fl_v2/fl_ui_core.h"

#include <stdlib.h>
#include <string.h>

struct fl_clap_gui {
    fl_clap_inst_t   *inst;
    fl_ui_t          *ui;
    fl_ui_cmd_list_t *cmd_list;
    fl_hal_gui_win_t *win;
    uint32_t          width;
    uint32_t          height;
    double            scale;
    int               visible;
};

static const char *fl_gui_native_api(void)
{
#if defined(_WIN32)
    return CLAP_WINDOW_API_WIN32;
#elif defined(__APPLE__)
    return CLAP_WINDOW_API_COCOA;
#else
    return CLAP_WINDOW_API_X11;
#endif
}

static void on_gui_paint(void *user_ctx, uint8_t *rgba_out, uint32_t w, uint32_t h)
{
    fl_clap_gui_t *g = (fl_clap_gui_t *)user_ctx;
    if (g == NULL || g->inst == NULL || g->inst->core == NULL || g->ui == NULL || g->cmd_list == NULL) {
        return;
    }
    fl_ui_build_frame(g->ui, g->inst->core, g->inst->seq, g->cmd_list);
    fl_ui_rasterize_rgba8888(g->cmd_list, rgba_out, w, h);
}

static void on_gui_touch(void *user_ctx, uint32_t kind, float x_norm, float y_norm)
{
    fl_clap_gui_t *g = (fl_clap_gui_t *)user_ctx;
    if (g == NULL || g->inst == NULL || g->inst->core == NULL || g->ui == NULL || kind > 2u) {
        return;
    }
    (void)fl_ui_touch(g->ui, g->inst->core, g->inst->seq, (fl_ui_touch_kind_t)kind,
                      x_norm * (float)FL_UI_WIDTH, y_norm * (float)FL_UI_HEIGHT);
}

static void on_gui_wheel(void *user_ctx, int32_t detents, int fine)
{
    fl_clap_gui_t *g = (fl_clap_gui_t *)user_ctx;
    if (g == NULL || g->inst == NULL || g->inst->core == NULL || g->ui == NULL) {
        return;
    }
    fl_ui_encoder(g->ui, g->inst->core, g->inst->seq, 0u, detents, fine);
}

void fl_clap_gui_cleanup(fl_clap_inst_t *inst)
{
    fl_clap_gui_t *g;
    if (inst == NULL || inst->gui == NULL) { return; }
    g = inst->gui;
    fl_hal_gui_destroy(g->win);
    g->win = NULL;
    free(g->cmd_list);
    fl_ui_destroy(g->ui);
    free(g);
    inst->gui = NULL;
}

static bool gui_is_api_supported(const clap_plugin_t *plugin, const char *api, bool is_floating)
{
    (void)plugin;
    if (is_floating || api == NULL) { return false; }
    return strcmp(api, fl_gui_native_api()) == 0;
}

static bool gui_get_preferred_api(const clap_plugin_t *plugin, const char **api, bool *is_floating)
{
    (void)plugin;
    if (api == NULL || is_floating == NULL) { return false; }
    *api = fl_gui_native_api();
    *is_floating = false;
    return true;
}

static bool gui_create(const clap_plugin_t *plugin, const char *api, bool is_floating)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    fl_clap_gui_t *g;
    if (inst == NULL || !gui_is_api_supported(plugin, api, is_floating)) { return false; }
    fl_clap_gui_cleanup(inst);

    g = (fl_clap_gui_t *)calloc(1u, sizeof(*g));
    if (g == NULL) { return false; }
    g->inst = inst;
    g->ui = fl_ui_create();
    g->cmd_list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*g->cmd_list));
    if (g->ui == NULL || g->cmd_list == NULL) {
        free(g->cmd_list);
        fl_ui_destroy(g->ui);
        free(g);
        return false;
    }
    g->width = FL_UI_WIDTH;
    g->height = FL_UI_HEIGHT;
    g->scale = 1.0;
    inst->gui = g;
    return true;
}

static void gui_destroy(const clap_plugin_t *plugin)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst != NULL) { fl_clap_gui_cleanup(inst); }
}

static bool gui_set_scale(const clap_plugin_t *plugin, double scale)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst == NULL || inst->gui == NULL || scale < 0.5 || scale > 4.0) { return false; }
    inst->gui->scale = scale;
    return true;
}

static bool gui_get_size(const clap_plugin_t *plugin, uint32_t *width, uint32_t *height)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst == NULL || inst->gui == NULL || width == NULL || height == NULL) { return false; }
    *width = inst->gui->width;
    *height = inst->gui->height;
    return true;
}

static bool gui_can_resize(const clap_plugin_t *plugin)
{
    (void)plugin;
    return true;
}

static bool gui_get_resize_hints(const clap_plugin_t *plugin, clap_gui_resize_hints_t *hints)
{
    (void)plugin;
    if (hints == NULL) { return false; }
    hints->can_resize_horizontally = true;
    hints->can_resize_vertically = true;
    hints->preserve_aspect_ratio = true;
    hints->aspect_ratio_width = 16u;
    hints->aspect_ratio_height = 10u;
    return true;
}

static bool gui_adjust_size(const clap_plugin_t *plugin, uint32_t *width, uint32_t *height)
{
    uint32_t w;
    (void)plugin;
    if (width == NULL || height == NULL) { return false; }
    w = *width;
    if (w < 480u) { w = 480u; }
    if (w > 1920u) { w = 1920u; }
    *width = w;
    *height = (w * 10u) / 16u;
    return true;
}

static bool gui_set_size(const clap_plugin_t *plugin, uint32_t width, uint32_t height)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    uint32_t w = width, h = height;
    if (inst == NULL || inst->gui == NULL) { return false; }
    (void)gui_adjust_size(plugin, &w, &h);
    inst->gui->width = w;
    inst->gui->height = h;
    fl_hal_gui_resize(inst->gui->win, w, h);
    return true;
}

static bool gui_set_parent(const clap_plugin_t *plugin, const clap_window_t *window)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    fl_hal_gui_callbacks_t cbs;
    if (inst == NULL || inst->gui == NULL || window == NULL) { return false; }
    fl_hal_gui_destroy(inst->gui->win);
    memset(&cbs, 0, sizeof(cbs));
    cbs.user_ctx = inst->gui;
    cbs.on_paint = on_gui_paint;
    cbs.on_touch = on_gui_touch;
    cbs.on_wheel = on_gui_wheel;
    inst->gui->win = fl_hal_gui_create(window->ptr, inst->gui->width, inst->gui->height,
                                       FL_UI_WIDTH, FL_UI_HEIGHT, &cbs);
    return true;
}

static bool gui_set_transient(const clap_plugin_t *plugin, const clap_window_t *window)
{
    (void)plugin; (void)window;
    return false;
}

static void gui_suggest_title(const clap_plugin_t *plugin, const char *title)
{
    (void)plugin; (void)title;
}

static bool gui_show(const clap_plugin_t *plugin)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst == NULL || inst->gui == NULL) { return false; }
    inst->gui->visible = 1;
    fl_hal_gui_set_visible(inst->gui->win, 1);
    return true;
}

static bool gui_hide(const clap_plugin_t *plugin)
{
    fl_clap_inst_t *inst = (fl_clap_inst_t *)plugin->plugin_data;
    if (inst == NULL || inst->gui == NULL) { return false; }
    inst->gui->visible = 0;
    fl_hal_gui_set_visible(inst->gui->win, 0);
    return true;
}

const clap_plugin_gui_t k_fl_clap_gui = {
    gui_is_api_supported,
    gui_get_preferred_api,
    gui_create,
    gui_destroy,
    gui_set_scale,
    gui_get_size,
    gui_can_resize,
    gui_get_resize_hints,
    gui_adjust_size,
    gui_set_size,
    gui_set_parent,
    gui_set_transient,
    gui_suggest_title,
    gui_show,
    gui_hide
};
