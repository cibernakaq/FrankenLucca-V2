<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 06 — Microtonal & Xenharmonic (`MICRO 77` + `.scl`/`.kbm` + `MTS-ESP`)

**Level:** 🚀 Complex · **Signal Flow:** `TUNING → ENG → SUBHARM → SMAT`

## Goal
Explore non-12-TET tunings, Just Intonation chords, Bohlen-Pierce, and global DAW microtuning via ODDSound `MTS-ESP`.

## Recipe
1. **Pick a Scale (`SCL > TUNING`):** Browse the **77 built-in scales** (`MICRO 77`: Maqam Bayati, Slendro, Pelog, Just 5-limit, 19-EDO, 31-EDO, Carlos Alpha) or load a custom `.scl` + `.kbm` mapping.
2. **Scale Lock (`SCL > SCALES`):** Toggle `SCALE LOCK` so generative sequencers, `ARP 30`, and `4×4` pads automatically quantize into the chosen tuning.
3. **Subharmonic Harmony (`SUBH #36`):** Open **`EDIT > B3/SUBH`**, enable custom dividers (`subh.custom_en`), try `[1, 3, 5, 7]` for pure undertonal ratios anchored to the tuned fundamental.
4. **DAW Global Sync (`MTS-ESP`):** When running `CLAP` or `VST3` alongside an MTS-ESP Master plugin, FrankenLucca V2 automatically follows real-time microtuning retunes across all 8 tracks.
5. **Flavor Lock:** Pin subtle per-note cutoff/detune offsets in `SCL > FLAV LCK` (`TLV 0x0013`) so every pitch degree carries unique timbre.

---
**Navigation:** [← 05 — Vocal & TTS](05_VOCAL_VOXSING_TTS.md) | [Cookbook Hub](INDEX.md) | [07 — MPC Beat Slicing →](07_MPC_BEAT_SLICING.md)
