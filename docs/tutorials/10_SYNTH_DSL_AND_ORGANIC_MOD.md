<!-- SPDX-License-Identifier: Apache-2.0 -->
# Tutorial 10 — `SYNTH-DSL` Live Coding & Organic Modulation (`TIDE 1–3` / `SWARM 8`)

**Level:** 🚀 Complex · **Signal Flow:** `DSL / TIDE / SWARM → SMAT 39×64 → ENG → ZDF`

This guide shows how to live-patch bounded float32 audio graphs with **`SYNTH-DSL`** and animate patches with non-repeating **`TIDE 1–3`** (Sprott RK4 chaotic attractors) and **`SWARM 8`** (Hurwitz golden-ratio LFOs).

## 1. Bounded `SYNTH-DSL` Audio Graphs
`fl_synth_dsl.c` compiles up to **32 deterministic nodes** with zero heap allocation and zero crash risk:
- **Opcodes:** `CONST`, `SIN`, `SAW`, `TRI`, `NOISE`, `ADD`, `MUL`, `LPF`, `FOLD`, `TANH`, `OUT`.
- Open **`SYS > SYNTHDSL`** on the Core LCD or **`DECK > TOOLS > DSL`** in Studio Pro (`DslScriptDeckCard`).
- Pick a quick-load chip (`Fold Lead`, `FM Bell`, `Acid Noise`, `Sub Drone`) or edit your own graph:
  ```text
  SAW 0 0 1.0 0.0
  FOLD 0 0 3.2 0.0
  LPF 1 0 0.28 0.0
  TANH 2 0 1.4 0.0
  OUT 3 0 0 0
  ```
- Press **`COMPILE & APPLY`**. Core validates every opcode via `fl_core_eval_synth_dsl()` and prints exact node count or line-level error feedback.

## 2. Sprott Chaotic Attractors (`TIDE 1–3`)
Each track embeds three independent Sprott (1997/2000) jerk attractors integrated via **RK4** (`x''' + 0.6x'' + x' = |x| - 1`, bipolar `x / 1.85`), persisted in **TLV `0x0019u`**:
- Route **`FL_MOD_SRC_TIDE1..3`** (indices `35..37`) in **`SMAT 39×64`** to cutoff, wavefolder drive, or stereo pan.
- Adjust rates on **`LFO > TIDE 1-3`** (`0.05..2.5 Hz`). Unlike standard LFOs, `TIDE` breathes organically without mechanical looping.

## 3. Golden-Ratio Anti-Sync Voices (`SWARM 8`)
**`FL_MOD_SRC_SWARM`** (index `38`) drives 8 oscillators spaced by the Hurwitz golden ratio **φ = 1.61803399**. Every polyphonic voice receives its own uncorrelated phase (`swarm_out[voice_idx & 7]`) so thick pads shimmer without phasing spikes.

## 4. Full 6-Bit `SMAT` Routing (`v2.9.0`)
`FL_RT_EVENT_SMAT_SLOT_EX` carries full **6-bit `src` (0..63), 6-bit `dst` (0..63), and 6-bit `via` (0..63)** over `fl_rt_event_t.aux` — so `VOICE_ID` (32), `MOTION 3/4` (33–34), `TIDE 1–3` (35–37), and `SWARM` (38) work as **both** source and `VIA` depth multiplier with zero truncation.

---
**Navigation:** [← Tutorials Hub](INDEX.md) | [11 — FL-ARCHITECT & Scene Matrix →](11_FL_ARCHITECT_AND_SCENE_MATRIX.md)
