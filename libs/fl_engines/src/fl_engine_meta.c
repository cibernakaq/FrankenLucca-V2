/* SPDX-License-Identifier: Apache-2.0 */
/* Immutable .rodata engine family, macro-label & FX-parameter metadata. */

#include "fl_v2/fl_engines.h"

static const char *const k_engine_families[FL_ENGINE_REGISTRY_COUNT] = {
    "VA & Acid",       /*  0 POLYBLEP    */
    "VA & Acid",       /*  1 VA PRO      */
    "Physical",        /*  2 COLLIDE-NL  */
    "Granular & Chaos",/*  3 SEEDS       */
    "FM & Wavefold",   /*  4 HYPER8      */
    "Spectral & OT",   /*  5 VITALIS     */
    "Granular & Chaos",/*  6 TAPE-TRON   */
    "Spectral & OT",   /*  7 ADDITIVE-512*/
    "FM & Wavefold",   /*  8 MODULAR-X   */
    "Vocal & Bio",     /*  9 VOX PRO     */
    "Granular & Chaos",/* 10 MOSAIC      */
    "Vocal & Bio",     /* 11 RAVE-AI     */
    "Granular & Chaos",/* 12 GENDYN      */
    "Physical",        /* 13 PIANO-PM    */
    "Physical",        /* 14 PLATE-2D    */
    "Physical",        /* 15 WIND-BOW    */
    "FM & Wavefold",   /* 16 TZFM-LPG    */
    "Granular & Chaos",/* 17 PULSAR      */
    "Physical",        /* 18 BRASS-LIP   */
    "Granular & Chaos",/* 19 SWARM-3D    */
    "Physical",        /* 20 SCANNED     */
    "FM & Wavefold",   /* 21 CHEBYSHEV   */
    "Physical",        /* 22 PHISEM      */
    "Spectral & OT",   /* 23 QUANTUM     */
    "Vocal & Bio",     /* 24 FAUNA       */
    "Spectral & OT",   /* 25 WAVELET     */
    "Granular & Chaos",/* 26 ATTRACTOR   */
    "Physical",        /* 27 PORT-HAM    */
    "Granular & Chaos",/* 28 MORPHO-RD   */
    "VA & Acid",       /* 29 SUBHARM     */
    "Drums & Organ",   /* 30 DRUM-SYN    */
    "Drums & Organ",   /* 31 DRAWBAR-R   */
    "Vocal & Bio",     /* 32 LYRIC-VOX   */
    "Vocal & Bio",     /* 33 LPC-BEND    */
    "Spectral & OT",   /* 34 PHASE-VOC   */
    "Spectral & OT",   /* 35 SPECTRA-SMS */
    "Spectral & OT",   /* 36 WASSERSTEIN */
    "VA & Acid",       /* 37 ACID-303    */
    "Granular & Chaos",/* 38 BYTEBEAT    */
    "Physical",        /* 39 WGUIDE-K    */
    "Granular & Chaos",/* 40 GLISSON     */
    "Granular & Chaos",/* 41 ITER-MOD    */
    "Granular & Chaos",/* 42 TEXTURA     */
    "Granular & Chaos",/* 43 NOISE-PRO   */
    "Physical",        /* 44 FRODHES     */
    "FM & Wavefold",   /* 45 PHASE-DIST  */
    "Vocal & Bio",     /* 46 VOSIM-FOF   */
    "FM & Wavefold",   /* 47 WAVEFOLD-W  */
    "Spectral & OT",   /* 48 TERRAIN-2D  */
    "VA & Acid",       /* 49 SUPERSAW-7  */
    "Physical",        /* 50 MODAL-BAR   */
    "Spectral & OT",   /* 51 VECTOR-4P   */
    "Physical",        /* 52 MEMBRANE-DR */
    "Physical",        /* 53 SYMP-SITAR  */
    "Granular & Chaos",/* 54 FBM-DRONE   */
    "VA & Acid",       /* 55 CHORD-MEM   */
    "Dual-Scene Hybrid",/* 56 TIDAL-DS   */
    "Spectral & OT",   /* 57 ADDITIVE-64 */
    "VA & Acid",       /* 58 BS-MONO     */
    "Granular & Chaos",/* 59 GRIMM       */
    "Granular & Chaos",/* 60 GRNSM       */
    "FM & Wavefold",   /* 61 FM6-DX      */
    "VA & Acid",       /* 62 PROPHET-R4  */
    "Macro & Modular", /* 63 MI-BRAIDS   */
    "Physical",        /* 64 MI-RINGS    */
    "FM & Wavefold",   /* 65 MI-WARPS    */
    "Macro & Modular", /* 66 MI-PLAITS   */
    "Physical",        /* 67 MI-ELEMENTS */
    "Sample & Acoustic",/* 68 ROMPLER-SF  */
    "Dual-Scene Hybrid",/* 69 WSEQ        */
    "Sample & Acoustic",/* 70 SLICE       */
    "Granular & Chaos",/* 71 MI-BEADS    */
    "Macro & Modular",  /* 72 USER-DSP      */
    "Vocal & Bio",      /* 73 VOXSING-G2P   */
    "Drums & Organ",    /* 74 X0X-KIT       */
    "VA & Acid",        /* 75 SID-8580      */
    "Sample & Acoustic",/* 76 STRING-BBD    */
    "Spectral & OT",    /* 77 STRETCH-RESYN */
    "Macro & Modular"   /* 78 LABYRINTH     */
};

static const char *const k_engine_macros[FL_ENGINE_REGISTRY_COUNT][8] = {
    { "Shape",   "PW",      "Detune",  "Drift",   "Color",   "Sub",     "Drive",   "Width"   }, /*  0 POLYBLEP */
    { "Shape",   "Osc2",    "Sub/Ns",  "Cutoff",  "Reso",    "KeyTrk",  "Drive",   "Width"   }, /*  1 VA PRO */
    { "Mass",    "Stiff",   "Coupl",   "Damp",    "Strike",  "Inharm",  "Body",    "Width"   }, /*  2 COLLIDE-NL */
    { "Density", "GrainMs", "Pitch",   "Scatter", "Formant", "Tone",    "Flutter", "Width"   }, /*  3 SEEDS */
    { "Algo",    "FMIdx",   "Ratio",   "Feedbk",  "Fold",    "Decay",   "Bright",  "Width"   }, /*  4 HYPER8 */
    { "Pos",     "Warp",    "Tilt",    "Spread",  "Unison",  "Formant", "Shift",   "Width"   }, /*  5 VITALIS */
    { "Flutter", "Wow",     "Sat",     "Hiss",    "Tone",    "Slip",    "Age",     "Width"   }, /*  6 TAPE-TRON */
    { "Tilt",    "OddEven", "Stretch", "Comb",    "Blur",    "HarmEnv", "Noise",   "Width"   }, /*  7 ADDITIVE-512 */
    { "Patch",   "Index",   "Fold",    "Cutoff",  "Reso",    "Ring",    "Drive",   "Width"   }, /*  8 MODULAR-X */
    { "Vowel",   "Gender",  "Breath",  "Jitter",  "Reso",    "Choir",   "Tilt",    "Width"   }, /*  9 VOX PRO */
    { "Grain",   "Cluster", "Pitch",   "Smooth",  "Select",  "Jitter",  "Tone",    "Width"   }, /* 10 MOSAIC */
    { "LatentX", "LatentY", "Tilt",    "Breath",  "Harm",    "Warp",    "Smooth",  "Width"   }, /* 11 RAVE-AI */
    { "AmpWalk", "DurWalk", "Barriers","Smooth",  "Steps",   "Tone",    "Symm",    "Width"   }, /* 12 GENDYN */
    { "Hammer",  "Stiff",   "Decay",   "Unison",  "Lid",     "Soundbd", "Felts",   "Width"   }, /* 13 PIANO-PM */
    { "Mode",    "Tension", "Damp",    "StrikeX", "StrikeY", "Pickup",  "Bright",  "Width"   }, /* 14 PLATE-2D */
    { "Model",   "Breath",  "Press",   "Position","Tone",    "Vibrato", "Noise",   "Width"   }, /* 15 WIND-BOW */
    { "Ratio",   "TZFM",    "Shape",   "Vactrol", "Decay",   "Reso",    "Drive",   "Width"   }, /* 16 TZFM-LPG */
    { "Rate",    "Duty",    "Formant", "Mask",    "Wave",    "Jitter",  "Tilt",    "Width"   }, /* 17 PULSAR */
    { "LipTns",  "Breath",  "Bore",    "Bell",    "Mute",    "Growl",   "Vibrato", "Width"   }, /* 18 BRASS-LIP */
    { "Cohesion","Sep",     "Align",   "Speed",   "Doppler", "SEM",     "Scatter", "Width"   }, /* 19 SWARM-3D */
    { "Mass",    "Spring",  "Damp",    "ScanHz",  "Hammer",  "Coupl",   "Bright",  "Width"   }, /* 20 SCANNED */
    { "Order",   "Drive",   "Tilt",    "Bias",    "Wave",    "Sub",     "Tone",    "Width"   }, /* 21 CHEBYSHEV */
    { "Shake",   "Decay",   "Reson",   "Pitch",   "Mat",     "Noise",   "Bright",  "Width"   }, /* 22 PHISEM */
    { "Well",    "Tunnel",  "Spread",  "Energy",  "Phase",   "Tilt",    "Drift",   "Width"   }, /* 23 QUANTUM */
    { "Syring",  "Press",   "Beak",    "Trachea", "Trill",   "Chirp",   "Breath",  "Width"   }, /* 24 FAUNA */
    { "Scale",   "Cycles",  "Shift",   "Density", "Tilt",    "Detune",  "Smooth",  "Width"   }, /* 25 WAVELET */
    { "System",  "Rate",    "Sigma",   "Chaos",   "Blend",   "Cutoff",  "Drive",   "Width"   }, /* 26 ATTRACTOR */
    { "Damp",    "Duffing", "Force",   "Substep", "Tone",    "Drive",   "Bias",    "Width"   }, /* 27 PORT-HAM */
    { "Feed",    "Kill",    "Diff",    "Scan",    "Rate",    "Tilt",    "Anchor",  "Width"   }, /* 28 MORPHO-RD */
    { "Div1",    "Div2",    "SubMix",  "Formant", "Cutoff",  "Reso",    "Drive",   "Width"   }, /* 29 SUBHARM */
    { "Model",   "Tune",    "Sweep",   "Decay",   "Snap",    "Metal",   "Drive",   "Width"   }, /* 30 DRUM-SYN */
    { "16'",     "5 1/3'",  "8'",      "4'",      "Click",   "Perc",    "Drive",   "Leslie"  }, /* 31 DRAWBAR-R */
    { "VowelA",  "VowelB",  "Morph",   "Conson",  "Breath",  "Gender",  "Vibrato", "Width"   }, /* 32 LYRIC-VOX */
    { "Warp",    "Tilt",    "Crush",   "Excite",  "Noise",   "Formant", "Drive",   "Width"   }, /* 33 LPC-BEND */
    { "Stretch", "Smear",   "Formant", "Bins",    "Tilt",    "Drift",   "Phase",   "Width"   }, /* 34 PHASE-VOC */
    { "Tilt",    "Noise",   "Bw",      "Cut",     "Vibrato", "Harm",    "Breath",  "Width"   }, /* 35 SPECTRA-SMS */
    { "Morph",   "SpecA",   "SpecB",   "Spread",  "Bright",  "Tilt",    "Drift",   "Width"   }, /* 36 WASSERSTEIN */
    { "Wave",    "Cutoff",  "Reso",    "EnvMod",  "Decay",   "Accent",  "Drive",   "Spread"  }, /* 37 ACID-303 */
    { "Formula", "ShiftA",  "ShiftB",  "Octave",  "Cutoff",  "Reso",    "Anchor",  "Offset"  }, /* 38 BYTEBEAT */
    { "PickPos", "Sustain", "Damp",    "Dispr",   "SympMix", "Detune",  "Bow",     "Width"   }, /* 39 WGUIDE-K */
    { "Rate",    "Dur",     "Gliss",   "Scatter", "Bright",  "Core",    "Shimmer", "Width"   }, /* 40 GLISSON */
    { "Map",     "K",       "Clock",   "Cutoff",  "Reso",    "Omega",   "Anchor",  "Width"   }, /* 41 ITER-MOD */
    { "Density", "Stretch", "Q",       "Motion",  "Anchor",  "Tilt",    "Breath",  "Width"   }, /* 42 TEXTURA */
    { "Color",   "CombFb",  "BP1",     "BP2",     "LFSR",    "Crush",   "FormMix", "Width"   }, /* 43 NOISE-PRO */
    { "Bell",    "Bark",    "Bias",    "Decay",   "TremHz",  "TremDp",  "Thump",   "Width"   }, /* 44 FRODHES */
    { "Shape",   "DCW",     "EnvAmt",  "Decay",   "Detune",  "LineB",   "Ring",    "Width"   }, /* 45 PHASE-DIST */
    { "VOS/FOF", "F1",      "F2",      "Damp",    "Pulses",  "F2Mix",   "Track",   "Width"   }, /* 46 VOSIM-FOF */
    { "Fold",    "Bias",    "Ratio",   "FM",      "Casc",    "Sub",     "Tilt",    "Width"   }, /* 47 WAVEFOLD-W */
    { "Terrain", "OrbitR",  "RatioK",  "CenterX", "CenterY", "Eccent",  "Tilt",    "Width"   }, /* 48 TERRAIN-2D */
    { "Detune",  "Mix",     "Cutoff",  "Reso",    "Sub",     "HPF",     "Drift",   "Width"   }, /* 49 SUPERSAW-7 */
    { "Material","Mallet",  "Decay",   "Inharm",  "Position","Shimmer", "Damp",    "Width"   }, /* 50 MODAL-BAR */
    { "VecX",    "VecY",    "OrbitHz", "OrbitDep","Detune",  "Cutoff",  "Bright",  "Width"   }, /* 51 VECTOR-4P */
    { "StrikeR", "Tension", "PitchEnv","Damp",    "Snare",   "Cavity",  "Rim",     "Width"   }, /* 52 MEMBRANE-DR */
    { "Jawari",  "PluckPos","Sustain", "SympMix", "Damp",    "Drone",   "Bright",  "Width"   }, /* 53 SYMP-SITAR */
    { "Slope",   "ResonQ",  "Chord",   "Drift",   "SubTone", "Breath",  "Tilt",    "Width"   }, /* 54 FBM-DRONE */
    { "Voicing", "Invers",  "Wave",    "Cutoff",  "Reso",    "EnvMod",  "Detune",  "Width"   }, /* 55 CHORD-MEM */
    { "SceneMix","OscShape","WT/Mod",  "Unison",  "Cutoff",  "Reso",    "Drive/WS","Width"   }, /* 56 TIDAL-DS */
    { "Shape",   "Tilt",    "OddEven", "Stretch", "Comb",    "Warp",    "Decay",   "Width"   }, /* 57 ADDITIVE-64 */
    { "Shape",   "Sub",     "FiltFM",  "Cutoff",  "Reso",    "Drive",   "Wobble",  "Diode"   }, /* 58 BS-MONO */
    { "Detune",  "Sub",     "Choir",   "Vowel",   "Dust",    "Wow",     "Reverb",  "Drive"   }, /* 59 GRIMM */
    { "Corpus",  "Pos",     "Spray",   "Density", "Dur",     "Cutoff",  "Drive",   "Width"   }, /* 60 GRNSM */
    { "Algo32",  "Ratio",   "Index",   "Feedbk",  "Decay",   "Detune",  "LFO PM",  "Width"   }, /* 61 FM6-DX */
    { "Shape",   "Detune",  "Sync",    "PolyMod", "Cutoff",  "Reso",    "Noise",   "Vintage" }, /* 62 PROPHET-R4 */
    { "Model24", "Timbre",  "Color",   "Harm",    "Morph",   "Drive",   "Drift",   "Width"   }, /* 63 MI-BRAIDS */
    { "Model3",  "Struct",  "Bright",  "Damp",    "Pos",     "Sustain", "Body",    "Width"   }, /* 64 MI-RINGS */
    { "Algo",    "Timbre",  "Ratio",   "Carrier", "Drive1",  "Drive2",  "Bias",    "Width"   }, /* 65 MI-WARPS */
    { "Model16", "Harm",    "Timbre",  "Morph",   "Damp",    "Color",   "Drive",   "Width"   }, /* 66 MI-PLAITS */
    { "Blow",    "Bow",     "Strike",  "Geom",    "Bright",  "Damp",    "Space",   "Width"   }, /* 67 MI-ELEMENTS */
    { "Inst",    "Tone",    "Attack",  "Ens",     "Shift",   "Body",    "Width",   "Warmth"  }, /* 68 ROMPLER-SF */
    { "Rate",    "XFade",   "Wave",    "Timbre",  "PitchAmt","Scale",   "Steps",   "Width"   }, /* 69 WSEQ */
    { "Offset",  "Speed",   "Decay",   "Punch",   "Grit",    "Reverse", "Repeat",  "Width"   }, /* 70 SLICE */
    { "Density", "SizeMs",  "Texture", "PitchRnd","Feedbk",  "Color",   "SeedLock","Width"   }, /* 71 MI-BEADS */
    { "Param1",  "Param2",  "Param3",  "Param4",  "Ratio",   "Fold",    "Tone",    "Width"   }, /* 72 USER-DSP */
    { "Vowel",   "Syllable","Formant", "Breath",  "Vibrato", "SingerF", "Choir",   "Width"   }, /* 73 VOXSING-G2P */
    { "Pitch",   "Decay",   "Punch",   "Snap",    "HatTone", "Drive",   "Spread",  "KitMorph"}, /* 74 X0X-KIT */
    { "Wave",    "PW",      "SyncRing","ArpTbl",  "Filter",  "Reso",    "Drive",   "Width"   }, /* 75 SID-8580 */
    { "Reg16_8", "Reg4_2",  "Choir",   "Ensemble","EnsRate", "Bright",  "Warmth",  "Width"   }, /* 76 STRING-BBD */
    { "Corpus",  "Position","Speed",   "Pitch",   "Grain",   "Freeze",  "Tone",    "Width"   }, /* 77 STRETCH-RESYN */
    { "Fold",    "Bias/Mod","FM/Ring", "Blend",   "Cutoff",  "Morph",   "Corrupt", "Dec/Frz" }  /* 78 LABYRINTH     */
};

static const char *const k_fx_param_names[FL_FX_TYPE_COUNT][3] = {
    { "Gain",    "Tone",    "Spread"  }, /*  0 BYPASS     */
    { "Freq",    "Pinch",   "Stages"  }, /*  1 DISPR      */
    { "Depth",   "Freq",    "Sharp"   }, /*  2 DYNEQ      */
    { "Model",   "Drive",   "Bias"    }, /*  3 TUBE RACK  */
    { "Size",    "Damp",    "Bright"  }, /*  4 FEM 3D     */
    { "Freeze",  "Blur",    "Tilt"    }, /*  5 SPFRZ      */
    { "Speed",   "Depth",   "Formant" }, /*  6 HTUNE      */
    { "Azimuth", "Elev",    "Spread"  }, /*  7 AMBI-VBAP  */
    { "Size",    "Damp",    "Mod"     }, /*  8 FDN8 REV   */
    { "Mode",    "Rate",    "Depth"   }, /*  9 BBD MOD    */
    { "Time",    "Fdbk",    "Tone"    }, /* 10 TAPE DLY   */
    { "Depth",   "Time",    "Tilt"    }, /* 11 OTT3B      */
    { "IR",      "Damp",    "Width"   }, /* 12 UPOLS CNV  */
    { "Tilt",    "Mid",     "Pres"    }, /* 13 EQ 4-BAND  */
    { "Thresh",  "Ratio",   "Release" }, /* 14 BUS COMP   */
    { "Bits",    "Downsmp", "Drive"   }, /* 15 BITCRUSH   */
    { "Freq",    "SSB Mix", "Spread"  }, /* 16 RING/HILB  */
    { "Attack",  "Sustain", "Sens"    }, /* 17 TRANSIENT  */
    { "Speed",   "Depth",   "Drive"   }, /* 18 ROTARY     */
    { "Width",   "BassMono","Haas"    }, /* 19 M-S WIDTH  */
    { "Rate",    "Depth",   "Fdbk"    }, /* 20 PHASER 8P  */
    { "Rate",    "Depth",   "Fdbk"    }, /* 21 TZ-FLANGE  */
    { "Rate",    "Depth",   "Spread"  }, /* 22 DIM CHORUS */
    { "Time",    "Fdbk",    "Tone"    }, /* 23 PING-PONG  */
    { "Decay",   "Shimmer", "Damp"    }, /* 24 SHIMMER    */
    { "Size",    "Decay",   "Damp"    }, /* 25 AIR-VERB   */
    { "Shift",   "Release", "Bright"  }, /* 26 VOCODER 24 */
    { "Drive",   "Tone",    "Bias"    }, /* 27 WDF CLIP   */
    { "Model",   "Drive",   "Bias"    }, /* 28 NN-PREAMP  */
    { "Pitch",   "Grain",   "Diffuse" }, /* 29 STRETCH    */
    { "Density", "Pitch",   "Size"    }, /* 30 GRAN CLOUD */
    { "Drive",   "Tone",    "Asym"    }, /* 31 OVERDRIVE  */
    { "Gain",    "Bias",    "Tone"    }, /* 32 FUZZ       */
    { "Folds",   "Sym",     "Tone"    }, /* 33 WAVEFOLD   */
    { "Gain",    "Cab",     "LowCut"  }, /* 34 AMP / CAB  */
    { "Freq",    "Harm",    "Even"    }, /* 35 EXCITER    */
    { "Freq",    "Level",   "Sat"     }, /* 36 SUB-BASS   */
    { "Knee",    "Drive",   "Trim"    }, /* 37 ADAA CLIP  */
    { "Drive",   "Hyst",    "Wow"     }, /* 38 TAPE+      */
    { "Sens",    "Reso",    "BaseHz"  }, /* 39 AUTO-WAH   */
    { "Vowel",   "Shift",   "Reso"    }, /* 40 FORMANT    */
    { "Delay",   "Fdbk",    "Damp"    }, /* 41 COMB FLT   */
    { "Rate",    "Depth",   "Spread"  }, /* 42 PAN / TREM */
    { "Rate",    "Depth",   "Stereo"  }, /* 43 VIBRATO    */
    { "Pattern", "Rate",    "Smooth"  }, /* 44 STEP GATE  */
    { "ShiftHz", "Side",    "Fdbk"    }, /* 45 FREQ SHFT  */
    { "Wow",     "Crackle", "Tone"    }, /* 46 VINYL LOFI */
    { "Freq",    "Thresh",  "Amount"  }, /* 47 DE-ESSER   */
    { "Thresh",  "Release", "Floor"   }, /* 48 NOISE GATE */
    { "LowDrv",  "MidDrv",  "HiDrv"   }, /* 49 MB SAT     */
    { "Thresh",  "Ratio",   "Makeup"  }, /* 50 PAR COMP   */
    { "Attack",  "Sustain", "Clip"    }, /* 51 TRANS PRO  */
    { "Width",   "Haas",    "SubMono" }, /* 52 STEREO IMG */
    { "Decay",   "Boing",   "Damp"    }, /* 53 SPRING REV */
    { "Decay",   "Damp",    "Mod"     }, /* 54 PLATE DATT */
    { "Time",    "Fdbk",    "Tone"    }, /* 55 REV DELAY  */
    { "Mode",    "Depth",   "Warmth"  }, /* 56 JUNO CHOR  */
    { "Time",    "Fdbk",    "Tone"    }, /* 57 SPACE ECHO */
    { "Time",    "Fdbk",    "Filter"  }, /* 58 DUB DELAY  */
    { "Tilt",    "LowMid",  "HiBand"  }, /* 59 914 F-BANK */
    { "XOver",   "LoDrive", "HiWidth" }, /* 60 MB-SPLT LR */
    { "ModeClk", "LoopLen", "DubSlip" }  /* 61 MICRO-LOOP */
};

const char *fl_engine_family_name(uint32_t engine_id)
{
    if (engine_id >= (uint32_t)FL_ENGINE_REGISTRY_COUNT) {
        return "Custom";
    }
    return k_engine_families[engine_id];
}

const char *fl_engine_macro_name(uint32_t engine_id, uint32_t macro_idx)
{
    if (engine_id >= (uint32_t)FL_ENGINE_REGISTRY_COUNT || macro_idx >= 8u) {
        return "Macro";
    }
    return k_engine_macros[engine_id][macro_idx];
}

const char *fl_fx_param_name(uint32_t fx_type, uint32_t param_idx)
{
    if (fx_type >= (uint32_t)FL_FX_TYPE_COUNT || param_idx >= 3u) {
        return "Param";
    }
    return k_fx_param_names[fx_type][param_idx];
}
