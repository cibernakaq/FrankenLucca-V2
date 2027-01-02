# FrankenLucca V2 Master Plan (`Apache-2.0` Core + Commercial Studio Pro)

> **Baseline Origin:** Sealed V1 `Felucca Unleashed v5.70` / `FrankenLucca Studio 5.5.25` LTS (`~8.6/10`, `GPL-3.0-only`).
> **License Architecture:** **Open-Core** — `FrankenLucca V2` (`Apache-2.0`) + `FrankenLucca Studio Pro` (`LicenseRef-FrankenLucca-Commercial`, `applicationId = org.frankenlucca.studiopro`).
> **Total Effort to Tablet MVF with Active Hexagon NPU (Fases 0 + 1 + 2):** **`~9.5×–15.5×` V1 Wave 1** (`~25–30%` faster than the original `v5.61` blueprint thanks to `v5.63–v5.70` kernel isolation).

---

## 1. Verified Reusable Asset Inventory from V1 (`v5.70`)

### Bucket B — Solo-Authored Isolated Zero-GPL (`72` Core files / `41,192` LOC, `65/65` standalone)
Re-licensed by sole author (`cibernakaq`) cleanly under `Apache-2.0` when imported into `FrankenLucca V2`:
- **Base headers (`3`):** `fl_orig_math.h`, `fl_orig_dsp.h`, `fl_orig_wdf.h`
- **Engine kernels (`47`):** 100% of solo-authored original engines (`VITALIS`, `HYPER8`, `VA PRO`, `FAUNA`, `SEEDS`, `VOX PRO`, `LYRIC-VOX`, `COLLIDE-NL`, `TAPE-TRON`, `ADDITIVE-512`, `MODULAR-X`, `RAVE-AI`, `MOSAIC`, `GENDYN`, `WAVELET`, `GLISSON`, `TEXTURA`, `ITER-MOD`, `WASSERSTEIN`, `PHISEM`, `PORT-HAM`, `QUANTUM`, `MORPHO-RD`, `TZFM-LPG`, `WIND-BOW`, `ADDITIVE-64`, `PIANO-PM`, `CHEBYSHEV`, `SUBHARM`, `LPC-BEND`, `BRASS-LIP`, `BYTEBEAT`, `GRIMM`, `FRODHES`, `NOISE PRO`, `PLATE-2D`, `PHASE-VOC`, `PULSAR`, `SCANNED`, `NEURAL`, `SPECTRA-SMS`, `ATTRACTOR`, `BS2`, `SWARM-3D`, `WGUIDE`, etc.)
- **FX / spatial (`9`):** `DISPR`, `DYNEQ`, `EBU R128 4× FIR TP`, `TUBE RACK`, `FEM 3D`, `ambi_vbap`, `mosaic_embed`, `spfrz`, `htune`
- **Sequencer / generative (`9`):** `Aksak`, `FL-PAT v2`, `Symbolic Groove`, `Canon`, `ChordCond`, `Polyrhythm`, `seq_gen_acad`, `seq_gen_frontier`, `gen_editor`
- **Portable infra (`4`):** `fl_simd.h` (NEON/SSE2/scalar), `platform/fl_hal.h`, `platform/fl_mc_posix.{h,c}` (`TSan`-clean)

### Bucket A — Permissive Third-Party (Attribution Required in `THIRD_PARTY_NOTICES.md`)
- `CLAP` (`MIT`) + `clap-wrapper` (`MIT`) for `VST3` / `AUv2` / Standalone DAW targets
- `wasm3` (`MIT`), `RTNeural` (`BSD-3`), `signalsmith-*` (`MIT`), `chowdsp_wdf` (`BSD-3`), `libebur128` (`MIT`), `libMTSClient` (`0BSD`), `audio_decoders` (`MIT/PD`), `lzfse` (`BSD-3`)
- `Mutable Instruments` (`MIT`), `Dexed msfa` (`Apache-2.0`), `Hügelton Felucca-Engines` (`MIT`), `DaisySP` / `klattsch` (`MIT`), `Saadet P5` & `keytouch` (`MPL-2.0`), `CC0`/`OFL` assets

### Bucket C — Strictly Excluded (`0%` Allowed)
`Felucca` core/LCD shell (`GPL-3.0-only`), `RemoteFM1` Android base, `Caravel`, `Stallion`, `Surge XT`/`sst-filters`, `Tessera`, `Quantum GammaWave`, `Guru-600`, `DUELL`, `Skiff`, `FuMi-1`, `KARMA/LXR-02`.

---

## 2. Phased Roadmap (`Fases 0 → 4+`)

### Fase 0 — Core Kernel, HAL, CLAP & CI (`~10–14k` LOC · `2.5×–4×` Wave 1)
- **Sprint 0.1 — Skeleton, Contracts & Gates (`~1.2×` Wave 1):**
  - Modular CMake static libraries (`libs/fl_hal`, `libs/fl_simd`, `libs/fl_core`, `libs/fl_dsp`, `plugins/fl_clap`, `tests/`, `tools/`).
  - Port `fl_simd.h`, evolve `fl_hal_host_t` with `void *ctx`, port `fl_mc_posix.{h,c}` (`TSan`-clean).
  - Lock-free C11 `_Atomic` SPSC event/parameter queues, typed `fl_param_id_t` bus, multi-instance PolyBLEP smoke engine.
  - Tests: `test_v2_multi_instance`, `test_spsc_tsan`, `test_simd_parity`.
- **Sprint 0.2 — Voices, Modulation, TLV & Multi-Instance DAW (`~1.5×–2.5×` Wave 1):**
  - 32-voice polyphonic voice manager (FTZ/DAZ entry, click-free steal, MPE, portamento).
  - Decoupled DADSR/MSEG envelopes, LFOs, `SMAT` modulation matrix, and `fl_engine_vtable_t`.
  - Versioned little-endian **TLV** state format with strict range/`isfinite()` validation + `ASan+UBSan` fuzzer.
  - **`CLAP` (`MIT`) + `clap-wrapper` (`MIT`)** emitting `.clap` and `.vst3` verified with **2+ simultaneous instances** + `BS.1770-4` harness.

### Fase 1 — Sound MVF (`~14–20k` LOC new/glue + `fl_orig/` · `2×–3.5×` Wave 1)
- Wire `16–20` flagship engines behind `fl_engine_vtable_t` (`VITALIS`, `HYPER8`, `VA PRO`, `FAUNA`, `SEEDS`, `VOX PRO`, `LYRIC-VOX`, `COLLIDE-NL`, `TAPE-TRON`, `ADDITIVE-512`, `MODULAR-X`, `RAVE-AI`, `MOSAIC` + Bucket A `MI`/`Dexed`/`Hügelton`/`P5`).
- Wire `fl_orig/fx/` (`DISPR`, `DYNEQ`, `TUBE RACK`, `FEM 3D`, `EBU R128 4× TP`, `SPFRZ`, `HTUNE`, `AMBI`) + `signalsmith`/`chowdsp_wdf`/`RTNeural`.
- Integrate `UserDspWasm` (`wasm3` MIT with preemptive fuel metering & capped `memory.grow`).
- Curate `300–400` audited presets passing `BS.1770-4` Dual-Regime, 20-dim MFCC diversity, and SFDR clarity gates.

### Fase 2 — `FrankenLucca Studio Pro` Android + Hexagon NPU (`~22–32k` LOC · `5×–8×` Wave 1)
- Executed in `FrankenLucca Studio Pro` (`applicationId = org.frankenlucca.studiopro`, side-by-side with V1 on `OPD2514`).
- Hardened typed JNI bridge over `fl_core_t*` (zero `800×600` LCD, zero `ED_CRV` SysEx), `Oboe` RT audio, USB/BLE MIDI.
- **Key Strategic Milestone:** Single `LiteRtRuntimeManager` linking **Qualcomm QNN Hexagon HTP NPU** (`SM8850P` / `OPD2514`) and **MediaTek NeuroPilot APU** with graceful GPU/CPU fallback and `onTrimMemory()`.
- Flagship Kotlin/Compose MVVM UI (light & dark themes from Day 1, R8 + `detekt 2.0` + Android Lint + `OPD2514` instrumented tests).

### Fase 3 — Sequencing & Clean-Room Macro Composer (`~8–12k` LOC + `fl_orig/seq/` · `2×–3×` Wave 1)
- 1024-step multi-track sequencer + `G3:GEN LAB` porting all `9` `fl_orig/seq/` modules.
- Fresh clean-room macro composer implemented from peer-reviewed literature (`SEQUENCER_ACADEMIC_REFERENCES.md`; zero Tessera/Skiff GPL code).
- `MTS-ESP` (`0BSD`) microtuning client.

### Fase 4+ — On-Demand Modular Expansion (`~2–4k` LOC / `1×–2×` Wave 1 per module)
- Remaining `47` `fl_orig/` kernels, new Zavalishin ZDF filters, Wasm `/demo/` V2, Linux ARM64 SBC (Raspberry Pi 5 / CM5), commercial distribution.

---

## 3. Directrices Estratégicas de Producto y UX (Obligatorias)

1. **Inspiración UX clean-room (0% copia de código):** Adoptar la ergonomía, flujos de trabajo y accesibilidad directa refinados en `Felucca Unleashed` y `FrankenLucca Studio` frente a sintetizadores flagship de hardware y software (acceso 1-tap, macro rings, feedback visual claro, comparación A/B y editores táctiles sin fricción), manteniendo `0%` GPL, cero framebuffer `800×600` LCD y cero puente `ED_CRV`.
2. **Paridad o superioridad funcional y sonora:** El resultado final de `FrankenLucca V2` + `FrankenLucca Studio Pro` debe igualar o superar a `Felucca Unleashed` y `FrankenLucca Studio` en características, expresividad, secuenciación generativa y diversidad sonora objetiva (`ITU-R BS.1770-4`, `MFCC-20`, `SFDR`).

### 3.1 Estrategia de Motores: Meta Curada de `48` Motores Ortogonales (`0%` GPL)
En lugar de inflar el conteo hasta `73` con variantes redundantes, V2 prioriza **profundidad técnica y diversidad tímbrica medible (`MFCC-20`)**:
- **Base actual (`24` motores):** Sustractiva VA, FM/TZFM, Wavetable, Aditiva 512, Granular/Concatenativa/Pulsar, Modelado Físico (cuerda, piano, placa 2D FDTD, vientos/arco, labio metal, scanned, PHISEM), Voz/Formantes, Cinta, Modular, Estocástica/Cuántica/Enjambre, Chebyshev y Neural latente (`RAVE-AI`).
- **Wave 3 (`24 → 32`):** `FAUNA` (siringe bioacústica), `WAVELET` (Morlet/Gabor multiresolución), `ATTRACTOR` (caos RK4 3D), `PORT-HAM` (Port-Hamiltoniano simpléctico), `MORPHO-RD` (reacción-difusión Gray–Scott), `SUBHARM` (Mixtur-Trautonium), `DRUM-SYN` (percusión electrónica 6 modelos) y `DRAWBAR-R` (órgano 9 barras + altavoz rotatorio).
- **Waves 4–5 (`32 → 48`, COMPLETO ✅):** `LYRIC-VOX`, `LPC-BEND`, `PHASE-VOC`, `SPECTRA-SMS`, `WASSERSTEIN`, `ACID-303`, `BYTEBEAT`, `WGUIDE-K` (OLA 4) + `GLISSON`, `ITER-MOD`, `TEXTURA`, `NOISE-PRO`, `FRODHES`, `PHASE-DIST`, `VOSIM-FOF`, `WAVEFOLD-W` (OLA 5) — **48 motores ortogonales + 960 presets auditados** + bus maestro ZDF de 9 modos, 8 FX estéreo y `UserDspWasm`.

---

## 4. Clean-Room & Legal Verification Checklist
- Every commit passes `python tools/audit_zero_gpl.py` (`0` violations).
- Every new/revised DSP engine logs verified academic citations in `docs/ACADEMIC_REFERENCES.md` prior to coding.
- Confirm final commercial licensing / EULA terms with an IP attorney before public commercial distribution.

---

## 5. Separación Explícita de Productos, UX Flagship y Estándar Web (Clean-Room, 0% GPL)

### 5.1 Diferenciación de Arquitectura y UX (`FrankenLucca V2` vs `FrankenLucca Studio Pro`)
| Dimensión | `FrankenLucca V2` (Core + Hardware/DAW Bundle) | `FrankenLucca Studio Pro` (Host Android + NPU) |
|---|---|---|
| **Licencia** | `Apache-2.0` (`0%` GPL/AGPL/LGPL) | `LicenseRef-FrankenLucca-Commercial` |
| **Propósito** | Motor DSP portable + **workstation hardware dedicada** (Raspberry Pi 5 / CM5 / futuros SBC ARM64) + plugins `CLAP`/`VST3` + `/demo/` WASM | **Workstation táctil flagship para tabletas Android** con aceleración **NPU activa** (Qualcomm Hexagon HTP / MediaTek NeuroPilot) |
| **Paridad de Controles** | `fl_hw_panel_t`: 8 encoders rotativos físicos + `SHIFT` fino + 8 páginas de soft-knobs + A/B TLV + snapshot OLED `128` pts (`DRM/KMS` + `GLES 3.1/Vulkan`) | Cockpit dual-zone sin scroll vertical (`maxWidth >= 720 dp`): osciloscopio OLED vivo, 8 rotary knobs con anillos de modulación tipo Pigments, `PADS 4×8` / `KEYS 2-OCT` / `XY PAD`, SMAT 4 slots, LFO1/2 y rack FX nombrado |
| **Metadatos Únicos en Core** | `fl_core_read_scope()`, `fl_engine_macro_name(engine, m)`, `fl_engine_family_name(engine)`, `fl_fx_param_name(fx, p)` en `.rodata` | Consumidos vía JNI tipado; cero lógica DSP y cero textos `"Macro 1..8"` genéricos |
| **Documentación Embebida** | [docs/HARDWARE_SBC_ARCHITECTURE.md](HARDWARE_SBC_ARCHITECTURE.md) | [docs/manual/04_STUDIO_PRO_AND_NPU.md](manual/04_STUDIO_PRO_AND_NPU.md) |

### 5.2 Estándar UX Flagship (Inspiración Clean-Room, 0% Copia de Código)
- **Visual Feedback Centralizado:** Osciloscopio / espectro / XY alimentados en vivo desde `fl_core_read_scope()` (anillo lock-free `FL_ATOMIC`).
- **Encoders con Identidad Musical:** Anillos concéntricos de modulación (estilo Arturia Pigments 6), nombres reales por motor/FX, ajuste fino con `SHIFT`, doble-tap reset y halo ámbar en MIDI Learn.
- **Superficie Multi-Táctil Intercambiable:** `PADS 4×8` isomórficos + `KEYS 2-OCT` expresivas + `XY PAD` asignable (estilo Waldorf Iridium / Push 3 / OP-XY).
- **Sitio Web de Nivel Workstation:** Sitio estático cero-CDN en `site/` con lenguaje obsidian/ámbar/teal (`Light` & `Dark`), stage interactivo de 6 vistas en el hero, explorador de 48 motores con los 8 macros reales y audición WebAudio inmediata, comparativa de 4 columnas, blueprint SBC RPi5/CM5 y base de conocimiento filtrable.

### 5.3 Regla Arquitectónica Fundamental: `WS` (Interfaz Hardware Pura) vs. `DECK` (Estudio Profundo & Composición Flagship)
- **Modo `WS` (Stage / Live):** `FrankenLucca Studio Pro` funciona estrictamente como interfaz hardware táctil sobre `FrankenLucca V2` Core (`960×600` LCD + controles perimetrales: 11 grupos independientes con ciclado por pulsación repetida, selector `◀ | ENG (Nombre) | ▶`, Live Quad, `T1..T8`, `MUTATE` tap=mutar / long-press=página Core `SAVE › MUTATE`, transporte y superficie táctil). Cero modales redundantes de edición profunda en Android; paridad 1:1 con RPi 5 SBC / Hardware DIY.
- **Modo `DECK` (Edición Profunda & Composición):** Cockpit visual flagship con gráficos interactivos en vivo y widgets especializados (Dual Bode+FFT arrastrable, Draw-EQ 16B táctil, DAHDSR/MSEG-16 con cabezal vivo, **Tap-to-Map** de modulación por colores con anillos bipolares, editor contextual por familia de motor, rack visual `INS 1→2→3`, timeline `WORK/FORM`, consola vertical 8ch + mastering BS.1770-4 y panel NPU Hexagon), manteniendo estrictamente cero DSP en Kotlin (100% thin-host sobre JNI `fl_core_*` / `fl_seq_*`).

---

## 6. Arquitectura V2.0 Flagship & Hoja de Ruta Vertical-Slice (Opción A Aprobada)

### 6.1 Referentes *Flagship* de Hardware y Software (Clean-Room, `0%` GPL)
- **Hardware Workstations & Boutiques:** Waldorf Iridium MK2, Arturia PolyBrute / MicroFreak, Elektron Digitakt II / Octatrack / Digitone, Teenage Engineering OP-1 Field / OP-XY, Ableton Push 3 / Akai MPC, Moog Muse / Sequential Prophet-5 Rev4 / Roland Juno-106 / Yamaha Montage & DX7 / Korg Wavestation / Buchla 259.
- **Software *Flagship* (2025–2026):** Arturia Pigments 6 (anillos concéntricos de modulación en vivo, *Tap-to-Map*), Xfer Serum 2 (híbrido espectral/granular/modal + Clip View), Vital, Surge XT (navegador multi-columna con `KEEP OPEN` y tags), Phase Plant y u-he Diva.

### 6.2 Frontera Oficial Core vs. `Studio Pro` (`16:10` `960×600` Core Display)
- **`FrankenLucca V2` (`Apache-2.0`, multi-instancia `fl_core_t*`):** Contiene el **100%** del workstation (8 pistas `T1..T8`, `ENG A+B` *Cross-Morph*, doble filtro ZDF, `INS 1..3`, `SSS`, `SMAT 40`, Smart `MUTATE` + 4 Undo, Compare `A/B`, `Voice FLAVOUR`, limitador `BS.1770-4` `4×` FIR *True-Peak*, secuenciador `1024` pasos + `GEN LAB` + `.mid` lineal, **56 motores ortogonales**) **y** el motor de pantalla portátil **`libs/fl_ui_core`** (`16:10` `960×600` lógico, Lista de Comandos Vectoriales 2D sin heap + rasterizador RGBA8888 opcional, entrada táctil y sincronización con `12` encoders físicos: `8` `E1..E8` + `4` Live Quad `Q1..Q4`).
- **`FrankenLucca Studio Pro` (`LicenseRef-FrankenLucca-Commercial`):** Carátula hardware boutique Android (`WS` + `DECK` Geometría A, 14 temas Light & Dark, OLED Side Rails, Live Quad, 8 encoders con anillos Pigments & `JOIN` catch, `4×4 RGB Pads`, `XYZ 3D`, Navegador Surge) **sin lógica DSP ni `ED_CRV` SysEx**, sumando ventajas exclusivas Android: **NPU Qualcomm QNN Hexagon HTP / MediaTek NeuroPilot activa**, `Studio Forge`, 8 perfiles MIDI auto-detectados y `Live Concert Mode`.

### 6.3 Secuencia de Ejecución Vertical-Slice (Opción A)
| Sprint | Alcance | Estado |
|---|---|---|
| **`V2-A0`** | Alineación de guardrails (`AGENTS.md` Ley #2/#6), arquitectura SBC (`7"+ 16:10`, 12 encoders) y Master Plan Sec. 6 | Completo ✅ |
| **`V2-A1`** | Base Workstation en Core: `fl_fx_insert_t`, limitador `BS.1770-4` `4×` FIR TP, `58` params, `SMAT 40` (curvas/polaridades/bypass), TLV extendido, 8 pistas `T1..T8` (`0%` idle), `SSS`, `ENG A+B` morph, `Voice FLAVOUR`, Dual ZDF, `INS 1..3`, Smart `MUTATE` + 4 Undo + Compare `A/B`, `fl_hw_panel` 12 encoders (`E1..E8` + `Q1..Q4`) | Completo ✅ |
| **`V2-B`** | Motor de Pantalla Portátil *Clean-Room* `libs/fl_ui_core` (`16:10` `960×600` HiDPI Vector Command List + RGBA8888 fallback + páginas `HOME`, `EDIT`, `FLT/EQ`, `ENV`, `MOD/SMAT`, `FX/MIX`, `SEQ/GEN`, `PRESETS`, `SYS`) | Completo ✅ |
| **`V2-C`** | Rediseño Boutique `FrankenLucca Studio Pro` (`WS` + `DECK`, `libs/fl_ui_core` GPU-native, 5 temas chasis, Live Quad, PlayBay, NPU Hexagon HTP activa) en tablet `OPD2514` (`d6ec374`) | Completo ✅ |
| **`V2-A2`** | Ola de Profundidad Sonora (`48 → 56` motores ortogonales, `1120` presets) + `SEQ 1024` pasos / `17` Trig Conditions / `GEN LAB` / reproductor `.mid` lineal SMF Type 0/1 / meta-presets `FLM2` | Completo ✅ |
| **`V2-D`** | RPi 5 / CM5 `DRM/KMS + GLES3`, DAW GUI nativa (`CLAP`/`VST3`) con `fl_ui_core`, `/demo/` Emscripten WASM real | Completo ✅ |
| **`V2-E`** | Sitio Web *Flagship* (`56` motores, `1,120` presets, captura real `OPD2514`, `/demo/` WASM real `809 KB`), matriz `V1 vs V2` y manuales/cookbook (`docs-craft`) | Completo ✅ |
| **`V2-F`** | Paridad total `Studio Pro 2.0.0-beta3` (`versionCode=11`): `FLM2` Meta-Presets (`16` kits), SMF `.mid` export/player, `FILL` + inspector `17` Trig Conds, `14` temas chasis, navegador Surge 3-col, `JOIN` catch knobs, pads `4×4` velocidad, `8` perfiles MIDI y `Live Concert Lock` | Completo ✅ |
| **`v2.0.0 Gold`** | `73` motores, `1,504` presets, `59` FX + `16` Punch-In FX, `72` Pattern Phrases, `30`-mode ARP, `27` temas independientes, `44/44` CTest PASS, QNN Hexagon HTP NPU real | Completo ✅ |
| **`H1–H6 → v2.1.0`** | Regla permanente `WS` vs. `DECK` + TopBar limpia (`≡ CONTROLS \| WS \| DECK`) + Flujo de señal `1·SEQ/GEN → 7·MIX/MST`, refactor `< 800 LOC` + Doxygen `>= 85%` + fuzzers, motor generativo tipo *Wotja*, `5` nuevos motores (`73 → 78`), Guía `ENGINE_GUIDE.md` | Completo ✅ |
| **`v2.2.0 → v2.3.0`** | Core-First `ARP 30` & `LIVE GEN`, `+37` presets MIT Hügelton, **`11 Groups × 52 Pages`** Core LCD, Draw-EQ 16B biquad real, `WS | DECK` dual-surface | Completo ✅ |
| **`v2.4.0`** | `PARTS + PARTS 2` (`11×53`), `72 PHR` preview, `WS` 3-tab `CONTEXT\|DEEP\|MACROS` + `56.dp` OLED rails + `Q1..Q4`, `MICRO 77 + .kbm`, `FLAV_LOCK`, `FL-SCRIPT`, `SYNTH-DSL`, `61 FX` (`914FB`, `MB-SPLT`), `SMAT 32×64`, `GEN LAB 31`, `Scene Matrix 4×4`, `32` Live Cords, `16-Ch GM Bus`, `VITALIS` ext, `10` Guitar Arts, `HOA2` aux, **`2,501` presets** (`51/51` CTest PASS), `DECK` flagship expansion (`NPU Probe`, `DISPR/DYNEQ`, `5` Keybed skins) | Completo ✅ |

## Regla Permanente UX: Separación `WS` vs. `DECK` + Flujo Natural de la Señal
- **TopBar (`HwMicroTopBar`)**: únicamente telemetría, **`≡ CONTROLS`**, y **dos selectores exclusivos: `WS` | `DECK`** (prohibidas pestañas redundantes `SEQ`, `MOD`, `PRST`, `NPU`).
- **`WS` (Stage / Live Performance)**: cero scroll, controles seguros en escenario y overlays modales.
- **`DECK` (Diseño Sonoro Profundo & Composición)**: ordenado estrictamente por flujo de señal: `1·SEQ/GEN → 2·OSC → 3·FLT → 4·ENV → 5·MOD/NPU → 6·FX → 7·MIX/MST`.
