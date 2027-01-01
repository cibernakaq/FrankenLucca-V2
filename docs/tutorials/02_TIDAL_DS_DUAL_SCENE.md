<!-- SPDX-License-Identifier: Apache-2.0 -->
# 02 — `TIDAL-DS` Dual-Scene Hybrid Synthesis (🎛️ Moderate)

Engine **`#56 TIDAL-DS`** packs two complete 6-oscillator scenes (`A` and `B`, **12 oscillators total**) inside a zero-global, `FS`-invariant C11 engine with **64 original presets (`1120..1183`)**.

1. **Select Mode (`FL_PARAM_DS_SCENE_MODE`):** `A` (single), `B` (single), `DUAL` (layered), or `SPLIT` (keyboard split at configurable note).
2. **Explore 16 Procedural Wavetables & Stereo HIIR 2×:** Use `M1..M4` to sweep wavetable position, detune/unison (4-lane SIMD), and cross-FM/ring modulation.
3. **Shape with 11 ZDF Filters & 8 Filter Routes:** Combine Ladder 4P, K35 Sallen-Key, Coupled Diode Ladder, OB-Xd SEM, and Comb/Allpass across 8 routes (`SERIAL`, `DUAL1`, `DUAL2`, `STEREO`, etc.).
4. **Drive Double-Precision `ADAA2` Shapers:** Add warm harmonic saturation with minimal aliasing, then tame dynamics via the master BS.1770-4 True-Peak limiter.
5. **Clean `AUDIN` Input:** Feed sidechain or external audio safely through `fl_core_process_with_input()` for hybrid vocoding/filtering.

---
**Navigation:** [← 01 — Fundamentals](01_FUNDAMENTALS.md) | [Hub](INDEX.md) | [03 — `SEQ 1024` & `GEN LAB` →](03_SEQ_1024_AND_GEN_LAB.md)
