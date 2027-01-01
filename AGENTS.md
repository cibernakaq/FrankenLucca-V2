# FrankenLucca V2 Core — Engineering Rules & Guardrails

`FrankenLucca V2` is the clean-room, **Open-Core (`Apache-2.0`)** portable C11/C++17 synthesizer engine, multi-instance DAW plugin (`CLAP`/`VST3`/`AUv2`), WebAssembly, and Linux ARM64 SBC core. Its commercial Android + NPU host lives in the sibling repository `FrankenLucca Studio Pro` (`LicenseRef-FrankenLucca-Commercial`).

## The 12 Clean-Room Day-1 Engineering Laws (Mandatory)

1. **Explicit Instance Context (`fl_core_t*`):** Zero mutable process globals. Native multi-instance DAW execution (`VST3`/`CLAP`/`AUv2`) from Day 1.
2. **True Modular Translation Units:** Standard CMake static libraries & `.c`/`.cpp` TUs. Zero `#include "*.c"`, zero dual-inclusion macros, target `< 800 LOC/file`, table-driven dispatch.
3. **Single Wired Host HAL (`fl_hal_host_t`):** All audio, MIDI, clock, logging, storage, and worker threads pass through one explicit context-bearing vtable (`void *ctx`). Zero legacy MCU mocks (`nor[]`, `fm1_adc_read`).
4. **Strict Real-Time Audio Isolation:** Zero heap allocs, zero blocking mutexes, zero `dlopen`/filesystem/UI calls on audio callbacks. Lock-free SPSC queues for MIDI/params. FTZ/DAZ enabled once at audio & worker thread entry.
5. **Formal Cross-Thread Atomics:** C11 `_Atomic` / C++17 `std::atomic` with explicit `memory_order_acquire`/`release` for every lock-free ring, seqlock, and telemetry buffer — never plain `volatile`.
6. **Strict Thin-Host Boundary & Portable Core Screen:** Single DSP, sequencing, `wasm3`, and clean-room portable Core Display (`libs/fl_ui_core`, `16:10` `960×600` HiDPI vector) implementation inside Core. `FrankenLucca Studio Pro` calls typed C ABI `fl_core_*` / `fl_ui_*` over JNI — **zero legacy GPL framebuffer, zero `ED_CRV` SysEx bridge.**
7. **Schema-Validated Serialization & Fuel-Metered Sandbox:** Explicit little-endian TLV encoders/decoders with bounds, enum, and `isfinite()` checks (zero raw struct `memcpy`). WASM execution uses fuel metering & capped `memory.grow`.
8. **Clean Companion Host Architecture:** `FrankenLucca Studio Pro` uses MVVM (`ViewModel` + `SavedStateHandle`), single `LiteRtRuntimeManager` w/ `onTrimMemory()`, and strict coroutine error propagation.
9. **Performance-First UI (Host):** `@Immutable` state, `derivedStateOf`, `drawWithCache`, 100% theme tokens (light & dark from Day 1).
10. **Hardened JNI Boundary:** Opaque typed handles with null guards, explicit lifetime sync, checked array lengths, zero offset-0 type punning.
11. **Zero Warning Suppression:** `/W4 /WX` (MSVC) and `-Wall -Wextra -Wpedantic -Werror` (GCC/Clang) across every Core/DAW target.
12. **Continuous Sanitizers, Fuzzing & CI:** Every push/PR runs `tools/audit_zero_gpl.py`, strict Release `-Werror`, `ASan + UBSan`, `TSan`, and parser fuzzers once TLV/MIDI/WASM parsers land.

## Mandatory Quality & Verification Gates

- **`ZERO_GPL_STRICT` Gate:** Always run `python tools/audit_zero_gpl.py` before committing. Every `.c`/`.h`/`.cpp`/`.hpp`/`.kt`/`.kts`/`.py` file must carry an allowed `SPDX-License-Identifier` header within the first 5 lines (`0%` GPL/AGPL/LGPL).
- **Academic Mathematical Verification Rule:** Before coding any new synthesis engine or revising a core DSP model, verify upfront against peer-reviewed literature (IEEE, DAFx, JASA, CMJ, AES): governing equations, equation-to-code correspondence (signs, discretization, CFL/stability, normalization, `FS` invariance), and published critiques/improvements. Record citations and deviations in `docs/ACADEMIC_REFERENCES.md`.
- **Clean-Room Isolation Rule:** Never copy or translate third-party `GPL-3.0-only` code (Bucket C) from V1. Only import Bucket A permissive code (with attribution in `THIRD_PARTY_NOTICES.md`) and solo-authored Bucket B isolated modules (`fl_orig/`, `fl_simd.h`, `fl_hal.h`, `fl_mc_posix.{h,c}`), or write fresh code from specifications and papers.
- **Audio Quality Gates (From Fase 1 Onward):** Enforce ITU-R BS.1770-4 Dual-Regime loudness, 20-dim MFCC objective preset diversity, and SFDR aliasing/distortion checks.
- **Mandatory V1 Solo-Authored Asset Catalog Consultation Rule:** Before authoring any new DSP module, DAW GUI, UI widget, NPU/MIDI/Forge subsystem, test, or script from scratch, check `FrankenLucca V2/docs/V1_SOLO_AUTHORED_ASSET_CATALOG.md` and its 4 companion inventories (`UI_CORE_REUSE_NOTES.md`, `UI_REUSE_INVENTORY.md`, and both `TEST_REUSE_INVENTORY.md`). When an eligible `100% ORIGINAL_SOLO_AUTHORED` asset exists, decouple and port it with `SPDX-License-Identifier: Apache-2.0` + `FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)`, log it in `docs/*_PROVENANCE_PORT_LOG.md`, and run `python tools/audit_zero_gpl.py` (`0` violations). **NEVER** copy, translate, or derive code from any Red-List file (`Felucca` legacy shell/UI/`hostsim.c`, `RemoteFM1IOS`, `WorkstationSysEx*`, `Surge XT` `ul_surge_pack.h`/presets/`.wt`/`sst-filters`, `Tessera`, `Caravel`, `Stallion`, `Quantum GammaWave`, `Guru-600`, `DUELL`, `Skiff`, `FuMi-1`, `LXR-02`, or the 10 upstream docs).
- **Mandatory Signal Flow & `WS` vs. `DECK` Surface Separation Rule:** Order every UI page, `DECK` tab, preset/modulation view, routing layout, and documentation chapter along the natural acoustic signal flow: `MIDI / ARP / SEQ / WORK` → `OSC / ENGINE (A+B)` → `FILTERS (ZDF 1–2)` → `AMP & ENVS` → `MOD (LFO / SMAT / NPU)` → `INS FX 1–3 & SENDS` → `MIXER (T1–T8)` → `MASTER BUS (EQ / Comp / BS.1770-4 TP)`. Separate **live/stage (`WS`)** from **deep sound design & composition (`DECK`)**; host top bars expose only `≡ CONTROLS` + `WS` | `DECK` (no redundant `SEQ/MOD/PRST/NPU` tabs).

## Permanent Development Policies (a–f)

- **(a) Docs & Website Sync:** Every significant iteration must update relevant manuals, catalogs, `README.md`, and `site/`.
- **(b) Signal-Flow Organization (with Performance Clause):** Organize DSP, UX, and docs along the natural audio signal flow (`MIDI/ARP/SEQ/WORK → OSC/ENGINE → FILTERS → AMP & ENVS → MOD → INS FX & SENDS → MIXER → MASTER BUS`), *unless* doing so degrades optimal workstation performance or live ergonomics.
- **(c) Mandatory Audio Quality Gates on Engine/Preset Changes:** Any change to synthesis engines, FX, or presets MUST pass ITU-R BS.1770-4 loudness, 20-dim MFCC preset diversity, and SFDR/no-click distortion gates.
- **(d) Surpass V1 Parents:** Continuously benchmark against `FrankenLucca Unleashed` and `FrankenLucca Studio` to match and surpass them in DSP, engines, FX, sequencing, and UX.
- **(e) Plan Completion Audit:** Before closing any task, verify 100% of every approved plan item has been implemented and tested.
- **(f) Core-First Portability Principle:** All synthesis, sequencing, modulation, FX, MIDI, and state logic MUST live in `FrankenLucca V2` (`Apache-2.0`); `FrankenLucca Studio Pro` is a thin Android host interface so Core remains 100% portable to ARM64 SBCs, dedicated hardware synths, and DIY hardware projects.
