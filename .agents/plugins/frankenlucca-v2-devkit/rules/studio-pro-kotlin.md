---
globs: "**/FrankenLucca Studio Pro/**/*.kt,**/FrankenLucca Studio Pro/**/*.kts"
---
# Commercial Host Kotlin & Compose Rules (`FrankenLucca Studio Pro`)

- **License & Package:** `// SPDX-License-Identifier: LicenseRef-FrankenLucca-Commercial` in lines 1–5; `applicationId = "org.frankenlucca.studiopro"` (side-by-side coexistence with V1 `org.frankenlucca.studio`, never touching V1 `States/` or `RemoteFM1/`).
- **Strict Thin-Host Contract:** Zero DSP, envelopes, LFOs, or step/generative logic in Kotlin. Drive `fl_core_t*` and `libs/fl_ui_core` (`960×600` `16:10` vector display list) exclusively via typed JNI (`FlCoreBridge` / `FlParamId`). Zero legacy SysEx bridges.
- **Flagship Hardware Visual Parity:** Match V1 flagship hardware aesthetics (3D knurled rotary knobs with glowing arcs, beveled tactile buttons with contextual LEDs, bold `>= 10–12 sp` labels without ellipsis, clean chassis top bar, zero-scroll `WS` & `STUDIO DECK` on `OPD2514`, 100% `StudioTheme.tokens` Light & Dark). Preserve non-return Mod Wheel and soft-pickup (`JOIN`) behavior.
- **MVVM, Performance & Coroutines:** `ViewModel` + `SavedStateHandle`, `@Immutable` state, `derivedStateOf`, `drawWithCache` on animated `Canvas`, and `runCatchingCancellable` (never blind `catch (_: Throwable)`).
- **NPU & Hardened Release:** Single `LiteRtRuntimeManager` with `onTrimMemory()` targeting Qualcomm QNN Hexagon HTP & MediaTek NeuroPilot APU with explicit fallback badge (`"NPU UNAVAILABLE — GPU/CPU MODE"`). Pass `audit_zero_gpl.py --commercial`, `detekt`, `lintDebug`, `R8 assembleRelease`, and Law #8 Release-only restore on `OPD2514`.
