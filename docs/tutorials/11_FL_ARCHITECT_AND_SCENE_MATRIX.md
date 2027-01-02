<!-- SPDX-License-Identifier: Apache-2.0 -->
# Tutorial 11 — `GEN LAB PRO` (54), `FL-ARCHITECT` & `Scene Matrix 8×8`

**Level:** 🎛️ Moderate → 🚀 Complex · **Signal Flow:** `GEN 54 / ARCHITECT → SCENE 8×8 → SEQ 1024`

Explore FrankenLucca V2's complete persistent generative composition suite — now fully integrated into real-time `fl_seq_t` playback, `FLS2 v5` TLV persistence (`0x001Au` / `0x001Bu`), the `112`-page Core LCD, and Studio Pro `DECK`.

## 1. All 54 `GEN LAB PRO` Algorithms
Across **`SEQ > GENLAB 1..4`** and **`SEQ > GEN LIVE`**:
- **`0..30`:** Classic Euclidean, Bjorklund, Aksak, Polyrhythm, Tonnetz, Frontier & Academic generators.
- **`31..40` (Live Streams, `< 2 µs/step`):** `TURNG`, `BOUNC`, `CNSTL`, `SERIS`, `ANSWR`, `MORPH`, `AWAKE`, `QUAD`, `POLY`, and **`LABYRINTH`** (dual 8/16-bit bit-flipping shift register).
- **`41..53` (Classic / Math / Spatial):** `GRIDS`, `MARBL`, `TB3PO`, `CA 1D`, `CNTPT`, `SIEVE`, `MESSN`, `V-LDR`, `LIFE2`, `PENDL`, `BOIDS`, `RUNGL`, `GENET`.

Switch any track between **`PRINT`** (writes notes to `SEQ 1024`), **`LIVE`** (streams fresh notes on every step tick), and **`AUTO-S`** (continuous evolving accompaniment).

## 2. `FL-ARCHITECT` — 8-Track Macro Song Generator
1. Open **`SEQ > ARCHITCT`** or **`DECK > V2.8/V2.9 PRO`**.
2. Pick one of **15 musical styles** (`AUTUMN` .. `WILD`), choose a meter (`4/4`, `POLY 3/4/5/7`, `AKSAK`, `AMB ENO`), set bar count (`8..64`), and tap **`GEN 8T`**.
3. **Non-Destructive `SWAP`:** Toggle `SWAP` to A/B a completely fresh 8-track draft without overwriting your current arrangement.
4. **Per-Track `CMT` & `UNDO`:** Commit winning tracks (`1B..64B`) into `SEQ 1024` while keeping a real 64-step `UNDO` snapshot per track (`fl_seq_architect_commit` / `undo`).
5. **SPEAC + ITPRA Tension Arc:** Automatically progresses across *Statement → Extension → Antecedent → Climax → Consequent* on bar boundaries.

## 3. Persistent `Scene Matrix 8×8` (TLV `0x001Bu`)
- Every cell (`row = T1..T8`, `col = S1..S8`) stores its clip seed, bar length (`1..16`), mute mask, and follow action (`LOOP`, `NEXT`, `PREV`, `RAND`, `STOP`).
- Tap an empty cell (or long-press) to toggle population; tap a populated cell to **queue a bar-quantized launch**; tap **`R1..R8 GO`** to advance an individual track cleanly across its populated scenes.
- Saved automatically inside `FLS2 v5` alongside patterns and `FL-ARCHITECT` state.

---
**Navigation:** [← 10 — SYNTH-DSL & Organic Mod](10_SYNTH_DSL_AND_ORGANIC_MOD.md) | [Tutorials Hub](INDEX.md) | [12 — RTNeural & Signalsmith DSP →](12_RTNEURAL_AND_SIGNALSMITH_DSP.md)
