# Core UI (`fl_ui_core`) Reuse & Clean-Room Notes (from V1 `Felucca Unleashed`)

> **SPDX / Target License:** `Apache-2.0` (`FrankenLucca V2`)
> **Goal:** Guide V2's clean-room **`fl_ui_core` (`960×600` 16:10 HiDPI vector display engine)** to match V1's flagship ergonomics and visual polish with **0% GPL contamination** and **zero legacy RGB565 `ui_draw.c` framebuffer code**.

## 1. Bucket B Solo-Authored V1 C UI Files (Visual Math & Parameter Layouts Only)

You may adapt **pure math, projection equations, and parameter groupings** written solely by `cibernakaq` into clean `fl_ui_core` (`Apache-2.0`) vector primitives. **Never** copy Felucca `ui_draw.c` pixel calls, `core.h` types, or `trk[]`/`song` mutable globals.

| V1 Path (`Felucca Unleashed/`) | LOC | Reusable Design / Math |
|---|---:|---|
| `firmware/src/unleashed/gen/ui_gen.c` | 1378 | GEN LAB PRO academic & frontier generative sequencer layout & controls |
| `firmware/src/unleashed/lote08/ul_seq_arp_ui.c` | 1092 | Sequencer / arp parameter layout & step visual conventions |
| `firmware/src/unleashed/lote24/ul_v230_ui_panels.h` | 934 | MOSAIC / ATTRACTOR / SPECTRA parameter panels |
| `firmware/src/unleashed/lote17/ul_modpro_ui.c` | 888 | Modulation pro routing & parameter layout |
| `firmware/src/unleashed/lote21/ul_vitalis_ui.c` | 783 | VITALIS / FAUNA control grouping & visuals |
| `firmware/src/unleashed/lote01/ul_smat_ui.c` | 776 | SMAT modulation matrix visual grouping |
| `firmware/src/unleashed/lote02/ul_zdf_ui.c` | 695 | ZDF filter parameter layout |
| `firmware/src/unleashed/lote03/ul_modseq_ui.c` | 501 | Modulation sequencer step lanes |
| `firmware/src/unleashed/lote04/ul_dual_ui.c` | 470 | Dual-layer split/stack layout |
| `firmware/src/unleashed/lote12/ul_l45_ui.c` | 278 | HYPER8 / VOX SING panel layout |
| `firmware/src/unleashed/lote05/ul_perf5_ui.c` | 206 | Performance macros layout |
| `firmware/src/unleashed/ui_graph3d.c` | 1748 | 3D isometric projection & surface math only (never copy `ui_draw.c` calls) |
| `firmware/src/unleashed/ul_v547_ui.c` | 814 | v5.47 feature panel layout concepts only |
| `firmware/src/unleashed/ul_v548_parity_ui.c` | 692 | v5.48 parity panel layout concepts only |

## 2. Design-Reference-Only Split Files (DO NOT COPY C CODE)

These files were carved out of `Felucca`'s `ui_graph.c` / `ui.c` during V1 modularity splits (`Ola R6–R8`). Treat them strictly as **functional/layout references** — reimplement every drawing routine cleanly in `fl_ui_core` using specs and the live `OPD2514` screenshots.

| V1 Path (`Felucca Unleashed/`) | LOC | Guidance |
|---|---:|---|
| `firmware/src/ui_graph_home_hd.c` | 1066 | Split from Felucca `ui_graph.c` — reimplement `8 ENG | 4+4 | MIX` & `SCOPE | FFT | 3D` layout cleanly in `fl_ui_core` from specs & screenshots |
| `firmware/src/ui_graph_panels_hd.c` | 1863 | Split from Felucca `ui_graph.c` — visual design reference only |
| `firmware/src/ui_graph_roll_hd.c` | 894 | Split from Felucca `ui_graph.c` — piano-roll layout reference only |
| `firmware/src/ui_graph_right_hd.c` | 644 | Split from Felucca `ui_graph.c` — right-side meters/inspector layout reference only |
| `firmware/src/ui_pages_ul.c` | 627 | Split from Felucca `ui.c` — parameter-page taxonomy reference only |

## 3. Strict Red List — Inherited & Community GPL UI Files (NEVER COPY OR TRANSLATE)

| V1 Path (`Felucca Unleashed/`) | LOC | Reason |
|---|---:|---|
| `firmware/src/ui.c` | 3562 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_graph.c` | 4383 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_draw.c` | 3302 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_layer.c` | 3269 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_input.c` | 3044 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_menu.c` | 1357 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_name.c` | 1090 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_tools.c` | 672 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_events.c` | 551 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_slice.c` | 280 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_fm6op.c` | 196 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/ui_help.c` | 112 | Inherited Felucca 1.8.4 GPL-3.0-only |
| `firmware/src/unleashed/duell_ui.c` | 2017 | Community GPL port (DUELL) |
| `firmware/src/unleashed/skiff_ui.c` | 997 | Community GPL port (Skiff) |
| `firmware/src/unleashed/tessera/ts_ui.c` | 783 | Community GPL port (Tessera) |
| `firmware/src/unleashed/tessera/ts_ui_cards.c` | 1109 | Community GPL port (Tessera) |
| `firmware/src/unleashed/tessera/ts_ui_draw.c` | 1584 | Community GPL port (Tessera) |
| `firmware/src/unleashed/caravel/ui_crv.c` | 766 | Community GPL port (Caravel) |
| `firmware/src/unleashed/fumi_ui.c` | 475 | Community GPL port (FuMi-1) |
| `firmware/src/unleashed/fumi_suite.c` | 383 | Community GPL port (FuMi-1) |
| `firmware/src/unleashed/qg/ui_qg.c` | 184 | Community GPL port (Quantum GammaWave) |

## 4. Visual Reference Assets & Companion Android Inventory

- **Live `OPD2514` `v5.70` / `5.5.25` Screenshots** (owned by `cibernakaq`, in `../Felucca Unleashed/docs/images/`): `tablet_ws_home.png`, `tablet_studio_deck.png`, `tablet_pads_4x4.png`, `tablet_preset_browser.png`, `tablet_xyz_3d.png`.
- **Companion Android Kotlin UI Inventory:** See `../FrankenLucca Studio Pro/docs/UI_REUSE_INVENTORY.md` (`64` eligible solo-authored Compose files / `42,542` LOC).

## 5. Mandatory Gate
- Run `python tools/audit_zero_gpl.py` after any `fl_ui_core` addition (`0` violations, `0` OS leaks, `0` legacy tokens).
- Add `/* SPDX-License-Identifier: Apache-2.0 */` in the first 5 lines of every new file.
