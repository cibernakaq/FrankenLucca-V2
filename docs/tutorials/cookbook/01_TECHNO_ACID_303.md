<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 01 — Acid / Techno (`VA PRO` + `LABYRINTH` + `SCENE 8×8`)

**Level:** 🌱 Simple → 🎛️ Moderate · **Signal Flow:** `SEQ → ENG → ZDF → FX → SCENE`

## Goal
Build a hypnotic 136 BPM Acid/Techno groove with evolving filter bites, bit-flipped `LABYRINTH` percussion, and instant `8×8` Scene drops.

## Recipe
1. **Kick & Sub (`T1`):** Load engine **`#75 X0X-KIT`** (or `DRUMSYN`). Sequence a straight 4-on-the-floor 16-step line with `FL_TRIG_FILL` offbeat hats.
2. **Acid Line (`T2`):** Load **`#37 ACID-303`**, route to Dual ZDF `SERIES` LP24, resonance `68%`, cutoff `420 Hz`, envelope mod `+45%`. Add alternating `micro_ticks = -4 / +8` and `swing = 0.18`.
3. **Chaotic Top-Line (`T3`):** Select **`#78 LABYRINTH`** (`v2.8.0` persistent dual-LFSR). Start with `bits_a = 8`, `corrupt = 0.15`, `freeze = OFF` so motifs mutate gently each bar; hit `FREEZE` on the drop.
4. **Insert FX:** Place **`MICRO-LOOP` (#61)** on `INS 1` (beat-repeat glitch on fills) and **`NN-PREAMP` (`RTNeural`)** on `T2` (`drive = 0.35`, `mix = 0.40`).
5. **Live Arrangement (`SEQ > SCENE8x8`):** Populate Columns `1..4` (`INTRO`, `BUILD`, `ACID DROP`, `BREAK`), launch rows quantized on bar boundaries.

## Performance Tip
Bind `Q1..Q4` Live Quad encoders to `T2` Cutoff, `T2` Resonance, `T3` Corrupt, and `INS 1` Micro-Loop Mix. Keep master True-Peak `<= -1.0 dBTP`.

---
**Navigation:** [← Cookbook Hub](INDEX.md) | [02 — Generative Ambient →](02_GENERATIVE_AMBIENT.md)
