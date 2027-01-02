<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 08 — Wave Sequencing & Polyrhythmic Motion (`WSEQ 2.0` + `Motion Lanes`)

**Level:** 🎛️ Moderate → 🚀 Complex · **Signal Flow:** `WSEQ 4L → MOTION → FL-AUTO → ZDF`

## Goal
Create shifting rhythmic timbres where waveform, timing, pitch, and shape loop at different prime lengths.

## Recipe
1. **Engine (`T1`):** Load **`#69 WSEQ`** (`EDIT > WSEQ 4L` or `DECK > WSEQ 2.0`).
2. **Polymetric Lanes:**
   - **Wave lane** length `5` (`DIR: FWD`)
   - **Timing lane** length `7` (`SYNC: 1/16`)
   - **Pitch lane** length `3` (`FIT SCALE: ON`)
   - **Shape/Prob lane** length `11` (`DIR: PING-PONG`)
3. **Dice & Recall:** Use `DICE` to seed musical variations across slots `0..3` (saved persistently in `TLV 0x0018`).
4. **Motion Lanes (`LFO > MOTION`):** Record or draw 16-step Filter Cutoff & Resonance grooves as `SMAT` sources `MOTION 1..4`, plus 64-point bar-synced `FL-AUTO` sweeps.
5. **Stereo Drift:** Pan alternate voices slightly using `VOICE_ID` → `PAN`.

---
**Navigation:** [← 07 — MPC Beat Slicing](07_MPC_BEAT_SLICING.md) | [Cookbook Hub](INDEX.md) | [09 — UserDSP & SYNTH-DSL →](09_USERDSP_WASM_AND_SYNTH_DSL.md)
