<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 10 — On-Device NPU Hexagon Forge (`RAVE`, `Basic Pitch`, `Groove`)

**Level:** 🚀 Complex · **Signal Flow:** `AUDIO/PROMPT → HEXAGON HTP NPU → TIMBRE / MIDI`

## Goal
Run sub-4 ms neural inference directly on Qualcomm QNN Hexagon HTP (`OPD2514` / `SM8850P`) or MediaTek NeuroPilot with automatic GPU/CPU fallback.

## Recipe
1. **Verify Silicon (`DECK > NPU FORGE`):** Tap **`PROBE SILICON`** (runs `probe_int8.tflite`). Confirm badge reads **`HEXAGON HTP NPU ACTIVE`** (or graceful **`GPU/CPU MODE`**).
2. **Timbre Companion (`HexagonAiCompanion`):** Trigger **`TIMBRE COMPANION`** to generate coherent macro offsets anchored to your active engine.
3. **Neural Tone (`RaveNeuralBridge`):** Apply **`RAVE NEURAL TONE`** (`rave_tiny_int8.tflite`) to morph timbral color cleanly off the real-time audio thread.
4. **Audio-to-MIDI (`BasicPitchRunner` + `AudioToMidiPyin`):** Capture hummed melodies or guitar riffs and transcribe notes directly into `SEQ 1024` (using bundled `basic_pitch.tflite`, Apache-2.0).
5. **Symbolic Groove (`SymbolicGrooveBridge`):** Generate velocity-aware drum/bass grooves on-device (`symbolic_groove_int8.tflite`) and commit straight to `T1..T8`.

---
**Navigation:** [← 09 — UserDSP & SYNTH-DSL](09_USERDSP_WASM_AND_SYNTH_DSL.md) | [Cookbook Hub](INDEX.md) | [11 — Macro Composition →](11_MACRO_ARRANGER_AND_ARCHITECT.md)
