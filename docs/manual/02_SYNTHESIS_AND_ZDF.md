# 02 — Synthesis, 8-Track Workstation & Master ZDF

**FrankenLucca V2** delivers **73 orthogonal clean-room synthesis engines**, **1,504 audited factory presets**, and **59 studio FX** inside an **8-track multitimbral (`T1..T8`)** engine with `0%` idle DSP overhead. Every engine publishes its exact family and 8 macro labels from `.rodata` (`fl_engine_meta.c`).

## 1. The 73 Engines by Family

| Family | Count | Engines |
|---|---:|---|
| **Dual-Scene Hybrid** | 1 | `TIDAL-DS` (12-osc Dual-Scene, 16 procedural wavetables, stereo HIIR 2×, 11 ZDF filters, 8 ADAA2 shapers, Thiran KS, clean `AUDIN`) |
| **VA & Acid** | 6 | `POLYBLEP`, `VA PRO`, `SUBHARM`, `ACID-303`, `SUPERSAW-7`, `CHORD-MEM` |
| **FM & Wavefold** | 6 | `HYPER8` (8-op DAG), `MODULAR-X`, `TZFM-LPG`, `CHEBYSHEV`, `PHASE-DIST`, `WAVEFOLD-W` |
| **Spectral & OT** | 9 | `VITALIS` (PADsynth), `ADDITIVE-512`, `QUANTUM`, `WAVELET`, `PHASE-VOC`, `SPECTRA-SMS`, `WASSERSTEIN`, `TERRAIN-2D`, `VECTOR-4P` |
| **Physical** | 13 | `COLLIDE-NL`, `PIANO-PM`, `PLATE-2D`, `WIND-BOW`, `BRASS-LIP`, `SCANNED`, `PHISEM`, `PORT-HAM`, `WGUIDE-K`, `FRODHES`, `MODAL-BAR`, `MEMBRANE-DR`, `SYMP-SITAR` |
| **Vocal & Bio** | 6 | `VOX PRO`, `RAVE-AI`, `FAUNA`, `LYRIC-VOX`, `LPC-BEND`, `VOSIM-FOF` |
| **Granular & Chaos** | 14 | `SEEDS`, `TAPE-TRON`, `MOSAIC`, `GENDYN`, `PULSAR`, `SWARM-3D`, `ATTRACTOR`, `MORPHO-RD`, `BYTEBEAT`, `GLISSON`, `ITER-MOD`, `TEXTURA`, `NOISE-PRO`, `FBM-DRONE` |
| **Drums & Organ** | 2 | `DRUM-SYN` (6 electronic drum models), `DRAWBAR-R` (9-drawbar tonewheel + rotary) |

> Check exact IDs, slugs, and preset counts in the auto-generated [Engines & Parameters Catalog](../reference/ENGINES_AND_PARAMS.md).

## 2. Workstation Voice Architecture (`T1..T8`)

- **Zero-Idle Multitimbral:** Disabled tracks consume zero DSP cycles. Route tracks by MIDI channel or keyboard split/layer zones.
- **Seamless Sound Switching (`SSS`):** Switching presets allows ringing tails from the previous patch to decay cleanly without clicks or abrupt voice cuts.
- **Dual-Engine Cross-Morph (`ENG A+B`):** Blend any two engines simultaneously inside a single track using `Engine B` and `Engine Morph`.
- **Voice `FLAVOUR`:** Subtle per-voice analog drift, tuning spread, and harmonic offset for organic ensemble width.

## 3. Dual ZDF Filter Bus, 3 Insert FX & Master True-Peak Limiter

Every track feeds a configurable **Dual Zavalishin ZDF Filter** (`SERIES`, `PARALLEL`, `FLT1`, or `SPLIT`) supporting **9 topologies** (Ladder 4P NR2, TB-303 Diode, Korg-35 Sallen-Key LP/HP, and Oberheim SEM SVF Morph).

Behind the filter sit **3 insert slots (`INS 1..3`)** drawn from **59 stereo FX processors** (plus **3 global Send/Return buses** and **16 momentary Live Punch-In FX**):

| FX | Named Controls (`P0 / P1 / P2`) | Role |
|---|---|---|
| `DISPR` | `Freq / Pinch / Stages` | Dispersive allpass phase shifter |
| `DYNEQ` | `Depth / Freq / Sharp` | Dynamic spectral resonance equalizer |
| `TUBE RACK` | `Model / Drive / Bias` | ADAA1 anti-aliased tube saturation |
| `FEM 3D` | `Size / Damp / Bright` | 3D cavity modal reverb |
| `SPFRZ` | `Freeze / Blur / Tilt` | Spectral freeze & ambient wash |
| `HTUNE` | `Speed / Depth / Formant` | Pitch/formant harmonic shimmer |
| `AMBI-VBAP` | `Azimuth / Elev / Spread` | Spatial Ambisonic/VBAP panner |

The master output passes through a zero-latency **ITU-R BS.1770-4 `4×` FIR True-Peak Limiter** (default ceiling `-1.0 dBTP`, bit-transparent unity below threshold).

## 4. `SMAT 40`, Smart `MUTATE` & Compare `A/B`

- **`SMAT 40` Modulation Matrix:** 40 routings per track with selectable response curves, unipolar/bipolar polarity, `VIA` sidechain modulator, bypass switch, and live visual offsets on rotary encoder rings.
- **Smart `MUTATE` + 4-Step `UNDO`:** Explore controlled variations across 8 parameter groups (`OSC`, `FLT`, `ENV`, `MOD`, `FX`, `ARP`, `DEEP`, `SPACE`) with guardrails (`KEEP_PLAYABLE`, `LOCK_PITCH`, `LOCK_FX`).
- **Compare `A/B`:** Snapshot any sound (`SNAP A`), sculpt boldly, and flip instantaneously (`CMP A/B`).

## Try This Right Now

1. Select `TERRAIN-2D` (Engine `48`) as **Engine A** and `FBM-DRONE` (Engine `54`) as **Engine B**.
2. Set `Engine Morph` to `0.50` and raise `Voice Flavour` to `0.30`.
3. Route `LFO1` to `Morph` in `SMAT 40` and dial `INS 1` to `FEM 3D`.

---
**Navigation:** [← Prev: 01 — Quick Start](01_QUICK_START.md) | [Hub](INDEX.md) | [Next: 03 — Sequencer, GEN LAB & Tuning →](03_SEQUENCER_GENLAB_TUNING.md)
