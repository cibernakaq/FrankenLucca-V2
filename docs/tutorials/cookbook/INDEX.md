<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 — Synthesis & Groove Cookbook

Quick, practical sound-design recipes ordered from 🌱 **Simple** to 🚀 **Complex**.

## 🌱 Simple — Punchy `ACID-303` Pocket Line
- Engine **`#37 ACID-303`** on `T1`, Dual ZDF `SERIES` LP24.
- `SEQ 1024`: 16-step pattern with `swing = 0.22`, alternating `micro_ticks = -6 / +10` on accented 16ths.
- Add gentle `TUBE RACK` (`INS 1`, mix `25%`) for warm odd harmonics while keeping `TP <= -1.0 dBTP`.

## 🎛️ Moderate — Glassy `TIDAL-DS` Dual-Scene Pad
- Engine **`#56 TIDAL-DS`** in `DUAL` mode: Scene A = procedural formant wavetable, Scene B = Thiran KS shimmer pluck.
- Filter route `DUAL1` (`OBXD` + `HP12`), slight stereo drift, slow LFO on wavetable morph via `SMAT 40`.
- Finish with `AMBI-VBAP` (`INS 2`, mix `35%`) for MagLS headphone width.

## 🎛️ Moderate — Evolving `QUANTUM` × `MODAL-BAR` Hybrid
- Track `T1`: **`#23 QUANTUM`** (double-well tunneling split, slow decoherence drift).
- Track `T2`: **`#50 MODAL-BAR`** (marimba ratios, length `11` steps polymetric against `T1`'s `16`).
- Use `NEI` trig condition on `T2` so bells sparkle only when `T1` sustains.

## 🚀 Complex — Live Concert `FLM2` Meta-Kit + Hexagon NPU
- Load any **`FLM2`** multi-track kit across `T1..T4` (`0%` idle on `T5..T8`).
- Engage **`LIVE LOCK`** on `FrankenLucca Studio Pro`, switch encoder rail to **`JOIN`** catch mode, and map `4×4` pads to velocity scenes.
- Toggle **`HEXAGON HTP NPU ACTIVE`** (`BLEND 35%`) to drift timbre smoothly off the RT audio thread with zero dropouts.

---
**Navigation:** [← Tutorials Hub](../INDEX.md) | [Manual Hub](../../manual/INDEX.md)
