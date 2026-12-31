/* SPDX-License-Identifier: Apache-2.0 */
/* Optional runtime MTS-ESP (0BSD) client shim isolated inside fl_hal.
 * Gracefully degrades when no libMTS shared library or DAW master is present. */

#include "fl_v2/fl_mts_esp.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
typedef HMODULE fl_lib_handle_t;
static fl_lib_handle_t fl_lib_open(const char *path) { return LoadLibraryA(path); }
static void fl_lib_close(fl_lib_handle_t h) { if (h != NULL) { (void)FreeLibrary(h); } }
static void *fl_lib_sym(fl_lib_handle_t h, const char *name)
{
    FARPROC p = GetProcAddress(h, name);
    void *out = NULL;
    memcpy(&out, &p, sizeof(out));
    return out;
}
static const char *const k_mts_candidates[] = { "LIBMTS.dll" };
#else
#  include <dlfcn.h>
typedef void *fl_lib_handle_t;
static fl_lib_handle_t fl_lib_open(const char *path) { return dlopen(path, RTLD_LAZY); }
static void fl_lib_close(fl_lib_handle_t h) { if (h != NULL) { (void)dlclose(h); } }
static void *fl_lib_sym(fl_lib_handle_t h, const char *name) { return dlsym(h, name); }
#  if defined(__APPLE__)
static const char *const k_mts_candidates[] = {
    "/Library/Application Support/MTS-ESP/libMTS.dylib"
};
#  else
static const char *const k_mts_candidates[] = {
    "libMTS.so",
    "/usr/local/lib/libMTS.so"
};
#  endif
#endif

typedef void        (*fl_mts_register_fn)(void);
typedef void        (*fl_mts_deregister_fn)(void);
typedef int         (*fl_mts_has_master_fn)(void);
typedef double      (*fl_mts_note_to_freq_fn)(signed char midinote, signed char midichannel);
typedef const char *(*fl_mts_get_scale_name_fn)(void);

struct fl_mts_client {
    fl_lib_handle_t          lib;
    fl_mts_register_fn       reg_fn;
    fl_mts_deregister_fn     dereg_fn;
    fl_mts_has_master_fn     has_master_fn;
    fl_mts_note_to_freq_fn   note_to_freq_fn;
    fl_mts_get_scale_name_fn get_name_fn;
    int                      registered;
};

fl_mts_client_t *fl_mts_client_open(void)
{
    fl_mts_client_t *c = (fl_mts_client_t *)calloc(1u, sizeof(*c));
    size_t i;
    if (c == NULL) {
        return NULL;
    }
    for (i = 0u; i < sizeof(k_mts_candidates) / sizeof(k_mts_candidates[0]); ++i) {
        c->lib = fl_lib_open(k_mts_candidates[i]);
        if (c->lib != NULL) {
            break;
        }
    }
    if (c->lib != NULL) {
        void *s_reg   = fl_lib_sym(c->lib, "MTS_RegisterClient");
        void *s_dereg = fl_lib_sym(c->lib, "MTS_DeregisterClient");
        void *s_has   = fl_lib_sym(c->lib, "MTS_HasMaster");
        void *s_freq  = fl_lib_sym(c->lib, "MTS_NoteToFrequency");
        void *s_name  = fl_lib_sym(c->lib, "MTS_GetScaleName");
        memcpy(&c->reg_fn, &s_reg, sizeof(c->reg_fn));
        memcpy(&c->dereg_fn, &s_dereg, sizeof(c->dereg_fn));
        memcpy(&c->has_master_fn, &s_has, sizeof(c->has_master_fn));
        memcpy(&c->note_to_freq_fn, &s_freq, sizeof(c->note_to_freq_fn));
        memcpy(&c->get_name_fn, &s_name, sizeof(c->get_name_fn));
        if (c->reg_fn != NULL && c->dereg_fn != NULL &&
            c->has_master_fn != NULL && c->note_to_freq_fn != NULL) {
            c->reg_fn();
            c->registered = 1;
        } else {
            fl_lib_close(c->lib);
            c->lib = NULL;
        }
    }
    return c;
}

void fl_mts_client_close(fl_mts_client_t *client)
{
    if (client == NULL) {
        return;
    }
    if (client->registered && client->dereg_fn != NULL) {
        client->dereg_fn();
    }
    if (client->lib != NULL) {
        fl_lib_close(client->lib);
    }
    free(client);
}

int fl_mts_client_has_master(const fl_mts_client_t *client)
{
    if (client == NULL || !client->registered || client->has_master_fn == NULL) {
        return 0;
    }
    return client->has_master_fn() ? 1 : 0;
}

int fl_mts_client_fill_table(const fl_mts_client_t *client,
                             double out_freq_hz[128],
                             char *out_name, size_t name_cap)
{
    int n;
    if (out_freq_hz == NULL || !fl_mts_client_has_master(client)) {
        return 0;
    }
    for (n = 0; n < 128; ++n) {
        double hz = client->note_to_freq_fn((signed char)n, (signed char)-1);
        if (!isfinite(hz) || hz <= 0.0 || hz > 24000.0) {
            return 0;
        }
        out_freq_hz[n] = hz;
    }
    if (out_name != NULL && name_cap > 0u) {
        const char *sn = (client->get_name_fn != NULL) ? client->get_name_fn() : "MTS-ESP";
        size_t i = 0u;
        if (sn == NULL) {
            sn = "MTS-ESP";
        }
        while (i + 1u < name_cap && sn[i] != '\0') {
            out_name[i] = sn[i];
            ++i;
        }
        out_name[i] = '\0';
    }
    return 1;
}
