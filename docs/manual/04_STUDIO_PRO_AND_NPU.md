# 04 — Studio Pro (`WS` + `DECK`) & Active On-Device NPU

**FrankenLucca Studio Pro** (`org.frankenlucca.studiopro`) is the commercial Android tablet cockpit driving the exact same `Apache-2.0` `FrankenLucca V2` core over a hardened typed JNI boundary—zero DSP logic in Kotlin, zero legacy `800×600` framebuffer, and zero `ED_CRV` SysEx bridge.

![FrankenLucca Studio Pro WS Faceplate on OPD2514](assets/studio_pro_ws.png)

## 1. Unified Hardware Faceplate (`WS` & `STUDIO DECK`)

On tablets (`>= 720 dp` wide), the **Perform** tab presents a single non-clipping hardware console with a pinned top status bar and tab strip:

- **Left Wing:** `2×2` **Live Quad** (`MST`, `BPM`, `CUT`, `RES`), `3×3` **Mode Matrix** (`HOME`, `EDIT`, `FLT`, `ENV`, `MOD`, `FX`, `SEQ`, `PRST`, `SYS`), utility keys (`MUTATE`, `UNDO`, `CMP`, `SNAP`, `ZDF`, `FOLW`), and `OCT - / +`.
- **Center `16:10` Core Display (`libs/fl_ui_core`):** GPU-native Compose rendering of the exact portable `960×600` display list with direct touch routing, flanked by OLED Side Rails (`PG- / PG+ / PR- / PR+ / 1x` and `XYZ / DECK / PLAY / HIDE / NPU`).
- **Under-LCD Encoder Deck:** 8 rotary knobs synced 1:1 with the active engine's real macro names and live modulation rings.
- **Right Wing:** `< ENGINE >` selector, `T1..T8` multitimbral buttons, `PLAY SEQ`, `PRESET BROWSER`, `NPU ACTIVE` indicator, and red **`● PANIC`** key.
- **`STUDIO DECK` Mode:** Tap **DECK** on the right rail to split the live `16:10` screen alongside deep contextual consoles (`1·OSC` through `6·SEQ`).

## 2. Expressive PlayBay & 5 Chassis Themes

Scroll slightly below the faceplate (or tap **HIDE** to maximize the faceplate) to access:
- **RibbonStrip:** `PITCH | MOD | MORPH | SPICE` (swipe for bends, tap for musical dice mutation).
- **Wheels:** Tactile Mod Wheel & spring-return Pitch Strip.
- **5 Play Surfaces:** `PADS` (isomorphic grid), `KEYS` (1-row keyboard), `2ROW` (dual-octave stacked keys), `SKIFF` (16-step live strip), and `XYZ` (3D morph pad).
- **5 Synced Chassis Themes:** Cycle `Stellar Freak`, `Leviathan Teal`, `Titanium Mk2`, `Studio Daylight`, and `High Contrast` in the top bar—both Jetpack Compose tokens and `fl_ui_core` update simultaneously.

## 3. Active On-Device NPU Acceleration

A single lifecycle-aware `LiteRtRuntimeManager` (`onTrimMemory()` safe) accelerates continuous timbre latent inference on supported silicon:
- **Qualcomm QNN Hexagon HTP NPU** (`SM8850P` / `OPD2514` — compiles in **~185 ms**, status badge: **`HEXAGON HTP NPU ACTIVE`**).
- **MediaTek NeuroPilot APU** on supported Dimensity tablets.
- **Graceful Degradation:** Devices without a compatible NPU run seamlessly on GPU/CPU with an explicit **`NPU UNAVAILABLE — GPU/CPU MODE`** badge.

## 4. Side-by-Side Coexistence with V1 Studio

Because Studio Pro uses `applicationId = org.frankenlucca.studiopro`, it installs cleanly alongside **FrankenLucca Studio V1** (`org.frankenlucca.studio`) without overwriting any V1 `States/` or `RemoteFM1/` directories.

## Try This Right Now

1. Tap **Stellar Freak** in the top bar to cycle through all 5 hardware chassis themes.
2. Tap **MUTATE**, play a chord, and compare with **CMP A/B** before pressing **UNDO**.
3. Open **NPU & Forge** and tap **Run 10x Benchmark** to measure live silicon latency on your tablet.

---
**Navigation:** [← Prev: 03 — Sequencer, GEN LAB & Tuning](03_SEQUENCER_GENLAB_TUNING.md) | [Hub](INDEX.md) | [Next: 05 — UserDspWasm & Development →](05_USER_DSP_WASM_AND_DEV.md)
