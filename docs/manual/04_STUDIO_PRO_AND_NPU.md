# 04 — FrankenLucca Studio Pro & On-Device NPU

[← Sequencer & Tuning](03_SEQUENCER_GENLAB_TUNING.md) | [Hub](INDEX.md) | [Next: UserDspWasm & Dev →](05_USER_DSP_WASM_AND_DEV.md)

**FrankenLucca Studio Pro** (`org.frankenlucca.studiopro`) is the commercial Android MVVM workstation host for **FrankenLucca V2**. It installs safely side-by-side with V1 (`org.frankenlucca.studio`) and drives the C core directly through typed JNI handles over `fl_core_t*`.

## Deck Layout (5 Tabs)

| Tab | Key Controls |
|---|---|
| **Perform** | Flagship strip (`‹`/`›` presets, **A/B TLV Compare**, `ZDF ON/BYPASS` pill, engine badge jump), 8 **Live Mod Rings**, non-return Mod Wheel, elastic Pitch Strip, and 4×8 **Isomorphic Pad Grid** |
| **Seq & Gen** | 1024-step sequencer grid, `G3:GEN LAB` generator cards, non-destructive editor chips, `FLS2` TLV check, and **Microtuning** `.scl` editor |
| **Mod / MSEG** | **Zavalishin ZDF Master Filter** (interactive 2D frequency-response canvas, 9 mode chips, Cutoff/Reso/Drive/Morph + MIDI Learn), **Touch MSEG** DADSR/FX editor, and 8 Mod Rings |
| **Presets** | Full 640-preset browser with instant search, 8 category filters, 32-engine selector, and live `FLV2` TLV round-trip verification |
| **NPU & Forge** | Silicon status badge, **NPU Assist** toggle & blend slider, 10× live inference benchmark, and ITU-R BS.1770-4 loudness readout |

## Active Hardware NPU Acceleration

A single process-wide `LiteRtRuntimeManager` manages LiteRT compilation and releases resources cleanly on `onTrimMemory()`:

- **Qualcomm QNN Hexagon HTP NPU** (e.g., `SM8850P` / `OPD2514`) via isolated per-vendor dispatch symlinks.
- **MediaTek NeuroPilot APU** on supported MediaTek tablets.
- **Graceful Fallback:** Devices without an active NPU run cleanly on GPU/CPU and display **`NPU UNAVAILABLE — GPU/CPU MODE`**.

## Touch Ergonomics & Shortcuts

- **Live Mod Rings:** Drag vertically for precision control; **double-tap** any ring to snap back to `50%`; tap its label (`M1..M8`) to arm **MIDI Learn**.
- **A/B Snapshot Compare:** Tap **Copy A→B** to capture your starting patch as a real native TLV snapshot, tweak freely, then tap the **Slot A / B** badge to flip instantaneously.
- **Interactive ZDF Canvas:** Drag horizontally for log cutoff (`20 Hz..20 kHz`) and vertically for resonance (`0..100%`).
- **Light & Dark Themes:** Toggle immediately from the top bar using 100% semantic theme tokens.

[← Sequencer & Tuning](03_SEQUENCER_GENLAB_TUNING.md) | [Hub](INDEX.md) | [Next: UserDspWasm & Dev →](05_USER_DSP_WASM_AND_DEV.md)
