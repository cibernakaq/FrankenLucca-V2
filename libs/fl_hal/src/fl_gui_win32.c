/* SPDX-License-Identifier: Apache-2.0 */
/* Win32 child-window host for RGBA8888 Core Display (Law #3 isolated in fl_hal). */

#include "fl_v2/fl_hal_gui.h"

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <stdlib.h>
#include <string.h>

#define FL_HAL_GUI_TIMER_ID 1u
#define FL_HAL_GUI_CLASS_W  L"FrankenLuccaV2HalGuiClass"

struct fl_hal_gui_win {
    HWND                   hwnd;
    UINT_PTR               timer_id;
    uint32_t               fb_w;
    uint32_t               fb_h;
    uint8_t               *rgba;
    uint8_t               *bgra;
    int                    dragging;
    fl_hal_gui_callbacks_t cbs;
};

static LRESULT CALLBACK fl_hal_gui_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    fl_hal_gui_win_t *w = (fl_hal_gui_win_t *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (w != NULL && w->rgba != NULL && w->bgra != NULL && w->cbs.on_paint != NULL) {
            uint32_t i, px = w->fb_w * w->fb_h;
            RECT rc;
            BITMAPINFO bmi;
            w->cbs.on_paint(w->cbs.user_ctx, w->rgba, w->fb_w, w->fb_h);
            for (i = 0u; i < px; ++i) {
                size_t o = (size_t)i * 4u;
                w->bgra[o + 0u] = w->rgba[o + 2u];
                w->bgra[o + 1u] = w->rgba[o + 1u];
                w->bgra[o + 2u] = w->rgba[o + 0u];
                w->bgra[o + 3u] = 255u;
            }
            GetClientRect(hwnd, &rc);
            memset(&bmi, 0, sizeof(bmi));
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = (LONG)w->fb_w;
            bmi.bmiHeader.biHeight = -(LONG)w->fb_h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            StretchDIBits(hdc, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                          0, 0, (int)w->fb_w, (int)w->fb_h,
                          w->bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_TIMER:
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_LBUTTONDOWN:
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
        if (w != NULL && w->cbs.on_touch != NULL) {
            RECT rc;
            float xn, yn;
            uint32_t kind;
            if (msg == WM_MOUSEMOVE && !w->dragging) { return 0; }
            GetClientRect(hwnd, &rc);
            xn = (float)(short)LOWORD(lp) / (float)(rc.right > 0 ? rc.right : 1);
            yn = (float)(short)HIWORD(lp) / (float)(rc.bottom > 0 ? rc.bottom : 1);
            if (msg == WM_LBUTTONDOWN) {
                w->dragging = 1;
                SetCapture(hwnd);
                kind = 0u;
            } else if (msg == WM_LBUTTONUP) {
                w->dragging = 0;
                ReleaseCapture();
                kind = 2u;
            } else {
                kind = 1u;
            }
            w->cbs.on_touch(w->cbs.user_ctx, kind, xn, yn);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL:
        if (w != NULL && w->cbs.on_wheel != NULL) {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            int fine = (GetKeyState(VK_SHIFT) & 0x8000) != 0 ? 1 : 0;
            w->cbs.on_wheel(w->cbs.user_ctx, (delta > 0) ? 1 : -1, fine);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

static INIT_ONCE g_fl_hal_gui_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK fl_hal_gui_register(PINIT_ONCE once, PVOID param, PVOID *ctx)
{
    WNDCLASSEXW wc;
    (void)once; (void)param; (void)ctx;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = fl_hal_gui_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = FL_HAL_GUI_CLASS_W;
    (void)RegisterClassExW(&wc);
    return TRUE;
}

fl_hal_gui_win_t *fl_hal_gui_create(void *parent_native, uint32_t width, uint32_t height,
                                    uint32_t fb_w, uint32_t fb_h,
                                    const fl_hal_gui_callbacks_t *cbs)
{
    fl_hal_gui_win_t *w;
    HWND parent = (HWND)parent_native;
    if (parent == NULL || fb_w == 0u || fb_h == 0u || cbs == NULL) {
        return NULL;
    }
    w = (fl_hal_gui_win_t *)calloc(1u, sizeof(*w));
    if (w == NULL) { return NULL; }
    w->fb_w = fb_w;
    w->fb_h = fb_h;
    w->cbs = *cbs;
    w->rgba = (uint8_t *)calloc((size_t)fb_w * (size_t)fb_h * 4u, 1u);
    w->bgra = (uint8_t *)calloc((size_t)fb_w * (size_t)fb_h * 4u, 1u);
    if (w->rgba == NULL || w->bgra == NULL) {
        free(w->bgra);
        free(w->rgba);
        free(w);
        return NULL;
    }
    (void)InitOnceExecuteOnce(&g_fl_hal_gui_once, fl_hal_gui_register, NULL, NULL);
    w->hwnd = CreateWindowExW(
        0, FL_HAL_GUI_CLASS_W, L"FrankenLucca V2",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        0, 0, (int)width, (int)height,
        parent, NULL, GetModuleHandleW(NULL), NULL);
    if (w->hwnd == NULL) {
        free(w->bgra);
        free(w->rgba);
        free(w);
        return NULL;
    }
    SetWindowLongPtrW(w->hwnd, GWLP_USERDATA, (LONG_PTR)w);
    w->timer_id = SetTimer(w->hwnd, FL_HAL_GUI_TIMER_ID, 33u, NULL);
    return w;
}

void fl_hal_gui_destroy(fl_hal_gui_win_t *win)
{
    if (win == NULL) { return; }
    if (win->hwnd != NULL) {
        if (win->timer_id != 0u) {
            (void)KillTimer(win->hwnd, win->timer_id);
        }
        (void)DestroyWindow(win->hwnd);
    }
    free(win->bgra);
    free(win->rgba);
    free(win);
}

void fl_hal_gui_resize(fl_hal_gui_win_t *win, uint32_t width, uint32_t height)
{
    if (win != NULL && win->hwnd != NULL) {
        SetWindowPos(win->hwnd, NULL, 0, 0, (int)width, (int)height, SWP_NOMOVE | SWP_NOZORDER);
    }
}

void fl_hal_gui_set_visible(fl_hal_gui_win_t *win, int visible)
{
    if (win != NULL && win->hwnd != NULL) {
        ShowWindow(win->hwnd, visible ? SW_SHOW : SW_HIDE);
        if (visible) { InvalidateRect(win->hwnd, NULL, FALSE); }
    }
}

void fl_hal_gui_invalidate(fl_hal_gui_win_t *win)
{
    if (win != NULL && win->hwnd != NULL) {
        InvalidateRect(win->hwnd, NULL, FALSE);
    }
}
