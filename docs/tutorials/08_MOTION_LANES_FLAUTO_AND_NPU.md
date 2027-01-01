<!-- SPDX-License-Identifier: Apache-2.0 -->
# Tutorial 08 — Motion Lanes, `FL-AUTO`, `SMAT 40` & NPU Assist

Bring static patches to life using **16-step Motion Lanes**, **64-point `FL-AUTO` parameter capture**, **40-slot `SMAT` routing**, and optional hardware **NPU acceleration** in Studio Pro.

**Time:** ~10 minutes · **Level:** 🚀 Complex

## 1. Signal-Flow Overview

```mermaid
flowchart LR
    ML["Motion Lanes 1-2 (16-step)"] --> SMAT["SMAT 40 Matrix (+Slew)"]
    AL["FL-AUTO (64-pt BPM-synced)"] --> PRM["Macros / Filter / FX"]
    NPU["Hexagon QNN / NeuroPilot NPU"] --> XY["Latent X/Y Seqlock"]
    XY --> SMAT
    SMAT --> DSP["78 Orthogonal Engines + Dual ZDF"]
```

## 2. 16-Step Motion Lanes (`1–2`)

Motion Lanes are per-track, BPM-synced step LFOs (`-1.0..+1.0`) processed inside `fl_core_t*` with zero allocations:

1. Open **`DECK → MOD`** (or the **`MOTION LANES · 16-STEP`** card in Studio Pro).
2. Draw bars across steps `1..16`, or tap **`RAMP`**, **`SINE`**, or **`CLR`**.
3. Route **`MOTION 1`** or **`MOTION 2`** inside **`SMAT 40`** to **`CUTOFF`**, **`PITCH`**, **`MORPH`**, or **`FX MIX`** with optional asymmetric rise/fall slew (`ms`).

## 3. 64-Point `FL-AUTO` Automation Lane

`FL-AUTO` records live knob gestures into a looping 64-point lane with linear interpolation:

1. Open **`FL-AUTO · MACRO CAPTURE`** inside `DECK`.
2. Tap **`ARM REC`**, sweep a Macro knob, and tap **`STOP REC`** to engage looping playback.
3. Both **Motion Lanes 1–2** (`0x0010`) and **`FL-AUTO`** (`0x0011`) save inside the standard CRC-32 `FLV2` TLV snapshot — older patches without those tags continue loading cleanly.

## 4. `ARP 30` & Long-Press Stage Shortcuts

- Press **`ARP`** to open the full **30-mode Arpeggiator** directly on the portable `960×600` Core Display (`E1–E8` adjust Mode, Octaves, Division, Gate, Swing, Strum, Humanize, and 13-mode Chord Memory).
- Hold any mode key (`HOME`, `EDIT`, `ENV`, `LFO`, `FX`, `ARP`, `SEQ`, `FLT`, `PRST`, `SYS`) for **400 ms or longer** on Studio Pro to jump straight to its live quick action or overlay.

## 5. Active NPU Degradation Policy

On supported tablets (e.g., **Qualcomm QNN Hexagon HTP** or **MediaTek NeuroPilot**), Studio Pro streams latent morph coordinates `(X, Y)` through a lock-free C11 seqlock straight into `SMAT 40`. On devices without a supported NPU, the host automatically drops to GPU/CPU mode and shows an explicit status badge — Core audio timing is never blocked.

---
**Navigation:** [← 07 — Live Gen & `flmix://`](07_LIVE_GEN_WOTJA_AND_FLMIX.md) | [Tutorials Hub](INDEX.md)
