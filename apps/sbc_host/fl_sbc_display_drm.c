/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room RPi 5 / CM5 DRM/KMS + GLES3 display backend with RGBA8888 fallback. */

#include "fl_sbc_display.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(FL_V2_SBC_DRM_GLES) && defined(__linux__)
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <fcntl.h>
#include <gbm.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

typedef struct fl_drm_gles_ctx {
    int               drm_fd;
    drmModeConnector *conn;
    drmModeModeInfo   mode;
    drmModeCrtc      *saved_crtc;
    uint32_t          crtc_id;
    struct gbm_device  *gbm_dev;
    struct gbm_surface *gbm_surf;
    EGLDisplay        egl_dpy;
    EGLContext        egl_ctx;
    EGLSurface        egl_surf;
    GLuint            tex;
    GLuint            prog;
    struct gbm_bo    *prev_bo;
    uint32_t          prev_fb;
    int               active;
} fl_drm_gles_ctx_t;
#endif

struct fl_sbc_display {
    fl_ui_t          *ui;
    fl_ui_cmd_list_t *cmd_list;
    uint8_t          *rgba;
    uint32_t          width;
    uint32_t          height;
    const char       *backend_name;
#if defined(FL_V2_SBC_DRM_GLES) && defined(__linux__)
    fl_drm_gles_ctx_t drm;
#endif
};

#if defined(FL_V2_SBC_DRM_GLES) && defined(__linux__)
static GLuint compile_shader(GLenum type, const char *src)
{
    GLuint s = glCreateShader(type);
    GLint ok = 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(s);
        return 0u;
    }
    return s;
}

static int drm_init_hw(fl_drm_gles_ctx_t *d, const char *card, uint32_t w, uint32_t h)
{
    static const char *k_vs =
        "#version 300 es\n"
        "const vec2 p[4]=vec2[4](vec2(-1,-1),vec2(1,-1),vec2(-1,1),vec2(1,1));\n"
        "const vec2 t[4]=vec2[4](vec2(0,1),vec2(1,1),vec2(0,0),vec2(1,0));\n"
        "out vec2 uv;\n"
        "void main(){gl_Position=vec4(p[gl_VertexID],0.0,1.0);uv=t[gl_VertexID];}\n";
    static const char *k_fs =
        "#version 300 es\n"
        "precision mediump float;\n"
        "in vec2 uv; out vec4 o; uniform sampler2D uTex;\n"
        "void main(){o=texture(uTex,uv);}\n";
    drmModeRes *res = NULL;
    int i;
    EGLConfig cfg = NULL;
    EGLint ncfg = 0;
    const EGLint egl_attr[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_NONE
    };
    const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    GLuint vs, fs;

    memset(d, 0, sizeof(*d));
    d->drm_fd = open(card != NULL ? card : "/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (d->drm_fd < 0) { return 0; }
    res = drmModeGetResources(d->drm_fd);
    if (res == NULL) { close(d->drm_fd); d->drm_fd = -1; return 0; }

    for (i = 0; i < res->count_connectors; ++i) {
        drmModeConnector *c = drmModeGetConnector(d->drm_fd, res->connectors[i]);
        if (c != NULL && c->connection == DRM_MODE_CONNECTED && c->count_modes > 0) {
            d->conn = c;
            break;
        }
        if (c != NULL) { drmModeFreeConnector(c); }
    }
    if (d->conn == NULL) {
        drmModeFreeResources(res);
        close(d->drm_fd);
        d->drm_fd = -1;
        return 0;
    }
    d->mode = d->conn->modes[0];
    if (res->count_crtcs > 0) { d->crtc_id = res->crtcs[0]; }
    if (d->conn->encoder_id != 0u) {
        drmModeEncoder *enc = drmModeGetEncoder(d->drm_fd, d->conn->encoder_id);
        if (enc != NULL && enc->crtc_id != 0u) { d->crtc_id = enc->crtc_id; }
        if (enc != NULL) { drmModeFreeEncoder(enc); }
    }
    d->saved_crtc = drmModeGetCrtc(d->drm_fd, d->crtc_id);
    drmModeFreeResources(res);

    d->gbm_dev = gbm_create_device(d->drm_fd);
    if (d->gbm_dev == NULL) { return 0; }
    d->gbm_surf = gbm_surface_create(d->gbm_dev, d->mode.hdisplay, d->mode.vdisplay,
                                     GBM_FORMAT_XRGB8888,
                                     GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);
    if (d->gbm_surf == NULL) { return 0; }

    d->egl_dpy = eglGetDisplay((EGLNativeDisplayType)d->gbm_dev);
    if (d->egl_dpy == EGL_NO_DISPLAY || !eglInitialize(d->egl_dpy, NULL, NULL)) { return 0; }
    if (!eglChooseConfig(d->egl_dpy, egl_attr, &cfg, 1, &ncfg) || ncfg < 1) { return 0; }
    d->egl_ctx = eglCreateContext(d->egl_dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    d->egl_surf = eglCreateWindowSurface(d->egl_dpy, cfg, (EGLNativeWindowType)d->gbm_surf, NULL);
    if (d->egl_ctx == EGL_NO_CONTEXT || d->egl_surf == EGL_NO_SURFACE) { return 0; }
    if (!eglMakeCurrent(d->egl_dpy, d->egl_surf, d->egl_surf, d->egl_ctx)) { return 0; }

    vs = compile_shader(GL_VERTEX_SHADER, k_vs);
    fs = compile_shader(GL_FRAGMENT_SHADER, k_fs);
    if (vs == 0u || fs == 0u) { return 0; }
    d->prog = glCreateProgram();
    glAttachShader(d->prog, vs);
    glAttachShader(d->prog, fs);
    glLinkProgram(d->prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    glGenTextures(1, &d->tex);
    glBindTexture(GL_TEXTURE_2D, d->tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    d->active = 1;
    return 1;
}

static void drm_present_hw(fl_drm_gles_ctx_t *d, const uint8_t *rgba, uint32_t w, uint32_t h)
{
    struct gbm_bo *bo;
    uint32_t handle, stride, fb = 0u;
    if (!d->active) { return; }
    glViewport(0, 0, (GLsizei)d->mode.hdisplay, (GLsizei)d->mode.vdisplay);
    glUseProgram(d->prog);
    glBindTexture(GL_TEXTURE_2D, d->tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)w, (GLsizei)h,
                    GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    eglSwapBuffers(d->egl_dpy, d->egl_surf);

    bo = gbm_surface_lock_front_buffer(d->gbm_surf);
    if (bo == NULL) { return; }
    handle = gbm_bo_get_handle(bo).u32;
    stride = gbm_bo_get_stride(bo);
    if (drmModeAddFB(d->drm_fd, d->mode.hdisplay, d->mode.vdisplay, 24, 32,
                     stride, handle, &fb) == 0) {
        if (d->prev_fb == 0u) {
            (void)drmModeSetCrtc(d->drm_fd, d->crtc_id, fb, 0, 0,
                                 &d->conn->connector_id, 1, &d->mode);
        } else {
            (void)drmModePageFlip(d->drm_fd, d->crtc_id, fb, 0u, NULL);
            drmModeRmFB(d->drm_fd, d->prev_fb);
            gbm_surface_release_buffer(d->gbm_surf, d->prev_bo);
        }
        d->prev_bo = bo;
        d->prev_fb = fb;
    } else {
        gbm_surface_release_buffer(d->gbm_surf, bo);
    }
}

static void drm_shutdown_hw(fl_drm_gles_ctx_t *d)
{
    if (d->active && d->saved_crtc != NULL) {
        (void)drmModeSetCrtc(d->drm_fd, d->saved_crtc->crtc_id,
                             d->saved_crtc->buffer_id, d->saved_crtc->x, d->saved_crtc->y,
                             &d->conn->connector_id, 1, &d->saved_crtc->mode);
    }
    if (d->prev_fb != 0u) { drmModeRmFB(d->drm_fd, d->prev_fb); }
    if (d->prev_bo != NULL && d->gbm_surf != NULL) { gbm_surface_release_buffer(d->gbm_surf, d->prev_bo); }
    if (d->tex != 0u) { glDeleteTextures(1, &d->tex); }
    if (d->prog != 0u) { glDeleteProgram(d->prog); }
    if (d->egl_dpy != EGL_NO_DISPLAY) {
        eglMakeCurrent(d->egl_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (d->egl_surf != EGL_NO_SURFACE) { eglDestroySurface(d->egl_dpy, d->egl_surf); }
        if (d->egl_ctx != EGL_NO_CONTEXT) { eglDestroyContext(d->egl_dpy, d->egl_ctx); }
        eglTerminate(d->egl_dpy);
    }
    if (d->gbm_surf != NULL) { gbm_surface_destroy(d->gbm_surf); }
    if (d->gbm_dev != NULL) { gbm_device_destroy(d->gbm_dev); }
    if (d->saved_crtc != NULL) { drmModeFreeCrtc(d->saved_crtc); }
    if (d->conn != NULL) { drmModeFreeConnector(d->conn); }
    if (d->drm_fd >= 0) { close(d->drm_fd); }
    memset(d, 0, sizeof(*d));
}
#endif

fl_sbc_display_t *fl_sbc_display_create(uint32_t width, uint32_t height,
                                        const char *drm_card_or_null)
{
    fl_sbc_display_t *disp;
    if (width < 160u) { width = FL_UI_WIDTH; }
    if (height < 100u) { height = FL_UI_HEIGHT; }
    if (width > 3840u) { width = 3840u; }
    if (height > 2400u) { height = 2400u; }

    disp = (fl_sbc_display_t *)calloc(1u, sizeof(*disp));
    if (disp == NULL) { return NULL; }
    disp->ui = fl_ui_create();
    disp->cmd_list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*disp->cmd_list));
    disp->rgba = (uint8_t *)calloc((size_t)width * (size_t)height * 4u, 1u);
    if (disp->ui == NULL || disp->cmd_list == NULL || disp->rgba == NULL) {
        fl_sbc_display_destroy(disp);
        return NULL;
    }
    disp->width = width;
    disp->height = height;
    disp->backend_name = "SOFTWARE-RGBA8888";

#if defined(FL_V2_SBC_DRM_GLES) && defined(__linux__)
    if (drm_card_or_null != NULL && drm_init_hw(&disp->drm, drm_card_or_null, width, height)) {
        disp->backend_name = "DRM/KMS+GLES3";
    } else {
        drm_shutdown_hw(&disp->drm);
    }
#else
    (void)drm_card_or_null;
#endif
    return disp;
}

void fl_sbc_display_destroy(fl_sbc_display_t *disp)
{
    if (disp == NULL) { return; }
#if defined(FL_V2_SBC_DRM_GLES) && defined(__linux__)
    drm_shutdown_hw(&disp->drm);
#endif
    free(disp->rgba);
    free(disp->cmd_list);
    fl_ui_destroy(disp->ui);
    free(disp);
}

const char *fl_sbc_display_backend_name(const fl_sbc_display_t *disp)
{
    return (disp != NULL && disp->backend_name != NULL) ? disp->backend_name : "NONE";
}

uint32_t fl_sbc_display_width(const fl_sbc_display_t *disp)
{
    return (disp != NULL) ? disp->width : 0u;
}

uint32_t fl_sbc_display_height(const fl_sbc_display_t *disp)
{
    return (disp != NULL) ? disp->height : 0u;
}

const uint8_t *fl_sbc_display_rgba(const fl_sbc_display_t *disp)
{
    return (disp != NULL) ? disp->rgba : NULL;
}

uint32_t fl_sbc_display_last_cmd_count(const fl_sbc_display_t *disp)
{
    return (disp != NULL && disp->cmd_list != NULL) ? disp->cmd_list->cmd_count : 0u;
}

void fl_sbc_display_set_page(fl_sbc_display_t *disp, fl_ui_page_t page)
{
    if (disp != NULL && disp->ui != NULL) { fl_ui_set_page(disp->ui, page); }
}

void fl_sbc_display_set_palette(fl_sbc_display_t *disp, fl_ui_palette_t pal)
{
    if (disp != NULL && disp->ui != NULL) { fl_ui_set_palette(disp->ui, pal); }
}

int fl_sbc_display_render_frame(fl_sbc_display_t *disp,
                                const fl_core_t *core, const fl_seq_t *seq)
{
    if (disp == NULL || disp->ui == NULL || disp->cmd_list == NULL || core == NULL) {
        return 0;
    }
    fl_ui_build_frame(disp->ui, core, seq, disp->cmd_list);
    fl_ui_rasterize_rgba8888(disp->cmd_list, disp->rgba, disp->width, disp->height);
#if defined(FL_V2_SBC_DRM_GLES) && defined(__linux__)
    if (disp->drm.active) {
        drm_present_hw(&disp->drm, disp->rgba, disp->width, disp->height);
    }
#endif
    return 1;
}

int fl_sbc_display_inject_touch(fl_sbc_display_t *disp,
                                fl_core_t *core, fl_seq_t *seq,
                                fl_ui_touch_kind_t kind, float x960, float y600)
{
    if (disp == NULL || disp->ui == NULL || core == NULL) { return 0; }
    return fl_ui_touch(disp->ui, core, seq, kind, x960, y600);
}

void fl_sbc_display_inject_encoder(fl_sbc_display_t *disp,
                                   fl_core_t *core, fl_seq_t *seq,
                                   uint32_t enc_idx, int32_t detents, int fine)
{
    if (disp == NULL || disp->ui == NULL || core == NULL) { return; }
    fl_ui_encoder(disp->ui, core, seq, enc_idx, detents, fine);
}

int fl_sbc_display_write_ppm(const fl_sbc_display_t *disp, const char *path)
{
    FILE *fp;
    uint32_t i, px;
    if (disp == NULL || disp->rgba == NULL || path == NULL) { return 0; }
    fp = fopen(path, "wb");
    if (fp == NULL) { return 0; }
    if (fprintf(fp, "P6\n%u %u\n255\n", disp->width, disp->height) < 0) {
        (void)fclose(fp);
        return 0;
    }
    px = disp->width * disp->height;
    for (i = 0u; i < px; ++i) {
        if (fwrite(disp->rgba + (size_t)i * 4u, 1u, 3u, fp) != 3u) {
            (void)fclose(fp);
            return 0;
        }
    }
    (void)fclose(fp);
    return 1;
}
