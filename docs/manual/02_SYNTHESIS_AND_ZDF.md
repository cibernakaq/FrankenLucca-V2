# 02 — Synthesis Engines, Master ZDF & FX Rack

[← Quick Start](01_QUICK_START.md) | [Hub](INDEX.md) | [Next: Sequencer & Tuning →](03_SEQUENCER_GENLAB_TUNING.md)

Every instance of **FrankenLucca V2** runs **32 polyphonic voices** with click-free stealing, MPE expression, portamento, and zero-malloc live switching across **48 distinct synthesis engines**.

## Synthesis Families at a Glance

| Family | Engines | Best For |
|---|---|---|
| **Virtual Analog & Subtractive** | `PolyBLEP`, `VA PRO`, `SUBHARM`, `ACID-303` | Punchy basses, squelchy diode lines, lush pads, Trautonium drones |
| **FM, Phase & Waveshaping** | `HYPER8`, `TZFM-LPG`, `CHEBYSHEV`, `PHASE-DIST`, `WAVEFOLD-W` | Bells, West-Coast wavefolding, CZ phase distortion, harmonic sculpting |
| **Spectral, Additive & Wavelet** | `VITALIS`, `ADDITIVE-512`, `QUANTUM`, `WAVELET`, `PHASE-VOC`, `SPECTRA-SMS`, `WASSERSTEIN` | Evolving choirs, glass textures, optimal-transport morphs |
| **Physical Modeling** | `COLLIDE-NL`, `PIANO-PM`, `PLATE-2D`, `WIND-BOW`, `BRASS-LIP`, `SCANNED`, `PHISEM`, `PORT-HAM`, `WGUIDE-K`, `FRODHES` | Acoustic & tine pianos, strings, plates, horns, bowed strings, shakers |
| **Bioacoustic, Vocal & Neural** | `VOX PRO`, `LYRIC-VOX`, `LPC-BEND`, `VOSIM-FOF`, `FAUNA`, `RAVE-AI` | Diphthongs, VOSIM/FOF formants, circuit-bent speech, syrinx, latent morphing |
| **Granular, Tape & Chaotic** | `SEEDS`, `TAPE-TRON`, `MOSAIC`, `GENDYN`, `GLISSON`, `TEXTURA`, `NOISE-PRO`, `SWARM-3D`, `ATTRACTOR`, `ITER-MOD`, `MORPHO-RD`, `BYTEBEAT` | Glisson clouds, velvet textures, colored pitch-comb noise, bitwise synths, chaos |
| **Modular, Drums & Organ** | `MODULAR-X`, `DRUM-SYN`, `DRAWBAR-R` | Patchable voices, kicks/hats/claps, B3 rotary organ |

See the complete auto-generated table in [ENGINES_AND_PARAMS.md](../reference/ENGINES_AND_PARAMS.md).

## Master Stereo Zavalishin ZDF Filter Bus

Insert a zero-delay feedback virtual-analog filter across the summed stereo voice bus (`FL_PARAM_FILTER_ENABLED`). By default it stays **BYPASS** so factory presets play untouched; flip it **ON** anytime to sculpt any engine.

- **9 topologies:** `SVF LP`, `SVF BP`, `SVF HP`, `Notch`, `Ladder 4P` (NR2 self-oscillating), `Diode 303`, `SK LP`, `SK HP`, and `SEM Morph`.
- **Controls:** Cutoff (`20..20,000 Hz`), Resonance (`0..100%`), Drive (`1.0..4.0×`), and SEM Morph (`LP → Notch → HP`).

## Modulation & Stereo FX Rack

- **8 Macros (`M1..M8`):** Engine-specific expressive controls mapped identically across DAW, Android, and Web.
- **Envelopes & LFOs:** Per-voice DADSR amp/mod envelopes, multi-node **MSEG**, dual LFOs, and the **SMAT** modulation matrix.
- **8-Module FX Rack (`FX_TYPE 0..7`):** `DISPR`, `DYNEQ`, `TUBE RACK` (ADAA1/2), `FEM 3D`, `SPFRZ`, `HTUNE` (YIN F0), `AMBI-VBAP`, and master `EBU R128 4× True-Peak` metering.

## Try This Right Now

1. Select engine **16 (`TZFM-LPG`)** and play a staccato bass line on C2.
2. Turn **ZDF ON**, pick **Diode 303**, sweep Cutoff around `450–1200 Hz`, and raise Drive to `2.2×`.
3. Double-tap any Macro ring in Studio Pro to snap it cleanly back to `50%`.

[← Quick Start](01_QUICK_START.md) | [Hub](INDEX.md) | [Next: Sequencer & Tuning →](03_SEQUENCER_GENLAB_TUNING.md)
