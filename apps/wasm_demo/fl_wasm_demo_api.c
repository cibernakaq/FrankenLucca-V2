/* SPDX-License-Identifier: Apache-2.0 */
/* Explicit-context WebAssembly /demo/ V2 host adapter with live 16:10 fl_ui_core. */

#include "fl_wasm_demo_api.h"

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_live_gen.h"
#include "fl_v2/fl_meta_preset.h"
#include "fl_v2/fl_presets.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_text_seed.h"
#include "fl_v2/fl_ui_core.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FL_DEMO_SCRATCH_FRAMES 1024u

struct fl_demo_ctx {
    fl_core_t        *core;
    fl_seq_t         *seq;
    fl_ui_t          *ui;
    fl_ui_cmd_list_t *ui_list;
    fl_live_gen_t     lg;
    double            sample_rate;
    float             scratch_l[FL_DEMO_SCRATCH_FRAMES];
    float             scratch_r[FL_DEMO_SCRATCH_FRAMES];
};

FL_DEMO_EXPORT fl_demo_ctx_t *fl_demo_create(double sample_rate)
{
    fl_demo_ctx_t *ctx = (fl_demo_ctx_t *)calloc(1u, sizeof(*ctx));
    fl_core_config_t cfg;
    double sr = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 192000.0)
        ? sample_rate : 48000.0;

    if (ctx == NULL) {
        return NULL;
    }
    ctx->sample_rate = sr;
    cfg = fl_core_default_config(sr, 256u);
    fl_engines_attach_config(&cfg);
    ctx->core = fl_core_create(&cfg);
    ctx->seq = fl_seq_create(sr, 0x13572468u);
    ctx->ui = fl_ui_create();
    ctx->ui_list = (fl_ui_cmd_list_t *)calloc(1u, sizeof(*ctx->ui_list));
    if (ctx->core == NULL || ctx->seq == NULL || ctx->ui == NULL || ctx->ui_list == NULL) {
        fl_demo_destroy(ctx);
        return NULL;
    }
    /* Browser demo has no dedicated hardware buttons — keep clickable LCD nav tabs ON. */
    fl_ui_set_show_nav_tabs(ctx->ui, 1);
    fl_live_gen_init(&ctx->lg, 0x464C3232ULL);
    fl_ui_attach_live_gen(ctx->ui, &ctx->lg);
    (void)fl_preset_apply(ctx->core, 0u);
    /* Leave step sequencer empty on boot so pressing PLAY is silent until programmed. */
    fl_seq_set_bpm(ctx->seq, 120.0f);
    return ctx;
}

FL_DEMO_EXPORT void fl_demo_destroy(fl_demo_ctx_t *ctx)
{
    if (ctx == NULL) { return; }
    free(ctx->ui_list);
    fl_ui_destroy(ctx->ui);
    fl_seq_destroy(ctx->seq);
    fl_core_destroy(ctx->core);
    free(ctx);
}

FL_DEMO_EXPORT uint32_t fl_demo_engine_count(const fl_demo_ctx_t *ctx)
{
    return (ctx != NULL && ctx->core != NULL) ? fl_core_engine_count(ctx->core) : 0u;
}

FL_DEMO_EXPORT const char *fl_demo_engine_name(const fl_demo_ctx_t *ctx, uint32_t idx)
{
    const char *name;
    if (ctx == NULL || ctx->core == NULL) { return ""; }
    name = fl_core_engine_name(ctx->core, idx);
    return (name != NULL) ? name : "";
}

FL_DEMO_EXPORT const char *fl_demo_engine_family(uint32_t idx)
{
    const char *fam = fl_engine_family_name(idx);
    return (fam != NULL) ? fam : "";
}

FL_DEMO_EXPORT const char *fl_demo_engine_macro_name(uint32_t eng, uint32_t macro_idx)
{
    const char *m = fl_engine_macro_name(eng, macro_idx);
    return (m != NULL) ? m : "";
}

FL_DEMO_EXPORT uint32_t fl_demo_preset_count(void)
{
    return fl_preset_count();
}

FL_DEMO_EXPORT const char *fl_demo_preset_name(uint32_t idx)
{
    const fl_preset_t *p = fl_preset_get(idx);
    return (p != NULL && p->name != NULL) ? p->name : "";
}

FL_DEMO_EXPORT int fl_demo_apply_preset(fl_demo_ctx_t *ctx, uint32_t idx)
{
    if (ctx == NULL || ctx->core == NULL) { return 0; }
    return fl_preset_apply(ctx->core, idx);
}

FL_DEMO_EXPORT uint32_t fl_demo_meta_preset_count(void)
{
    return fl_meta_preset_factory_count();
}

FL_DEMO_EXPORT const char *fl_demo_meta_preset_name(uint32_t idx)
{
    const fl_meta_preset_info_t *info = fl_meta_preset_factory_info(idx);
    return (info != NULL) ? info->name : "";
}

FL_DEMO_EXPORT int fl_demo_apply_meta_preset(fl_demo_ctx_t *ctx, uint32_t idx)
{
    if (ctx == NULL || ctx->core == NULL) { return 0; }
    return fl_meta_preset_apply_factory(ctx->core, ctx->seq, idx);
}

FL_DEMO_EXPORT void fl_demo_set_param(fl_demo_ctx_t *ctx, uint32_t param_id, float value)
{
    if (ctx == NULL || ctx->core == NULL || param_id >= (uint32_t)FL_PARAM_COUNT) { return; }
    fl_core_set_param(ctx->core, (fl_param_id_t)param_id, value);
}

FL_DEMO_EXPORT float fl_demo_get_param(const fl_demo_ctx_t *ctx, uint32_t param_id)
{
    if (ctx == NULL || ctx->core == NULL || param_id >= (uint32_t)FL_PARAM_COUNT) { return 0.0f; }
    return fl_core_get_param(ctx->core, (fl_param_id_t)param_id);
}

FL_DEMO_EXPORT void fl_demo_note_on(fl_demo_ctx_t *ctx, uint8_t note, uint8_t vel)
{
    if (ctx != NULL && ctx->core != NULL) { fl_core_note_on(ctx->core, note, vel); }
}

FL_DEMO_EXPORT void fl_demo_note_off(fl_demo_ctx_t *ctx, uint8_t note)
{
    if (ctx != NULL && ctx->core != NULL) { fl_core_note_off(ctx->core, note); }
}

FL_DEMO_EXPORT void fl_demo_all_notes_off(fl_demo_ctx_t *ctx)
{
    if (ctx != NULL && ctx->core != NULL) { fl_core_all_notes_off(ctx->core); }
}

FL_DEMO_EXPORT void fl_demo_midi_cc(fl_demo_ctx_t *ctx, uint8_t ch, uint8_t cc, uint8_t val)
{
    float n;
    if (ctx == NULL || ctx->core == NULL) { return; }
    n = (float)(val & 0x7Fu) * (1.0f / 127.0f);
    cc &= 0x7Fu;
    if (cc == 120u || cc == 123u) {
        fl_core_all_notes_off(ctx->core);
    } else if (cc == 1u) {
        fl_core_mod_wheel(ctx->core, ch & 0x0Fu, n);
    } else if (cc == 7u) {
        fl_core_set_param(ctx->core, FL_PARAM_MASTER_GAIN, n);
    } else if (cc == 71u) {
        fl_core_set_param(ctx->core, FL_PARAM_FILTER_RESO, n);
    } else if (cc == 74u) {
        fl_core_mpe_slide(ctx->core, ch & 0x0Fu, n);
        fl_core_set_param(ctx->core, FL_PARAM_FILTER_CUTOFF, 20.0f * powf(1000.0f, n));
    } else if (cc >= 56u && cc <= 63u) {
        fl_core_set_param(ctx->core, (fl_param_id_t)(FL_PARAM_MACRO_1 + (cc - 56u)), n);
    }
    if (fl_core_gm_bus_is_enabled(ctx->core)) {
        fl_core_gm_bus_cc(ctx->core, ch & 0x0Fu, cc, val & 0x7Fu);
    }
}

FL_DEMO_EXPORT void fl_demo_midi_pb(fl_demo_ctx_t *ctx, uint8_t ch, float semitones)
{
    if (ctx != NULL && ctx->core != NULL && isfinite(semitones)) {
        fl_core_mpe_pitch_bend(ctx->core, ch & 0x0Fu, semitones);
    }
}

FL_DEMO_EXPORT void fl_demo_midi_pressure(fl_demo_ctx_t *ctx, uint8_t ch, float val01)
{
    if (ctx != NULL && ctx->core != NULL && isfinite(val01)) {
        fl_core_mpe_pressure(ctx->core, ch & 0x0Fu, val01);
    }
}

FL_DEMO_EXPORT void fl_demo_midi_poly_at(fl_demo_ctx_t *ctx, uint8_t ch, uint8_t note, float val01)
{
    if (ctx != NULL && ctx->core != NULL && isfinite(val01)) {
        fl_core_poly_pressure(ctx->core, ch & 0x0Fu, note & 0x7Fu, val01);
    }
}

FL_DEMO_EXPORT void fl_demo_midi_clock_byte(fl_demo_ctx_t *ctx, uint8_t byte)
{
    if (ctx == NULL || ctx->seq == NULL || ctx->core == NULL) { return; }
    if (byte == 0xFAu || byte == 0xFBu) {
        fl_seq_set_playing(ctx->seq, 1, ctx->core);
    } else if (byte == 0xFCu) {
        fl_seq_set_playing(ctx->seq, 0, ctx->core);
        fl_core_all_notes_off(ctx->core);
    }
}

FL_DEMO_EXPORT void fl_demo_mutate(fl_demo_ctx_t *ctx, uint32_t seed)
{
    fl_mutate_config_t mc;
    if (ctx == NULL || ctx->core == NULL) { return; }
    mc.group_mask = FL_MUT_OSC | FL_MUT_FLT | FL_MUT_ENV | FL_MUT_MOD | FL_MUT_FX;
    mc.intensity = 0.45f;
    mc.guardrails = FL_MUT_KEEP_PLAYABLE | FL_MUT_LOCK_PITCH;
    mc.seed = seed;
    (void)fl_core_mutate(ctx->core, fl_core_get_active_track(ctx->core), &mc);
}

FL_DEMO_EXPORT int fl_demo_undo(fl_demo_ctx_t *ctx)
{
    if (ctx == NULL || ctx->core == NULL) { return 0; }
    return fl_core_undo_mutate(ctx->core, fl_core_get_active_track(ctx->core));
}

FL_DEMO_EXPORT void fl_demo_seq_set_playing(fl_demo_ctx_t *ctx, int playing)
{
    if (ctx != NULL && ctx->seq != NULL && ctx->core != NULL) {
        fl_seq_set_playing(ctx->seq, playing, ctx->core);
    }
}

FL_DEMO_EXPORT void fl_demo_seq_set_bpm(fl_demo_ctx_t *ctx, float bpm)
{
    if (ctx != NULL && ctx->seq != NULL) { fl_seq_set_bpm(ctx->seq, bpm); }
}

FL_DEMO_EXPORT void fl_demo_seq_set_fill(fl_demo_ctx_t *ctx, int active)
{
    if (ctx != NULL && ctx->seq != NULL) { fl_seq_set_fill(ctx->seq, active); }
}

FL_DEMO_EXPORT int fl_demo_gen_track(fl_demo_ctx_t *ctx, uint32_t track,
                                     uint32_t algo, uint32_t seed,
                                     uint32_t length, uint32_t scale)
{
    fl_gen_config_t cfg;
    if (ctx == NULL || ctx->seq == NULL || track >= FL_SEQ_MAX_TRACKS ||
        algo >= (uint32_t)FL_GEN_ALGO_COUNT) {
        return 0;
    }
    fl_gen_config_default(&cfg, (fl_gen_algo_t)algo);
    cfg.seed = seed;
    cfg.length = (length > 0u && length <= FL_SEQ_MAX_STEPS) ? length : 16u;
    cfg.scale = (scale < (uint32_t)FL_GEN_SCALE_COUNT) ? (fl_gen_scale_t)scale : FL_GEN_SCALE_MINOR_NATURAL;
    cfg.root_note = (track == 0u) ? 48u : 60u;
    return fl_gen_generate_track(ctx->seq, track, &cfg);
}

FL_DEMO_EXPORT int fl_demo_set_tuning_preset(fl_demo_ctx_t *ctx,
                                             uint32_t preset, float ref_a4_hz)
{
    if (ctx == NULL || ctx->core == NULL || preset >= (uint32_t)FL_TUNING_CUSTOM) {
        return 0;
    }
    return fl_core_set_tuning_preset(ctx->core, (fl_tuning_preset_t)preset, 69u, ref_a4_hz);
}

FL_DEMO_EXPORT int fl_demo_load_tuning_scl(fl_demo_ctx_t *ctx,
                                           const char *scl_text, size_t len,
                                           float ref_a4_hz)
{
    if (ctx == NULL || ctx->core == NULL || scl_text == NULL || len == 0u) { return 0; }
    return fl_core_load_tuning_scl(ctx->core, scl_text, len, 60u, ref_a4_hz);
}

FL_DEMO_EXPORT void fl_demo_ui_set_page(fl_demo_ctx_t *ctx, uint32_t page)
{
    if (ctx != NULL && ctx->ui != NULL && page < (uint32_t)FL_UI_PAGE_COUNT) {
        fl_ui_set_page(ctx->ui, (fl_ui_page_t)page);
        fl_ui_phrase_restore_if_needed(ctx->ui, ctx->seq);
    }
}

FL_DEMO_EXPORT void fl_demo_ui_press_group_key(fl_demo_ctx_t *ctx, uint32_t grp)
{
    if (ctx != NULL && ctx->ui != NULL && grp < (uint32_t)FL_UI_GRP_COUNT) {
        fl_ui_press_group_key(ctx->ui, (fl_ui_group_t)grp);
        fl_ui_phrase_restore_if_needed(ctx->ui, ctx->seq);
    }
}

FL_DEMO_EXPORT void fl_demo_ui_step_page(fl_demo_ctx_t *ctx, int32_t delta)
{
    if (ctx != NULL && ctx->ui != NULL) {
        fl_ui_step_page(ctx->ui, delta);
        fl_ui_phrase_restore_if_needed(ctx->ui, ctx->seq);
    }
}

FL_DEMO_EXPORT void fl_demo_ui_toggle_nav_map(fl_demo_ctx_t *ctx)
{
    if (ctx != NULL && ctx->ui != NULL) {
        fl_ui_toggle_nav_map(ctx->ui);
        fl_ui_phrase_restore_if_needed(ctx->ui, ctx->seq);
    }
}

FL_DEMO_EXPORT void fl_demo_ui_set_draweq_band(fl_demo_ctx_t *ctx, uint32_t band, float gain_db)
{
    if (ctx != NULL && ctx->core != NULL && band < FL_DRAWEQ_BANDS) {
        fl_core_set_draweq_band(ctx->core, fl_core_get_active_track(ctx->core), band, gain_db);
    }
}

FL_DEMO_EXPORT int fl_demo_ui_is_phrase_page(const fl_demo_ctx_t *ctx)
{
    return (ctx != NULL && ctx->ui != NULL) ? fl_ui_is_phrase_page(ctx->ui) : 0;
}

FL_DEMO_EXPORT int fl_demo_ui_phrase_preview_toggle(fl_demo_ctx_t *ctx)
{
    if (ctx == NULL || ctx->ui == NULL || ctx->core == NULL || ctx->seq == NULL) { return 0; }
    return fl_ui_phrase_preview_toggle(ctx->ui, ctx->core, ctx->seq);
}

FL_DEMO_EXPORT void fl_demo_ui_phrase_preview_stop(fl_demo_ctx_t *ctx)
{
    if (ctx != NULL && ctx->ui != NULL && ctx->seq != NULL) {
        fl_ui_phrase_preview_stop(ctx->ui, ctx->seq);
    }
}

FL_DEMO_EXPORT void fl_demo_ui_phrase_commit_to_seq(fl_demo_ctx_t *ctx)
{
    if (ctx != NULL && ctx->ui != NULL && ctx->core != NULL && ctx->seq != NULL) {
        fl_ui_phrase_commit_to_seq(ctx->ui, ctx->core, ctx->seq);
    }
}

FL_DEMO_EXPORT uint32_t fl_demo_ui_palette_count(void)
{
    return (uint32_t)FL_UI_PAL_COUNT;
}

FL_DEMO_EXPORT const char *fl_demo_ui_palette_name(uint32_t pal)
{
    const char *n = fl_ui_palette_name((fl_ui_palette_t)(pal % (uint32_t)FL_UI_PAL_COUNT));
    return (n != NULL) ? n : "Palette";
}

FL_DEMO_EXPORT void fl_demo_ui_set_palette(fl_demo_ctx_t *ctx, uint32_t pal)
{
    if (ctx != NULL && ctx->ui != NULL && pal < (uint32_t)FL_UI_PAL_COUNT) {
        fl_ui_set_palette(ctx->ui, (fl_ui_palette_t)pal);
    }
}

FL_DEMO_EXPORT int fl_demo_ui_touch(fl_demo_ctx_t *ctx, uint32_t kind,
                                    float x960, float y600)
{
    if (ctx == NULL || ctx->ui == NULL || ctx->core == NULL || kind > 2u) { return 0; }
    return fl_ui_touch(ctx->ui, ctx->core, ctx->seq, (fl_ui_touch_kind_t)kind, x960, y600);
}

FL_DEMO_EXPORT void fl_demo_ui_encoder(fl_demo_ctx_t *ctx, uint32_t enc_idx,
                                       int32_t detents, int fine)
{
    if (ctx != NULL && ctx->ui != NULL && ctx->core != NULL) {
        fl_ui_encoder(ctx->ui, ctx->core, ctx->seq, enc_idx, detents, fine);
    }
}

FL_DEMO_EXPORT uint32_t fl_demo_ui_render_rgba(fl_demo_ctx_t *ctx,
                                               uint8_t *rgba_out, uint32_t w, uint32_t h)
{
    if (ctx == NULL || ctx->ui == NULL || ctx->ui_list == NULL ||
        ctx->core == NULL || rgba_out == NULL || w == 0u || h == 0u) {
        return 0u;
    }
    fl_ui_build_frame(ctx->ui, ctx->core, ctx->seq, ctx->ui_list);
    fl_ui_rasterize_rgba8888(ctx->ui_list, rgba_out, w, h);
    return ctx->ui_list->cmd_count;
}

FL_DEMO_EXPORT void fl_demo_process_interleaved(fl_demo_ctx_t *ctx,
                                                float *out_stereo, uint32_t frames)
{
    uint32_t offset = 0u;
    if (ctx == NULL || ctx->core == NULL || out_stereo == NULL || frames == 0u) { return; }
    while (offset < frames) {
        uint32_t chunk = frames - offset;
        uint32_t i;
        if (chunk > FL_DEMO_SCRATCH_FRAMES) { chunk = FL_DEMO_SCRATCH_FRAMES; }
        if (ctx->seq != NULL && ctx->seq->playing) {
            fl_seq_process_block(ctx->seq, ctx->core, chunk);
        }
        fl_core_process(ctx->core, ctx->scratch_l, ctx->scratch_r, chunk);
        for (i = 0u; i < chunk; ++i) {
            out_stereo[(offset + i) * 2u] = ctx->scratch_l[i];
            out_stereo[(offset + i) * 2u + 1u] = ctx->scratch_r[i];
        }
        offset += chunk;
    }
}

FL_DEMO_EXPORT float fl_demo_get_momentary_lufs(const fl_demo_ctx_t *ctx)
{
    fl_loudness_telemetry_t loud;
    if (ctx == NULL || ctx->core == NULL) { return -70.0f; }
    fl_core_get_loudness_telemetry(ctx->core, &loud);
    return isfinite(loud.momentary_lufs) ? loud.momentary_lufs : -70.0f;
}

FL_DEMO_EXPORT float fl_demo_get_true_peak_db(const fl_demo_ctx_t *ctx)
{
    fl_loudness_telemetry_t loud;
    if (ctx == NULL || ctx->core == NULL) { return -120.0f; }
    fl_core_get_loudness_telemetry(ctx->core, &loud);
    return isfinite(loud.true_peak_db) ? loud.true_peak_db : -120.0f;
}

FL_DEMO_EXPORT int fl_demo_live_gen_apply(fl_demo_ctx_t *ctx, uint32_t scene_idx,
                                          float drift01, int seed_lock)
{
    uint32_t s = scene_idx % FL_LIVE_GEN_SCENES;
    if (ctx == NULL || ctx->seq == NULL) { return 0; }
    ctx->lg.active_scene = (uint8_t)s;
    ctx->lg.rules.evolve_drift = isfinite(drift01)
        ? (drift01 < 0.0f ? 0.0f : (drift01 > 1.0f ? 1.0f : drift01)) : 0.2f;
    ctx->lg.rules.seed_lock = seed_lock ? 1u : 0u;
    fl_live_gen_apply_to_seq(&ctx->lg, ctx->seq, 16u);
    return 1;
}

FL_DEMO_EXPORT int fl_demo_live_gen_text_seed(fl_demo_ctx_t *ctx, const char *text,
                                              int cutup, uint32_t seed)
{
    if (ctx == NULL || ctx->seq == NULL || text == NULL) { return -1; }
    return fl_text_seed_generate(text, &ctx->lg.rules, cutup, seed, ctx->seq, 0u);
}

FL_DEMO_EXPORT int fl_demo_live_gen_export_uri(fl_demo_ctx_t *ctx, char *out_uri,
                                               uint32_t capacity)
{
    size_t n;
    if (ctx == NULL || out_uri == NULL || capacity == 0u) { return -1; }
    n = fl_live_gen_export_uri(&ctx->lg, out_uri, (size_t)capacity);
    return (n > 0u) ? (int)n : -1;
}

FL_DEMO_EXPORT int fl_demo_live_gen_import_uri(fl_demo_ctx_t *ctx, const char *uri)
{
    if (ctx == NULL || uri == NULL) { return -1; }
    return fl_live_gen_import_uri(&ctx->lg, uri);
}
