<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 03 — Expressive Plucked & Bowed Strings (`STRING-BBD` + `10` Articulations)

**Level:** 🎛️ Moderate · **Signal Flow:** `PLAY/ARTIC → ENG → RESO → FX`

## Goal
Perform realistic guitar, charango, bowed strings, and modal resonances with authentic physical articulations and zero plastic attack.

## Recipe
1. **Primary Voice (`T1`):** Load **`#77 STRING-BBD`** (Karplus-Strong + BBD dispersive body) or **`#49 SYMP-SITAR`**.
2. **Articulation Engine (`EDIT > ARTIC`):** Enable velocity-mapped string articulations — choose among the 10 modes (`PLUCK`, `PALM MUTE`, `HAMMER-ON`, `PULL-OFF`, `SLIDE`, `HARMONIC`, `TREMOLO`, `RAKE`, `BEND`, `VIBRATO`).
3. **Resonant Body (`T2` layer):** Layer **`#66 MI-RINGS`** softly (`-12 dB`) keyed from `T1` MIDI via `PARTS` layer mode for sympathetic soundboard bloom.
4. **Expression Routing (`SMAT`):**
   - `MPE_PRESSURE` → `VIBRATO` / `FLT_CUTOFF`
   - `VELOCITY` → `STRIKE_POS` / `BRIGHTNESS`
   - `KEYTRACK` → `DAMPING` (warmer bass, crisp treble)
5. **Finish:** Subtle `PLATE` reverb (`SEND 1`, pre-delay `18 ms`, mix `24%`) and gentle `TUBE` warmth.

---
**Navigation:** [← 02 — Generative Ambient](02_GENERATIVE_AMBIENT.md) | [Cookbook Hub](INDEX.md) | [04 — Cinematic FM →](04_CINEMATIC_FM_DUAL_SCENE.md)
