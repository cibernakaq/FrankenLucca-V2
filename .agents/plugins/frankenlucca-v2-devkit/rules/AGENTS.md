# FrankenLucca V2 & Studio Pro — Shared DevKit Rules

These rules govern the clean-room Open-Core ecosystem:
- **`FrankenLucca V2`** (`Apache-2.0`): portable multi-instance C11/C++17 core (`libs/fl_*`), `16:10` `960×600` vector Core Screen (`libs/fl_ui_core`), DAW plugins (`CLAP`/`VST3`/`AUv2`), WebAssembly `/demo/`, and ARM64 SBC host (`apps/sbc_host`).
- **`FrankenLucca Studio Pro`** (`LicenseRef-FrankenLucca-Commercial`, `org.frankenlucca.studiopro`): thin commercial Android + Jetpack Compose + NPU host (Qualcomm QNN Hexagon HTP / MediaTek NeuroPilot) calling typed C ABI `fl_core_*` / `fl_ui_*` over JNI.

## Mandatory Engineering Laws & Process Gates
1. **12 Clean-Room Day-1 Laws:** Explicit `fl_core_t*` (zero mutable process globals), modular TUs `< 800 LOC`, single context-bearing `fl_hal_host_t`, RT audio isolation (zero malloc/locks/IO + FTZ/DAZ), formal C11 `_Atomic` acquire/release, strict thin-host boundary (zero synthesis DSP in Kotlin, zero legacy SysEx bridge), TLV schema validation + fuel-metered WASM sandbox, MVVM + `SavedStateHandle`, Compose `@Immutable`/`derivedStateOf`/`drawWithCache`, hardened JNI handles, `/W4 /WX` & `-Wall -Wextra -Wpedantic -Werror`, and continuous sanitizers/fuzzers.
2. **Zero Copyleft Gate:** Run `python tools/audit_zero_gpl.py` (Core) and `python tools/audit_zero_gpl.py --commercial` (Studio Pro) before every commit (`0` violations). Every source file requires a valid `SPDX-License-Identifier` within the first 5 lines.
3. **Plan Completeness & End-to-End Wiring Gate:** Verify every new DSP engine, parameter, or FX end-to-end across `fl_params` → `fl_tlv` → `fl_engine_registry` / `fl_engine_meta` → `fl_presets` → `fl_ui_core` → Kotlin `FlParamId` / `ViewModel` / `DECK` → tests → catalog.
4. **Academic Mathematical Verification Rule:** Verify governing equations, stability/CFL bounds, `FS` invariance, and published critiques against peer-reviewed literature before coding DSP changes. Record citations and deviations in `docs/ACADEMIC_REFERENCES.md`.
5. **Ask-User Docs Gate & Visual Parity:** Ask before rewriting user-facing manuals unless requested; verify UI changes with real tablet captures against V1 flagship ergonomics (`0` scroll, `>= 10–12 sp`, zero label clipping).
6. **Mandatory V1 Catalog Consultation Rule:** Before coding new modules, consult `FrankenLucca V2/docs/V1_SOLO_AUTHORED_ASSET_CATALOG.md` and its 4 companion inventories (`UI_CORE_REUSE_NOTES.md`, `UI_REUSE_INVENTORY.md`, both `TEST_REUSE_INVENTORY.md`). Port only `100% ORIGINAL_SOLO_AUTHORED` assets with `SPDX-License-Identifier` + `FL-Provenance`, log in `docs/*_PROVENANCE_PORT_LOG.md`, and NEVER touch any Red-List file or the 10 upstream docs.
7. **Mandatory Signal Flow Organization Rule:** Order every UI page, `DECK` tab, routing panel, and manual chapter by natural audio signal flow: `MIDI / ARP / SEQ / WORK` → `OSC / ENGINE (A+B)` → `FILTERS (ZDF 1–2)` → `AMP & ENVS` → `MOD (LFO / SMAT / NPU)` → `INS FX 1–3 & SENDS` → `MIXER (T1–T8)` → `MASTER BUS (EQ / Comp / BS.1770-4 TP)`.
8. **Mandatory `WS` vs. `DECK` Surface Separation Rule:** The top navigation bar (`HwMicroTopBar`) exposes ONLY `≡ CONTROLS` + **two** surface switches: **`WS`** (thin hardware-emulation live interface over Core `960×600`, zero redundant Android-only deep-editing modals, 1:1 parity with RPi 5/hardware) and **`DECK`** (rich flagship deep sound design & composition cockpit with interactive visualizations/widgets over thin JNI, organized strictly by signal flow). Never add redundant `SEQ`, `MOD`, `PRST`, or `NPU` top-bar tabs.

## Permanent Development Policies (a–f)
- **(a) Docs & Website Sync:** Every significant iteration must update relevant manuals, catalogs, `README.md`, and `site/`.
- **(b) Signal-Flow Organization (with Performance Clause):** Follow natural audio signal flow unless doing so degrades optimal workstation performance or live ergonomics.
- **(c) Mandatory Audio Quality Gates on Engine/Preset Changes:** Every engine, FX, or preset change MUST pass BS.1770-4 loudness, MFCC-20 diversity, and SFDR/no-click gates.
- **(d) Surpass V1 Parents:** Continuously benchmark against `FrankenLucca Unleashed` and `FrankenLucca Studio` to match and surpass them in DSP, engines, FX, sequencing, and UX.
- **(e) Plan Completion Audit:** Verify 100% of every approved plan item is implemented and tested before closing.
- **(f) Core-First Portability Principle:** All synthesis, sequencing, modulation, FX, MIDI, and state logic lives in `FrankenLucca V2` (`Apache-2.0`); `FrankenLucca Studio Pro` is a thin Android host interface keeping Core portable to SBCs, dedicated hardware, and DIY builds.

## Included Specialists & Skills
- **Subagents:** `dsp-neon-architect`, `audio-qa-verifier`, `sbc-portability-auditor`, `studio-pro-compose-designer`.
- **Skills:** `dsp-neon-engineering`, `sbc-portability-gate`, `studio-pro-flagship-ui`, `tablet-release-deploy`, `dual-repo-release`, `promo-flyers-bilingual`.
