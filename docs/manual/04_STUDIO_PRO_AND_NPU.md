# 04 — Studio Pro (`WS` + `DECK`) & Active On-Device NPU

**FrankenLucca Studio Pro** (`org.frankenlucca.studiopro`) is the commercial Android tablet cockpit driving the exact same `Apache-2.0` `FrankenLucca V2` core over a hardened typed JNI boundary — zero synthesis DSP in Kotlin, zero legacy framebuffer, and zero `ED_CRV` SysEx bridge.

![FrankenLucca Studio Pro WS Faceplate on OPD2514](assets/studio_pro_ws.png)

## 1. Two Dedicated Surfaces (`≡ CONTROLS | WS | DECK`)

The top bar exposes **only** `≡ CONTROLS`, **`WS`**, and **`DECK`** alongside status badges (`NPU`, `LUFS`, **`VuHealthPill` `L|R` + `C%/R%`**, `MIDI`, `1x/0.25x/JOIN/STEP-1`, theme, `LIVE` lock, `LT/DK`).

- **`WS` Mode (Stage / Live):** Zero-scroll hardware-emulation control surface over the top-pinned `16:10` Core Display (`960×600`, `11 Groups × 53 Pages`).
  - **Left Wing:** `MASTER/BPM`, `CUTOFF/RESO`, **`ENV REL/FX MIX`**, compact `3×3` decoupled mode matrix (`EDIT/ENV/LFO`, `FX/ARP/SEQ`, `FLT/SAVE/SYS`), `MOD/ZDF/SCL`, and `RST/OCT-/OCT+`.
  - **Customizable `56 dp` OLED Side Rails:** Long-press any of the 10 rail keys to rebind across **17 actions** (`PG-`, `PG+`, `PR-`, `PR+`, `FAV`, `XYZ`, `MUTE`, `CLICK`, `CMP`, `VOC`, `NAV`, `MUT`, `UNDO`, `RST`, `ARP`, `REC`, `MAN`).
  - **3-Tab Under-LCD Encoder Bay:** Switch directly between **`CONTEXT`** (active Core page `E1..E8`), **`DEEP`** (8 sculpting params), and **`MACROS`** (`CC 56..63` with live mod rings). Supports `1x`, `0.25x`, `JOIN`, **`STEP-1`**, and 2-finger fine drag.
  - **Right Wing:** `< | ENG | >` selector (tap = 8-family picker, long-press = `EDIT › ENG DEEP`), `T1..T8` bank toggle, compact unlit-at-idle `LATCH/TAP`, `MUTATE/UNDO`, `HOME/NPU`, color-coded `▶/❚❚` + `■` + `FILL` + `●REC`, `PRST/● PANIC`, **`Q1..Q4`** quick-recall snapshots (tap = recall, long-press = capture) + `MAN`, `DECK`, `HIDE KB`, and 6 PlayBay switches.
  - **`SAVE > 72 PHR` Preview:** Selecting a phrase highlights its card without overwriting the sequencer. `PLAY/PAUSE` and `STOP` audition/restore non-destructively; **`LOAD -> SEQ`** commits.
  - **`HOME > PARTS` & `PARTS 2`:** 7 play modes (`MONO`, `LAYER`, `SPLIT`, `R-RBN`, `RND-R`, `XFADE`, `DUEL`), draggable `C1..C7` split slider, and per-track power (`MIN 1 ON`), MIDI Ch, Octave (`-2..+2`), and Key Range (`Lo..Hi`).
- **`DECK` Mode (Deep Sound Design):** Rich interactive signal-flow cockpit (7 tabs) over thin JNI.

## 2. Expressive 6-Mode PlayBay

- **6 Play Surfaces:** `KEYS`, `2ROW`, **`PADS`** (`4×4` RGB with **`SCALE`, `DRUM` [Note Repeat + HH Choke], `SMPL`, `FX` [MOM/LATCH + CLR FX], `ARP`, `WP`**), `SKIFF`, `ISO`, and `XYZ`.

## 3. Active On-Device NPU Acceleration

A single lifecycle-aware `LiteRtRuntimeManager` (`onTrimMemory()` safe) drives continuous latent timbre control and Forge synthesis on **Qualcomm QNN Hexagon HTP NPU** (`SM8850P` / `OPD2514`) and **MediaTek NeuroPilot APU**, with clean GPU/CPU fallback when unavailable.

## 4. Side-by-Side Coexistence

`applicationId = org.frankenlucca.studiopro` installs alongside **FrankenLucca Studio V1** (`org.frankenlucca.studio`) without overwriting V1 folders.

---
**Navigation:** [← Prev: 03 — Sequencer, GEN LAB & Tuning](03_SEQUENCER_GENLAB_TUNING.md) | [Hub](INDEX.md) | [Next: 05 — UserDspWasm & Development →](05_USER_DSP_WASM_AND_DEV.md)
