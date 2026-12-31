# FrankenLucca V2

Clean-room, modular, **multi-instance** C11/C++17 synthesizer core (`Apache-2.0`).

- **Core License:** `Apache-2.0` (`LICENSE`, `THIRD_PARTY_NOTICES.md`)
- **Open-Core Companion Host:** `FrankenLucca Studio Pro` (Proprietary Commercial Android + Qualcomm QNN Hexagon HTP NPU / MediaTek NeuroPilot host, `org.frankenlucca.studiopro`)
- **Copyleft Policy:** **0% GPL / AGPL / LGPL** enforced by `tools/audit_zero_gpl.py`

## Highlights

- **48 orthogonal synthesis engines** (`fl_engine_vtable_t` ABI v2, 32 polyphonic voices, zero-malloc live switching): subtractive VA & Acid-303, 8-op DAG FM, TZFM-LPG, Chebyshev, ADAA1 West-Coast Wavefolder, Phase Distortion, additive 512, spectral wavetable/phase-vocoder/SMS/Wasserstein OT, wavelet packets, quantum wavepackets, physical modeling (piano, tine EP `FRODHES`, 2D FDTD plate, wind/bow, brass lip-reed, scanned ring, PHISEM, Port-Hamiltonian Duffing, Karplus-Strong waveguide), bioacoustic syrinx, 3D chaotic attractors, iterated circle/logistic maps, Gray–Scott reaction-diffusion, Mixtur-Trautonium subharmonics, 6-model electronic drums, 9-drawbar rotary organ, vocal/diphthong/LPC-bend/VOSIM-FOF, tape, modular, granular/glisson/textura/concatenative/pulsar, colored pitch-comb noise, bytebeat, Boids swarm, and latent neural morph.
- **960 audited factory presets** (`.rodata`, 20 × 48 engines across 8 categories) verified against **ITU-R BS.1770-4** Dual-Regime loudness, **True-Peak**, and **20-dim MFCC** diversity.
- **Master Stereo Zavalishin ZDF Filter Bus** (`FL_PARAM_FILTER_*`, 9 modes incl. 4-pole Ladder NR2 self-oscillation, TB-303 Diode, Sallen-Key LP/HP, and Oberheim SEM morph; bypassed by default).
- **8-Module Stereo FX Rack** (`DISPR`, `DYNEQ`, `TUBE RACK` ADAA1/2, `FEM 3D`, `SPFRZ`, `HTUNE` YIN F0, `AMBI-VBAP`, and `EBU R128 4× FIR True-Peak`).
- **1024-Step × 4-Track Polymetric Sequencer & `G3:GEN LAB`** (`libs/fl_seq`): Aksak, Bjorklund Euclidean (`FL-PAT v2`), Groove, Polyrhythm, Canon, ChordCond, **Neo-Riemannian / Tonnetz (`P`/`L`/`R`)**, Markov, bounded DOL-systems, logistic chaos, non-destructive `gen_editor`, CRC-32 `FLS2` TLV persistence, Scala `.scl`, and optional runtime `MTS-ESP` (`0BSD`).
- **Multi-Platform Hosts:** `CLAP 1.2.9` + `VST3` (`clap-wrapper`), fuel-metered `UserDspWasm` (`wasm3`), WebAssembly `/demo/` V2 (`apps/wasm_demo/`), Linux ARM64 RPi5/CM5 SBC (`apps/sbc_host/`), and **FrankenLucca Studio Pro** (Android + Hexagon HTP NPU).

## Documentation & Website

- **[User Manuals (`docs/manual/INDEX.md`)](docs/manual/INDEX.md)** — Quick Start, Synthesis & ZDF, Sequencer & Tuning, Studio Pro & NPU, and UserDspWasm / Developer guide.
- **[Auto-Generated Reference Catalog (`docs/reference/ENGINES_AND_PARAMS.md`)](docs/reference/ENGINES_AND_PARAMS.md)** — Exact engine, parameter, TLV tag, and preset tables (`python tools/gen_docs_catalog.py`).
- **[Static Website (`site/index.html`)](site/index.html)** — Zero-CDN GitHub Pages site with interactive engine & preset explorer (`site/data/catalog.json`).
- **[Academic References](docs/ACADEMIC_REFERENCES.md)** · **[Sequencer References](docs/SEQUENCER_ACADEMIC_REFERENCES.md)** · **[Master Plan](docs/V2_MASTER_PLAN.md)**.

## Build, Test & Audit

```powershell
# 1. Zero-GPL hygiene audit
python tools/audit_zero_gpl.py

# 2. Configure, build & test (CMake + CTest)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure

# 3. Regenerate reference catalog & website JSON
python tools/gen_docs_catalog.py
```
