<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 04 — Cinematic FM & Dual-Scene Pads (`FM6-DX` + `TIDAL-DS` + `CROSS-MORPH`)

**Level:** 🎛️ Moderate → 🚀 Complex · **Signal Flow:** `DUAL A+B → ZDF 1-2 → MORPH → FX`

## Goal
Design widescreen evolving film-score beds combining 6-operator DX FM clarity with Dual-Scene 64-wavetable synthesis and smooth XY morphing.

## Recipe
1. **Scene A (`TIDAL-DS` #56):** Select **DUAL** mode (`A+B`). On Scene A pick a swept formant wavetable, slight unison detune (`12 ct`), slow `MSEG-16` loop driving WT position.
2. **Scene B (`FM6-DX` #63 or `TIDAL-DS` Scene B):** Use bell-like harmonic ratios (`1:2:3:7`), soft operator feedback, velocity-scaled index so quiet chords glow warmly and loud chords shimmer.
3. **Dual ZDF Filter:** Route `DUAL` parallel — ZDF 1 `OBXD LP12` on Scene A, ZDF 2 `HP12` on Scene B — with `SMAT` cross-fade driven by `MOD_WHEEL` or `TIDE 3`.
4. **Cross-Morph (`DECK > CROSS-MORPH`):** Capture Snapshot `A` (dark intimate pad) and `B` (bright brassy climax), sweep morph pad smoothly during performance.
5. **Mastering:** Add `914FB` subtle spectral tilt + `FDN8` cathedral send (`32%`) + `BS.1770-4` TP limiter (`-1.0 dBTP`).

---
**Navigation:** [← 03 — Expressive Strings](03_EXPRESSIVE_STRINGS.md) | [Cookbook Hub](INDEX.md) | [05 — Vocal & TTS →](05_VOCAL_VOXSING_TTS.md)
