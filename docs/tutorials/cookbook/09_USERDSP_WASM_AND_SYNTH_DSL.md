<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 09 — UserDSP WASM (C11 / Faust / PlugData) & `SYNTH-DSL` Scripting

**Level:** 🚀 Complex · **Signal Flow:** `CODE → WASM3 / DSL VM → CORE TRACK → FX`

## Goal
Write custom synthesis chips in C11, Faust, or PlugData (Pure Data) and live-patch bounded audio graphs with `SYNTH-DSL`—zero compiler needed on tablet.

## Recipe A — `SYNTH-DSL` Live Audio Graph
1. Open **`SYS > SYNTHDSL`** on the Core LCD or **`DECK > TOOLS > DSL Script`** in Studio Pro.
2. Enter a bounded graph (`<= 32` nodes, zero heap):
   ```text
   CONST 2.0
   SAW 1.0
   FOLD 0.65
   LPF 0.32 0.45
   TANH 0.8
   OUT
   ```
3. Press **`COMPILE & APPLY`**. Core evaluates via `fl_core_eval_synth_dsl()` and prints exact node count or syntax feedback.

## Recipe B — Sandboxed `UserDspWasm`
1. Compile C11 (`tools/dsp2felucca.py`), Faust (`faust2wasm`), or PlugData (`hvcc`) into `.wasm` + `.json`.
2. Load onto any track using engine **`#72 USER-DSP`** (28 pre-built 3-ABI chips ship in `assets/dsp/`).
3. `wasm3` executes inside a **fuel-metered, memory-capped sandbox** (Law #7) with zero host crash risk.

---
**Navigation:** [← 08 — Wave Sequencing](08_WSEQ_POLYRHYTHM_MOTION.md) | [Cookbook Hub](INDEX.md) | [10 — NPU Hexagon Forge →](10_NPU_HEXAGON_FORGE.md)
