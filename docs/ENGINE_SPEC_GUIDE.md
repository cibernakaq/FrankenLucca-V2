<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 — Synthesis Engine Specification & Wiring Guide

Step-by-step clean-room checklist for adding or upgrading any DSP engine, parameter, filter, or effect inside **`FrankenLucca V2`** (`Apache-2.0`).

## 1. Mandatory Pre-Code Gates

1. **Academic Mathematical Verification:** Verify governing equations, discretization, stability/CFL bounds, Nyquist handling, and $f_s$ invariance against peer-reviewed literature (`IEEE`, `DAFx`, `JASA`, `CMJ`, `AES`). Record citations, critiques, and deviations in `docs/ACADEMIC_REFERENCES.md` (or `docs/ENV_LFO_FX_ACADEMIC_AUDIT.md`).
2. **Clean-Room Provenance:** Add valid `SPDX-License-Identifier: Apache-2.0` within the first 5 lines of every new source file. Never copy copyleft code, third-party preset packs, or copyrighted wavetables.
3. **RT Safety & Zero Globals:** Every engine owns per-voice state (`voice_state_size`) and optional immutable/read-mostly shared tables (`shared_state_size`). Zero mutable globals, zero `malloc`/`free`, zero mutexes, zero I/O inside `render()`.

## 2. End-to-End Wiring Checklist

Every new engine or parameter must be wired across **every** layer before merging:

1. **Core Parameters & TLV:** `libs/fl_core/include/fl_v2/fl_params.h`, `libs/fl_core/src/fl_params.c` (`FL_PARAM_COUNT`, unique TLV tags, `isfinite()` bounds).
2. **DSP Implementation:** Modular `.c`/`.h` translation units (`< 800 LOC` each) under `libs/fl_engines/src/`, honoring `fl_simd.h` NEON/SSE2 parity and FTZ/DAZ.
3. **Registry, Metadata & Engine Guide:** Register vtable in `libs/fl_engines/src/fl_engine_registry.c`, add family & 8 human-readable macro names in `fl_engine_meta.c`, update `CMakeLists.txt`, and add mandatory **`summary`**, **`features`**, **`bestFor`** (best instruments & musical uses), and **`limitations`** (honest trade-offs & pairing tips) in `tools/engine_guide_data.py` so `tools/gen_docs_catalog.py` automatically publishes [`docs/reference/ENGINE_GUIDE.md`](reference/ENGINE_GUIDE.md) and the interactive website inspector.
4. **Original Factory Presets:** Author at least 20 unique original presets (`.rodata`) in `libs/fl_presets/src/` covering all 8 categories, avoiding uncalibrated extremes (`[-42, -4] LUFS`, `TP <= +1.0 dBTP`).
5. **Core UI (`libs/fl_ui_core`):** Expose controls/indicators on the appropriate page (`EDIT`, `FLT`, `FX`, etc.) and confirm `test_ui_core` passes across all 9 pages × 14 palettes.
6. **Companion Host (`FrankenLucca Studio Pro`):** Mirror parameter IDs/ranges in `FlParamId.kt`, update `ViewModel` + `DECK` UI cards, and verify Kotlin unit tests + `OPD2514` tablet QA.
7. **Automated Docs & Catalog:** Run `python tools/gen_docs_catalog.py` and `python tools/check_v2_sync.py`.

## 3. Mandatory Verification Suite

```bash
python tools/audit_zero_gpl.py
python tools/check_v2_sync.py
ctest --test-dir build --output-on-failure
```

Confirm all gates pass cleanly:
- **Compiler strictness:** `/W4 /WX` (MSVC) and `-Wall -Wextra -Wpedantic -Werror` (GCC/Clang).
- **Audio Quality (`ITU-R BS.1770-4`):** Dual-Regime loudness, `20D MFCC` preset diversity, `SFDR` aliasing & DC clarity (`test_engine_clarity_distortion_qa`).
- **Bank Audit:** `100%` pass on `test_preset_bank_audit` (`0` failed presets).
- **CPU Headroom:** Worst-case engine `< 35%` real-time budget in `test_dsp_cpu_bench`.
- **Multi-Instance & Sanitizers:** Clean `test_v2_multi_instance`, `test_spsc_tsan`, and dedicated engine unit test.
