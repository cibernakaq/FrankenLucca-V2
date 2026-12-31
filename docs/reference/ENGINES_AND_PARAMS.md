# FrankenLucca V2 — Engines, Parameters & Preset Reference

> Auto-generated from C sources by `tools/gen_docs_catalog.py`. Do not edit manually.

- **Registered Engines:** `48`
- **Typed Core Parameters (`fl_param_id_t`):** `36`
- **Factory Presets (`.rodata`):** `960`

## Synthesis Engines

| ID | Slug | Display Name | Family | Presets | Architecture |
|---:|---|---|---|---:|---|
| 0 | `fl.polyblep.smoke` | **PolyBLEP Smoke** | VA & Acid | 20 | Clean-room Apache-2.0 synthesis engine. |
| 1 | `fl.vapro` | **VA PRO** | VA & Acid | 20 | Clean-room Apache-2.0 synthesis engine. |
| 2 | `fl.collide_nl` | **COLLIDE-NL** | Physical | 20 | Clean-room Apache-2.0 synthesis engine. |
| 3 | `fl.seeds` | **SEEDS** | Granular & Chaos | 20 | Clean-room Apache-2.0 synthesis engine. |
| 4 | `fl.hyper8` | **HYPER8** | FM & Wavefold | 20 | Clean-room Apache-2.0 synthesis engine. |
| 5 | `fl.vitalis` | **VITALIS** | Spectral & OT | 20 | Clean-room Apache-2.0 synthesis engine. |
| 6 | `fl.tapetron` | **TAPE-TRON** | Granular & Chaos | 20 | Clean-room Apache-2.0 synthesis engine. |
| 7 | `fl.add512` | **ADDITIVE-512** | Spectral & OT | 20 | Clean-room Apache-2.0 synthesis engine. |
| 8 | `fl.modularx` | **MODULAR-X** | FM & Wavefold | 20 | Clean-room Apache-2.0 synthesis engine. |
| 9 | `fl.voxpro` | **VOX PRO** | Vocal & Bio | 20 | Clean-room Apache-2.0 synthesis engine. |
| 10 | `fl.mosaic` | **MOSAIC** | Granular & Chaos | 20 | Clean-room Apache-2.0 synthesis engine. |
| 11 | `fl.rave_ai` | **RAVE-AI** | Vocal & Bio | 20 | Clean-room Apache-2.0 synthesis engine. |
| 12 | `fl.gendyn` | **GENDYN** | Granular & Chaos | 20 | Clean-room Apache-2.0 synthesis engine. |
| 13 | `fl.piano_pm` | **PIANO-PM** | Physical | 20 | Clean-room Apache-2.0 synthesis engine. |
| 14 | `fl.plate_2d` | **PLATE-2D** | Physical | 20 | Clean-room Apache-2.0 synthesis engine. |
| 15 | `fl.wind_bow` | **WIND-BOW** | Physical | 20 | Clean-room Apache-2.0 synthesis engine. |
| 16 | `tzfm_lpg` | **TZFM-LPG** | FM & Wavefold | 20 | Through-zero linear FM with dual-RC vactrol Sallen-Key lowpass gate. |
| 17 | `pulsar` | **PULSAR** | Granular & Chaos | 20 | Roads pulsar formant synthesis with burst masking and stereo alternation. |
| 18 | `brass_lip` | **BRASS-LIP** | Physical | 20 | Coupled 2D lip-reed brass waveguide with bore reflection & mute filter. |
| 19 | `swarm3d` | **SWARM-3D** | Granular & Chaos | 20 | 8-agent 3D Boids flocking micro-swarm with Doppler & SEM morphing. |
| 20 | `scanned` | **SCANNED** | Physical | 20 | 64-mass damped ring scanned synthesis with cubic Hermite stereo scan. |
| 21 | `chebyshev` | **CHEBYSHEV** | FM & Wavefold | 20 | 8-order Chebyshev polynomial waveshaper with Nyquist partial fade. |
| 22 | `phisem` | **PHISEM** | Physical | 20 | Stochastic Poisson particle collision synth with 4-mode passive cavities. |
| 23 | `quantum` | **QUANTUM** | Spectral & OT | 20 | 12-eigenstate 1D quantum wavepacket synth across 4 potential wells. |
| 24 | `fauna` | **FAUNA** | Vocal & Bio | 20 | Bioacoustic coupled syrinx oscillator & trachea/beak formant filter. |
| 25 | `wavelet` | **WAVELET** | Spectral & OT | 20 | 4-scale Morlet/Gabor multi-resolution wavelet packet synthesizer. |
| 26 | `attractor` | **ATTRACTOR** | Granular & Chaos | 20 | RK4 3D chaotic attractor ODEs (Lorenz, Rossler, Chua, Halvorsen). |
| 27 | `port_ham` | **PORT-HAM** | Physical | 20 | Symplectic Stormer-Verlet Port-Hamiltonian Duffing resonator. |
| 28 | `morpho_rd` | **MORPHO-RD** | Granular & Chaos | 20 | 1D Gray-Scott reaction-diffusion PDE ring scanned at audio rate. |
| 29 | `subharm` | **SUBHARM** | VA & Acid | 20 | Mixtur-Trautonium 4-voice integer subharmonic divider bank. |
| 30 | `drum_syn` | **DRUM-SYN** | Drums & Organ | 20 | 6-model electronic drum synth (kick, FM tom, hat, clap, rim, impact). |
| 31 | `drawbar_r` | **DRAWBAR-R** | Drums & Organ | 20 | 9-drawbar tonewheel organ with key-click, percussion & Doppler rotary. |
| 32 | `lyric_vox` | **LYRIC-VOX** | Vocal & Bio | 20 | 3-formant diphthong vocal tract with LF glottal pulse & consonant onset. |
| 33 | `lpc_bend` | **LPC-BEND** | Vocal & Bio | 20 | Schur-Cohn stable 4-stage all-pole lattice LPC circuit-bender. |
| 34 | `phase_voc` | **PHASE-VOC** | Spectral & OT | 20 | Phase-coherent 12-bin spectral vocoder oscillator with stretch & smear. |
| 35 | `spectra_sms` | **SPECTRA-SMS** | Spectral & OT | 20 | Deterministic sinusoidal tracks + filtered stochastic residual (SMS). |
| 36 | `wasserstein` | **WASSERSTEIN** | Spectral & OT | 20 | 1D Optimal Transport (W2 barycenter) geodesic spectral morph. |
| 37 | `acid_303` | **ACID-303** | VA & Acid | 20 | PolyBLEP saw/square + accent envelope driving ZDF Diode 303 ladder. |
| 38 | `bytebeat` | **BYTEBEAT** | Granular & Chaos | 20 | Anti-aliased pitch-tracked bitwise formulas (4x boxcar + ZDF LP). |
| 39 | `wguide_k` | **WGUIDE-K** | Physical | 20 | Extended Karplus-Strong fractional dual-string sympathetic waveguide. |
| 40 | `glisson` | **GLISSON** | Granular & Chaos | 20 | Microsound granular cloud with per-grain exponential pitch glissando. |
| 41 | `iter_mod` | **ITER-MOD** | Granular & Chaos | 20 | Anti-aliased discrete nonlinear maps (Arnold circle, sine, logistic, Henon). |
| 42 | `textura` | **TEXTURA** | Granular & Chaos | 20 | Sparse velvet-noise statistical texture driving 6 passive modal bands. |
| 43 | `noise_pro` | **NOISE-PRO** | Granular & Chaos | 20 | Continuous 1/f^a colored noise with passive pitch-comb & LFSR blend. |
| 44 | `frodhes` | **FRODHES** | Physical | 20 | Electro-mechanical tine electric piano with asymmetric pickup bark. |
| 45 | `phase_dist` | **PHASE-DIST** | FM & Wavefold | 20 | Piecewise-linear & windowed resonant phase distortion synthesizer. |
| 46 | `vosim_fof` | **VOSIM-FOF** | Vocal & Bio | 20 | Time-domain Kaegi VOSIM & Rodet FOF dual-formant wavelet synthesizer. |
| 47 | `wavefold_w` | **WAVEFOLD-W** | FM & Wavefold | 20 | ADAA1 anti-aliased West-Coast sine wavefolder with linear FM & sub. |

## Typed Parameter Bus (`fl_param_id_t`)

| ID | Enum | TLV Tag | Name | Range | Default | Unit |
|---:|---|---|---|---:|---:|---|
| 0 | `FL_PARAM_MASTER_GAIN` | `0x0001` | Master Gain | `0..1` | `0.5` | gain |
| 1 | `FL_PARAM_OSC_DETUNE_CENTS` | `0x0002` | Osc Detune | `-1200..1200` | `0` | cents |
| 2 | `FL_PARAM_OSC_WAVEFORM` | `0x0003` | Osc Waveform | `0..2` | `0` | enum |
| 3 | `FL_PARAM_OSC_PULSE_WIDTH` | `0x0004` | Osc Pulse Width | `0.05..0.95` | `0.5` | ratio |
| 4 | `FL_PARAM_ENV_SMOOTH_MS` | `0x0005` | Env Smooth | `0.5..50` | `2` | ms |
| 5 | `FL_PARAM_ENV_DELAY_MS` | `0x0010` | Env Delay | `0..5000` | `0` | ms |
| 6 | `FL_PARAM_ENV_ATTACK_MS` | `0x0011` | Env Attack | `0.5..10000` | `2` | ms |
| 7 | `FL_PARAM_ENV_DECAY_MS` | `0x0012` | Env Decay | `1..10000` | `150` | ms |
| 8 | `FL_PARAM_ENV_SUSTAIN` | `0x0013` | Env Sustain | `0..1` | `1` | level |
| 9 | `FL_PARAM_ENV_RELEASE_MS` | `0x0014` | Env Release | `1..10000` | `15` | ms |
| 10 | `FL_PARAM_PORTAMENTO_MS` | `0x0015` | Portamento | `0..5000` | `0` | ms |
| 11 | `FL_PARAM_LFO1_RATE_HZ` | `0x0020` | LFO1 Rate | `0.01..40` | `2` | Hz |
| 12 | `FL_PARAM_LFO1_SHAPE` | `0x0021` | LFO1 Shape | `0..5` | `0` | enum |
| 13 | `FL_PARAM_LFO2_RATE_HZ` | `0x0022` | LFO2 Rate | `0.01..40` | `0.5` | Hz |
| 14 | `FL_PARAM_LFO2_SHAPE` | `0x0023` | LFO2 Shape | `0..5` | `1` | enum |
| 15 | `FL_PARAM_MPE_PITCH_RANGE` | `0x0030` | MPE Pitch Range | `1..48` | `48` | semi |
| 16 | `FL_PARAM_ENGINE_ID` | `0x0040` | Engine | `0..47` | `0` | enum |
| 17 | `FL_PARAM_MACRO_0` | `0x0041` | Macro 1 | `0..1` | `0.5` | norm |
| 18 | `FL_PARAM_MACRO_1` | `0x0042` | Macro 2 | `0..1` | `0.5` | norm |
| 19 | `FL_PARAM_MACRO_2` | `0x0043` | Macro 3 | `0..1` | `0.5` | norm |
| 20 | `FL_PARAM_MACRO_3` | `0x0044` | Macro 4 | `0..1` | `0.5` | norm |
| 21 | `FL_PARAM_MACRO_4` | `0x0045` | Macro 5 | `0..1` | `0.5` | norm |
| 22 | `FL_PARAM_MACRO_5` | `0x0046` | Macro 6 | `0..1` | `0.5` | norm |
| 23 | `FL_PARAM_MACRO_6` | `0x0047` | Macro 7 | `0..1` | `0.5` | norm |
| 24 | `FL_PARAM_MACRO_7` | `0x0048` | Macro 8 | `0..1` | `0.5` | norm |
| 25 | `FL_PARAM_FX_TYPE` | `0x0050` | FX Type | `0..7` | `0` | enum |
| 26 | `FL_PARAM_FX_MIX` | `0x0051` | FX Mix | `0..1` | `0.5` | norm |
| 27 | `FL_PARAM_FX_P0` | `0x0052` | FX Param 1 | `0..1` | `0.5` | norm |
| 28 | `FL_PARAM_FX_P1` | `0x0053` | FX Param 2 | `0..1` | `0.5` | norm |
| 29 | `FL_PARAM_FX_P2` | `0x0054` | FX Param 3 | `0..1` | `0.5` | norm |
| 30 | `FL_PARAM_FILTER_ENABLED` | `0x0060` | ZDF Active | `0..1` | `0` | bool |
| 31 | `FL_PARAM_FILTER_MODE` | `0x0061` | ZDF Mode | `0..8` | `4` | enum |
| 32 | `FL_PARAM_FILTER_CUTOFF` | `0x0062` | ZDF Cutoff | `20..20000` | `8000` | Hz |
| 33 | `FL_PARAM_FILTER_RESO` | `0x0063` | ZDF Resonance | `0..1` | `0.15` | norm |
| 34 | `FL_PARAM_FILTER_DRIVE` | `0x0064` | ZDF Drive | `1..4` | `1` | x |
| 35 | `FL_PARAM_FILTER_MORPH` | `0x0065` | ZDF Morph | `0..1` | `0` | norm |

## Preset Distribution by Category

| Category | Count |
|---|---:|
| Bass | 96 |
| Lead | 96 |
| Pad | 96 |
| Keys | 144 |
| Pluck | 96 |
| Percussion | 96 |
| Vocal/Organic | 96 |
| FX/Texture | 240 |
