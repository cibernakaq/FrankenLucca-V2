/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Core-First Wotja-inspired Live Generative Music page inside libs/fl_ui_core
 * (PG 7/9 subview 2: PAT | WORK | LIVE). Exposes 8 scenes, drift, seed lock,
 * deterministic Text-to-Music / Cut-Up seeds, T1-T8 roles & flmix:// URI preview. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_text_seed.h"

#include <stdio.h>
#include <string.h>

static const char *const k_seed_phrases[4] = {
    "glass rain drift over quiet chords",
    "midnight pulse beneath warm tape sky",
    "distant bells fold into deep ocean",
    "silver wind sparks rhythmic echoes"
};

void fl_ui_render_livegen(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_live_gen_t *lg = ui->lg;
    uint32_t i;
    char buf[96];
    char uri[96];
    (void)core;
    (void)seq;

    /* Row 1: PAT | WORK | LIVE subview selector */
    fl_ui_emit_rect(l, 12.0f, 140.0f, 52.0f, 34.0f, 5.0f, c->card);
    fl_ui_emit_text(l, 38.0f, 151.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text, "PAT");
    fl_ui_add_hit(ui, 12.0f, 140.0f, 52.0f, 34.0f, FL_HIT_SEQ_SUBVIEW, 0u, 0u);

    fl_ui_emit_rect(l, 68.0f, 140.0f, 58.0f, 34.0f, 5.0f, c->card);
    fl_ui_emit_text(l, 97.0f, 151.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text, "WORK");
    fl_ui_add_hit(ui, 68.0f, 140.0f, 58.0f, 34.0f, FL_HIT_SEQ_SUBVIEW, 1u, 0u);

    fl_ui_emit_rect(l, 130.0f, 140.0f, 58.0f, 34.0f, 5.0f, c->accent);
    fl_ui_emit_text(l, 159.0f, 151.0f, 10.0f, FL_UI_ALIGN_CENTER, c->bg, "LIVE");
    fl_ui_add_hit(ui, 130.0f, 140.0f, 58.0f, 34.0f, FL_HIT_SEQ_SUBVIEW, 2u, 0u);

    /* Action buttons */
    fl_ui_emit_rect(l, 520.0f, 140.0f, 96.0f, 34.0f, 5.0f, c->accent2);
    fl_ui_emit_text(l, 568.0f, 151.0f, 10.0f, FL_UI_ALIGN_CENTER, c->bg, "APPLY");
    fl_ui_add_hit(ui, 520.0f, 140.0f, 96.0f, 34.0f, FL_HIT_LG_CTL, 0u, 0u);

    fl_ui_emit_rect(l, 624.0f, 140.0f, 102.0f, 34.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 675.0f, 151.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text, "TEXT SEED");
    fl_ui_add_hit(ui, 624.0f, 140.0f, 102.0f, 34.0f, FL_HIT_LG_CTL, 1u, 0u);

    fl_ui_emit_rect(l, 734.0f, 140.0f, 96.0f, 34.0f, 5.0f, c->warn);
    fl_ui_emit_text(l, 782.0f, 151.0f, 10.0f, FL_UI_ALIGN_CENTER, c->bg, "CUT-UP");
    fl_ui_add_hit(ui, 734.0f, 140.0f, 96.0f, 34.0f, FL_HIT_LG_CTL, 2u, 0u);

    {
        int locked = (lg != NULL && lg->rules.seed_lock != 0u);
        fl_ui_emit_rect(l, 838.0f, 140.0f, 110.0f, 34.0f, 5.0f, locked ? c->accent : c->card);
        fl_ui_emit_outline(l, 838.0f, 140.0f, 110.0f, 34.0f, 5.0f, 1.0f, c->border);
        fl_ui_emit_text(l, 893.0f, 151.0f, 10.0f, FL_UI_ALIGN_CENTER,
                        locked ? c->bg : c->text, locked ? "LOCK: ON" : "LOCK: OFF");
        fl_ui_add_hit(ui, 838.0f, 140.0f, 110.0f, 34.0f, FL_HIT_LG_CTL, 3u, 0u);
    }

    if (lg == NULL) {
        fl_ui_emit_rect(l, 12.0f, 186.0f, 936.0f, 356.0f, 8.0f, c->card);
        fl_ui_emit_text(l, 480.0f, 348.0f, 14.0f, FL_UI_ALIGN_CENTER, c->text_dim,
                        "LIVE GEN DETACHED — CALL fl_ui_attach_live_gen()");
        return;
    }

    /* Row 2: 8 bar-quantized scenes */
    for (i = 0u; i < FL_LIVE_GEN_SCENES; ++i) {
        float sx = 12.0f + (float)i * 118.0f;
        int act = ((uint32_t)lg->active_scene == i);
        fl_ui_emit_rect(l, sx, 186.0f, 110.0f, 54.0f, 6.0f, act ? c->accent : c->card);
        fl_ui_emit_outline(l, sx, 186.0f, 110.0f, 54.0f, 6.0f, act ? 1.5f : 1.0f,
                           act ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "S%u", i + 1u);
        fl_ui_emit_text(l, sx + 55.0f, 198.0f, 13.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, buf);
        (void)snprintf(buf, sizeof(buf), "D:%u%%", (unsigned)(lg->scenes[i].evolve_drift * 100.0f));
        fl_ui_emit_text(l, sx + 55.0f, 219.0f, 9.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->accent2, buf);
        fl_ui_add_hit(ui, sx, 186.0f, 110.0f, 54.0f, FL_HIT_LG_SCENE, (uint16_t)i, 0u);
    }

    /* Drift bar + steppers */
    fl_ui_emit_rect(l, 12.0f, 250.0f, 936.0f, 48.0f, 7.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 250.0f, 936.0f, 48.0f, 7.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "EVOLVE DRIFT: %.0f%%   |   ROOT PC: %u   |   SCALE: %u",
                   (double)(lg->rules.evolve_drift * 100.0f),
                   (unsigned)lg->rules.root_pc, (unsigned)lg->rules.scale_id);
    fl_ui_emit_text(l, 26.0f, 268.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
    fl_ui_emit_rect(l, 420.0f, 266.0f, 380.0f, 16.0f, 4.0f, c->grid);
    fl_ui_emit_rect(l, 420.0f, 266.0f, 380.0f * fl_ui_clampf(lg->rules.evolve_drift, 0.0f, 1.0f),
                    16.0f, 4.0f, c->warn);
    fl_ui_emit_rect(l, 814.0f, 258.0f, 58.0f, 32.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 843.0f, 268.0f, 13.0f, FL_UI_ALIGN_CENTER, c->accent, "-");
    fl_ui_add_hit(ui, 814.0f, 258.0f, 58.0f, 32.0f, FL_HIT_LG_CTL, 4u, 0u);
    fl_ui_emit_rect(l, 878.0f, 258.0f, 58.0f, 32.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 907.0f, 268.0f, 13.0f, FL_UI_ALIGN_CENTER, c->accent, "+");
    fl_ui_add_hit(ui, 878.0f, 258.0f, 58.0f, 32.0f, FL_HIT_LG_CTL, 5u, 0u);

    /* T1-T8 Live Gen role table */
    for (i = 0u; i < FL_LIVE_GEN_TRACKS; ++i) {
        const fl_live_track_cfg_t *tc = &lg->tracks[i];
        uint32_t tcol = fl_ui_track_color(ui->palette, i);
        float rx = 12.0f + (float)(i & 3u) * 236.0f;
        float ry = 308.0f + (float)(i >> 2u) * 90.0f;
        fl_ui_emit_rect(l, rx, ry, 228.0f, 82.0f, 7.0f, c->card);
        fl_ui_emit_rect(l, rx, ry + 6.0f, 5.0f, 70.0f, 2.0f, tcol);
        fl_ui_emit_outline(l, rx, ry, 228.0f, 82.0f, 7.0f, 1.0f, c->border);
        (void)snprintf(buf, sizeof(buf), "T%u  ·  %s", i + 1u,
                       fl_live_gen_role_name((fl_gen_role_t)tc->role));
        fl_ui_emit_text(l, rx + 12.0f, ry + 12.0f, 11.5f, FL_UI_ALIGN_LEFT, tcol, buf);
        (void)snprintf(buf, sizeof(buf), "%s  |  DENS %u%%",
                       fl_live_gen_archetype_name((fl_gen_archetype_t)tc->archetype),
                       (unsigned)tc->density_pct);
        fl_ui_emit_text(l, rx + 12.0f, ry + 36.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text, buf);
        (void)snprintf(buf, sizeof(buf), "SRC T%u  ·  REP %ub  ·  MUT %u%%",
                       (unsigned)tc->source_track + 1u,
                       (unsigned)tc->repeat_bars, (unsigned)tc->mutate_pct);
        fl_ui_emit_text(l, rx + 12.0f, ry + 58.0f, 9.2f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
    }

    /* Footer URI preview */
    memset(uri, 0, sizeof(uri));
    (void)fl_live_gen_export_uri(lg, uri, sizeof(uri));
    uri[68] = '\0';
    fl_ui_emit_rect(l, 12.0f, 496.0f, 936.0f, 46.0f, 7.0f, c->panel);
    fl_ui_emit_outline(l, 12.0f, 496.0f, 936.0f, 46.0f, 7.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "SEED: \"%s\"",
                   ui->lg_seed_text[0] ? ui->lg_seed_text : k_seed_phrases[0]);
    fl_ui_emit_text(l, 24.0f, 504.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    fl_ui_emit_text(l, 24.0f, 522.0f, 9.2f, FL_UI_ALIGN_LEFT, c->text_dim, uri);
}

int fl_ui_livegen_handle_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h)
{
    fl_live_gen_t *lg = ui->lg;
    (void)core;
    if (lg == NULL) { return 0; }
    if (h->kind == FL_HIT_LG_SCENE) {
        (void)fl_live_gen_queue_scene(lg, h->arg0);
        lg->active_scene = (uint8_t)(h->arg0 % FL_LIVE_GEN_SCENES);
        if (seq != NULL) { fl_live_gen_apply_to_seq(lg, seq, 16u); }
        return 1;
    }
    if (h->kind == FL_HIT_LG_CTL) {
        switch (h->arg0) {
        case 0u:
            if (seq != NULL) { fl_live_gen_apply_to_seq(lg, seq, 16u); }
            return 1;
        case 1u:
        case 2u: {
            uint32_t idx = (ui->lg_seed_rng++) & 3u;
            (void)snprintf(ui->lg_seed_text, sizeof(ui->lg_seed_text), "%s", k_seed_phrases[idx]);
            if (seq != NULL) {
                (void)fl_text_seed_generate(ui->lg_seed_text, &lg->rules,
                                            h->arg0 == 2u ? 1 : 0,
                                            0x464C3231u + ui->lg_seed_rng, seq, 0u);
            }
            return 1;
        }
        case 3u:
            lg->rules.seed_lock = lg->rules.seed_lock ? 0u : 1u;
            return 1;
        case 4u:
            lg->rules.evolve_drift = fl_ui_clampf(lg->rules.evolve_drift - 0.1f, 0.0f, 1.0f);
            return 1;
        case 5u:
            lg->rules.evolve_drift = fl_ui_clampf(lg->rules.evolve_drift + 0.1f, 0.0f, 1.0f);
            return 1;
        default: break;
        }
    }
    return 0;
}

int fl_ui_livegen_handle_encoder(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                                 uint32_t enc_idx, int32_t detents, int fine)
{
    fl_live_gen_t *lg = ui->lg;
    float s = fine ? 0.25f : 1.0f;
    (void)core;
    if (lg == NULL || detents == 0) { return 0; }
    switch (enc_idx) {
    case 0u:
        lg->active_scene = (uint8_t)(((int32_t)lg->active_scene + detents + 80) % (int32_t)FL_LIVE_GEN_SCENES);
        break;
    case 1u:
        lg->rules.evolve_drift = fl_ui_clampf(lg->rules.evolve_drift + (float)detents * 0.05f * s, 0.0f, 1.0f);
        break;
    case 2u:
        lg->rules.root_pc = (uint8_t)(((int32_t)lg->rules.root_pc + detents + 120) % 12);
        break;
    case 3u:
        lg->rules.scale_id = (uint8_t)(((int32_t)lg->rules.scale_id + detents + 120) % 12);
        break;
    default: return 0;
    }
    if (seq != NULL) { fl_live_gen_apply_to_seq(lg, seq, 16u); }
    return 1;
}
