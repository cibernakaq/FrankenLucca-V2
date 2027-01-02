<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 05 — Vocal Synthesis & Offline TTS (`VOX PRO` + `VOXSING-G2P` + `TTS`)

**Level:** 🎛️ Moderate · **Signal Flow:** `TTS/TEXT → VOXSING-G2P → FORMANT → FX`

## Goal
Generate clean, distortion-free solo sopranos, choral pads, and robotic/expressive spoken phrases completely offline on device.

## Recipe
1. **Clean Lead Soprano (`VOX PRO`):** Load **`#18 VOX PRO`** (e.g., *VX Soprano Soloist* — calibrated headroom in v2.7+ with zero clipping). Set vibrato delay `260 ms` and subtle breathiness (`18%`).
2. **Singing Phrases (`VOXSING-G2P` #74):** Open **`DECK > OSC/ENGINE`**, enter a phrase in the **Offline TTS → VOXSING** box (backed by `OfflineTtsSynthesizer`), click **`SEND`**. Play chords on the keybed or sequence legato notes to sing the syllables in pitch.
3. **Articulation Tip:** Keep notes slightly overlapping (`gate_pct = 105%`) for natural vowel-to-vowel glides without glottal clicks.
4. **Vocal Double & Polish:** Insert `FORMANT` shifter gently (`+5%`), `CHORUS` (`22%`), and `PLATE` send (`28%`). Use `DE-ESSER` on `INS 2` if sibilants poke above `6 kHz`.

---
**Navigation:** [← 04 — Cinematic FM](04_CINEMATIC_FM_DUAL_SCENE.md) | [Cookbook Hub](INDEX.md) | [06 — Microtonal →](06_MICROTONAL_XENHARMONIC.md)
