/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* X11 child-window host for RGBA8888 Core Display (Law #3 isolated in fl_hal). */

#include "fl_v2/fl_hal_gui.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>

#include <stdlib.h>
#include <string.h>

struct fl_hal_gui_win {
    Display                *dpy;
    Window                  win;
    GC                      gc;
    XImage                 *img;
    uint32_t                width;
    uint32_t                height;
    uint32_t                fb_w;
    uint32_t                fb_h;
    uint8_t                *rgba;
    uint8_t                *bgra;
    int                     dragging;
    fl_hal_gui_callbacks_t  cbs;
};

static void fl_x11_blit(fl_hal_gui_win_t *w)
{
    uint32_t i, px;
    if (w == NULL || w->dpy == NULL || w->win == 0 || w->img == NULL ||
        w->rgba == NULL || w->bgra == NULL || w->cbs.on_paint == NULL) {
        return;
    }
    w->cbs.on_paint(w->cbs.user_ctx, w->rgba, w->fb_w, w->fb_h);
    px = w->fb_w * w->fb_h;
    for (i = 0u; i < px; ++i) {
        size_t o = (size_t)i * 4u;
        w->bgra[o + 0u] = w->rgba[o + 2u];
        w->bgra[o + 1u] = w->rgba[o + 1u];
        w->bgra[o + 2u] = w->rgba[o + 0u];
        w->bgra[o + 3u] = 255u;
    }
    XPutImage(w->dpy, w->win, w->gc, w->img, 0, 0, 0, 0, w->fb_w, w->fb_h);
    XFlush(w->dpy);
}

static void fl_x11_pump_events(fl_hal_gui_win_t *w)
{
    if (w == NULL || w->dpy == NULL || w->win == 0) {
        return;
    }
    while (XPending(w->dpy) > 0) {
        XEvent ev;
        XNextEvent(w->dpy, &ev);
        if (ev.xany.window != w->win) {
            continue;
        }
        switch (ev.type) {
        case Expose:
            if (ev.xexpose.count == 0) {
                fl_x11_blit(w);
            }
            break;
        case ButtonPress:
            if (ev.xbutton.button == Button1) {
                w->dragging = 1;
                if (w->cbs.on_touch != NULL) {
                    float xn = (float)ev.xbutton.x / (float)(w->width > 0u ? w->width : 1u);
                    float yn = (float)ev.xbutton.y / (float)(w->height > 0u ? w->height : 1u);
                    w->cbs.on_touch(w->cbs.user_ctx, 0u, xn, yn);
                }
            } else if ((ev.xbutton.button == Button4 || ev.xbutton.button == Button5) &&
                       w->cbs.on_wheel != NULL) {
                int32_t det = (ev.xbutton.button == Button4) ? 1 : -1;
                int fine = (ev.xbutton.state & ShiftMask) ? 1 : 0;
                w->cbs.on_wheel(w->cbs.user_ctx, det, fine);
            }
            break;
        case MotionNotify:
            if (w->dragging && w->cbs.on_touch != NULL) {
                float xn = (float)ev.xmotion.x / (float)(w->width > 0u ? w->width : 1u);
                float yn = (float)ev.xmotion.y / (float)(w->height > 0u ? w->height : 1u);
                w->cbs.on_touch(w->cbs.user_ctx, 1u, xn, yn);
            }
            break;
        case ButtonRelease:
            if (ev.xbutton.button == Button1 && w->dragging) {
                w->dragging = 0;
                if (w->cbs.on_touch != NULL) {
                    float xn = (float)ev.xbutton.x / (float)(w->width > 0u ? w->width : 1u);
                    float yn = (float)ev.xbutton.y / (float)(w->height > 0u ? w->height : 1u);
                    w->cbs.on_touch(w->cbs.user_ctx, 2u, xn, yn);
                }
            }
            break;
        default:
            break;
        }
    }
}

fl_hal_gui_win_t *fl_hal_gui_create(void *parent_native, uint32_t width, uint32_t height,
                                    uint32_t fb_w, uint32_t fb_h,
                                    const fl_hal_gui_callbacks_t *cbs)
{
    fl_hal_gui_win_t *w;
    size_t bytes;
    int screen;
    Window parent;
    Visual *vis;
    int depth;

    if (parent_native == NULL || fb_w == 0u || fb_h == 0u || cbs == NULL) {
        return NULL;
    }
    w = (fl_hal_gui_win_t *)calloc(1u, sizeof(*w));
    if (w == NULL) {
        return NULL;
    }
    w->dpy = XOpenDisplay(NULL);
    if (w->dpy == NULL) {
        free(w);
        return NULL;
    }
    screen = DefaultScreen(w->dpy);
    parent = (Window)(uintptr_t)parent_native;
    vis = DefaultVisual(w->dpy, screen);
    depth = DefaultDepth(w->dpy, screen);

    w->width = (width > 0u) ? width : fb_w;
    w->height = (height > 0u) ? height : fb_h;
    w->fb_w = fb_w;
    w->fb_h = fb_h;
    w->cbs = *cbs;

    bytes = (size_t)fb_w * (size_t)fb_h * 4u;
    w->rgba = (uint8_t *)calloc(1u, bytes);
    w->bgra = (uint8_t *)calloc(1u, bytes);
    if (w->rgba == NULL || w->bgra == NULL) {
        fl_hal_gui_destroy(w);
        return NULL;
    }

    w->win = XCreateSimpleWindow(w->dpy, parent, 0, 0, w->width, w->height, 0u, 0UL, 0UL);
    XSelectInput(w->dpy, w->win,
                 ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask);
    w->gc = XCreateGC(w->dpy, w->win, 0UL, NULL);
    w->img = XCreateImage(w->dpy, vis, (unsigned int)depth, ZPixmap, 0,
                          (char *)w->bgra, fb_w, fb_h, 32, (int)(fb_w * 4u));
    if (w->img == NULL) {
        fl_hal_gui_destroy(w);
        return NULL;
    }
    return w;
}

void fl_hal_gui_destroy(fl_hal_gui_win_t *win)
{
    if (win == NULL) {
        return;
    }
    if (win->img != NULL) {
        win->img->data = NULL; /* owned by win->bgra */
        XDestroyImage(win->img);
    }
    if (win->dpy != NULL) {
        if (win->gc != NULL) {
            XFreeGC(win->dpy, win->gc);
        }
        if (win->win != 0) {
            XDestroyWindow(win->dpy, win->win);
        }
        XCloseDisplay(win->dpy);
    }
    free(win->rgba);
    free(win->bgra);
    free(win);
}

void fl_hal_gui_resize(fl_hal_gui_win_t *win, uint32_t width, uint32_t height)
{
    if (win == NULL || win->dpy == NULL || win->win == 0 || width == 0u || height == 0u) {
        return;
    }
    win->width = width;
    win->height = height;
    XResizeWindow(win->dpy, win->win, width, height);
    XFlush(win->dpy);
}

void fl_hal_gui_set_visible(fl_hal_gui_win_t *win, int visible)
{
    if (win == NULL || win->dpy == NULL || win->win == 0) {
        return;
    }
    if (visible) {
        XMapWindow(win->dpy, win->win);
        fl_x11_blit(win);
    } else {
        XUnmapWindow(win->dpy, win->win);
    }
    XFlush(win->dpy);
}

void fl_hal_gui_invalidate(fl_hal_gui_win_t *win)
{
    if (win == NULL) {
        return;
    }
    fl_x11_pump_events(win);
    fl_x11_blit(win);
}
