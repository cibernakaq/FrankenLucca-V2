/* SPDX-License-Identifier: Apache-2.0 */
/* Multi-instance C ABI bridge for WebAssembly /demo/ V2 (zero mutable globals). */

#ifndef FL_V2_WASM_DEMO_API_H
#define FL_V2_WASM_DEMO_API_H

#include <stddef.h>
#include <stdint.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define FL_DEMO_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define FL_DEMO_EXPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_demo_ctx fl_demo_ctx_t;

FL_DEMO_EXPORT fl_demo_ctx_t *fl_demo_create(double sample_rate);
FL_DEMO_EXPORT void           fl_demo_destroy(fl_demo_ctx_t *ctx);

FL_DEMO_EXPORT uint32_t       fl_demo_engine_count(const fl_demo_ctx_t *ctx);
FL_DEMO_EXPORT const char    *fl_demo_engine_name(const fl_demo_ctx_t *ctx, uint32_t idx);
FL_DEMO_EXPORT const char    *fl_demo_engine_family(uint32_t idx);
FL_DEMO_EXPORT const char    *fl_demo_engine_macro_name(uint32_t eng, uint32_t macro_idx);

FL_DEMO_EXPORT uint32_t       fl_demo_preset_count(void);
FL_DEMO_EXPORT const char    *fl_demo_preset_name(uint32_t idx);
FL_DEMO_EXPORT int            fl_demo_apply_preset(fl_demo_ctx_t *ctx, uint32_t idx);

FL_DEMO_EXPORT uint32_t       fl_demo_meta_preset_count(void);
FL_DEMO_EXPORT const char    *fl_demo_meta_preset_name(uint32_t idx);
FL_DEMO_EXPORT int            fl_demo_apply_meta_preset(fl_demo_ctx_t *ctx, uint32_t idx);

FL_DEMO_EXPORT void           fl_demo_set_param(fl_demo_ctx_t *ctx, uint32_t param_id, float value);
FL_DEMO_EXPORT float          fl_demo_get_param(const fl_demo_ctx_t *ctx, uint32_t param_id);
FL_DEMO_EXPORT void           fl_demo_note_on(fl_demo_ctx_t *ctx, uint8_t note, uint8_t vel);
FL_DEMO_EXPORT void           fl_demo_note_off(fl_demo_ctx_t *ctx, uint8_t note);
FL_DEMO_EXPORT void           fl_demo_all_notes_off(fl_demo_ctx_t *ctx);
FL_DEMO_EXPORT void           fl_demo_midi_cc(fl_demo_ctx_t *ctx, uint8_t ch, uint8_t cc, uint8_t val);
FL_DEMO_EXPORT void           fl_demo_midi_pb(fl_demo_ctx_t *ctx, uint8_t ch, float semitones);
FL_DEMO_EXPORT void           fl_demo_midi_pressure(fl_demo_ctx_t *ctx, uint8_t ch, float val01);
FL_DEMO_EXPORT void           fl_demo_midi_poly_at(fl_demo_ctx_t *ctx, uint8_t ch, uint8_t note, float val01);
FL_DEMO_EXPORT void           fl_demo_midi_clock_byte(fl_demo_ctx_t *ctx, uint8_t byte);

FL_DEMO_EXPORT void           fl_demo_mutate(fl_demo_ctx_t *ctx, uint32_t seed);
FL_DEMO_EXPORT int            fl_demo_undo(fl_demo_ctx_t *ctx);

FL_DEMO_EXPORT void           fl_demo_seq_set_playing(fl_demo_ctx_t *ctx, int playing);
FL_DEMO_EXPORT void           fl_demo_seq_set_bpm(fl_demo_ctx_t *ctx, float bpm);
FL_DEMO_EXPORT void           fl_demo_seq_set_fill(fl_demo_ctx_t *ctx, int active);
FL_DEMO_EXPORT int            fl_demo_gen_track(fl_demo_ctx_t *ctx, uint32_t track,
                                                uint32_t algo, uint32_t seed,
                                                uint32_t length, uint32_t scale);

FL_DEMO_EXPORT int            fl_demo_set_tuning_preset(fl_demo_ctx_t *ctx,
                                                        uint32_t preset, float ref_a4_hz);
FL_DEMO_EXPORT int            fl_demo_load_tuning_scl(fl_demo_ctx_t *ctx,
                                                      const char *scl_text, size_t len,
                                                      float ref_a4_hz);

FL_DEMO_EXPORT void           fl_demo_ui_set_page(fl_demo_ctx_t *ctx, uint32_t page);
FL_DEMO_EXPORT void           fl_demo_ui_press_group_key(fl_demo_ctx_t *ctx, uint32_t grp);
FL_DEMO_EXPORT void           fl_demo_ui_step_page(fl_demo_ctx_t *ctx, int32_t delta);
FL_DEMO_EXPORT void           fl_demo_ui_toggle_nav_map(fl_demo_ctx_t *ctx);
FL_DEMO_EXPORT void           fl_demo_ui_set_draweq_band(fl_demo_ctx_t *ctx, uint32_t band, float gain_db);
FL_DEMO_EXPORT int            fl_demo_ui_is_phrase_page(const fl_demo_ctx_t *ctx);
FL_DEMO_EXPORT int            fl_demo_ui_phrase_preview_toggle(fl_demo_ctx_t *ctx);
FL_DEMO_EXPORT void           fl_demo_ui_phrase_preview_stop(fl_demo_ctx_t *ctx);
FL_DEMO_EXPORT void           fl_demo_ui_phrase_commit_to_seq(fl_demo_ctx_t *ctx);
FL_DEMO_EXPORT uint32_t       fl_demo_ui_palette_count(void);
FL_DEMO_EXPORT const char    *fl_demo_ui_palette_name(uint32_t pal);
FL_DEMO_EXPORT void           fl_demo_ui_set_palette(fl_demo_ctx_t *ctx, uint32_t pal);
FL_DEMO_EXPORT int            fl_demo_ui_touch(fl_demo_ctx_t *ctx, uint32_t kind,
                                               float x960, float y600);
FL_DEMO_EXPORT void           fl_demo_ui_encoder(fl_demo_ctx_t *ctx, uint32_t enc_idx,
                                                 int32_t detents, int fine);
FL_DEMO_EXPORT uint32_t       fl_demo_ui_render_rgba(fl_demo_ctx_t *ctx,
                                                     uint8_t *rgba_out, uint32_t w, uint32_t h);

FL_DEMO_EXPORT void           fl_demo_process_interleaved(fl_demo_ctx_t *ctx,
                                                          float *out_stereo, uint32_t frames);
FL_DEMO_EXPORT float          fl_demo_get_momentary_lufs(const fl_demo_ctx_t *ctx);
FL_DEMO_EXPORT float          fl_demo_get_true_peak_db(const fl_demo_ctx_t *ctx);

FL_DEMO_EXPORT int            fl_demo_live_gen_apply(fl_demo_ctx_t *ctx, uint32_t scene_idx,
                                                     float drift01, int seed_lock);
FL_DEMO_EXPORT int            fl_demo_live_gen_text_seed(fl_demo_ctx_t *ctx, const char *text,
                                                         int cutup, uint32_t seed);
FL_DEMO_EXPORT int            fl_demo_live_gen_export_uri(fl_demo_ctx_t *ctx, char *out_uri,
                                                          uint32_t capacity);
FL_DEMO_EXPORT int            fl_demo_live_gen_import_uri(fl_demo_ctx_t *ctx, const char *uri);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_WASM_DEMO_API_H */
