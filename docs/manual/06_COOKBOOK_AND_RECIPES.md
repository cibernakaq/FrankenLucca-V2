# 06 — Cookbook & Musical Recipes

Five fast, practical recipes that showcase what **FrankenLucca V2** and **Studio Pro** do best—each takes under 3 minutes to dial in.

## Recipe 1: Dual-Engine Cross-Morph Ambient Pad
**Goal:** Evolving glass-to-atmosphere pad using `ENG A+B` and `SMAT 32×64`.
1. Set **Track 1** Engine A to **`VITALIS`** (Engine `5`) and Engine B to **`FBM-DRONE`** (Engine `54`).
2. Switch **Dual ZDF** routing to `PARALLEL` with Filter 1 on **SEM Morph** (`3.8 kHz`) and Filter 2 on **LP** (`1.2 kHz`).
3. Set `Engine Morph = 0.45`, `Voice Flavour = 0.35`, and route **`LFO2` (0.18 Hz Sine)** → `Morph` in **`SMAT 32×64`**.
4. Insert **`INS 1 = FEM 3D`** (`Mix 0.42`) and **`INS 2 = SPFRZ`** (`Mix 0.25`). Hold a minor-9 chord and hear the timbre breathe indefinitely.

## Recipe 2: 17-Trig Polyrhythmic Techno Groove
**Goal:** A 1-bar pattern that never sounds robotic across 4 bars.
1. Load **`MEMBRANE-DR`** (Engine `52`) on Track 1 (length `16`) and **`ACID-303`** (Engine `37`) on Track 2 (length `11` for instant polymeter).
2. In **`G3:GEN LAB`**, run **`FL-PAT v2`** on Track 1 and **`Aksak`** on Track 2.
3. Stamp **`2:2`** on off-beat snare accents, **`4:4`** on the bar-4 turnaround, and **`FILL`** on steps `13..16`.
4. During playback, tap **FILL** on the final beat of every phrase—then use **Export `.mid`** (`fl_midi_export_seq`) to drag the groove into your DAW.

## Recipe 3: Microtonal Sympathetic Sitar Raga
**Goal:** Shimmering organic drone tuned in pure ratios.
1. Load **`FLM2` Meta-Preset `#5` (`Sitar Jawari Raga`)** — pairs **`SYMP-SITAR`** (Engine `53`) with a `Markov` harmonic minor sequence.
2. Raise **`Jawari`** to `0.78` and **`SympMix`** to `0.85` for authentic curved-bridge harmonic bloom.
3. Switch tuning from `12-TET` to **`Just 5-Limit`** (`A4 = 440 Hz`) or drop in a custom **Scala `.scl`** file.
4. Use **Live Quad `Q3` (Cutoff)** and **Ribbon `MORPH`** to swell the sympathetic strings in real time.

## Recipe 4: Live 12-Encoder Raspberry Pi 5 Rig
**Goal:** Zero-mouse standalone stage performance.
1. Launch `fl_sbc_host` with ALSA RT (`64–128` frames @ `48 kHz`) and `DRM/KMS + GLES3` (`-DFL_V2_SBC_DRM_GLES=ON`).
2. Assign **`Q1..Q4`** mentally as your muscle memory: `MASTER`, `BPM`, `CUTOFF`, `RESO` stay live on **every** page.
3. Keep `E1..E8` on Page 1 (`OSC_MACROS`) during verses, tap **`SHIFT`** for `5×` fine sweeps, and flip Page 7 (`PRESETS`) for instant **A/B TLV** drops.

## Recipe 5: One-Click `FLM2` Meta-Preset Sound Design
**Goal:** Build and recall a complete song snapshot safely.
1. Dial your multi-track synth patch + `1024`-step pattern with Trig Conditions.
2. Press **`SNAP A`**, try a bold **`MUTATE`** pass (keeping `LOCK_PITCH` enabled), and flip **`CMP A/B`**.
3. Save as an **`FLM2`** bundle (`fl_meta_preset_save`): the entire core (`FLV2`) and sequence (`FLS2` v2) round-trip atomically with **IEEE CRC-32** tamper verification.

---
**Navigation:** [← Prev: 05 — UserDspWasm & Development](05_USER_DSP_WASM_AND_DEV.md) | [Hub](INDEX.md)
