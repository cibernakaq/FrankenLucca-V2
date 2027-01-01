# 04 — Studio Pro (`WS` + `DECK`) & Active On-Device NPU

**FrankenLucca Studio Pro** (`org.frankenlucca.studiopro`, **`2.0.0-beta12`**) is the commercial Android tablet cockpit driving the exact same `Apache-2.0` `FrankenLucca V2` core over a hardened typed JNI boundary—zero DSP logic in Kotlin, zero legacy `800×600` framebuffer, and zero `ED_CRV` SysEx bridge.

![FrankenLucca Studio Pro WS Faceplate on OPD2514](assets/studio_pro_ws.png)

## 1. Unified Hardware Faceplate (`WS` & `STUDIO DECK`)

On tablets (`>= 720 dp` wide), the **Perform** tab presents a single non-clipping hardware console with a pinned top status bar and tab strip:

- **Top Bar & Live Concert Lock:** **`LIVE`** lock hides destructive theme switching and displays a high-visibility `LIVE LOCK` badge for stage safety. Status strip shows active NPU backend, connected MIDI ports + auto-detected hardware controller profile (`8` profiles), signal chain, and XRUN count.
- **Left Wing:** `2×2` **Live Quad** (`MST`, `BPM`, `CUT`, `RES`), `3×3` **Mode Matrix** (`HOME`, `EDIT`, `FLT`, `ENV`, `MOD`, `FX`, `SEQ`, `PRST`, `SYS`), utility keys (`MUTATE`, `UNDO`, `CMP`, `SNAP`, `ZDF`, `FOLW`), and `OCT - / +`.
- **Center `16:10` Core Display (`libs/fl_ui_core`):** GPU-native Compose rendering of the exact portable `960×600` display list with direct touch routing, flanked by OLED Side Rails (`PG- / PG+ / PR- / PR+ / 1x·0.25x·JOIN` and `XYZ / DECK / PLAY / HIDE / NPU`).
- **Under-LCD Encoder Deck:** 8 rotary knobs synced 1:1 with the active engine's real macro names, live modulation rings, **`0.25x` Fine**, and **`JOIN` (Pickup/Catch)** mode with amber ghost indicator.
- **Right Wing:** `< ENGINE >` selector, `T1..T8` multitimbral buttons, **`PLAY` + `FILL`**, `PRESET BROWSER`, `NPU ACTIVE` indicator, and red **`● PANIC`** key.
- **`STUDIO DECK` Mode:** Tap **DECK** on the right rail to split the live `16:10` screen alongside deep contextual consoles (`1·OSC` through `6·SEQ`).

## 2. Expressive PlayBay, Sequencer & 3-Column Browser

- **6 Play Surfaces:** `PADS` (isomorphic grid), `KEYS` (1-row keyboard), `2ROW` (dual-octave stacked keys), **`4x4`** (RGB velocity pads), `SKIFF` (16-step live strip), and `XYZ` (3D morph pad), paired with the **`PITCH | MOD | MORPH | SPICE`** RibbonStrip and Wheels.
- **`Seq & Gen` Tab:** Global **`FILL`** button, **Step Trig Condition Inspector** covering all **`17` Trig Conds** (`ALL`, `FILL`, `!FIL`, `PRE`, `!PRE`, `NEI`, `!NEI`, `1ST`, `!1ST`, `1:2..4:4`), and **Linear SMF `.mid` Bar** (`Export .mid`, `Play/Stop .mid`, `Loop`, live position/note telemetry).
- **3-Column Preset Browser (`Presets` tab):** Engines column + Categories column + Presets / **`16` `FLM2` Meta-Kits** column, with `★ Favs` filter, `Keep Open` toggle, and live `Verify TLV` / `Verify FLM2` round-trip checks.
- **14 Hardware Chassis Themes:** Synced Light & Dark themes (`Stellar Freak`, `Leviathan Teal`, `Titanium MK2`, `Moog Walnut`, `Prophet Wood`, `Buchla Blue`, `Juno Midnight`, `Elektron Carbon`, `Amber CRT`, `High Contrast`, `Studio Daylight`, `OP-Field White`, `Warm Parchment`, `Silver Rack`). Selection persists across rotation via `SavedStateHandle`.
- **8 Hardware MIDI Controller Profiles:** Auto-detects Arturia KeyStep/MiniLab, Novation Launch, Akai MPK/APC, Ableton Push, Korg Control, NI Komplete, MPE Surface, and Generic MIDI on USB/BLE plug-in.

## 3. Active On-Device NPU Acceleration

A single lifecycle-aware `LiteRtRuntimeManager` (`onTrimMemory()` safe) accelerates continuous timbre latent inference on supported silicon:
- **Qualcomm QNN Hexagon HTP NPU** (`SM8850P` / `OPD2514` — compiles in **~223 ms**, **~3.18 ms p50** inference, status badge: **`HEXAGON HTP NPU ACTIVE`**).
- **MediaTek NeuroPilot APU** on supported Dimensity tablets.
- **Graceful Degradation:** Devices without a compatible NPU run seamlessly on GPU/CPU with an explicit **`NPU UNAVAILABLE — GPU/CPU MODE`** badge.

## 4. Side-by-Side Coexistence with V1 Studio

Because Studio Pro uses `applicationId = org.frankenlucca.studiopro`, it installs cleanly alongside **FrankenLucca Studio V1** (`org.frankenlucca.studio`) without overwriting any V1 `States/` or `RemoteFM1/` directories.

## Try This Right Now

1. Tap **`1x`** on the left OLED rail to cycle `1x` → `0.25x` Fine → **`JOIN`** Pickup mode.
2. Open **Seq & Gen**, tap **`Export .mid`**, and press **`Play .mid`** to audition the linear SMF Type 1 export live.
3. Open **Presets**, switch to **`Meta-Kits FLM2`**, and tap **`Verify FLM2`** to confirm CRC-32 bundle round-trip integrity.

---
**Navigation:** [← Prev: 03 — Sequencer, GEN LAB & Tuning](03_SEQUENCER_GENLAB_TUNING.md) | [Hub](INDEX.md) | [Next: 05 — UserDspWasm & Development →](05_USER_DSP_WASM_AND_DEV.md)
