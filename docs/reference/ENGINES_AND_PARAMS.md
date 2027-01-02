# FrankenLucca V2 — Engines, Parameters & Preset Reference

> Auto-generated from C sources by `tools/gen_docs_catalog.py`. Do not edit manually.

- **Registered Engines:** `79`
- **Typed Core Parameters (`fl_param_id_t`):** `72`
- **Factory Presets (`.rodata`):** `2597`

## Synthesis Engines

| ID | Slug | Display Name | Family | Presets | Architecture |
|---:|---|---|---|---:|---|
| 0 | `fl.polyblep.smoke` | **PolyBLEP Smoke** | VA & Acid | 31 | Band-limited PolyBLEP VA reference oscillator (Saw/Pulse/Tri). |
| 1 | `fl.vapro` | **VA PRO** | VA & Acid | 37 | Classic dual-oscillator virtual analog synthesizer with zero-delay feedback feel. |
| 2 | `fl.collide_nl` | **COLLIDE-NL** | Physical | 31 | Nonlinear coupled-oscillator percussion and metallic resonator. |
| 3 | `fl.seeds` | **SEEDS** | Granular & Chaos | 31 | Organic physical seed-grain and resonant excitation engine. |
| 4 | `fl.hyper8` | **HYPER8** | FM & Wavefold | 31 | 8-operator configurable DAG FM/PM synthesizer. |
| 5 | `fl.vitalis` | **VITALIS** | Spectral & OT | 31 | FFT-driven spectral wavetable and harmonic morphing engine. |
| 6 | `fl.tapetron` | **TAPE-TRON** | Granular & Chaos | 31 | Vintage tape-loop replay and pitch-flutter character engine. |
| 7 | `fl.add512` | **ADDITIVE-512** | Spectral & OT | 31 | 512-partial additive harmonic synthesizer. |
| 8 | `fl.modularx` | **MODULAR-X** | FM & Wavefold | 31 | Semi-modular West-Coast / patchable DSP voice engine. |
| 9 | `fl.voxpro` | **VOX PRO** | Vocal & Bio | 31 | Formant and glottal vocal tract synthesizer. |
| 10 | `fl.mosaic` | **MOSAIC** | Granular & Chaos | 31 | Concatenative kNN descriptor-space granular engine. |
| 11 | `fl.rave_ai` | **RAVE-AI** | Vocal & Bio | 31 | Latent-space neural-style harmonic/noise spectral morph engine. |
| 12 | `fl.gendyn` | **GENDYN** | Granular & Chaos | 31 | Xenakis stochastic breakpoint random-walk synthesizer. |
| 13 | `fl.piano_pm` | **PIANO-PM** | Physical | 31 | 3-string unison physical-modeling piano with dispersion & felt hammer. |
| 14 | `fl.plate_2d` | **PLATE-2D** | Physical | 31 | 2D Kirchhoff-Love FDTD vibrating plate + modal hybrid. |
| 15 | `fl.wind_bow` | **WIND-BOW** | Physical | 31 | Unified flute/reed/brass/bowed-string waveguide physical model. |
| 16 | `tzfm_lpg` | **TZFM-LPG** | FM & Wavefold | 31 | Through-zero linear FM with dual-RC vactrol Sallen-Key lowpass gate. |
| 17 | `pulsar` | **PULSAR** | Granular & Chaos | 31 | Roads pulsar formant synthesis with burst masking and stereo alternation. |
| 18 | `brass_lip` | **BRASS-LIP** | Physical | 31 | Coupled 2D lip-reed brass waveguide with bore reflection & mute filter. |
| 19 | `swarm3d` | **SWARM-3D** | Granular & Chaos | 31 | 8-agent 3D Boids flocking micro-swarm with Doppler & SEM morphing. |
| 20 | `scanned` | **SCANNED** | Physical | 31 | 64-mass damped ring scanned synthesis with cubic Hermite stereo scan. |
| 21 | `chebyshev` | **CHEBYSHEV** | FM & Wavefold | 31 | 8-order Chebyshev polynomial waveshaper with Nyquist partial fade. |
| 22 | `phisem` | **PHISEM** | Physical | 31 | Stochastic Poisson particle collision synth with 4-mode passive cavities. |
| 23 | `quantum` | **QUANTUM** | Spectral & OT | 31 | 12-eigenstate 1D quantum wavepacket synth across 4 potential wells. |
| 24 | `fauna` | **FAUNA** | Vocal & Bio | 31 | Bioacoustic coupled syrinx oscillator & trachea/beak formant filter. |
| 25 | `wavelet` | **WAVELET** | Spectral & OT | 31 | 4-scale Morlet/Gabor multi-resolution wavelet packet synthesizer. |
| 26 | `attractor` | **ATTRACTOR** | Granular & Chaos | 31 | RK4 3D chaotic attractor ODEs (Lorenz, Rossler, Chua, Halvorsen). |
| 27 | `port_ham` | **PORT-HAM** | Physical | 31 | Symplectic Stormer-Verlet Port-Hamiltonian Duffing resonator. |
| 28 | `morpho_rd` | **MORPHO-RD** | Granular & Chaos | 31 | 1D Gray-Scott reaction-diffusion PDE ring scanned at audio rate. |
| 29 | `subharm` | **SUBHARM** | VA & Acid | 31 | Mixtur-Trautonium 4-voice integer subharmonic divider bank. |
| 30 | `drum_syn` | **DRUM-SYN** | Drums & Organ | 31 | 6-model electronic drum synth (kick, FM tom, hat, clap, rim, impact). |
| 31 | `drawbar_r` | **DRAWBAR-R** | Drums & Organ | 36 | 9-drawbar tonewheel organ with key-click, percussion & Doppler rotary. |
| 32 | `lyric_vox` | **LYRIC-VOX** | Vocal & Bio | 31 | 3-formant diphthong vocal tract with LF glottal pulse & consonant onset. |
| 33 | `lpc_bend` | **LPC-BEND** | Vocal & Bio | 31 | Schur-Cohn stable 4-stage all-pole lattice LPC circuit-bender. |
| 34 | `phase_voc` | **PHASE-VOC** | Spectral & OT | 31 | Phase-coherent 12-bin spectral vocoder oscillator with stretch & smear. |
| 35 | `spectra_sms` | **SPECTRA-SMS** | Spectral & OT | 31 | Deterministic sinusoidal tracks + filtered stochastic residual (SMS). |
| 36 | `wasserstein` | **WASSERSTEIN** | Spectral & OT | 31 | 1D Optimal Transport (W2 barycenter) geodesic spectral morph. |
| 37 | `acid_303` | **ACID-303** | VA & Acid | 31 | PolyBLEP saw/square + accent envelope driving ZDF Diode 303 ladder. |
| 38 | `bytebeat` | **BYTEBEAT** | Granular & Chaos | 33 | Anti-aliased pitch-tracked bitwise formulas (4x boxcar + ZDF LP). |
| 39 | `wguide_k` | **WGUIDE-K** | Physical | 31 | Extended Karplus-Strong fractional dual-string sympathetic waveguide. |
| 40 | `glisson` | **GLISSON** | Granular & Chaos | 31 | Microsound granular cloud with per-grain exponential pitch glissando. |
| 41 | `iter_mod` | **ITER-MOD** | Granular & Chaos | 31 | Anti-aliased discrete nonlinear maps (Arnold circle, sine, logistic, Henon). |
| 42 | `textura` | **TEXTURA** | Granular & Chaos | 31 | Sparse velvet-noise statistical texture driving 6 passive modal bands. |
| 43 | `noise_pro` | **NOISE-PRO** | Granular & Chaos | 35 | Continuous 1/f^a colored noise with passive pitch-comb & LFSR blend. |
| 44 | `frodhes` | **FRODHES** | Physical | 31 | Electro-mechanical tine electric piano with asymmetric pickup bark. |
| 45 | `phase_dist` | **PHASE-DIST** | FM & Wavefold | 37 | Piecewise-linear & windowed resonant phase distortion synthesizer. |
| 46 | `vosim_fof` | **VOSIM-FOF** | Vocal & Bio | 31 | Time-domain Kaegi VOSIM & Rodet FOF dual-formant wavelet synthesizer. |
| 47 | `wavefold_w` | **WAVEFOLD-W** | FM & Wavefold | 31 | ADAA1 anti-aliased West-Coast sine wavefolder with linear FM & sub. |
| 48 | `terrain2d` | **TERRAIN-2D** | Spectral & OT | 31 | 2D analytical wave-terrain synthesizer with 2x oversampling & DC blocker. |
| 49 | `supersaw7` | **SUPERSAW-7** | VA & Acid | 31 | 7-voice JP-style PolyBLEP detuned supersaw with tracking HPF & stereo spread. |
| 50 | `modal_bar` | **MODAL-BAR** | Physical | 31 | 12-mode Euler-Bernoulli beam & circular bell complex-conjugate resonator bank. |
| 51 | `vector4p` | **VECTOR-4P** | Spectral & OT | 31 | 4-corner bilinear X/Y vector wave synthesizer with 2D orbital modulation. |
| 52 | `membrane_dr` | **MEMBRANE-DR** | Physical | 31 | 10-mode Bessel circular acoustic membrane drum with tension pitch bloom & snare. |
| 53 | `symp_sitar` | **SYMP-SITAR** | Physical | 31 | Fractional-delay waveguide string with curved jawari bridge & 4 sympathetic drones. |
| 54 | `fbm_drone` | **FBM-DRONE** | Granular & Chaos | 31 | Continuous 1/f^beta pink/brown spectral noise driving 6 resonant harmonic TPT bands. |
| 55 | `chord_mem` | **CHORD-MEM** | VA & Acid | 36 | 4-note chord memory workstation (12 voicings, inversions, PolyBLEP & TPT filter). |
| 56 | `tidal_ds` | **TIDAL-DS** | Dual-Scene Hybrid | 141 | Dual-Scene 12-oscillator hybrid synth (16 procedural wavetables, stereo HIIR 2x, Thiran KS, 11 ZDF filters, 8 ADAA2 shapers, 8 routes & clean AUDIN). |
| 57 | `add64` | **ADDITIVE-64** | Spectral & OT | 31 | 64-partial SIMD harmonic/inharmonic additive synth (shape, tilt, odd/even, stretch, comb, warp, decay). |
| 58 | `bs_mono` | **BS-MONO** | VA & Acid | 31 | Dual PolyBLEP/BLAMP DCO bass/acid synth with sub, DCO2-to-filter FM, OTA/303 ZDF ladder & wobble LFO. |
| 59 | `grimm` | **GRIMM** | Granular & Chaos | 31 | Dark ambient & dungeon synth with ghost-choir formants, vinyl dust, tape wow & 4-line Hadamard FDN. |
| 60 | `grnsm` | **GRNSM** | Granular & Chaos | 31 | Polyphonic granular/WSOLA engine over 8 procedural corpora with 6 overlapping Hann grains & ZDF SVF. |
| 61 | `fm6_dx` | **FM6-DX** | FM & Wavefold | 31 | Clean-room 6-operator 32-algorithm FM synth with DX7 128/155/4104-byte .syx voice parser. |
| 62 | `prophet_r4` | **PROPHET-R4** | VA & Acid | 37 | Clean-room dual-VCO polyphonic VA with hard sync, Poly-Mod, Curtis 4-pole ZDF ladder & vintage slop. |
| 63 | `mi_braids` | **MI-BRAIDS** | Macro & Modular | 31 | Vendored MIT Mutable Instruments Braids macro oscillator (24 digital/analog shapes, DC-blocked). |
| 64 | `mi_rings` | **MI-RINGS** | Physical | 31 | Vendored MIT Mutable Instruments Rings modal, sympathetic string & FM resonator voice. |
| 65 | `mi_warps` | **MI-WARPS** | FM & Wavefold | 31 | Vendored MIT Mutable Instruments Warps cross-modulation meta-oscillator (fold/ring/XOR/cmp). |
| 66 | `mi_plaits` | **MI-PLAITS** | Macro & Modular | 31 | Clean-room 16-paradigm FS-invariant macro oscillator (VA, folder, FM, formant, chords, perc). |
| 67 | `mi_elements` | **MI-ELEMENTS** | Physical | 31 | Clean-room coupled blow/bow/strike exciter feeding a 12-mode stereo passive modal resonator bank. |
| 68 | `rompler_sf` | **ROMPLER-SF** | Sample & Acoustic | 31 | Clean-room 8-instrument multi-zone Hermite rompler with CC0/SF2/SFZ control-thread loader via fl_audio_io. |
| 69 | `wseq` | **WSEQ 2.0** | Dual-Scene Hybrid | 43 | Clean-room 8-step wave sequencer with equal-power crossfade morphing, rhythmic swing, and per-step pitch/timbre. |
| 70 | `slice` | **SLICE BeatChop** | Sample & Acoustic | 31 | Clean-room transient/beat loop slicer with zero-crossing Hermite playback, reverse, stutter roll, and lo-fi chop. |
| 71 | `mi_beads` | **MI-BEADS Cloud** | Granular & Chaos | 31 | Clean-room Roads 2001 polyphonic granular texture cloud with seed lock, pitch drift, freeze, and stereo scatter. |
| 72 | `user_dsp` | **USER-DSP WASM** | Macro & Modular | 31 | Sandboxed fuel-metered WebAssembly (wasm3) user DSP oscillator host with fallback clean FM carrier. |
| 73 | `voxsing` | **VOXSING-G2P** | Vocal & Bio | 31 | Clean-room singing vocal synthesizer with LF glottal pulse, 5-band Klatt formants, G2P syllables & choir spread. |
| 74 | `x0x_kit` | **X0X-KIT** | Drums & Organ | 31 | 12-piece note-mapped analog/FM drum kit (BD to TM) with choked hi-hats and soft-limited drum bus. |
| 75 | `sid8580` | **SID-8580** | VA & Acid | 34 | 3-voice hybrid chiptune engine with 23-bit LFSR noise, ring/sync cross-mod, chip arp & 8580 ZDF filter. |
| 76 | `string_bbd` | **STRING-BBD** | Sample & Acoustic | 31 | Divide-down string & VP-330 choir machine feeding a classic 3-phase 120-degree BBD ensemble chorus. |
| 77 | `stretch_resyn` | **STRETCH-RESYN** | Spectral & OT | 31 | Spectral time-stretch & residual SMS resynthesizer with independent position, speed, pitch & instant freeze. |
| 78 | `labyrinth` | **LABYRINTH** | Macro & Modular | 20 | East/West-Coast parallel hybrid synthesizer combining a Sine VCO, Triangle MOD VCO, Cross-FM/Ring, ADAA2 Wavefolder, morphing 2-pole ZDF SEM filter, and dual 8-bit shift registers. |

## Typed Parameter Bus (`fl_param_id_t`)

| ID | Enum | TLV Tag | Name | Range | Default | Unit |
|---:|---|---|---|---:|---:|---|
| 0 | `FL_PARAM_MASTER_GAIN` | `0x0001` | Master Gain | `0..1` | `0.66` | gain |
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
| 16 | `FL_PARAM_ENGINE_ID` | `0x0040` | Engine | `0..77` | `0` | enum |
| 17 | `FL_PARAM_MACRO_0` | `0x0041` | Macro 1 | `0..1` | `0.5` | norm |
| 18 | `FL_PARAM_MACRO_1` | `0x0042` | Macro 2 | `0..1` | `0.5` | norm |
| 19 | `FL_PARAM_MACRO_2` | `0x0043` | Macro 3 | `0..1` | `0.5` | norm |
| 20 | `FL_PARAM_MACRO_3` | `0x0044` | Macro 4 | `0..1` | `0.5` | norm |
| 21 | `FL_PARAM_MACRO_4` | `0x0045` | Macro 5 | `0..1` | `0.5` | norm |
| 22 | `FL_PARAM_MACRO_5` | `0x0046` | Macro 6 | `0..1` | `0.5` | norm |
| 23 | `FL_PARAM_MACRO_6` | `0x0047` | Macro 7 | `0..1` | `0.5` | norm |
| 24 | `FL_PARAM_MACRO_7` | `0x0048` | Macro 8 | `0..1` | `0.5` | norm |
| 25 | `FL_PARAM_FX_TYPE` | `0x0050` | FX Type | `0..60` | `0` | enum |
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
| 36 | `FL_PARAM_ENGINE_B_ID` | `0x0070` | Engine B | `0..77` | `0` | enum |
| 37 | `FL_PARAM_ENGINE_MORPH` | `0x0071` | Engine Morph | `0..1` | `0` | norm |
| 38 | `FL_PARAM_FILTER2_ENABLED` | `0x0072` | ZDF2 Active | `0..1` | `0` | bool |
| 39 | `FL_PARAM_FILTER2_MODE` | `0x0073` | ZDF2 Mode | `0..8` | `4` | enum |
| 40 | `FL_PARAM_FILTER2_CUTOFF` | `0x0074` | ZDF2 Cutoff | `20..20000` | `12000` | Hz |
| 41 | `FL_PARAM_FILTER2_RESO` | `0x0075` | ZDF2 Resonance | `0..1` | `0.15` | norm |
| 42 | `FL_PARAM_FILTER2_DRIVE` | `0x0076` | ZDF2 Drive | `1..4` | `1` | x |
| 43 | `FL_PARAM_FILTER_ROUTING` | `0x0077` | Filter Route | `0..3` | `0` | enum |
| 44 | `FL_PARAM_VOICE_FLAVOUR` | `0x0078` | Voice Flavour | `0..1` | `0` | norm |
| 45 | `FL_PARAM_FX2_TYPE` | `0x0080` | FX2 Type | `0..60` | `0` | enum |
| 46 | `FL_PARAM_FX2_MIX` | `0x0081` | FX2 Mix | `0..1` | `0.5` | norm |
| 47 | `FL_PARAM_FX2_P0` | `0x0082` | FX2 Param 1 | `0..1` | `0.5` | norm |
| 48 | `FL_PARAM_FX2_P1` | `0x0083` | FX2 Param 2 | `0..1` | `0.5` | norm |
| 49 | `FL_PARAM_FX2_P2` | `0x0084` | FX2 Param 3 | `0..1` | `0.5` | norm |
| 50 | `FL_PARAM_FX3_TYPE` | `0x0085` | FX3 Type | `0..60` | `0` | enum |
| 51 | `FL_PARAM_FX3_MIX` | `0x0086` | FX3 Mix | `0..1` | `0.5` | norm |
| 52 | `FL_PARAM_FX3_P0` | `0x0087` | FX3 Param 1 | `0..1` | `0.5` | norm |
| 53 | `FL_PARAM_FX3_P1` | `0x0088` | FX3 Param 2 | `0..1` | `0.5` | norm |
| 54 | `FL_PARAM_FX3_P2` | `0x0089` | FX3 Param 3 | `0..1` | `0.5` | norm |
| 55 | `FL_PARAM_PRESET_FX_MODE` | `0x0090` | Preset FX Mode | `0..2` | `0` | enum |
| 56 | `FL_PARAM_MASTER_LIMITER` | `0x0091` | Master Limiter | `0..1` | `1` | bool |
| 57 | `FL_PARAM_BPM` | `0x0092` | BPM | `40..240` | `120` | BPM |
| 58 | `FL_PARAM_DS_SCENE_MODE` | `0x00A0` | DS Scene Mode | `0..3` | `2` | enum |
| 59 | `FL_PARAM_DS_OSC1_TYPE` | `0x00A1` | DS Osc1 Type | `0..11` | `0` | enum |
| 60 | `FL_PARAM_DS_OSC2_TYPE` | `0x00A2` | DS Osc2 Type | `0..11` | `1` | enum |
| 61 | `FL_PARAM_DS_OSC3_TYPE` | `0x00A3` | DS Osc3 Type | `0..11` | `4` | enum |
| 62 | `FL_PARAM_DS_FLT_ROUTE` | `0x00A4` | DS Flt Route | `0..7` | `0` | enum |
| 63 | `FL_PARAM_DS_FLT1_TYPE` | `0x00A5` | DS Flt1 Type | `0..10` | `0` | enum |
| 64 | `FL_PARAM_DS_FLT2_TYPE` | `0x00A6` | DS Flt2 Type | `0..10` | `5` | enum |
| 65 | `FL_PARAM_DS_WS_TYPE` | `0x00A7` | DS Waveshaper | `0..7` | `1` | enum |
| 66 | `FL_PARAM_DS_CROSS_MOD` | `0x00A8` | DS Cross Mod | `0..1` | `0.15` | norm |
| 67 | `FL_PARAM_DUAL_ROUTE` | `0x00B0` | Dual Route | `0..3` | `0` | enum |
| 68 | `FL_PARAM_VOICE_BINAURAL` | `0x00B1` | Voice Binaural | `0..1` | `0` | norm |
| 69 | `FL_PARAM_ARP_ENTROPY` | `0x00B2` | Arp Entropy | `0..1` | `0` | norm |
| 70 | `FL_PARAM_FM_ALG_MORPH` | `0x00B3` | FM Alg Morph | `0..1` | `0` | norm |
| 71 | `FL_PARAM_FX_ROUTING` | `0x00B4` | FX Routing | `0..1` | `0` | enum |

## Preset Distribution by Category

| Category | Count |
|---|---:|
| Bass | 298 |
| Lead | 302 |
| Pad | 321 |
| Keys | 376 |
| Pluck | 292 |
| Percussion | 289 |
| Vocal/Organic | 272 |
| FX/Texture | 447 |
