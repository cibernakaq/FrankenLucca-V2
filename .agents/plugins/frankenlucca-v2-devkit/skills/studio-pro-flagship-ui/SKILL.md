---
name: studio-pro-flagship-ui
description: Flagship Jetpack Compose hardware UI design & verification workflow for FrankenLucca Studio Pro with V1 visual/ergonomic parity and 16:10 fl_ui_core integration.
---
# Studio Pro Flagship UI (`FrankenLucca Studio Pro`)

## Design Standards
- **Thin Host:** Zero synthesis DSP in Kotlin; zero legacy SysEx bridges. Drive `fl_core_t*` and `libs/fl_ui_core` (`960×600` `16:10` vector display list) over typed JNI (`FlCoreBridge` / `FlParamId`).
- **V1 Industrial Parity:** 3D knurled rotary knobs with glowing arcs & bold pill labels, beveled tactile buttons with contextual LEDs, clean chassis top bar, zero-scroll `WS` and `STUDIO DECK` layouts on `OPD2514`, `>= 10–12 sp` bold text with zero static-label ellipsis, and 100% `StudioTheme.tokens` Light & Dark parity.
- **Ergonomics & Safety:** Non-return Mod Wheel, soft-pickup (`JOIN`), `ViewModel` + `SavedStateHandle`, `@Immutable`, `derivedStateOf`, `drawWithCache`, `runCatchingCancellable`, explicit NPU badge (`HEXAGON HTP NPU ACTIVE` / `NPU UNAVAILABLE — GPU/CPU MODE`).

## Verification Loop
1. Log any ported solo-authored file in `docs/UI_PROVENANCE_PORT_LOG.md`.
2. Run `python tools/audit_zero_gpl.py --commercial` (`0` violations).
3. Run `detekt`, `testDebugUnitTest`, `lintDebug`, and `assembleRelease` (`R8`).
4. Verify live on `OPD2514` (`1b0f0788`) via `tablet-release-deploy` and inspect real `adb exec-out screencap -p` captures side-by-side against V1 reference screenshots.
