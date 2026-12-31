# FrankenLucca V2 & Studio Pro — Release Notes (`2.0.0-beta3`)

**Date:** 2026-12-31
**License:** `Apache-2.0` (`FrankenLucca V2` Core) · `LicenseRef-FrankenLucca-Commercial` (`FrankenLucca Studio Pro`) · **`0%` GPL / AGPL / LGPL**

`2.0.0-beta3` completes the clean-room V1-parity workstation wave, exposing every `V2-A2` core capability inside the physical-tablet-verified **FrankenLucca Studio Pro** faceplate (`OPD2514`, `versionCode=11`).

## Highlights vs. `Felucca Unleashed` V1 & `FrankenLucca Studio` V1

### `FrankenLucca V2` Core (`Apache-2.0`)
- **56 Orthogonal Engines & 1,120 Audited Presets:** Mathematically verified across 70 peer-reviewed citations (`docs/ACADEMIC_REFERENCES.md`); `1,540` `MFCC-20` pairs all `> 0.5`.
- **8-Track Multitimbral Workstation:** `T1..T8` (`0%` idle DSP), `SSS`, `ENG A+B` cross-morph, `Voice FLAVOUR`, `SMAT 40`, Dual ZDF (`9` modes) + `INS 1..3`, Smart `MUTATE` + `4`-step `UNDO` + Compare `A/B`, and `ITU-R BS.1770-4` `4×` FIR True-Peak Limiter.
- **`SEQ 1024`, `17` Trig Conds, `FLM2` & Linear `.mid`:** `FLS2` TLV v2 (`21 B`, v1 backward compatible), `16` factory `FLM2` CRC-32 Meta-Preset kits, and RT-safe linear SMF Type 0/1 parser/player (`65,536` events) + Type 1 exporter.
- **Portable `16:10` Core Display (`libs/fl_ui_core`):** Shared across Raspberry Pi 5 / CM5 (`DRM/KMS + GLES3`, `12` physical encoders), native `CLAP_EXT_GUI`, **Android Studio Pro GPU Canvas**, and compiled **809 KB Emscripten WebAssembly `/demo/`**.

### `FrankenLucca Studio Pro` (`versionCode=11`, `OPD2514` Release Verified)
- **V2-A2 Native Feature Exposure (`FlMetaMidiBridge` + `FlMetaMidiJni.cpp`):**
  - Global **`FILL`** button (both `WS` Right Wing & `Seq & Gen` transport) + **Step Trig Condition Inspector** covering all `17` conditions (`ALL`, `FILL`, `!FIL`, `PRE`, `!PRE`, `NEI`, `!NEI`, `1ST`, `!1ST`, `1:2..4:4`).
  - **`16` Factory `FLM2` Meta-Presets** + live CRC-32 round-trip verification (`Verify FLM2`).
  - **Linear SMF `.mid` Bar:** One-tap `Export .mid` → RT player load, `Play/Stop .mid`, `Loop`, and live position/note telemetry.
- **Boutique Workstation UX Parity:**
  - **`14` Hardware Chassis Themes** (10 Dark + 4 Light, persisted via `SavedStateHandle`, synced to `fl_ui_core` palettes).
  - **Surge-Style 3-Column Browser** (Engines | Categories | Presets / `FLM2` Meta-Kits) with `★ Favs` and `Keep Open` toggle.
  - **`JOIN` (Pickup/Catch) Knob Mode** + `0.25×` Fine precision toggle (`1x / 0.25x / JOIN`).
  - **`4×4` RGB Velocity Pads** alongside `PADS`, `KEYS`, `2ROW`, `SKIFF`, and `XYZ` surfaces.
  - **`8` Hardware MIDI Controller Auto-Detect Profiles** (Arturia KeyStep/MiniLab, Novation Launch, Akai MPK/APC, Ableton Push, Korg Control, NI Komplete, MPE Surface, Generic MIDI).
  - **`LIVE` Concert Lock** preventing accidental theme/layout changes on stage.
- **Verified Hardware & Quality Gates:**
  - Zero-GPL commercial audit: **`67/67` files clean, `0` violations**.
  - `detekt 2.0` (`warningsAsErrors`), Android Lint (`abortOnError`), JVM unit tests (`Beta3ParityFeaturesTest` + existing suites), R8 signed `assembleRelease`.
  - Instrumented `UiControlsExhaustiveTest` **`PASS` on `OPD2514` (`1b0f0788`)**, Law #8 Release-only deployed (`versionCode=11`, zero `DEBUGGABLE`, V1 `org.frankenlucca.studio` preserved, **Hexagon HTP NPU Active**).
