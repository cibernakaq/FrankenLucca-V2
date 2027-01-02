<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 07 — MPC-Style Beat Slicing & Finger Drumming (`SLICE 32-PAD` + `TIME-LOCK`)

**Level:** 🌱 Simple → 🎛️ Moderate · **Signal Flow:** `SAMPLE/SLICE → PADS → COMPANION → FX`

## Goal
Chop a drum break across 32 expressive pads with real `signalsmith-stretch` **TIME-LOCK** pitch shifting and live `NOTE REPEAT` / `FLAM` / `SWING`.

## Recipe
1. **Load Engine (`T1`):** Select **`#70 SLICE`** (`EDIT > SLICE 32`). Tap `AUTO-CHOP` to distribute slice markers cleanly (`16` or `32` pads).
2. **Time-Lock (`TIME-LOCK = ON`):** Transpose slices `-12..+12 st` while keeping groove tempo locked via our integrated `signalsmith-stretch` bridge.
3. **Choke Groups:** Assign hi-hat slices to `choke_grp = 1` so closed hats cleanly cut open hats.
4. **Live Finger Drumming (`WS > PADS`):** Enable the right-side **Companion Performance Panel**:
   - `REPEAT` (`1/8`, `1/16`, `1/16T`, `1/32`) wired directly to `v24.setPlayArtic`
   - `FLAM` for tight snare grace notes
   - `SWING` (`50%..68%`) synced live with the sequencer
5. **Punch:** Add `PARALLEL COMP` + gentle `TAPE SAT` on `INS 1`.

---
**Navigation:** [← 06 — Microtonal](06_MICROTONAL_XENHARMONIC.md) | [Cookbook Hub](INDEX.md) | [08 — Wave Sequencing →](08_WSEQ_POLYRHYTHM_MOTION.md)
