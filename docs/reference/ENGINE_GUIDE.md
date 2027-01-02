# FrankenLucca V2 — Synthesis Engine Specification Guide (All 78 Engines)

> Auto-generated from `libs/fl_engines/`, `tools/engine_guide_data.py`, and `libs/fl_presets/` by `tools/gen_docs_catalog.py`. Do not edit manually.

Complete reference sheet covering **Sumilla (Summary)**, **Características (Key Features)**, **Mejores Usos e Instrumentos (Best For)**, **8 Macros (`M1–M8`)**, and **Limitaciones (Limitations & Pairing Tips)** for every clean-room `Apache-2.0` synthesis engine.

- **Engines:** `79` orthogonal clean-room synthesis engines (`#00..#78`)
- **Audited Presets:** `2597` factory `.rodata` presets
- **Verification:** ITU-R BS.1770-4 Dual-Regime loudness, 20-dim MFCC diversity, SFDR/no-click QA, `-Werror` / `/W4 /WX`, `0%` GPL.

## Quick-Selector Matrix

| # | Engine | Family | Best Instruments & Uses | Key Limitation / Pairing Tip |
|---:|---|---|---|---|
| 00 | **PolyBLEP Smoke** | VA & Acid | Sub-bass, Classic VA mono leads, Dry reference layers, Chiptune/retro pulse lines | Single-oscillator simplicity with fewer built-in harmonics than dual/hybrid VA engines; pair with Dual ZDF filter or HYPER8/TIDAL-DS for richer motion. |
| 01 | **VA PRO** | VA & Acid | Punchy analog basses, Warm brass stabs, Synthwave leads, Lush polyphonic pads | Fixed dual-osc architecture without hard-sync/Poly-Mod routing; reach for PROPHET-R4 (#62) or TIDAL-DS (#56) for complex cross-mod. |
| 02 | **COLLIDE-NL** | Physical | Industrial percussion, Gamelan & tubular bells, Prepared-piano hits, Metallic risers | Strongly inharmonic at high coupling; harder to tune cleanly for standard Western chord progressions without lowering Coupl/Inharm. |
| 03 | **SEEDS** | Granular & Chaos | Organic ambient beds, Rain/foliage textures, Breathy mallet pads, Film-score transitions | Loose transient definition at low density; layer with PIANO-PM (#13) or X0X-KIT (#74) when sharp rhythmic attacks are required. |
| 04 | **HYPER8** | FM & Wavefold | FM basses, Glassy DX/modern bells, Clavinet & tine keys, Dubstep/DnB growls | Steep timbral jumps at high FMIdx and Fold; use subtle modulation or ZDF LP smoothing to prevent harshness in the upper mids. |
| 05 | **VITALIS** | Spectral & OT | Cinematic evolving pads, Choir-like shimmer chords, Modern supersynth leads, Ambient drones | Moderate CPU cost when combined with high unison polyphony; slow attacks suit pads best rather than ultra-tight percussive plucks. |
| 06 | **TAPE-TRON** | Granular & Chaos | Lo-fi strings & choir, Haunted cinema keys, Vaporwave pads, Warm flute loops | Intentionally rolls off extreme highs and lows; not suited for clinical hi-fi subs or razor-sharp digital transients. |
| 07 | **ADDITIVE-512** | Spectral & OT | Cathedral organs, Glass harp & celesta, Spectral bell pads, Inharmonic sci-fi drones | Heavier CPU load than basic VA engines; harmonic envelope changes can sound clinical without light chorus or tape saturation. |
| 08 | **MODULAR-X** | FM & Wavefold | West-Coast plucks, IDM/experimental bass, Bleep-bloop modular seqs, Aggressive acid leads | Complex interactions between Patch, Fold, and Ring can surprise beginners; start with Drive/Ring low before automating macros. |
| 09 | **VOX PRO** | Vocal & Bio | Choir pads, Talkbox-style leads, Robotic/cyber vocals, Film-score chanting | Continuous vowels rather than full lyric syllables; use VOXSING-G2P (#73) or LYRIC-VOX (#32) for scripted syllable articulation. |
| 10 | **MOSAIC** | Granular & Chaos | Evolving microsound pads, Found-sound textures, Glitchy melodic stabs, Experimental scoring | Less predictable pitch center at high Jitter/Select; constrain with the scale quantizer or lower Jitter for tonal melodies. |
| 11 | **RAVE-AI** | Vocal & Bio | AI-guided evolving pads, Hybrid acoustic/synth leads, Real-time NPU morphing, Sound-design transitions | Abstract macro mapping feels less literal than ADSR/cutoff knobs; pair with live XY control or NPU Assist for best expression. |
| 12 | **GENDYN** | Granular & Chaos | Avant-garde drones, Chaotic basslines, Gritty electro leads, Generative sound art | Inherent pitch/amplitude drift resists sterile pop tuning; tighten Barriers & Smooth when stable melodies are desired. |
| 13 | **PIANO-PM** | Physical | Intimate felt upright piano, Bright pop/rock piano, Ambient prepared piano, Plucked harp-piano hybrids | Synthesized physical model rather than gigabyte multisampled grand; pair with ROMPLER-SF (#68) for classic recorded piano realism. |
| 14 | **PLATE-2D** | Physical | Gongs & cymbals, Thunder sheets, Vibraphone/marimba hits, Industrial metallic beds | Higher per-voice math cost during long tails; manage polyphony or shorten Damp when layering dense chords. |
| 15 | **WIND-BOW** | Physical | Solo flute & shakuhachi, Clarinet/reed melodies, Expressive solo violin/cello, Chamber textures | High breath/pressure settings can squeak or overblow authentically; modulate Breath smoothly with velocity, mod wheel, or MPE. |
| 16 | **TZFM-LPG** | FM & Wavefold | Buchla-style bongos/plucks, Rubberized techno bass, Clean glassy FM bells, Syncopated percussive arps | Vactrol LPG rolls off sustain naturally unless Decay is opened; pair with external ENV if long organ-like holds are needed. |
| 17 | **PULSAR** | Granular & Chaos | Glitch/IDM rhythms, Laser/vocal formant leads, Granular bass pulses, Poly-rhythmic textures | Very short duty cycles drop perceived loudness quickly; keep Rate/Duty balanced or boost gently with PAR COMP FX. |
| 18 | **BRASS-LIP** | Physical | Solo trumpet & French horn, Trombone swells, Muted jazz brass, Epic trailer brass stabs | Sensitive to extreme LipTns/Breath mismatches; narrow sweet spot rewards mapping expression or mod wheel to Breath. |
| 19 | **SWARM-3D** | Granular & Chaos | Swarming string/insect pads, Cinematic horror risers, Spatial ambient clouds, Thick animated unison leads | Chaotic detuning makes crisp single-note staccato bass muddy; ideal for stereo width, motion, and atmospheric layers. |
| 20 | **SCANNED** | Physical | Warm evolving cello pads, Metallic bowed textures, Living basslines, Ambient choral swells | Fast pitch jumps take a moment to settle physically; lower Damp/Spring coupling for tighter melodic agility. |
| 21 | **CHEBYSHEV** | FM & Wavefold | Fat sub-rich basses, Pure-to-gritty morph leads, Clarinet-like odd-harmonic woodwinds, Organ drawbar beds | Relies on clean sinusoidal excitation internally; less noisy/percussive than FM or physical models unless layered. |
| 22 | **PHISEM** | Physical | Shakers & maracas, Tambourines & sleigh bells, Cabasa & wind chimes, Rain/gravel foley | Designed primarily for unpitched/semi-pitched percussion; limited harmonic sustain for melodic pad/lead roles. |
| 23 | **QUANTUM** | Spectral & OT | Ethereal crystal pads, Glassy bell sequences, Quantum/sci-fi drones, Soft atmospheric keys | Sparse lower-mid punch on default wells; layer with VA PRO (#01) or SUBHARM (#29) if heavy bass weight is needed. |
| 24 | **FAUNA** | Vocal & Bio | Birdsong & jungle foley, Sci-fi creature voices, Whistling lead melodies, Organic ambient accents | Distinctive character can dominate dense pop mixes; best used sparingly as signature motifs, SFX, or panned ambience. |
| 25 | **WAVELET** | Spectral & OT | Airy harmonic pads, Chime/marimba plucks, Ambient motion beds, IDM melodic sparkles | Moderate transient weight; pair with subtle compressor or transient shaper FX for sharper mix cut. |
| 26 | **ATTRACTOR** | Granular & Chaos | Evolving sci-fi drones, Dark industrial bass, Aggressive glitch leads, Generative soundscapes | Chaos knob intentionally destabilizes periodicity and tuning; keep Chaos moderate for playable pitched passages. |
| 27 | **PORT-HAM** | Physical | Elastic bass plucks, Analog brass/strings, Nonlinear bell hits, Modular percussion | Extreme Duffing forcing pulls pitch sharp dynamically; calibrate Force carefully when layering with fixed-pitch instruments. |
| 28 | **MORPHO-RD** | Granular & Chaos | Living ambient drones, Biomorphic pads, Alien basslines, Psytrance textures | Some Feed/Kill extremes collapse to silence or flat buzz; keep within active morphogenesis bands for richest motion. |
| 29 | **SUBHARM** | VA & Acid | Monumental sub-bass, Vintage cinema organs, Berlin-School sequences, Polyrhythmic harmonic drones | Sub-ratios lower fundamental sharply—avoid playing dense low-register chords to prevent mud below 120 Hz. |
| 30 | **DRUM-SYN** | Drums & Organ | Single-voice 808/909 kicks, FM percussion loops, Industrial impacts, Tuned tom fills | Synthesizes one drum model per track; use X0X-KIT (#74) when you want a full 12-piece chromatic drum kit on one track. |
| 31 | **DRAWBAR-R** | Drums & Organ | Gospel & soul organs, Classic rock B3 riffs, Jazz combo comps, Warm ballad beds | Drawbars grouped into 4 performance macros for fast tweaking rather than 9 independent physical sliders. |
| 32 | **LYRIC-VOX** | Vocal & Bio | Speaking/singing pads, Expressive vocal leads, Robotic chants, Atmospheric choirs | Fixed 3-formant tract is lighter than 5-formant VOXSING-G2P (#73); use VOXSING-G2P for full multi-syllable lyric lines. |
| 33 | **LPC-BEND** | Vocal & Bio | Lo-fi robot voices, Circuit-bent IDM leads, Gritty electro FX, Retro game dialogue textures | Deliberately crunchy and colored; not intended for silky hi-fi acoustic vocal realism. |
| 34 | **PHASE-VOC** | Spectral & OT | Frozen ambient washes, Glassy vocal pads, Experimental film beds, Shimmering drones | 12-bin harmonic model offers stylized electronic sheen rather than surgical 2048-pt offline vocal resynthesis. |
| 35 | **SPECTRA-SMS** | Spectral & OT | Breathy flutes & pipes, Hybrid acoustic pads, Expressive soft leads, Ambient wind textures | Subtle dynamic bite on fast staccato hits; boost attack or add EXCITER FX for sharper lead presence. |
| 36 | **WASSERSTEIN** | Spectral & OT | Morphing pad landscapes, Smooth brass-to-string blends, Evolving ambient drones, Modern scoring | Excels at continuous timbral interpolation rather than punchy percussive drum transients. |
| 37 | **ACID-303** | VA & Acid | Acid techno basslines, Psytrance squelches, Punchy house basses, Aggressive electro leads | Unmistakably monophonic/acid character; layer with SUPERSAW-7 (#49) or TIDAL-DS (#56) for wide lush chords. |
| 38 | **BYTEBEAT** | Granular & Chaos | Chiptune/8-bit bass, Glitch/hyperpop leads, Industrial noise riffs, Retro arcade SFX | Wildly chaotic parameter jumps between integer shifts; awesome for live glitch performance, less predictable for gentle ballads. |
| 39 | **WGUIDE-K** | Physical | Acoustic/nylon guitar plucks, Harp & koto, Electric bass plucks, Bowed dulcimer drones | Very high Sustain + Bow can saturate gently; keep Damp balanced for clean chord articulation. |
| 40 | **GLISSON** | Granular & Chaos | Sweeping ambient risers, Bird/chime-like shimmer, Psychedelic textures, Experimental film cues | Heavy gliss obscures strict chord roots; keep Gliss centered near neutral when locking tightly to harmonic progressions. |
| 41 | **ITER-MOD** | Granular & Chaos | Biting industrial leads, Glitch percussive blips, Nonlinear acid bass, Chaotic arpeggio voices | Rapid bifurcation regions introduce noise bursts; lower K or filter down with Cutoff for smooth melodic parts. |
| 42 | **TEXTURA** | Granular & Chaos | Wind & chime beds, Vinyl/rain ambient pads, Soft bowed-glass drones, Minimalist soundtracks | Low fundamental punch; excels as upper-register sparkle or glue beneath warm bass/chord engines. |
| 43 | **NOISE-PRO** | Granular & Chaos | Snare/hi-hat layers, Ocean/wind/surf beds, Risers & white-noise sweeps, Lo-fi radio hiss | Primarily a noise/texture engine; rely on pitched comb/BP tuning for subtle tonal cues rather than pure melodic leads. |
| 44 | **FRODHES** | Physical | Rhodes/EP neo-soul chords, Lo-fi hip-hop keys, Jazz fusion comps, Dreamy ambient ballads | Warm mid-centric tine voice; brighten with EXCITER or AIR-VERB if you need sparkly acoustic grand sheen. |
| 45 | **PHASE-DIST** | FM & Wavefold | 80s synth-pop basses, Digital brass & keys, Crisp glassy plucks, Synthwave stabs | Bright digital harmonic edge can sound clinical; warm gently with TAPE+ or JUNO CHORUS FX. |
| 46 | **VOSIM-FOF** | Vocal & Bio | Classic computer speech, Hollow vocal plucks, Quirky techno leads, Percussive formant bass | Distinct synthetic/robotic vowel edge; pair with VOXSING-G2P (#73) or STRING-BBD (#76) for lush natural warmth. |
| 47 | **WAVEFOLD-W** | FM & Wavefold | Rubber modular basses, Aggressive hyperpop leads, Woody FM plucks, Harmonic riser sweeps | Extreme cascade folding quickly fills the spectrum; sculpt excess upper edge with the ZDF LP filter. |
| 48 | **TERRAIN-2D** | Spectral & OT | Evolving vector pads, Complex morphing leads, Glassy FM-like bells, Micro-modulated basses | Orbit mathematics feel less intuitive than standard subtractive knobs—sweep CenterX/Y and RatioK by ear. |
| 49 | **SUPERSAW-7** | VA & Acid | Trance/EDM euphoric leads, Wide supersaw chord stacks, Synthwave anthems, Future-bass drops | Wide dense spectrum can mask vocals or snare mids; carve room with EQ 4-BAND or HPF. |
| 50 | **MODAL-BAR** | Physical | Marimba & vibraphone, Glockenspiel & celesta, Church & tubular bells, Kalimba plucks | Purely percussive/decaying struck envelope; blend with pad engines for sustained harmonic beds. |
| 51 | **VECTOR-4P** | Spectral & OT | Evolving vector pads, Retro-futuristic keys, Animated ambient beds, Dreamy string-bell hybrids | 4 built-in spectral corners rather than custom user sample imports; pair with WSEQ (#69) for rhythmic step jumps. |
| 52 | **MEMBRANE-DR** | Physical | Acoustic & orchestral toms, Timpani swells, Frame drums & tabla-like hits, Snare/rim layers | Focused on drumhead percussion; combine with X0X-KIT (#74) for full multi-voice beat kits. |
| 53 | **SYMP-SITAR** | Physical | Sitar & tanpura drones, Sarod/world string leads, Psychedelic plucked riffs, Cinematic world-fusion beds | Jawari buzz + sympathetic drones build rich energy rapidly; trim SympMix/Drone on fast busy passages. |
| 54 | **FBM-DRONE** | Granular & Chaos | Meditative ambient drones, Dark cinema tension beds, Infinite wind-chord washes, Sleep/focus soundscapes | Slow resonant swell makes it unsuitable for snappy rhythmic basslines or sharp solo leads. |
| 55 | **CHORD-MEM** | VA & Acid | House/techno chord stabs, One-finger lush pads, Neo-soul keys, Future-garage chops | Fixed 4-note internal voicing offsets—transpose or automate Voicing carefully to stay strictly inside modal keys. |
| 56 | **TIDAL-DS** | Dual-Scene Hybrid | Flagship cinematic pads, Complex dubstep/EDM basses, Layered lead+pad stacks, Modern sound design | Highest DSP depth and CPU usage per voice; great centerpiece engine, use lighter engines on supporting background tracks. |
| 57 | **ADDITIVE-64** | Spectral & OT | Glassy keys & bells, Smooth organ/pad hybrids, Metallic plucks, Crisp arpeggios | Fewer ultra-high partials than ADDITIVE-512 (#07), trading extreme shimmer density for faster polyphonic performance. |
| 58 | **BS-MONO** | VA & Acid | Heavy analog bass, Dubstep/UKG wobble bass, Electro & acid lines, Driving synthwave bass | Voiced aggressively for bass & lead presence; dial back Drive/FiltFM for soft background pads. |
| 59 | **GRIMM** | Granular & Chaos | Dungeon synth & dark ambient, Horror cinema drones, Haunted organ/choir pads, Post-apocalyptic scores | Built-in reverb tail intentionally blurs dry transients; keep Reverb low when tight rhythmic clarity is needed. |
| 60 | **GRNSM** | Granular & Chaos | Lush granular pads, Ambient texture morphs, Crystalline vocal washes, Cinematic time-freeze beds | Operates over 8 built-in corpora rather than live arbitrary sample buffers; use STRETCH-RESYN (#77) for freeze/pitch-shift focus. |
| 61 | **FM6-DX** | FM & Wavefold | Classic 80s electric pianos, Lately/solid FM basses, Tubular & glass bells, Bright pop brass | No built-in resonant analog filter inside the FM core; route through Dual ZDF filter or EQ FX for warmer analog toning. |
| 62 | **PROPHET-R4** | VA & Acid | Classic analog brass pads, Warm polyphonic keys, Expressive sync leads, Vintage funk bass | Classic 2-VCO palette favors warmth over extreme digital/metallic FX; pair with TIDAL-DS (#56) for wavetable/FM hybrids. |
| 63 | **MI-BRAIDS** | Macro & Modular | Modular-style leads & bass, Fast sound sketching, Chime/bell plucks, Gritty wavetable/vowel riffs | Single-macro model selection exposes fewer internal parameters than dedicated engines like HYPER8 (#04) or PIANO-PM (#13). |
| 64 | **MI-RINGS** | Physical | Ambient harp & guitar plucks, Glass bells & marimbas, Sympathetic drone pads, Modular techno stabs | High Sustain/Damp rings long across dense chords—manage polyphony or mute tails with gentle gating. |
| 65 | **MI-WARPS** | FM & Wavefold | Industrial & acid bass, Aggressive sci-fi leads, Glitch/IDM percussion, Metallic drones | Can quickly get raw and dense at high Drive; tame upper harmonics with Dual ZDF LP or subtle chorus. |
| 66 | **MI-PLAITS** | Macro & Modular | All-purpose sketchpad voice, Hybrid chord/FM/pluck tracks, Drum & noise hits, Rapid live performance morphing | Macro-simplified per paradigm—use specialist engines (e.g., FM6-DX, PIANO-PM, X0X-KIT) for deeper per-engine control. |
| 67 | **MI-ELEMENTS** | Physical | Exotic acoustic hybrids, Bowed bells & vibraphones, Airy woodwind-string blends, Cinematic impacts | Combining all 3 exciters at max can mask transients; focus 1–2 exciters per patch for cleanest acoustic realism. |
| 68 | **ROMPLER-SF** | Sample & Acoustic | Acoustic piano & keys, Orchestral strings/pizzicato, Flute, sax & brass, Realistic backing tracks | Multi-zone sample realism depends on loaded `.sf2`/`.sfz` memory; use physical models for ultra-compact zero-ROM footprint. |
| 69 | **WSEQ 2.0** | Dual-Scene Hybrid | Wavestation-style evolving pads, Rhythmic pulsating textures, Melodic arpeggiated beds, Cinematic motion cues | Free-running step rate requires manual Rate matching to exact BPM divisions when tight sync to drums is critical. |
| 70 | **SLICE BeatChop** | Sample & Acoustic | Breakbeat/jungle chopping, Stutter vocal glitches, Boom-bap drum flips, IDM micro-edits | Designed around rhythmic slices rather than sustained melodic chords; complement with pads or bass engines. |
| 71 | **MI-BEADS Cloud** | Granular & Chaos | Infinite ambient pads, Frozen shimmer tails, Cinematic soundscapes, Experimental glitch clouds | Diffuse, washed-out attack at high Density/Feedback; pair with percussive/lead engines for rhythmic definition. |
| 72 | **USER-DSP WASM** | Macro & Modular | Custom DIY DSP oscillators, PlugData/Heavy & Faust patches, Experimental user algorithms, Education & prototyping | Fuel metering caps extreme per-sample compute loops inside WASM; optimize heavy DSP into native C11 engines for max polyphony. |
| 73 | **VOXSING-G2P** | Vocal & Bio | Soprano/tenor choir pads, Articulated vocal syllables, Operatic solo leads, Sacred hymn beds | Uses curated vowel/syllable phrase banks rather than arbitrary typed-lyric singing TTS; keep Vibrato moderate for pop polish. |
| 74 | **X0X-KIT** | Drums & Organ | House/techno 808 & 909 beats, Electro & hip-hop kits, Industrial distorted drums, Live pad finger-drumming | Shared global kit macros shape all 12 drums together; use multiple tracks or DRUM-SYN (#30) for separate FX per drum piece. |
| 75 | **SID-8580** | VA & Acid | C64/retro chiptune leads, Fast video-game chord arps, Acidic 8580 basses, Sci-fi laser FX | Intentionally raw, bright retro character; roll off highs with LP or add subtle reverb for modern cinematic blends. |
| 76 | **STRING-BBD** | Sample & Acoustic | Classic disco/70s string pads, Velvet cinematic violins, VP-330 human choir swells, Warm synthwave beds | Deliberately soft attack and ensemble chorus blur fast staccato notes; excels on sustained chords and sweeping pads. |
| 77 | **STRETCH-RESYN** | Spectral & OT | Frozen cinematic pads, Stretched vocal/string textures, Time-warped ambient beds, Evolving film transitions | Operates over built-in procedural harmonic corpora rather than arbitrary long audio stems; smooth Tone for clean mix sit. |
| 78 | **LABYRINTH** | Macro & Modular | West-Coast Buchla plucks, Generative Krell/shift-register sequences, Folded analog basses, Evolving parallel filter textures | Intentionally raw, expressive 2-oscillator topology; layer with TIDAL-DS (#56) or Dual ZDF when huge multi-osc unison stacks are needed. |

## Family: VA & Acid

### #00 — PolyBLEP Smoke (`fl.polyblep.smoke`)

- **Sumilla / Summary:** Band-limited PolyBLEP virtual analog reference oscillator featuring Saw, Pulse, and Triangle cores with analog drift and sub.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Sub-bass**, **Classic VA mono leads**, **Dry reference layers**, **Chiptune/retro pulse lines**, **Fast modulation testing**
- **Macros:** `M1 Shape` · `M2 PW` · `M3 Detune` · `M4 Drift` · `M5 Color` · `M6 Sub` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - PolyBLEP anti-aliased transitions across full MIDI pitch range
  - Continuous pulse-width & sub-octave mix
  - Per-voice micro-drift & gentle internal drive
  - Ultra-low CPU footprint ideal for high polyphony
- **Limitations & Pairing Tips:**
  - Single-oscillator simplicity with fewer built-in harmonics than dual/hybrid VA engines; pair with Dual ZDF filter or HYPER8/TIDAL-DS for richer motion.

### #01 — VA PRO (`fl.vapro`)

- **Sumilla / Summary:** Classic dual-oscillator virtual analog synthesizer with sub/noise mixer, integrated filter tracking, and stereo width.
- **Presets:** `37` audited factory presets
- **Best Instruments & Uses:** **Punchy analog basses**, **Warm brass stabs**, **Synthwave leads**, **Lush polyphonic pads**, **Plucked arpeggios**
- **Macros:** `M1 Shape` · `M2 Osc2` · `M3 Sub/Ns` · `M4 Cutoff` · `M5 Reso` · `M6 KeyTrk` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - Two detunable VA oscillators plus sub & noise source
  - Keyboard-tracking filter cutoff with soft saturation
  - Dedicated drive & stereo spread controls
  - Balanced mix presence out of the box
- **Limitations & Pairing Tips:**
  - Fixed dual-osc architecture without hard-sync/Poly-Mod routing; reach for PROPHET-R4 (#62) or TIDAL-DS (#56) for complex cross-mod.

### #29 — SUBHARM (`subharm`)

- **Sumilla / Summary:** Mixtur-Trautonium inspired 4-voice integer subharmonic divider bank with resonant formant filtering.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Monumental sub-bass**, **Vintage cinema organs**, **Berlin-School sequences**, **Polyrhythmic harmonic drones**, **Thick octave leads**
- **Macros:** `M1 Div1` · `M2 Div2` · `M3 SubMix` · `M4 Formant` · `M5 Cutoff` · `M6 Reso` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - Dual tunable integer subharmonic divisors
  - Sub-mix balance & formant resonance
  - Drive & ZDF resonant cutoff
  - Rich, monumental vintage poly-divider warmth
- **Limitations & Pairing Tips:**
  - Sub-ratios lower fundamental sharply—avoid playing dense low-register chords to prevent mud below 120 Hz.

### #37 — ACID-303 (`acid_303`)

- **Sumilla / Summary:** Band-limited PolyBLEP saw/square acid synthesizer with accent envelope driving a ZDF Diode 303 ladder.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Acid techno basslines**, **Psytrance squelches**, **Punchy house basses**, **Aggressive electro leads**, **Sequenced 16th hooks**
- **Macros:** `M1 Wave` · `M2 Cutoff` · `M3 Reso` · `M4 EnvMod` · `M5 Decay` · `M6 Accent` · `M7 Drive` · `M8 Spread`
- **Key Features:**
  - Authentic Diode-ladder nonlinear resonance
  - Accent-linked cutoff & decay behavior
  - Continuous EnvMod, Drive & Stereo Spread
  - Zero-delay stability across full squelch range
- **Limitations & Pairing Tips:**
  - Unmistakably monophonic/acid character; layer with SUPERSAW-7 (#49) or TIDAL-DS (#56) for wide lush chords.

### #49 — SUPERSAW-7 (`supersaw7`)

- **Sumilla / Summary:** 7-voice JP-style PolyBLEP detuned supersaw with tracking HPF, sub, analog drift, and stereo spread.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Trance/EDM euphoric leads**, **Wide supersaw chord stacks**, **Synthwave anthems**, **Future-bass drops**, **Rich cinematic brass pads**
- **Macros:** `M1 Detune` · `M2 Mix` · `M3 Cutoff` · `M4 Reso` · `M5 Sub` · `M6 HPF` · `M7 Drift` · `M8 Width`
- **Key Features:**
  - 7 phase-free PolyBLEP saw oscillators per voice
  - Tracking high-pass filter keeps lows clean
  - Sub oscillator & gentle analog pitch drift
  - Huge festival-ready stereo spread
- **Limitations & Pairing Tips:**
  - Wide dense spectrum can mask vocals or snare mids; carve room with EQ 4-BAND or HPF.

### #55 — CHORD-MEM (`chord_mem`)

- **Sumilla / Summary:** 4-note chord memory workstation engine with 12 musical voicings, inversions, PolyBLEP oscs, and TPT filter.
- **Presets:** `36` audited factory presets
- **Best Instruments & Uses:** **House/techno chord stabs**, **One-finger lush pads**, **Neo-soul keys**, **Future-garage chops**, **Rapid sketching**
- **Macros:** `M1 Voicing` · `M2 Invers` · `M3 Wave` · `M4 Cutoff` · `M5 Reso` · `M6 EnvMod` · `M7 Detune` · `M8 Width`
- **Key Features:**
  - 12 instant chord voicings + inversion control
  - Built-in detune, filter envelope & resonance
  - Full minor/major/7th/9th/sus stacks per single key
  - Effortless deep-house & techno chord stabs
- **Limitations & Pairing Tips:**
  - Fixed 4-note internal voicing offsets—transpose or automate Voicing carefully to stay strictly inside modal keys.

### #58 — BS-MONO (`bs_mono`)

- **Sumilla / Summary:** Dual PolyBLEP/BLAMP DCO bass/acid synth with sub, DCO2-to-filter FM, OTA/303 ZDF ladder, and wobble LFO.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Heavy analog bass**, **Dubstep/UKG wobble bass**, **Electro & acid lines**, **Driving synthwave bass**, **Punchy mono leads**
- **Macros:** `M1 Shape` · `M2 Sub` · `M3 FiltFM` · `M4 Cutoff` · `M5 Reso` · `M6 Drive` · `M7 Wobble` · `M8 Diode`
- **Key Features:**
  - Zero-alias PolyBLEP/BLAMP DCOs + sub-oscillator
  - Audio-rate DCO2-to-filter FM grit
  - Switchable OTA / 303 Diode ZDF ladder
  - Built-in wobble LFO for rhythmic bass motion
- **Limitations & Pairing Tips:**
  - Voiced aggressively for bass & lead presence; dial back Drive/FiltFM for soft background pads.

### #62 — PROPHET-R4 (`prophet_r4`)

- **Sumilla / Summary:** Clean-room dual-VCO polyphonic VA inspired by classic 5-voice analog flagships with hard sync, Poly-Mod & Curtis ladder.
- **Presets:** `37` audited factory presets
- **Best Instruments & Uses:** **Classic analog brass pads**, **Warm polyphonic keys**, **Expressive sync leads**, **Vintage funk bass**, **Analog string washes**
- **Macros:** `M1 Shape` · `M2 Detune` · `M3 Sync` · `M4 PolyMod` · `M5 Cutoff` · `M6 Reso` · `M7 Noise` · `M8 Vintage`
- **Key Features:**
  - Hard sync & authentic Poly-Mod cross-modulation
  - Curtis-style 4-pole ZDF resonant ladder filter
  - Adjustable vintage component slop & noise mixer
  - Warm, broad brassy harmonic density
- **Limitations & Pairing Tips:**
  - Classic 2-VCO palette favors warmth over extreme digital/metallic FX; pair with TIDAL-DS (#56) for wavetable/FM hybrids.

### #75 — SID-8580 (`sid8580`)

- **Sumilla / Summary:** 3-voice hybrid chiptune engine modeling 6581/8580 architecture with 23-bit LFSR noise, ring/sync, and chip arp.
- **Presets:** `34` audited factory presets
- **Best Instruments & Uses:** **C64/retro chiptune leads**, **Fast video-game chord arps**, **Acidic 8580 basses**, **Sci-fi laser FX**, **Synthwave nostalgia pads**
- **Macros:** `M1 Wave` · `M2 PW` · `M3 SyncRing` · `M4 ArpTbl` · `M5 Filter` · `M6 Reso` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - Triangle, Saw, PWM Pulse & exact 23-bit Galois LFSR noise
  - Cross-voice hard sync & ring modulation matrix
  - Built-in rapid tracker-style chord arpeggiator
  - Clean 8580-style multi-mode ZDF resonant filter
- **Limitations & Pairing Tips:**
  - Intentionally raw, bright retro character; roll off highs with LP or add subtle reverb for modern cinematic blends.


## Family: Physical

### #02 — COLLIDE-NL (`fl.collide_nl`)

- **Sumilla / Summary:** Nonlinear coupled-oscillator percussion and metallic resonator simulating struck/colliding rigid bodies.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Industrial percussion**, **Gamelan & tubular bells**, **Prepared-piano hits**, **Metallic risers**, **Foley impacts**
- **Macros:** `M1 Mass` · `M2 Stiff` · `M3 Coupl` · `M4 Damp` · `M5 Strike` · `M6 Inharm` · `M7 Body` · `M8 Width`
- **Key Features:**
  - Bidirectional nonlinear coupling between modes
  - Continuous mass, stiffness & inharmonicity shaping
  - Velocity-sensitive strike excitation
  - Natural metallic clang to woody knock morphing
- **Limitations & Pairing Tips:**
  - Strongly inharmonic at high coupling; harder to tune cleanly for standard Western chord progressions without lowering Coupl/Inharm.

### #13 — PIANO-PM (`fl.piano_pm`)

- **Sumilla / Summary:** 3-string unison physical-modeling piano with stiffness dispersion, felt hammer voicing, and soundboard coupling.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Intimate felt upright piano**, **Bright pop/rock piano**, **Ambient prepared piano**, **Plucked harp-piano hybrids**, **Neo-classical chords**
- **Macros:** `M1 Hammer` · `M2 Stiff` · `M3 Decay` · `M4 Unison` · `M5 Lid` · `M6 Soundbd` · `M7 Felts` · `M8 Width`
- **Key Features:**
  - Physically modeled hammer hardness & soft felt layer
  - String stiffness inharmonicity & unison detune
  - Adjustable lid opening & soundboard resonance
  - Zero sample memory footprint
- **Limitations & Pairing Tips:**
  - Synthesized physical model rather than gigabyte multisampled grand; pair with ROMPLER-SF (#68) for classic recorded piano realism.

### #14 — PLATE-2D (`fl.plate_2d`)

- **Sumilla / Summary:** 2D Kirchhoff-Love finite-difference vibrating plate plus modal hybrid for shimmering metallic acoustics.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Gongs & cymbals**, **Thunder sheets**, **Vibraphone/marimba hits**, **Industrial metallic beds**, **Dramatic film hits**
- **Macros:** `M1 Mode` · `M2 Tension` · `M3 Damp` · `M4 StrikeX` · `M5 StrikeY` · `M6 Pickup` · `M7 Bright` · `M8 Width`
- **Key Features:**
  - Controllable strike X/Y & pickup coordinates
  - Continuous plate tension, damping & mode blend
  - Natural stereo metallic bloom
  - Responsive to velocity & rapid rolls
- **Limitations & Pairing Tips:**
  - Higher per-voice math cost during long tails; manage polyphony or shorten Damp when layering dense chords.

### #15 — WIND-BOW (`fl.wind_bow`)

- **Sumilla / Summary:** Unified physical-model waveguide covering flute/jet, single-reed, brass, and Helmholtz bowed string behaviors.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Solo flute & shakuhachi**, **Clarinet/reed melodies**, **Expressive solo violin/cello**, **Chamber textures**, **Bowed metallic drones**
- **Macros:** `M1 Model` · `M2 Breath` · `M3 Press` · `M4 Position` · `M5 Tone` · `M6 Vibrato` · `M7 Noise` · `M8 Width`
- **Key Features:**
  - Multi-model acoustic waveguide selector
  - Expressive breath/bow pressure & contact position
  - Built-in vibrato & air/rosin noise control
  - Strong dynamic response to MPE/aftertouch
- **Limitations & Pairing Tips:**
  - High breath/pressure settings can squeak or overblow authentically; modulate Breath smoothly with velocity, mod wheel, or MPE.

### #18 — BRASS-LIP (`brass_lip`)

- **Sumilla / Summary:** Coupled 2D lip-reed brass waveguide modeling embouchure tension, flared bore reflection, and horn mute.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Solo trumpet & French horn**, **Trombone swells**, **Muted jazz brass**, **Epic trailer brass stabs**, **Funk horn lines**
- **Macros:** `M1 LipTns` · `M2 Breath` · `M3 Bore` · `M4 Bell` · `M5 Mute` · `M6 Growl` · `M7 Vibrato` · `M8 Width`
- **Key Features:**
  - Physical lip tension vs. breath pressure dynamics
  - Bore geometry, bell flare & mute filter modeling
  - Expressive growl & lip vibrato control
  - Authentic brassy blare on high velocity
- **Limitations & Pairing Tips:**
  - Sensitive to extreme LipTns/Breath mismatches; narrow sweet spot rewards mapping expression or mod wheel to Breath.

### #20 — SCANNED (`scanned`)

- **Sumilla / Summary:** 64-mass damped ring scanned synthesis engine interpolated via cubic Hermite stereo scanning.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Warm evolving cello pads**, **Metallic bowed textures**, **Living basslines**, **Ambient choral swells**, **Experimental plucks**
- **Macros:** `M1 Mass` · `M2 Spring` · `M3 Damp` · `M4 ScanHz` · `M5 Hammer` · `M6 Coupl` · `M7 Bright` · `M8 Width`
- **Key Features:**
  - Real-time physics simulation of 64 coupled masses
  - Adjustable scan rate decoupling timbre from pitch
  - Hammer impulse excitation & damping control
  - Rich, slow-evolving harmonic animations
- **Limitations & Pairing Tips:**
  - Fast pitch jumps take a moment to settle physically; lower Damp/Spring coupling for tighter melodic agility.

### #22 — PHISEM (`phisem`)

- **Sumilla / Summary:** PHISEM stochastic Poisson particle collision synth driving 4-mode passive acoustic cavities.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Shakers & maracas**, **Tambourines & sleigh bells**, **Cabasa & wind chimes**, **Rain/gravel foley**, **Rhythmic hi-hat layers**
- **Macros:** `M1 Shake` · `M2 Decay` · `M3 Reson` · `M4 Pitch` · `M5 Mat` · `M6 Noise` · `M7 Bright` · `M8 Width`
- **Key Features:**
  - Physically motivated bean/sand/maraca collision timing
  - Tunable passive resonant cavity & material voicing
  - Instant shake intensity & decay control
  - Natural non-repeating organic hits
- **Limitations & Pairing Tips:**
  - Designed primarily for unpitched/semi-pitched percussion; limited harmonic sustain for melodic pad/lead roles.

### #27 — PORT-HAM (`port_ham`)

- **Sumilla / Summary:** Symplectic Störmer-Verlet Port-Hamiltonian Duffing resonator guaranteeing energy-conserving nonlinear oscillation.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Elastic bass plucks**, **Analog brass/strings**, **Nonlinear bell hits**, **Modular percussion**, **Expressive experimental leads**
- **Macros:** `M1 Damp` · `M2 Duffing` · `M3 Force` · `M4 Substep` · `M5 Tone` · `M6 Drive` · `M7 Bias` · `M8 Width`
- **Key Features:**
  - Symplectic integration prevents numerical blow-up
  - Authentic Duffing hardening-spring pitch bend
  - Adjustable substep precision & forcing drive
  - Warm woody-to-metallic resonance
- **Limitations & Pairing Tips:**
  - Extreme Duffing forcing pulls pitch sharp dynamically; calibrate Force carefully when layering with fixed-pitch instruments.

### #39 — WGUIDE-K (`wguide_k`)

- **Sumilla / Summary:** Extended Karplus-Strong fractional-delay dual-string waveguide with sympathetic coupling and bowing mode.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Acoustic/nylon guitar plucks**, **Harp & koto**, **Electric bass plucks**, **Bowed dulcimer drones**, **Folk/world melodies**
- **Macros:** `M1 PickPos` · `M2 Sustain` · `M3 Damp` · `M4 Dispr` · `M5 SympMix` · `M6 Detune` · `M7 Bow` · `M8 Width`
- **Key Features:**
  - Fractional-delay precision tuning
  - Pick position comb filtering & dispersion
  - Sympathetic dual-string shimmer
  - Smooth transition from pluck to continuous bow
- **Limitations & Pairing Tips:**
  - Very high Sustain + Bow can saturate gently; keep Damp balanced for clean chord articulation.

### #44 — FRODHES (`frodhes`)

- **Sumilla / Summary:** Electro-mechanical tine electric piano model featuring bell strike, asymmetric pickup bark, and stereo tremolo.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Rhodes/EP neo-soul chords**, **Lo-fi hip-hop keys**, **Jazz fusion comps**, **Dreamy ambient ballads**, **Funk electric piano**
- **Macros:** `M1 Bell` · `M2 Bark` · `M3 Bias` · `M4 Decay` · `M5 TremHz` · `M6 TremDp` · `M7 Thump` · `M8 Width`
- **Key Features:**
  - Independent bell transient & tine bark saturation
  - Classic sinusoidal/stereo autopan tremolo
  - Authentic key-thump mechanical noise
  - Warm velocity-sensitive dynamic range
- **Limitations & Pairing Tips:**
  - Warm mid-centric tine voice; brighten with EXCITER or AIR-VERB if you need sparkly acoustic grand sheen.

### #50 — MODAL-BAR (`modal_bar`)

- **Sumilla / Summary:** 12-mode Euler-Bernoulli beam and circular bell complex-conjugate resonator bank.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Marimba & vibraphone**, **Glockenspiel & celesta**, **Church & tubular bells**, **Kalimba plucks**, **Film-score shimmer hits**
- **Macros:** `M1 Material` · `M2 Mallet` · `M3 Decay` · `M4 Inharm` · `M5 Position` · `M6 Shimmer` · `M7 Damp` · `M8 Width`
- **Key Features:**
  - Material morph (wood, marimba, steel, glass, bell)
  - Mallet hardness & strike-position node filtering
  - Adjustable inharmonicity & shimmer tail
  - Crisp zero-sample acoustic realism
- **Limitations & Pairing Tips:**
  - Purely percussive/decaying struck envelope; blend with pad engines for sustained harmonic beds.

### #52 — MEMBRANE-DR (`membrane_dr`)

- **Sumilla / Summary:** 10-mode Bessel circular acoustic membrane drum with tension pitch bloom, snare wire, and cavity resonance.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Acoustic & orchestral toms**, **Timpani swells**, **Frame drums & tabla-like hits**, **Snare/rim layers**, **Cinematic taiko impacts**
- **Macros:** `M1 StrikeR` · `M2 Tension` · `M3 PitchEnv` · `M4 Damp` · `M5 Snare` · `M6 Cavity` · `M7 Rim` · `M8 Width`
- **Key Features:**
  - True Bessel-mode circular drumhead ratios
  - Strike radius shifts fundamental vs. rim overtones
  - Dynamic pitch bloom, snare buzz & body cavity
  - Highly responsive to velocity dynamics
- **Limitations & Pairing Tips:**
  - Focused on drumhead percussion; combine with X0X-KIT (#74) for full multi-voice beat kits.

### #53 — SYMP-SITAR (`symp_sitar`)

- **Sumilla / Summary:** Fractional-delay waveguide string with curved jawari bridgebuzz and 4 sympathetic drone strings.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Sitar & tanpura drones**, **Sarod/world string leads**, **Psychedelic plucked riffs**, **Cinematic world-fusion beds**, **Modal raga solos**
- **Macros:** `M1 Jawari` · `M2 PluckPos` · `M3 Sustain` · `M4 SympMix` · `M5 Damp` · `M6 Drone` · `M7 Bright` · `M8 Width`
- **Key Features:**
  - Nonlinear curved jawari bridge simulation
  - 4 sympathetic drone strings ringing with pitch
  - Adjustable pluck position & damping
  - Rich shimmering harmonic bloom
- **Limitations & Pairing Tips:**
  - Jawari buzz + sympathetic drones build rich energy rapidly; trim SympMix/Drone on fast busy passages.

### #64 — MI-RINGS (`mi_rings`)

- **Sumilla / Summary:** Vendored MIT Mutable Instruments Rings modal, sympathetic string, and FM resonator physical voice.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Ambient harp & guitar plucks**, **Glass bells & marimbas**, **Sympathetic drone pads**, **Modular techno stabs**, **Dreamy film motifs**
- **Macros:** `M1 Model3` · `M2 Struct` · `M3 Bright` · `M4 Damp` · `M5 Pos` · `M6 Sustain` · `M7 Body` · `M8 Width`
- **Key Features:**
  - 3 classic resonator models (modal, sympathetic, FM)
  - Exact Struc/Bright/Damp/Pos acoustic shaping
  - Rich natural decay & sympathetic body bloom
  - Iconic tactile ambient harp/bell tone
- **Limitations & Pairing Tips:**
  - High Sustain/Damp rings long across dense chords—manage polyphony or mute tails with gentle gating.

### #67 — MI-ELEMENTS (`mi_elements`)

- **Sumilla / Summary:** Clean-room coupled blow/bow/strike exciter feeding a 12-mode stereo passive modal resonator bank.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Exotic acoustic hybrids**, **Bowed bells & vibraphones**, **Airy woodwind-string blends**, **Cinematic impacts**, **Tactile plucks**
- **Macros:** `M1 Blow` · `M2 Bow` · `M3 Strike` · `M4 Geom` · `M5 Bright` · `M6 Damp` · `M7 Space` · `M8 Width`
- **Key Features:**
  - Simultaneous blendable Blow, Bow & Strike exciters
  - 12-mode stereo geometry/brightness/damping bank
  - Integrated resonant space control
  - Hyper-organic acoustic hybrid sound design
- **Limitations & Pairing Tips:**
  - Combining all 3 exciters at max can mask transients; focus 1–2 exciters per patch for cleanest acoustic realism.


## Family: Granular & Chaos

### #03 — SEEDS (`fl.seeds`)

- **Sumilla / Summary:** Organic physical seed-grain and resonant excitation engine generating evolving acoustic-like clouds.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Organic ambient beds**, **Rain/foliage textures**, **Breathy mallet pads**, **Film-score transitions**, **Generative soundscapes**
- **Macros:** `M1 Density` · `M2 GrainMs` · `M3 Pitch` · `M4 Scatter` · `M5 Formant` · `M6 Tone` · `M7 Flutter` · `M8 Width`
- **Key Features:**
  - Micro-grain density and duration control (ms)
  - Integrated formant & tone sculpting
  - Pitch scatter with subtle analog flutter
  - Smooth transition from pluck to continuous shimmer
- **Limitations & Pairing Tips:**
  - Loose transient definition at low density; layer with PIANO-PM (#13) or X0X-KIT (#74) when sharp rhythmic attacks are required.

### #06 — TAPE-TRON (`fl.tapetron`)

- **Sumilla / Summary:** Vintage tape-loop replay and pitch-flutter character engine recreating aged Mellotron-style nostalgia.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Lo-fi strings & choir**, **Haunted cinema keys**, **Vaporwave pads**, **Warm flute loops**, **Boom-bap sample beds**
- **Macros:** `M1 Flutter` · `M2 Wow` · `M3 Sat` · `M4 Hiss` · `M5 Tone` · `M6 Slip` · `M7 Age` · `M8 Width`
- **Key Features:**
  - Controllable wow, flutter, slip & magnetic saturation
  - Adjustable tape hiss & aging coloration
  - Warm mid-forward frequency contour
  - Natural stereo drift without external FX
- **Limitations & Pairing Tips:**
  - Intentionally rolls off extreme highs and lows; not suited for clinical hi-fi subs or razor-sharp digital transients.

### #10 — MOSAIC (`fl.mosaic`)

- **Sumilla / Summary:** Concatenative kNN descriptor-space granular engine assembling evolving timbres from micro-grains.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Evolving microsound pads**, **Found-sound textures**, **Glitchy melodic stabs**, **Experimental scoring**, **Granular ambience**
- **Macros:** `M1 Grain` · `M2 Cluster` · `M3 Pitch` · `M4 Smooth` · `M5 Select` · `M6 Jitter` · `M7 Tone` · `M8 Width`
- **Key Features:**
  - Descriptor-guided grain clustering & selection
  - Adjustable grain size, smoothness & pitch jitter
  - Organic timbral cross-breeding
  - Pairs directly with Mosaic embedding workflows
- **Limitations & Pairing Tips:**
  - Less predictable pitch center at high Jitter/Select; constrain with the scale quantizer or lower Jitter for tonal melodies.

### #12 — GENDYN (`fl.gendyn`)

- **Sumilla / Summary:** Xenakis-inspired GENDYN stochastic breakpoint random-walk synthesizer for restless dynamic timbres.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Avant-garde drones**, **Chaotic basslines**, **Gritty electro leads**, **Generative sound art**, **Unpredictable SFX**
- **Macros:** `M1 AmpWalk` · `M2 DurWalk` · `M3 Barriers` · `M4 Smooth` · `M5 Steps` · `M6 Tone` · `M7 Symm` · `M8 Width`
- **Key Features:**
  - Independent amplitude & duration random walks
  - Reflective mirror barriers & symmetry control
  - Adjustable breakpoint count & smoothing
  - Unique living waveform motion every note
- **Limitations & Pairing Tips:**
  - Inherent pitch/amplitude drift resists sterile pop tuning; tighten Barriers & Smooth when stable melodies are desired.

### #17 — PULSAR (`pulsar`)

- **Sumilla / Summary:** Curtis Roads pulsar synthesis engine generating masked formant bursts with duty-cycle pitch/timbre decoupling.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Glitch/IDM rhythms**, **Laser/vocal formant leads**, **Granular bass pulses**, **Poly-rhythmic textures**, **Sci-fi telemetry SFX**
- **Macros:** `M1 Rate` · `M2 Duty` · `M3 Formant` · `M4 Mask` · `M5 Wave` · `M6 Jitter` · `M7 Tilt` · `M8 Width`
- **Key Features:**
  - Independent fundamental rate, duty cycle & formant freq
  - Burst masking & jitter for stuttering rhythms
  - Selectable carrier wavelet shapes
  - Crisp spectral sculpting without filters
- **Limitations & Pairing Tips:**
  - Very short duty cycles drop perceived loudness quickly; keep Rate/Duty balanced or boost gently with PAR COMP FX.

### #19 — SWARM-3D (`swarm3d`)

- **Sumilla / Summary:** 8-agent 3D Boids flocking micro-swarm engine featuring Doppler pitch shifts and Oberheim SEM filter morphing.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Swarming string/insect pads**, **Cinematic horror risers**, **Spatial ambient clouds**, **Thick animated unison leads**, **Generative sound design**
- **Macros:** `M1 Cohesion` · `M2 Sep` · `M3 Align` · `M4 Speed` · `M5 Doppler` · `M6 SEM` · `M7 Scatter` · `M8 Width`
- **Key Features:**
  - Real-time cohesion/separation/alignment flocking
  - Built-in 3D Doppler shift & spatial scatter
  - Integrated SEM LP–Notch–HP morph filter
  - Perpetually evolving organic ensemble movement
- **Limitations & Pairing Tips:**
  - Chaotic detuning makes crisp single-note staccato bass muddy; ideal for stereo width, motion, and atmospheric layers.

### #26 — ATTRACTOR (`attractor`)

- **Sumilla / Summary:** RK4-integrated 3D chaotic attractor ODE synthesizer (Lorenz, Rössler, Chua, Halvorsen).
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Evolving sci-fi drones**, **Dark industrial bass**, **Aggressive glitch leads**, **Generative soundscapes**, **Tension risers**
- **Macros:** `M1 System` · `M2 Rate` · `M3 Sigma` · `M4 Chaos` · `M5 Blend` · `M6 Cutoff` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - 4 classic nonlinear dynamical systems
  - Real-time rate, sigma & chaos bifurcation knobs
  - Integrated cutoff & drive stage
  - Organic non-periodic evolution
- **Limitations & Pairing Tips:**
  - Chaos knob intentionally destabilizes periodicity and tuning; keep Chaos moderate for playable pitched passages.

### #28 — MORPHO-RD (`morpho_rd`)

- **Sumilla / Summary:** 1D Gray-Scott reaction-diffusion PDE ring scanned continuously at audio rate for morphogenetic timbres.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Living ambient drones**, **Biomorphic pads**, **Alien basslines**, **Psytrance textures**, **Generative cinema beds**
- **Macros:** `M1 Feed` · `M2 Kill` · `M3 Diff` · `M4 Scan` · `M5 Rate` · `M6 Tilt` · `M7 Anchor` · `M8 Width`
- **Key Features:**
  - Real-time PDE Feed, Kill & Diffusion controls
  - Continuous wavetable-like ring scan
  - Spectral tilt & pitch-anchoring control
  - Self-organizing stripe/spot harmonic evolution
- **Limitations & Pairing Tips:**
  - Some Feed/Kill extremes collapse to silence or flat buzz; keep within active morphogenesis bands for richest motion.

### #38 — BYTEBEAT (`bytebeat`)

- **Sumilla / Summary:** Anti-aliased pitch-tracked bitwise bytebeat synthesizer (4× boxcar oversampling + ZDF lowpass).
- **Presets:** `33` audited factory presets
- **Best Instruments & Uses:** **Chiptune/8-bit bass**, **Glitch/hyperpop leads**, **Industrial noise riffs**, **Retro arcade SFX**, **Experimental sequences**
- **Macros:** `M1 Formula` · `M2 ShiftA` · `M3 ShiftB` · `M4 Octave` · `M5 Cutoff` · `M6 Reso` · `M7 Anchor` · `M8 Offset`
- **Key Features:**
  - Multiple classic algorithmic bitwise formulas
  - Interactive ShiftA/ShiftB integer mutations
  - Musical pitch tracking with octave control
  - Oversampled ZDF LP keeps harsh aliasing musical
- **Limitations & Pairing Tips:**
  - Wildly chaotic parameter jumps between integer shifts; awesome for live glitch performance, less predictable for gentle ballads.

### #40 — GLISSON (`glisson`)

- **Sumilla / Summary:** Microsound granular cloud synthesizer with per-grain exponential pitch glissando.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Sweeping ambient risers**, **Bird/chime-like shimmer**, **Psychedelic textures**, **Experimental film cues**, **Dreamy harp clouds**
- **Macros:** `M1 Rate` · `M2 Dur` · `M3 Gliss` · `M4 Scatter` · `M5 Bright` · `M6 Core` · `M7 Shimmer` · `M8 Width`
- **Key Features:**
  - Adjustable grain rate, duration & gliss slope
  - Stereo scatter & shimmer harmonic core
  - Fluid upward/downward pitch-swoop clouds
  - Click-free Hann grain windowing
- **Limitations & Pairing Tips:**
  - Heavy gliss obscures strict chord roots; keep Gliss centered near neutral when locking tightly to harmonic progressions.

### #41 — ITER-MOD (`iter_mod`)

- **Sumilla / Summary:** Anti-aliased discrete nonlinear iterative map synth (Arnold circle, sine, logistic, Hénon).
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Biting industrial leads**, **Glitch percussive blips**, **Nonlinear acid bass**, **Chaotic arpeggio voices**, **Sci-fi sound design**
- **Macros:** `M1 Map` · `M2 K` · `M3 Clock` · `M4 Cutoff` · `M5 Reso` · `M6 Omega` · `M7 Anchor` · `M8 Width`
- **Key Features:**
  - 4 classic chaotic iterative map modes
  - Bifurcation control K & clock decimation
  - Built-in resonant filter & pitch anchor
  - Metallic-to-acidic harmonic range
- **Limitations & Pairing Tips:**
  - Rapid bifurcation regions introduce noise bursts; lower K or filter down with Cutoff for smooth melodic parts.

### #42 — TEXTURA (`textura`)

- **Sumilla / Summary:** Sparse velvet-noise statistical texture engine exciting 6 passive modal resonant bands.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Wind & chime beds**, **Vinyl/rain ambient pads**, **Soft bowed-glass drones**, **Minimalist soundtracks**, **Organic percussion dust**
- **Macros:** `M1 Density` · `M2 Stretch` · `M3 Q` · `M4 Motion` · `M5 Anchor` · `M6 Tilt` · `M7 Breath` · `M8 Width`
- **Key Features:**
  - Click-free velvet-noise sparse impulse stream
  - 6 tunable high-Q modal resonant filters
  - Motion drift, density & spectral tilt
  - Light CPU for lush organic ambience
- **Limitations & Pairing Tips:**
  - Low fundamental punch; excels as upper-register sparkle or glue beneath warm bass/chord engines.

### #43 — NOISE-PRO (`noise_pro`)

- **Sumilla / Summary:** Continuous 1/f^α colored noise synthesizer with passive pitch-comb resonator and LFSR crush.
- **Presets:** `35` audited factory presets
- **Best Instruments & Uses:** **Snare/hi-hat layers**, **Ocean/wind/surf beds**, **Risers & white-noise sweeps**, **Lo-fi radio hiss**, **Breathy synth woodwinds**
- **Macros:** `M1 Color` · `M2 CombFb` · `M3 BP1` · `M4 BP2` · `M5 LFSR` · `M6 Crush` · `M7 FormMix` · `M8 Width`
- **Key Features:**
  - Continuous white–pink–brown–violet noise color
  - Pitched comb feedback & dual bandpass peaks
  - Vintage LFSR & bit-crush texture
  - Mixable dry noise vs. pitched formant blend
- **Limitations & Pairing Tips:**
  - Primarily a noise/texture engine; rely on pitched comb/BP tuning for subtle tonal cues rather than pure melodic leads.

### #54 — FBM-DRONE (`fbm_drone`)

- **Sumilla / Summary:** Continuous 1/f^β fractional Brownian noise driving 6 resonant harmonic TPT bandpass bands.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Meditative ambient drones**, **Dark cinema tension beds**, **Infinite wind-chord washes**, **Sleep/focus soundscapes**, **Texture gluing**
- **Macros:** `M1 Slope` · `M2 ResonQ` · `M3 Chord` · `M4 Drift` · `M5 SubTone` · `M6 Breath` · `M7 Tilt` · `M8 Width`
- **Key Features:**
  - Smooth pink/brown spectral slope control
  - High-Q chordal resonator tuning
  - Organic slow drift & sub-tone reinforcement
  - Never cycles or repeats like static loops
- **Limitations & Pairing Tips:**
  - Slow resonant swell makes it unsuitable for snappy rhythmic basslines or sharp solo leads.

### #59 — GRIMM (`grimm`)

- **Sumilla / Summary:** Dark ambient and dungeon synth featuring ghost-choir formants, vinyl dust, tape wow, and a 4-line Hadamard FDN.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Dungeon synth & dark ambient**, **Horror cinema drones**, **Haunted organ/choir pads**, **Post-apocalyptic scores**, **Slow gothic leads**
- **Macros:** `M1 Detune` · `M2 Sub` · `M3 Choir` · `M4 Vowel` · `M5 Dust` · `M6 Wow` · `M7 Reverb` · `M8 Drive`
- **Key Features:**
  - Built-in 4-line Hadamard FDN cavern reverb
  - Haunting ghost-choir vowel formants
  - Integrated vinyl dust, tape wow & soft drive
  - Instant gothic/dungeon atmosphere on one track
- **Limitations & Pairing Tips:**
  - Built-in reverb tail intentionally blurs dry transients; keep Reverb low when tight rhythmic clarity is needed.

### #60 — GRNSM (`grnsm`)

- **Sumilla / Summary:** Polyphonic granular/WSOLA engine over 8 procedural corpora with 6 overlapping Hann grains and ZDF SVF.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Lush granular pads**, **Ambient texture morphs**, **Crystalline vocal washes**, **Cinematic time-freeze beds**, **Organic pluck clouds**
- **Macros:** `M1 Corpus` · `M2 Pos` · `M3 Spray` · `M4 Density` · `M5 Dur` · `M6 Cutoff` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - 8 built-in procedural sound corpora
  - 6 overlapping Hann grains with spray & position
  - WSOLA-inspired smooth duration control
  - Integrated ZDF SVF filter & drive
- **Limitations & Pairing Tips:**
  - Operates over 8 built-in corpora rather than live arbitrary sample buffers; use STRETCH-RESYN (#77) for freeze/pitch-shift focus.

### #71 — MI-BEADS Cloud (`mi_beads`)

- **Sumilla / Summary:** Clean-room Roads 2001 polyphonic granular texture cloud featuring seed lock, pitch drift, freeze, and stereo scatter.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Infinite ambient pads**, **Frozen shimmer tails**, **Cinematic soundscapes**, **Experimental glitch clouds**, **Atmospheric intros**
- **Macros:** `M1 Density` · `M2 SizeMs` · `M3 Texture` · `M4 PitchRnd` · `M5 Feedbk` · `M6 Color` · `M7 SeedLock` · `M8 Width`
- **Key Features:**
  - Deterministic SeedLock for repeatable clouds
  - Independent grain Density, Size (ms) & Texture
  - Self-feeding ambient tail & pitch randomization
  - Lush wide stereo grain scatter
- **Limitations & Pairing Tips:**
  - Diffuse, washed-out attack at high Density/Feedback; pair with percussive/lead engines for rhythmic definition.


## Family: FM & Wavefold

### #04 — HYPER8 (`fl.hyper8`)

- **Sumilla / Summary:** 8-operator configurable DAG FM/PM synthesizer supporting classic electric tones through savage modern metallic growls.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **FM basses**, **Glassy DX/modern bells**, **Clavinet & tine keys**, **Dubstep/DnB growls**, **Crystalline plucks**
- **Macros:** `M1 Algo` · `M2 FMIdx` · `M3 Ratio` · `M4 Feedbk` · `M5 Fold` · `M6 Decay` · `M7 Bright` · `M8 Width`
- **Key Features:**
  - 8 phase-modulation operators with selectable DAG algorithms
  - Per-patch feedback, harmonic ratio & wavefold stage
  - Independent decay & brightness macro control
  - Crisp high-order harmonic generation
- **Limitations & Pairing Tips:**
  - Steep timbral jumps at high FMIdx and Fold; use subtle modulation or ZDF LP smoothing to prevent harshness in the upper mids.

### #08 — MODULAR-X (`fl.modularx`)

- **Sumilla / Summary:** Semi-modular West-Coast inspired voice engine combining wavefolding, ring modulation, and resonant filtering.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **West-Coast plucks**, **IDM/experimental bass**, **Bleep-bloop modular seqs**, **Aggressive acid leads**, **Sci-fi FX**
- **Macros:** `M1 Patch` · `M2 Index` · `M3 Fold` · `M4 Cutoff` · `M5 Reso` · `M6 Ring` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - Selectable internal patch topologies
  - Integrated wavefolder + ring modulator + drive
  - Tight resonant filter stage inside the voice
  - Wide range from polite woodwind to Buchla squelch
- **Limitations & Pairing Tips:**
  - Complex interactions between Patch, Fold, and Ring can surprise beginners; start with Drive/Ring low before automating macros.

### #16 — TZFM-LPG (`tzfm_lpg`)

- **Sumilla / Summary:** Through-zero linear FM oscillator feeding a dual-RC vactrol Sallen-Key lowpass gate (LPG).
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Buchla-style bongos/plucks**, **Rubberized techno bass**, **Clean glassy FM bells**, **Syncopated percussive arps**, **Expressive solo tones**
- **Macros:** `M1 Ratio` · `M2 TZFM` · `M3 Shape` · `M4 Vactrol` · `M5 Decay` · `M6 Reso` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - True through-zero phase modulation preserving pitch
  - Organic vactrol decay & strike-like ringing
  - Combined resonance & internal drive
  - Iconic woody 'bong' West-Coast transients
- **Limitations & Pairing Tips:**
  - Vactrol LPG rolls off sustain naturally unless Decay is opened; pair with external ENV if long organ-like holds are needed.

### #21 — CHEBYSHEV (`chebyshev`)

- **Sumilla / Summary:** 8-order Chebyshev polynomial waveshaper engine adding exact harmonic partials with Nyquist-safe fade.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Fat sub-rich basses**, **Pure-to-gritty morph leads**, **Clarinet-like odd-harmonic woodwinds**, **Organ drawbar beds**, **Modern synth brass**
- **Macros:** `M1 Order` · `M2 Drive` · `M3 Tilt` · `M4 Bias` · `M5 Wave` · `M6 Sub` · `M7 Tone` · `M8 Width`
- **Key Features:**
  - Algebraic order control (1st–8th harmonics)
  - Harmonic tilt & DC bias for even/odd asymmetry
  - Sub-oscillator reinforcement & soft tone filter
  - Clean alias-managed harmonic expansion
- **Limitations & Pairing Tips:**
  - Relies on clean sinusoidal excitation internally; less noisy/percussive than FM or physical models unless layered.

### #45 — PHASE-DIST (`phase_dist`)

- **Sumilla / Summary:** Piecewise-linear and windowed-resonant phase distortion synthesizer evoking classic 80s digital icons.
- **Presets:** `37` audited factory presets
- **Best Instruments & Uses:** **80s synth-pop basses**, **Digital brass & keys**, **Crisp glassy plucks**, **Synthwave stabs**, **Retro video-game leads**
- **Macros:** `M1 Shape` · `M2 DCW` · `M3 EnvAmt` · `M4 Decay` · `M5 Detune` · `M6 LineB` · `M7 Ring` · `M8 Width`
- **Key Features:**
  - Digital Control Wave (DCW) envelope shaping
  - Dual-line detune & metallic ring mod
  - Clean crisp resonant peaks without ladder mud
  - Instant glassy-to-snappy envelope control
- **Limitations & Pairing Tips:**
  - Bright digital harmonic edge can sound clinical; warm gently with TAPE+ or JUNO CHORUS FX.

### #47 — WAVEFOLD-W (`wavefold_w`)

- **Sumilla / Summary:** ADAA1 anti-aliased West-Coast sine wavefolder with linear FM, cascade folding, and sub reinforcement.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Rubber modular basses**, **Aggressive hyperpop leads**, **Woody FM plucks**, **Harmonic riser sweeps**, **West-Coast sequences**
- **Macros:** `M1 Fold` · `M2 Bias` · `M3 Ratio` · `M4 FM` · `M5 Casc` · `M6 Sub` · `M7 Tilt` · `M8 Width`
- **Key Features:**
  - First-order antiderivative anti-aliasing (ADAA1)
  - Cascaded wavefolding + bias symmetry shift
  - Linear FM modulator & solid sub-octave
  - Smooth harmonics even under heavy fold drive
- **Limitations & Pairing Tips:**
  - Extreme cascade folding quickly fills the spectrum; sculpt excess upper edge with the ZDF LP filter.

### #61 — FM6-DX (`fm6_dx`)

- **Sumilla / Summary:** Clean-room 6-operator, 32-algorithm FM synthesizer with native DX7 128/155/4104-byte `.syx` voice importer.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Classic 80s electric pianos**, **Lately/solid FM basses**, **Tubular & glass bells**, **Bright pop brass**, **Retro FM pads**
- **Macros:** `M1 Algo32` · `M2 Ratio` · `M3 Index` · `M4 Feedbk` · `M5 Decay` · `M6 Detune` · `M7 LFO PM` · `M8 Width`
- **Key Features:**
  - All 32 classic 6-operator FM routing topologies
  - Import user `.syx` patch files (single or 32-voice bank)
  - Classic ratio, feedback, detune & LFO PM controls
  - Authentic crystalline 80s FM bell/tine clarity
- **Limitations & Pairing Tips:**
  - No built-in resonant analog filter inside the FM core; route through Dual ZDF filter or EQ FX for warmer analog toning.

### #65 — MI-WARPS (`mi_warps`)

- **Sumilla / Summary:** Vendored MIT Mutable Instruments Warps cross-modulation meta-oscillator (fold, ring, XOR, comparator, vocode).
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Industrial & acid bass**, **Aggressive sci-fi leads**, **Glitch/IDM percussion**, **Metallic drones**, **Thick FM/fold stabs**
- **Macros:** `M1 Algo` · `M2 Timbre` · `M3 Ratio` · `M4 Carrier` · `M5 Drive1` · `M6 Drive2` · `M7 Bias` · `M8 Width`
- **Key Features:**
  - Continuous analog/digital cross-mod algorithm morph
  - Independent Drive1/Drive2 & carrier ratio
  - Thick wavefold, ring-mod & bitwise grit
  - High-energy nonlinear harmonic generation
- **Limitations & Pairing Tips:**
  - Can quickly get raw and dense at high Drive; tame upper harmonics with Dual ZDF LP or subtle chorus.


## Family: Spectral & OT

### #05 — VITALIS (`fl.vitalis`)

- **Sumilla / Summary:** FFT-driven spectral wavetable and harmonic morphing engine with unison detune and formant shifting.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Cinematic evolving pads**, **Choir-like shimmer chords**, **Modern supersynth leads**, **Ambient drones**, **Future-bass chords**
- **Macros:** `M1 Pos` · `M2 Warp` · `M3 Tilt` · `M4 Spread` · `M5 Unison` · `M6 Formant` · `M7 Shift` · `M8 Width`
- **Key Features:**
  - High-resolution spectral/PADsynth-inspired wavetable sweep
  - Independent spectral tilt & formant shift
  - Built-in unison spread & stereo width
  - Silky morphing free of blocky table stepping
- **Limitations & Pairing Tips:**
  - Moderate CPU cost when combined with high unison polyphony; slow attacks suit pads best rather than ultra-tight percussive plucks.

### #07 — ADDITIVE-512 (`fl.add512`)

- **Sumilla / Summary:** 512-partial additive harmonic synthesizer offering surgical spectral sculpting, comb filtering, and odd/even balance.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Cathedral organs**, **Glass harp & celesta**, **Spectral bell pads**, **Inharmonic sci-fi drones**, **Vocal-like resonant leads**
- **Macros:** `M1 Tilt` · `M2 OddEven` · `M3 Stretch` · `M4 Comb` · `M5 Blur` · `M6 HarmEnv` · `M7 Noise` · `M8 Width`
- **Key Features:**
  - Up to 512 partials with Nyquist-safe roll-off
  - Harmonic stretch, comb notch & odd/even weighting
  - Spectral blur & harmonic envelope morphing
  - Built-in noise residual blend
- **Limitations & Pairing Tips:**
  - Heavier CPU load than basic VA engines; harmonic envelope changes can sound clinical without light chorus or tape saturation.

### #23 — QUANTUM (`quantum`)

- **Sumilla / Summary:** 12-eigenstate 1D quantum wavepacket synthesizer traversing 4 distinct potential wells with tunneling.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Ethereal crystal pads**, **Glassy bell sequences**, **Quantum/sci-fi drones**, **Soft atmospheric keys**, **Ambient soundtracks**
- **Macros:** `M1 Well` · `M2 Tunnel` · `M3 Spread` · `M4 Energy` · `M5 Phase` · `M6 Tilt` · `M7 Drift` · `M8 Width`
- **Key Features:**
  - 4 potential well spectra (harmonic, box, double, Morse)
  - Tunneling & energy-state phase dispersion
  - Subtle organic interference drift
  - Pure, haunting sci-fi harmonic overtones
- **Limitations & Pairing Tips:**
  - Sparse lower-mid punch on default wells; layer with VA PRO (#01) or SUBHARM (#29) if heavy bass weight is needed.

### #25 — WAVELET (`wavelet`)

- **Sumilla / Summary:** 4-scale Morlet/Gabor multi-resolution wavelet packet synthesizer sculpting localized time-frequency grains.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Airy harmonic pads**, **Chime/marimba plucks**, **Ambient motion beds**, **IDM melodic sparkles**, **Post-rock swells**
- **Macros:** `M1 Scale` · `M2 Cycles` · `M3 Shift` · `M4 Density` · `M5 Tilt` · `M6 Detune` · `M7 Smooth` · `M8 Width`
- **Key Features:**
  - Independent wavelet scale, cycles & shift
  - Smooth spectral tilt & stereo detune
  - Zero abrupt spectral window clicks
  - Flexible blend from tonal chime to airy wash
- **Limitations & Pairing Tips:**
  - Moderate transient weight; pair with subtle compressor or transient shaper FX for sharper mix cut.

### #34 — PHASE-VOC (`phase_voc`)

- **Sumilla / Summary:** Phase-coherent 12-bin spectral vocoder oscillator supporting time stretch, smear, and formant preservation.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Frozen ambient washes**, **Glassy vocal pads**, **Experimental film beds**, **Shimmering drones**, **Spectral keys**
- **Macros:** `M1 Stretch` · `M2 Smear` · `M3 Formant` · `M4 Bins` · `M5 Tilt` · `M6 Drift` · `M7 Phase` · `M8 Width`
- **Key Features:**
  - Independent spectral stretch & temporal smear
  - Formant shift decoupled from pitch
  - Adjustable bin resolution & phase drift
  - Dreamy frozen-air harmonic character
- **Limitations & Pairing Tips:**
  - 12-bin harmonic model offers stylized electronic sheen rather than surgical 2048-pt offline vocal resynthesis.

### #35 — SPECTRA-SMS (`spectra_sms`)

- **Sumilla / Summary:** Deterministic sinusoidal tracks plus filtered stochastic residual (Spectral Modeling Synthesis).
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Breathy flutes & pipes**, **Hybrid acoustic pads**, **Expressive soft leads**, **Ambient wind textures**, **Cinematic strings**
- **Macros:** `M1 Tilt` · `M2 Noise` · `M3 Bw` · `M4 Cut` · `M5 Vibrato` · `M6 Harm` · `M7 Breath` · `M8 Width`
- **Key Features:**
  - Separable harmonic partials vs. breath noise
  - Independent bandwidth, cut & spectral tilt
  - Organic vibrato modulation
  - Smooth blend from flute-pure to windy hush
- **Limitations & Pairing Tips:**
  - Subtle dynamic bite on fast staccato hits; boost attack or add EXCITER FX for sharper lead presence.

### #36 — WASSERSTEIN (`wasserstein`)

- **Sumilla / Summary:** 1D Optimal Transport (W2 Wasserstein barycenter) geodesic spectral morphing synthesizer.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Morphing pad landscapes**, **Smooth brass-to-string blends**, **Evolving ambient drones**, **Modern scoring**, **Unique hybrid keys**
- **Macros:** `M1 Morph` · `M2 SpecA` · `M3 SpecB` · `M4 Spread` · `M5 Bright` · `M6 Tilt` · `M7 Drift` · `M8 Width`
- **Key Features:**
  - True mass-transport morphing instead of flat crossfade
  - Selectable source spectra SpecA & SpecB
  - Spectral spread, brightness & gentle drift
  - Smooth intermediate pitch/formant glides
- **Limitations & Pairing Tips:**
  - Excels at continuous timbral interpolation rather than punchy percussive drum transients.

### #48 — TERRAIN-2D (`terrain2d`)

- **Sumilla / Summary:** 2D analytical wave-terrain synthesizer with 2× oversampling and DC blocking.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Evolving vector pads**, **Complex morphing leads**, **Glassy FM-like bells**, **Micro-modulated basses**, **Sci-fi motion cues**
- **Macros:** `M1 Terrain` · `M2 OrbitR` · `M3 RatioK` · `M4 CenterX` · `M5 CenterY` · `M6 Eccent` · `M7 Tilt` · `M8 Width`
- **Key Features:**
  - Selectable 2D mathematical height surfaces
  - Elliptical orbit radius, ratio & eccentricity
  - Off-center X/Y terrain scanning for morphing
  - Clean 2× oversampled trajectories
- **Limitations & Pairing Tips:**
  - Orbit mathematics feel less intuitive than standard subtractive knobs—sweep CenterX/Y and RatioK by ear.

### #51 — VECTOR-4P (`vector4p`)

- **Sumilla / Summary:** 4-corner bilinear X/Y vector wave synthesizer featuring automated 2D orbital modulation.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Evolving vector pads**, **Retro-futuristic keys**, **Animated ambient beds**, **Dreamy string-bell hybrids**, **Polyphonic arps**
- **Macros:** `M1 VecX` · `M2 VecY` · `M3 OrbitHz` · `M4 OrbitDep` · `M5 Detune` · `M6 Cutoff` · `M7 Bright` · `M8 Width`
- **Key Features:**
  - Seamless bilinear morphing across 4 wave corners
  - Built-in orbital LFO (rate & depth)
  - Detune, cutoff & brightness controls
  - Smooth Prophet-VS / Wavestation motion
- **Limitations & Pairing Tips:**
  - 4 built-in spectral corners rather than custom user sample imports; pair with WSEQ (#69) for rhythmic step jumps.

### #57 — ADDITIVE-64 (`add64`)

- **Sumilla / Summary:** 64-partial SIMD harmonic/inharmonic additive synth with shape, tilt, stretch, comb, and spectral warp.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Glassy keys & bells**, **Smooth organ/pad hybrids**, **Metallic plucks**, **Crisp arpeggios**, **Modern additive basses**
- **Macros:** `M1 Shape` · `M2 Tilt` · `M3 OddEven` · `M4 Stretch` · `M5 Comb` · `M6 Warp` · `M7 Decay` · `M8 Width`
- **Key Features:**
  - Fast SIMD 64-partial additive engine
  - Harmonic stretch, comb notch & spectral warp
  - Odd/even harmonic ratio & per-partial decay
  - Clean hi-fi sheen with low CPU cost
- **Limitations & Pairing Tips:**
  - Fewer ultra-high partials than ADDITIVE-512 (#07), trading extreme shimmer density for faster polyphonic performance.

### #77 — STRETCH-RESYN (`stretch_resyn`)

- **Sumilla / Summary:** Spectral time-stretch and residual resynthesizer separating harmonic partials from breathy noise with instant freeze.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Frozen cinematic pads**, **Stretched vocal/string textures**, **Time-warped ambient beds**, **Evolving film transitions**, **Glitch-free harmonic drones**
- **Macros:** `M1 Corpus` · `M2 Position` · `M3 Speed` · `M4 Pitch` · `M5 Grain` · `M6 Freeze` · `M7 Tone` · `M8 Width`
- **Key Features:**
  - Independent playback Position, Speed & Pitch offset
  - Zero-click spectral Freeze for infinite sustains
  - Selectable procedural corpora & grain smoothing
  - Balanced harmonic + residual SMS tone control
- **Limitations & Pairing Tips:**
  - Operates over built-in procedural harmonic corpora rather than arbitrary long audio stems; smooth Tone for clean mix sit.


## Family: Vocal & Bio

### #09 — VOX PRO (`fl.voxpro`)

- **Sumilla / Summary:** Formant and glottal vocal tract synthesizer supporting choral ensembles, gender shifting, and breath control.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Choir pads**, **Talkbox-style leads**, **Robotic/cyber vocals**, **Film-score chanting**, **Atmospheric hum beds**
- **Macros:** `M1 Vowel` · `M2 Gender` · `M3 Breath` · `M4 Jitter` · `M5 Reso` · `M6 Choir` · `M7 Tilt` · `M8 Width`
- **Key Features:**
  - Continuous vowel morphing & gender formant scaling
  - Adjustable glottal jitter, breathiness & tilt
  - Built-in multi-voice choir widening
  - Strong intelligibility across tenor to soprano
- **Limitations & Pairing Tips:**
  - Continuous vowels rather than full lyric syllables; use VOXSING-G2P (#73) or LYRIC-VOX (#32) for scripted syllable articulation.

### #11 — RAVE-AI (`fl.rave_ai`)

- **Sumilla / Summary:** Latent-space neural-style harmonic/noise spectral morph engine driven directly by X/Y coordinates or NPU output.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **AI-guided evolving pads**, **Hybrid acoustic/synth leads**, **Real-time NPU morphing**, **Sound-design transitions**, **Textural basses**
- **Macros:** `M1 LatentX` · `M2 LatentY` · `M3 Tilt` · `M4 Breath` · `M5 Harm` · `M6 Warp` · `M7 Smooth` · `M8 Width`
- **Key Features:**
  - Smooth 2D LatentX/LatentY timbre navigation
  - Separable harmonic vs. breath/noise tilt
  - Real-time NPU latent injection ready
  - Continuous morphing without clicks
- **Limitations & Pairing Tips:**
  - Abstract macro mapping feels less literal than ADSR/cutoff knobs; pair with live XY control or NPU Assist for best expression.

### #24 — FAUNA (`fauna`)

- **Sumilla / Summary:** Bioacoustic coupled syrinx oscillator feeding dual trachea/beak formant filters for organic calls.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Birdsong & jungle foley**, **Sci-fi creature voices**, **Whistling lead melodies**, **Organic ambient accents**, **Expressive solo calls**
- **Macros:** `M1 Syring` · `M2 Press` · `M3 Beak` · `M4 Trachea` · `M5 Trill` · `M6 Chirp` · `M7 Breath` · `M8 Width`
- **Key Features:**
  - Syrinx nonlinear pressure coupling
  - Trachea & beak resonant formant tuning
  - Built-in trill & chirp modulation
  - Breath turbulence for lifelike articulation
- **Limitations & Pairing Tips:**
  - Distinctive character can dominate dense pop mixes; best used sparingly as signature motifs, SFX, or panned ambience.

### #32 — LYRIC-VOX (`lyric_vox`)

- **Sumilla / Summary:** 3-formant diphthong vocal tract synthesizer with LF glottal pulse and consonant onset articulation.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Speaking/singing pads**, **Expressive vocal leads**, **Robotic chants**, **Atmospheric choirs**, **Pop vocal chops**
- **Macros:** `M1 VowelA` · `M2 VowelB` · `M3 Morph` · `M4 Conson` · `M5 Breath` · `M6 Gender` · `M7 Vibrato` · `M8 Width`
- **Key Features:**
  - Morphable VowelA → VowelB diphthong sweeps
  - Consonant burst onset & gender shift
  - Natural vibrato & breathiness
  - Lightweight formant tracking
- **Limitations & Pairing Tips:**
  - Fixed 3-formant tract is lighter than 5-formant VOXSING-G2P (#73); use VOXSING-G2P for full multi-syllable lyric lines.

### #33 — LPC-BEND (`lpc_bend`)

- **Sumilla / Summary:** Schur-Cohn guaranteed-stable 4-stage all-pole lattice LPC circuit-bender for retro speaking-synth grit.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Lo-fi robot voices**, **Circuit-bent IDM leads**, **Gritty electro FX**, **Retro game dialogue textures**, **Industrial accents**
- **Macros:** `M1 Warp` · `M2 Tilt` · `M3 Crush` · `M4 Excite` · `M5 Noise` · `M6 Formant` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - Unconditionally stable lattice LPC coefficients
  - Extreme formant warp, tilt & bit-crush
  - Selectable excitation & noise mix
  - Authentic Speak-&-Spell style artifacts
- **Limitations & Pairing Tips:**
  - Deliberately crunchy and colored; not intended for silky hi-fi acoustic vocal realism.

### #46 — VOSIM-FOF (`vosim_fof`)

- **Sumilla / Summary:** Time-domain Kaegi VOSIM & Rodet FOF dual-formant wavelet synthesizer for crisp vocal-like pulses.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Classic computer speech**, **Hollow vocal plucks**, **Quirky techno leads**, **Percussive formant bass**, **Experimental choirs**
- **Macros:** `M1 VOS/FOF` · `M2 F1` · `M3 F2` · `M4 Damp` · `M5 Pulses` · `M6 F2Mix` · `M7 Track` · `M8 Width`
- **Key Features:**
  - Switchable VOSIM / FOF synthesis paradigms
  - Dual tunable formants F1/F2 & damping
  - Adjustable pulse count & pitch tracking
  - Strong punchy formant articulation
- **Limitations & Pairing Tips:**
  - Distinct synthetic/robotic vowel edge; pair with VOXSING-G2P (#73) or STRING-BBD (#76) for lush natural warmth.

### #73 — VOXSING-G2P (`voxsing`)

- **Sumilla / Summary:** Clean-room singing vocal synthesizer with Liljencrants-Fant glottal pulse, 5-band parallel Klatt formants & G2P syllables.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Soprano/tenor choir pads**, **Articulated vocal syllables**, **Operatic solo leads**, **Sacred hymn beds**, **Cyber formant vocals**
- **Macros:** `M1 Vowel` · `M2 Syllable` · `M3 Formant` · `M4 Breath` · `M5 Vibrato` · `M6 SingerF` · `M7 Choir` · `M8 Width`
- **Key Features:**
  - 5 parallel ZDF/TPT resonant formants incl. singer's formant
  - G2P vowel/syllable phrase stepper with consonant bursts
  - Independent breath, vibrato & stereo choir spread
  - Calibrated output gain with soft tanh & DC blocking
- **Limitations & Pairing Tips:**
  - Uses curated vowel/syllable phrase banks rather than arbitrary typed-lyric singing TTS; keep Vibrato moderate for pop polish.


## Family: Drums & Organ

### #30 — DRUM-SYN (`drum_syn`)

- **Sumilla / Summary:** 6-model electronic drum synthesizer covering Kick, FM Tom, Hi-Hat, Clap, Rimshot, and Impact.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Single-voice 808/909 kicks**, **FM percussion loops**, **Industrial impacts**, **Tuned tom fills**, **Layered snare snaps**
- **Macros:** `M1 Model` · `M2 Tune` · `M3 Sweep` · `M4 Decay` · `M5 Snap` · `M6 Metal` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - Instant 6-model percussion engine selector
  - Independent tune, pitch sweep, decay & snap
  - Metallic overtone & drive shaping
  - Single-track quick drum synthesis
- **Limitations & Pairing Tips:**
  - Synthesizes one drum model per track; use X0X-KIT (#74) when you want a full 12-piece chromatic drum kit on one track.

### #31 — DRAWBAR-R (`drawbar_r`)

- **Sumilla / Summary:** 9-drawbar tonewheel organ featuring key-click, harmonic percussion, tube drive, and Doppler rotary speaker.
- **Presets:** `36` audited factory presets
- **Best Instruments & Uses:** **Gospel & soul organs**, **Classic rock B3 riffs**, **Jazz combo comps**, **Warm ballad beds**, **Deep house organ bass**
- **Macros:** `M1 16'` · `M2 5 1/3'` · `M3 8'` · `M4 4'` · `M5 Click` · `M6 Perc` · `M7 Drive` · `M8 Leslie`
- **Key Features:**
  - Classic 16', 5 1/3', 8', 4' drawbar footing balance
  - Authentic transient key-click & 2nd/3rd percussion
  - Built-in grit/overdrive stage
  - Integrated stereo Leslie rotary simulation
- **Limitations & Pairing Tips:**
  - Drawbars grouped into 4 performance macros for fast tweaking rather than 9 independent physical sliders.

### #74 — X0X-KIT (`x0x_kit`)

- **Sumilla / Summary:** 12-piece note-mapped analog/FM drum kit engine covering classic 808/909 percussion with choked hi-hats.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **House/techno 808 & 909 beats**, **Electro & hip-hop kits**, **Industrial distorted drums**, **Live pad finger-drumming**, **Minimal micro-perc**
- **Macros:** `M1 Pitch` · `M2 Decay` · `M3 Punch` · `M4 Snap` · `M5 HatTone` · `M6 Drive` · `M7 Spread` · `M8 KitMorph`
- **Key Features:**
  - Full 12-voice chromatic drum kit on one track (BD→TM)
  - Authentic hi-hat choke interaction & metallic cluster
  - Global Pitch, Decay, Punch, Snap, Drive & KitMorph
  - Soft-limited drum bus for tight punchy beats
- **Limitations & Pairing Tips:**
  - Shared global kit macros shape all 12 drums together; use multiple tracks or DRUM-SYN (#30) for separate FX per drum piece.


## Family: Dual-Scene Hybrid

### #56 — TIDAL-DS (`tidal_ds`)

- **Sumilla / Summary:** Dual-Scene 12-oscillator hybrid flagship synthesizer with 16 procedural wavetables, HIIR 2×, 11 ZDF filters & 8 ADAA2 shapers.
- **Presets:** `141` audited factory presets
- **Best Instruments & Uses:** **Flagship cinematic pads**, **Complex dubstep/EDM basses**, **Layered lead+pad stacks**, **Modern sound design**, **Hybrid analog/digital keys**
- **Macros:** `M1 SceneMix` · `M2 OscShape` · `M3 WT/Mod` · `M4 Unison` · `M5 Cutoff` · `M6 Reso` · `M7 Drive/WS` · `M8 Width`
- **Key Features:**
  - Two full layered scenes (Scene A + B) with SceneMix
  - 16 procedural wavetables + cross-FM/ring + unison
  - Stereo HIIR 2× oversampling & 11 ZDF filter models
  - 8 ADAA2 waveshapers, 8 filter routes & clean AUDIN
- **Limitations & Pairing Tips:**
  - Highest DSP depth and CPU usage per voice; great centerpiece engine, use lighter engines on supporting background tracks.

### #69 — WSEQ 2.0 (`wseq`)

- **Sumilla / Summary:** Clean-room 8-step wave sequencer with equal-power crossfade morphing, rhythmic swing, and per-step pitch/timbre.
- **Presets:** `43` audited factory presets
- **Best Instruments & Uses:** **Wavestation-style evolving pads**, **Rhythmic pulsating textures**, **Melodic arpeggiated beds**, **Cinematic motion cues**, **Trance gates**
- **Macros:** `M1 Rate` · `M2 XFade` · `M3 Wave` · `M4 Timbre` · `M5 PitchAmt` · `M6 Scale` · `M7 Steps` · `M8 Width`
- **Key Features:**
  - 8-step wave table/timbre/pitch sequence loop
  - Equal-power crossfade eliminates clicks between waves
  - Scale-quantized pitch offsets & adjustable step count
  - Built-in rate & rhythmic animation
- **Limitations & Pairing Tips:**
  - Free-running step rate requires manual Rate matching to exact BPM divisions when tight sync to drums is critical.


## Family: Macro & Modular

### #63 — MI-BRAIDS (`mi_braids`)

- **Sumilla / Summary:** Vendored MIT Mutable Instruments Braids macro oscillator offering 24 iconic digital, analog, and physical shapes.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Modular-style leads & bass**, **Fast sound sketching**, **Chime/bell plucks**, **Gritty wavetable/vowel riffs**, **Percussive hits**
- **Macros:** `M1 Model24` · `M2 Timbre` · `M3 Color` · `M4 Harm` · `M5 Morph` · `M6 Drive` · `M7 Drift` · `M8 Width`
- **Key Features:**
  - 24 battle-tested synthesis algorithms on one knob
  - DC-blocked output with internal drive & drift
  - Immediate Timbre/Color/Harm/Morph ergonomics
  - Huge sonic range from VA to vowel/chime/noise
- **Limitations & Pairing Tips:**
  - Single-macro model selection exposes fewer internal parameters than dedicated engines like HYPER8 (#04) or PIANO-PM (#13).

### #66 — MI-PLAITS (`mi_plaits`)

- **Sumilla / Summary:** Clean-room 16-paradigm FS-invariant macro oscillator spanning VA, folder, FM, formant, chords, and percussion.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **All-purpose sketchpad voice**, **Hybrid chord/FM/pluck tracks**, **Drum & noise hits**, **Rapid live performance morphing**, **Layering**
- **Macros:** `M1 Model16` · `M2 Harm` · `M3 Timbre` · `M4 Morph` · `M5 Damp` · `M6 Color` · `M7 Drive` · `M8 Width`
- **Key Features:**
  - 16 orthogonal synthesis paradigms in one slot
  - Uniform Harm/Timbre/Morph ergonomics across models
  - Sample-rate invariant DSP behavior
  - Low CPU with built-in damping & drive
- **Limitations & Pairing Tips:**
  - Macro-simplified per paradigm—use specialist engines (e.g., FM6-DX, PIANO-PM, X0X-KIT) for deeper per-engine control.

### #72 — USER-DSP WASM (`user_dsp`)

- **Sumilla / Summary:** Sandboxed fuel-metered WebAssembly (`wasm3`) UserDSP oscillator host with clean FM fallback carrier.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Custom DIY DSP oscillators**, **PlugData/Heavy & Faust patches**, **Experimental user algorithms**, **Education & prototyping**, **Community chips**
- **Macros:** `M1 Param1` · `M2 Param2` · `M3 Param3` · `M4 Param4` · `M5 Ratio` · `M6 Fold` · `M7 Tone` · `M8 Width`
- **Key Features:**
  - Load custom C/Rust/Heavy/Faust `.wasm` synths safely
  - Strict fuel metering & memory caps protect RT audio
  - 4 direct user parameters + Ratio/Fold/Tone/Width
  - Zero-crash fallback carrier when no module is loaded
- **Limitations & Pairing Tips:**
  - Fuel metering caps extreme per-sample compute loops inside WASM; optimize heavy DSP into native C11 engines for max polyphony.

### #78 — LABYRINTH (`labyrinth`)

- **Sumilla / Summary:** East/West-Coast parallel hybrid synthesizer combining a Sine VCO, Triangle MOD VCO, Cross-FM/Ring, ADAA2 Wavefolder, morphing 2-pole ZDF SEM filter, and dual 8-bit shift registers.
- **Presets:** `20` audited factory presets
- **Best Instruments & Uses:** **West-Coast Buchla plucks**, **Generative Krell/shift-register sequences**, **Folded analog basses**, **Evolving parallel filter textures**, **Metallic FM/Ring bells**
- **Macros:** `M1 Fold` · `M2 Bias/Mod` · `M3 FM/Ring` · `M4 Blend` · `M5 Cutoff` · `M6 Morph` · `M7 Corrupt` · `M8 Dec/Frz`
- **Key Features:**
  - Parallel/series Blend between ADAA2 Wavefolder and morphing LP↔BP↔HP ZDF SEM filter
  - Dual snappy decay envelopes for West-Coast plucks & East-Coast stabs
  - Dual 8-bit bit-flipping shift registers with CORRUPT & FREEZE
  - 20 original factory presets covering Buchla plucks, folded subs & chaos beds
- **Limitations & Pairing Tips:**
  - Intentionally raw, expressive 2-oscillator topology; layer with TIDAL-DS (#56) or Dual ZDF when huge multi-osc unison stacks are needed.


## Family: Sample & Acoustic

### #68 — ROMPLER-SF (`rompler_sf`)

- **Sumilla / Summary:** Clean-room 8-instrument multi-zone Hermite rompler with CC0 SoundFont (`.sf2`) and SFZ control-thread loading.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Acoustic piano & keys**, **Orchestral strings/pizzicato**, **Flute, sax & brass**, **Realistic backing tracks**, **Classic sampler layers**
- **Macros:** `M1 Inst` · `M2 Tone` · `M3 Attack` · `M4 Ens` · `M5 Shift` · `M6 Body` · `M7 Width` · `M8 Warmth`
- **Key Features:**
  - Smooth Hermite cubic interpolation resampling
  - 8 built-in instruments + live `.sf2`/`.sfz` pack loading
  - Body resonance, warmth & ensemble shaping
  - Ships with CC0 orchestral/keys SoundFonts
- **Limitations & Pairing Tips:**
  - Multi-zone sample realism depends on loaded `.sf2`/`.sfz` memory; use physical models for ultra-compact zero-ROM footprint.

### #70 — SLICE BeatChop (`slice`)

- **Sumilla / Summary:** Clean-room transient/beat loop slicer with zero-crossing Hermite playback, reverse, stutter roll, and lo-fi chop.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Breakbeat/jungle chopping**, **Stutter vocal glitches**, **Boom-bap drum flips**, **IDM micro-edits**, **Lo-fi rhythmic loops**
- **Macros:** `M1 Offset` · `M2 Speed` · `M3 Decay` · `M4 Punch` · `M5 Grit` · `M6 Reverse` · `M7 Repeat` · `M8 Width`
- **Key Features:**
  - Smooth zero-crossing slice offset & speed control
  - Instant Reverse, Repeat stutter roll & Grit
  - Punchy transient decay shaping
  - Ideal for breakbeat & vocal-chop grooves
- **Limitations & Pairing Tips:**
  - Designed around rhythmic slices rather than sustained melodic chords; complement with pads or bass engines.

### #76 — STRING-BBD (`string_bbd`)

- **Sumilla / Summary:** Divide-down string & choir machine feeding a 3-phase 120° BBD ensemble chorus inspired by classic Solina/VP-330 icons.
- **Presets:** `31` audited factory presets
- **Best Instruments & Uses:** **Classic disco/70s string pads**, **Velvet cinematic violins**, **VP-330 human choir swells**, **Warm synthwave beds**, **Dark cello sections**
- **Macros:** `M1 Reg16_8` · `M2 Reg4_2` · `M3 Choir` · `M4 Ensemble` · `M5 EnsRate` · `M6 Bright` · `M7 Warmth` · `M8 Width`
- **Key Features:**
  - Blendable 16'/8' and 4'/2' octave string registers
  - Built-in VP-330 style vowel choir blend
  - Lush 3-phase 120° BBD ensemble chorus
  - Warm vintage analog top-end smoothing
- **Limitations & Pairing Tips:**
  - Deliberately soft attack and ensemble chorus blur fast staccato notes; excels on sustained chords and sweeping pads.
