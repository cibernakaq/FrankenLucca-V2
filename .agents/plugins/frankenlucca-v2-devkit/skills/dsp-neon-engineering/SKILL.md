---
name: dsp-neon-engineering
description: End-to-end clean-room C11 DSP & fl_simd.h NEON/SSE2 engineering workflow for FrankenLucca V2 synthesis engines, filters, envelopes, and FX.
---
# DSP & NEON Engineering (`FrankenLucca V2`)

## Workflow
1. **Academic Verification First:** Validate governing equations, stability/CFL limits, `FS` invariance (`44.1 / 48 / 96 kHz`), and published critiques against peer-reviewed literature. Record citations and deliberate deviations in `docs/ACADEMIC_REFERENCES.md`.
2. **Baseline Audit:** Run `python tools/audit_zero_gpl.py` and capture baseline `test_dsp_cpu_bench` RT% + `audit_audio_clarity.py` metrics before optimizing.
3. **Clean-Room Implementation:** Place code in `libs/fl_{core,dsp,engines,fx,presets,seq,simd}/` with `/* SPDX-License-Identifier: Apache-2.0 */` in lines 1–5. Zero mutable globals (`fl_core_t*` slab state only), zero heap/locks/IO in RT callbacks, FTZ/DAZ guard, C11 `_Atomic` acquire/release, zero OS headers.
4. **4-Lane Vectorization:** Use `fl_f32x4_t` (`fl_vloadu4`, `fl_vstoreu4`, `fl_vadd4`, `fl_vsub4`, `fl_vmul4`, `fl_vsplat4`, `fl_vfma4`) from `libs/fl_simd/include/fl_v2/fl_simd.h`.
5. **Verification Gates:** Compile under `/W4 /WX` & `-Wall -Wextra -Wpedantic -Werror`. Run `python tools/run_qa.py --build-dir <dir>` (CTest, `test_simd_parity`, `test_audio_quality_gate`, `test_preset_diversity_matrix`, `audit_audio_clarity.py`, `test_dsp_cpu_bench` `< 35% RT`). Compare before/after using `python tools/diff_engine_audio_qa.py`.
