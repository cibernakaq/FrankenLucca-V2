/* SPDX-License-Identifier: Apache-2.0 */
#include <clap/clap.h>

#include "fl_v2/fl_params.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
typedef HMODULE fl_dynlib_t;
static fl_dynlib_t fl_dlopen(const char *path) { return LoadLibraryA(path); }
static void *fl_dlsym(fl_dynlib_t h, const char *sym)
{
    FARPROC p = GetProcAddress(h, sym);
    void *out = NULL;
    memcpy(&out, &p, sizeof(out));
    return out;
}
static void fl_dlclose(fl_dynlib_t h) { (void)FreeLibrary(h); }
#else
#  include <dlfcn.h>
typedef void *fl_dynlib_t;
static fl_dynlib_t fl_dlopen(const char *path) { return dlopen(path, RTLD_NOW | RTLD_LOCAL); }
static void *fl_dlsym(fl_dynlib_t h, const char *sym) { return dlsym(h, sym); }
static void fl_dlclose(fl_dynlib_t h) { (void)dlclose(h); }
#endif

#define TEST_FRAMES 256u
#define TEST_SR     48000.0

typedef struct mem_stream_ctx {
    uint8_t data[16384];
    size_t  len;
    size_t  pos;
} mem_stream_ctx_t;

static int64_t mem_write(const clap_ostream_t *stream, const void *buffer, uint64_t size)
{
    mem_stream_ctx_t *m = (mem_stream_ctx_t *)stream->ctx;
    size_t avail = sizeof(m->data) - m->len;
    size_t to_copy = (size > (uint64_t)avail) ? avail : (size_t)size;
    if (to_copy == 0u) {
        return -1;
    }
    memcpy(m->data + m->len, buffer, to_copy);
    m->len += to_copy;
    return (int64_t)to_copy;
}

static int64_t mem_read(const clap_istream_t *stream, void *buffer, uint64_t size)
{
    mem_stream_ctx_t *m = (mem_stream_ctx_t *)stream->ctx;
    size_t rem = m->len - m->pos;
    size_t to_copy = (size > (uint64_t)rem) ? rem : (size_t)size;
    if (to_copy == 0u) {
        return 0;
    }
    memcpy(buffer, m->data + m->pos, to_copy);
    m->pos += to_copy;
    return (int64_t)to_copy;
}

typedef struct ev_list_ctx {
    const clap_event_header_t *events[8];
    uint32_t                   count;
} ev_list_ctx_t;

static uint32_t ev_list_size(const clap_input_events_t *list)
{
    return ((const ev_list_ctx_t *)list->ctx)->count;
}

static const clap_event_header_t *ev_list_get(const clap_input_events_t *list, uint32_t idx)
{
    const ev_list_ctx_t *c = (const ev_list_ctx_t *)list->ctx;
    return (idx < c->count) ? c->events[idx] : NULL;
}

static bool out_ev_push(const clap_output_events_t *list, const clap_event_header_t *ev)
{
    (void)list;
    (void)ev;
    return true;
}

static const void *host_get_ext(const clap_host_t *host, const char *ext_id)
{
    (void)host;
    (void)ext_id;
    return NULL;
}
static void host_noop(const clap_host_t *host) { (void)host; }

static float compute_rms(const float *buf, uint32_t n)
{
    double sum = 0.0;
    uint32_t i;
    for (i = 0u; i < n; ++i) {
        if (!isfinite(buf[i])) {
            return -1.0f;
        }
        sum += (double)buf[i] * (double)buf[i];
    }
    return (float)sqrt(sum / (double)n);
}

static int verify_vst3_export(const char *vst3_path)
{
    typedef void *(*get_factory_fn)(void);
    fl_dynlib_t lib;
    void *sym;
    get_factory_fn get_factory = NULL;
    void *factory;

    if (vst3_path == NULL || vst3_path[0] == '\0') {
        return 1;
    }
    lib = fl_dlopen(vst3_path);
    if (lib == NULL) {
        fprintf(stderr, "FAIL: could not load VST3 binary: %s\n", vst3_path);
        return 0;
    }
    sym = fl_dlsym(lib, "GetPluginFactory");
    memcpy(&get_factory, &sym, sizeof(get_factory));
    if (get_factory == NULL) {
        fprintf(stderr, "FAIL: VST3 missing GetPluginFactory export\n");
        fl_dlclose(lib);
        return 0;
    }
    factory = get_factory();
    fl_dlclose(lib);
    if (factory == NULL) {
        fprintf(stderr, "FAIL: VST3 GetPluginFactory returned NULL\n");
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    const char *clap_path = (argc > 1) ? argv[1] : NULL;
    const char *vst3_path = (argc > 2) ? argv[2] : NULL;
    fl_dynlib_t lib;
    const clap_plugin_entry_t *entry;
    const clap_plugin_factory_t *factory;
    const clap_plugin_descriptor_t *desc;
    const clap_plugin_t *inst_a;
    const clap_plugin_t *inst_b;
    const clap_plugin_audio_ports_t *ap;
    const clap_plugin_note_ports_t *np;
    const clap_plugin_params_t *params;
    const clap_plugin_state_t *state;
    clap_host_t host;
    mem_stream_ctx_t ms;
    clap_ostream_t ostream;
    clap_istream_t istream;
    clap_output_events_t out_evs = {NULL, out_ev_push};
    ev_list_ctx_t ev_a_ctx;
    ev_list_ctx_t ev_b_ctx;
    clap_input_events_t in_a;
    clap_input_events_t in_b;
    clap_event_param_value_t p_ev;
    clap_event_note_t note_on_a;
    clap_event_note_t note_on_b;
    clap_event_note_t note_off_a;
    clap_event_note_expression_t expr_a;
    float a_l[TEST_FRAMES], a_r[TEST_FRAMES];
    float b_l[TEST_FRAMES], b_r[TEST_FRAMES];
    float *ptrs_a[2];
    float *ptrs_b[2];
    clap_audio_buffer_t abuf_a;
    clap_audio_buffer_t abuf_b;
    clap_process_t proc_a;
    clap_process_t proc_b;
    double val_b = 0.0;
    float rms_a;
    float rms_b;
    uint32_t k;

    if (clap_path == NULL) {
        fprintf(stderr, "FAIL: missing .clap binary path argument\n");
        return 1;
    }

    lib = fl_dlopen(clap_path);
    if (lib == NULL) {
        fprintf(stderr, "FAIL: could not load CLAP plugin: %s\n", clap_path);
        return 1;
    }
    entry = (const clap_plugin_entry_t *)fl_dlsym(lib, "clap_entry");
    if (entry == NULL || !clap_version_is_compatible(entry->clap_version) || !entry->init(clap_path)) {
        fprintf(stderr, "FAIL: invalid or failing clap_entry\n");
        fl_dlclose(lib);
        return 1;
    }
    factory = (const clap_plugin_factory_t *)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
    if (factory == NULL || factory->get_plugin_count(factory) != 1u) {
        fprintf(stderr, "FAIL: invalid CLAP plugin factory\n");
        entry->deinit();
        fl_dlclose(lib);
        return 1;
    }
    desc = factory->get_plugin_descriptor(factory, 0u);
    if (desc == NULL || strcmp(desc->id, "org.frankenlucca.v2") != 0) {
        fprintf(stderr, "FAIL: unexpected CLAP descriptor\n");
        entry->deinit();
        fl_dlclose(lib);
        return 1;
    }

    memset(&host, 0, sizeof(host));
    host.clap_version = (clap_version_t)CLAP_VERSION_INIT;
    host.name = "FrankenLucca Test Host";
    host.get_extension = host_get_ext;
    host.request_restart = host_noop;
    host.request_process = host_noop;
    host.request_callback = host_noop;

    inst_a = factory->create_plugin(factory, &host, desc->id);
    inst_b = factory->create_plugin(factory, &host, desc->id);
    if (inst_a == NULL || inst_b == NULL || !inst_a->init(inst_a) || !inst_b->init(inst_b)) {
        fprintf(stderr, "FAIL: failed to create/init dual CLAP instances\n");
        if (inst_a) { inst_a->destroy(inst_a); }
        if (inst_b) { inst_b->destroy(inst_b); }
        entry->deinit();
        fl_dlclose(lib);
        return 1;
    }

    ap = (const clap_plugin_audio_ports_t *)inst_a->get_extension(inst_a, CLAP_EXT_AUDIO_PORTS);
    np = (const clap_plugin_note_ports_t *)inst_a->get_extension(inst_a, CLAP_EXT_NOTE_PORTS);
    params = (const clap_plugin_params_t *)inst_a->get_extension(inst_a, CLAP_EXT_PARAMS);
    state = (const clap_plugin_state_t *)inst_a->get_extension(inst_a, CLAP_EXT_STATE);
    if (ap == NULL || np == NULL || params == NULL || state == NULL ||
        ap->count(inst_a, false) != 1u || np->count(inst_a, true) != 1u ||
        params->count(inst_a) != fl_param_count()) {
        fprintf(stderr, "FAIL: CLAP extensions contract mismatch\n");
        inst_a->destroy(inst_a);
        inst_b->destroy(inst_b);
        entry->deinit();
        fl_dlclose(lib);
        return 1;
    }

    /* Flush param change on A, save TLV state from A, load into B. */
    memset(&p_ev, 0, sizeof(p_ev));
    p_ev.header.size = sizeof(p_ev);
    p_ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    p_ev.header.type = CLAP_EVENT_PARAM_VALUE;
    p_ev.param_id = 0x0001u; /* FL_PARAM_MASTER_GAIN */
    p_ev.value = 0.65;
    ev_a_ctx.events[0] = &p_ev.header;
    ev_a_ctx.count = 1u;
    in_a.ctx = &ev_a_ctx;
    in_a.size = ev_list_size;
    in_a.get = ev_list_get;
    params->flush(inst_a, &in_a, &out_evs);

    memset(&ms, 0, sizeof(ms));
    ostream.ctx = &ms;
    ostream.write = mem_write;
    istream.ctx = &ms;
    istream.read = mem_read;
    if (!state->save(inst_a, &ostream) || !state->load(inst_b, &istream) ||
        !params->get_value(inst_b, 0x0001u, &val_b) || fabs(val_b - 0.65) > 1.0e-5) {
        fprintf(stderr, "FAIL: CLAP state save/load parity failed (val_b=%f)\n", val_b);
        inst_a->destroy(inst_a);
        inst_b->destroy(inst_b);
        entry->deinit();
        fl_dlclose(lib);
        return 1;
    }

    /* Activate & process dual simultaneous instances with distinct notes & expressions. */
    if (!inst_a->activate(inst_a, TEST_SR, 64u, TEST_FRAMES) ||
        !inst_b->activate(inst_b, TEST_SR, 64u, TEST_FRAMES) ||
        !inst_a->start_processing(inst_a) ||
        !inst_b->start_processing(inst_b)) {
        fprintf(stderr, "FAIL: CLAP activate/start_processing failed\n");
        inst_a->destroy(inst_a);
        inst_b->destroy(inst_b);
        entry->deinit();
        fl_dlclose(lib);
        return 1;
    }

    memset(&note_on_a, 0, sizeof(note_on_a));
    note_on_a.header.size = sizeof(note_on_a);
    note_on_a.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    note_on_a.header.type = CLAP_EVENT_NOTE_ON;
    note_on_a.key = 60;
    note_on_a.velocity = 1.0;

    memset(&expr_a, 0, sizeof(expr_a));
    expr_a.header.size = sizeof(expr_a);
    expr_a.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    expr_a.header.type = CLAP_EVENT_NOTE_EXPRESSION;
    expr_a.expression_id = CLAP_NOTE_EXPRESSION_TUNING;
    expr_a.value = 0.5;

    memset(&note_on_b, 0, sizeof(note_on_b));
    note_on_b.header.size = sizeof(note_on_b);
    note_on_b.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    note_on_b.header.type = CLAP_EVENT_NOTE_ON;
    note_on_b.key = 69;
    note_on_b.velocity = 0.9;

    ev_a_ctx.events[0] = &note_on_a.header;
    ev_a_ctx.events[1] = &expr_a.header;
    ev_a_ctx.count = 2u;
    ev_b_ctx.events[0] = &note_on_b.header;
    ev_b_ctx.count = 1u;
    in_b.ctx = &ev_b_ctx;
    in_b.size = ev_list_size;
    in_b.get = ev_list_get;

    ptrs_a[0] = a_l; ptrs_a[1] = a_r;
    ptrs_b[0] = b_l; ptrs_b[1] = b_r;
    memset(&abuf_a, 0, sizeof(abuf_a));
    memset(&abuf_b, 0, sizeof(abuf_b));
    abuf_a.data32 = ptrs_a; abuf_a.channel_count = 2u;
    abuf_b.data32 = ptrs_b; abuf_b.channel_count = 2u;

    memset(&proc_a, 0, sizeof(proc_a));
    memset(&proc_b, 0, sizeof(proc_b));
    proc_a.frames_count = TEST_FRAMES; proc_a.audio_outputs = &abuf_a; proc_a.audio_outputs_count = 1u; proc_a.in_events = &in_a; proc_a.out_events = &out_evs;
    proc_b.frames_count = TEST_FRAMES; proc_b.audio_outputs = &abuf_b; proc_b.audio_outputs_count = 1u; proc_b.in_events = &in_b; proc_b.out_events = &out_evs;

    (void)inst_a->process(inst_a, &proc_a);
    (void)inst_b->process(inst_b, &proc_b);
    ev_a_ctx.count = 0u;
    ev_b_ctx.count = 0u;
    for (k = 0u; k < 5u; ++k) {
        (void)inst_a->process(inst_a, &proc_a);
        (void)inst_b->process(inst_b, &proc_b);
    }

    rms_a = compute_rms(a_l, TEST_FRAMES);
    rms_b = compute_rms(b_l, TEST_FRAMES);
    if (rms_a < 0.08f || rms_b < 0.08f) {
        fprintf(stderr, "FAIL: silent CLAP output (rms_a=%f rms_b=%f)\n", (double)rms_a, (double)rms_b);
        inst_a->destroy(inst_a);
        inst_b->destroy(inst_b);
        entry->deinit();
        fl_dlclose(lib);
        return 1;
    }

    /* Release A; B must remain active (zero cross-talk). */
    memset(&note_off_a, 0, sizeof(note_off_a));
    note_off_a.header.size = sizeof(note_off_a);
    note_off_a.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    note_off_a.header.type = CLAP_EVENT_NOTE_OFF;
    note_off_a.key = 60;
    ev_a_ctx.events[0] = &note_off_a.header;
    ev_a_ctx.count = 1u;
    (void)inst_a->process(inst_a, &proc_a);
    (void)inst_b->process(inst_b, &proc_b);
    ev_a_ctx.count = 0u;
    for (k = 0u; k < 24u; ++k) {
        (void)inst_a->process(inst_a, &proc_a);
        (void)inst_b->process(inst_b, &proc_b);
    }

    /* Verify multi-instance CLAP_EXT_GUI (16:10 960x600 HiDPI, zero cross-talk). */
    {
        const clap_plugin_gui_t *gui_a = (const clap_plugin_gui_t *)inst_a->get_extension(inst_a, CLAP_EXT_GUI);
        const clap_plugin_gui_t *gui_b = (const clap_plugin_gui_t *)inst_b->get_extension(inst_b, CLAP_EXT_GUI);
        const char *api = NULL;
        bool is_flt = true;
        uint32_t w = 0u, h = 0u;
        uint32_t aw = 1280u, ah = 700u;
        clap_gui_resize_hints_t hints;
        if (gui_a == NULL || gui_b == NULL ||
            !gui_a->get_preferred_api(inst_a, &api, &is_flt) || is_flt ||
            !gui_a->is_api_supported(inst_a, api, false) ||
            !gui_a->create(inst_a, api, false) ||
            !gui_b->create(inst_b, api, false) ||
            !gui_a->get_size(inst_a, &w, &h) || w != 960u || h != 600u ||
            !gui_a->can_resize(inst_a) ||
            !gui_a->get_resize_hints(inst_a, &hints) || !hints.preserve_aspect_ratio ||
            !gui_a->adjust_size(inst_a, &aw, &ah) || aw != 1280u || ah != 800u ||
            !gui_a->set_size(inst_a, aw, ah) ||
            !gui_a->set_scale(inst_a, 1.5)) {
            fprintf(stderr, "FAIL: CLAP_EXT_GUI contract check failed\n");
            if (gui_a != NULL) { gui_a->destroy(inst_a); }
            if (gui_b != NULL) { gui_b->destroy(inst_b); }
            inst_a->destroy(inst_a);
            inst_b->destroy(inst_b);
            entry->deinit();
            fl_dlclose(lib);
            return 1;
        }
        gui_a->destroy(inst_a);
        gui_b->destroy(inst_b);
    }

    rms_a = compute_rms(a_l, TEST_FRAMES);
    rms_b = compute_rms(b_l, TEST_FRAMES);
    inst_a->stop_processing(inst_a);
    inst_b->stop_processing(inst_b);
    inst_a->deactivate(inst_a);
    inst_b->deactivate(inst_b);
    inst_a->destroy(inst_a);
    inst_b->destroy(inst_b);
    entry->deinit();
    fl_dlclose(lib);

    if (rms_a > 0.005f || rms_b < 0.08f) {
        fprintf(stderr, "FAIL: CLAP cross-talk detected (rms_a=%f rms_b=%f)\n",
                (double)rms_a, (double)rms_b);
        return 1;
    }

    if (!verify_vst3_export(vst3_path)) {
        return 1;
    }

    printf("PASS: test_clap_multi_instance (dual .clap + CLAP_EXT_GUI 16:10 + state parity, rms_a=%.5f rms_b=%.5f%s)\n",
           (double)rms_a, (double)rms_b,
           (vst3_path != NULL && vst3_path[0] != '\0') ? " + vst3=OK" : "");
    return 0;
}
