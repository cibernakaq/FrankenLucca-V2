# Master V1 Solo-Authored Asset Catalog (Clean-Room V2 Reference)

> **Source Baseline:** Sealed V1 `Felucca Unleashed v5.70` / `FrankenLucca Studio 5.5.25` LTS (`~8.6/10`, `GPL-3.0-only`).
> **Target Licenses:** `Apache-2.0` (`FrankenLucca V2`) and `LicenseRef-FrankenLucca-Commercial` (`FrankenLucca Studio Pro`).
> **Sole Copyright Holder:** `cibernakaq` — verified via `git log` against `upstream/main` (`Felucca`) and `b041dfdd` (`RemoteFM1Android`).
> **Golden Rule:** Only reuse **100% solo-authored assets** (relicensed by sole author `cibernakaq`) and **Bucket A permissive third-party libraries** (with attribution). **0% GPL / AGPL / LGPL** enforced by `tools/audit_zero_gpl.py`.

---

## 1. Master Map & Companion Inventories

| Inventory Document | Scope | Eligible Assets | Strict Red List |
|---|---|---:|---:|
| `FrankenLucca V2/docs/UI_CORE_REUSE_NOTES.md` | Core `fl_ui_core` 16:10 vector screen | `14` Bucket-B visual/math + `5` ref-only | `21` GPL C UI files |
| `FrankenLucca Studio Pro/docs/UI_REUSE_INVENTORY.md` | Jetpack Compose UI, Deck, Surfaces | **`64` Kotlin files (`42,542` LOC)** (`3` SysEx SKIP) | `32` `RemoteFM1IOS` UI files |
| `FrankenLucca V2/docs/TEST_REUSE_INVENTORY.md` | Core QA tests & Python tools | **`167` files (`80,448` LOC)** | `110` upstream files (incl. `hostsim.c`) |
| `FrankenLucca Studio Pro/docs/TEST_REUSE_INVENTORY.md` | Studio JVM/Tablet tests & scripts | **`71` files (`18,047` LOC)** (`2` SysEx SKIP) | `59` upstream files |
| **This Document (`V1_SOLO_AUTHORED_ASSET_CATALOG.md`)** | DSP, Platform, DAW, Android Non-UI, DevKit, Docs, CI, Media | **Full cross-repo map** | Global Red List (Section 6) |

---

## 2. Core DSP, Platform, DAW & UserDSP Assets (`→ Apache-2.0`)

| Asset Group | Exact V1 Path (`Felucca Unleashed/`) | Count / LOC | Notes & Caveats |
|---|---|---:|---|
| **Isolated Base Headers** | `firmware/src/fl_orig/{fl_orig_math,fl_orig_dsp,fl_orig_wdf}.h` | `3` files / `1,063` LOC | Pure C11, zero `core.h`, zero globals |
| **Original Engine Kernels** | `firmware/src/fl_orig/kernels/*.h` | **`47` files / `35,195` LOC** | `100%` of original solo-authored engines (incl. `vitalis_spectral_kernel.h`, `hyper8_kernel.h`, `fauna_kernel.h`, `modular_x_kernel.h`, `voxpro_kernel.h`, `collide_nl_kernel.h`, etc.) |
| **Original FX & Spatial Kernels** | `firmware/src/fl_orig/fx/*.h` | **`9` files / `1,678` LOC** | `DISPR`, `DYNEQ`, `EBU R128 4x FIR TP`, `TUBE RACK`, `FEM 3D`, `ambi_vbap`, `mosaic_embed`, `spfrz`, `htune` |
| **Original Seq / Gen Kernels** | `firmware/src/fl_orig/seq/*.h` | **`9` files / `1,671` LOC** | `Aksak`, `FL-PAT v2`, `Symbolic Groove`, `Canon`, `ChordCond`, `Polyrhythm`, `seq_gen_acad`, `seq_gen_frontier`, `gen_editor` |
| **SIMD & Multi-Core Platform** | `firmware/src/fl_simd.h`, `platform/{fl_hal.h,fl_mc_posix.h,fl_mc_posix.c,CMakeLists.txt}` | `5` files / `1,649` LOC | Dual-licensed `MPL-2.0 OR GPL-3.0-only`, ARM64 NEON/SSE2/scalar + `TSan`-verified futex pool |
| **Dual-Scene 12-Osc Hybrid DSP** | `firmware/src/unleashed/lote11/eng_surge.c` (**lines `1–1474` ONLY**) | `1,474` LOC | **CRITICAL:** Clean-room rename (e.g. `DUAL-HYBRID` / `APEX-DS`). **NEVER** include `ul_surge_pack.h` (line 1475), `data_pack/` Surge XT presets/`.wt`, or `sst-filters` code. Use procedural/CC0 wavetables & 100% original presets. |
| **DAW Native GUI & Tests** | `daw/gui/{fl_daw_gui.h,fl_daw_gui_shared.hpp,fl_daw_gui_win32.cpp,fl_daw_gui_x11.cpp}`, `daw/tests/test_daw_plugins.c` | `5` files / `4,171` LOC | Already hardened in V1 `v5.70`; decouple from `fl_daw_core.c` Felucca shell |
| **UserDSP WASM Examples & Tool** | `tests/dsp_examples/*.c`, `examples/plugdata/*`, `tools/dsp2felucca.py` | `22` files / `3,368` LOC | Curated procedural `.wasm` chips, Heavy/PlugData examples & compiler helper |
| **NPU Forge Pack Builders** | `tools/forge_packs/*` | `8` files / `1,119` LOC | Offline `P4`/`P5`/`P6` `.tflite` pack build recipes & scripts |

---

## 3. Android Non-UI Subsystems & Native C++ (`→ LicenseRef-FrankenLucca-Commercial`)

All files below live in `RemoteFM1Android` (`0` third-party commits, `0` lines from `RemoteFM1IOS`). Decouple `com.quixotic7.remotefm1` → `org.frankenlucca.studiopro` and replace legacy `WorkstationSysEx` calls with typed JNI over `fl_core_t*`.

### AI / NPU / LiteRT (`ai/`) — `7` files / `4,149` LOC

| V1 Path (`RemoteFM1Android/`) | LOC | Porting Notes |
|---|---:|---|
| `app/src/main/java/com/quixotic7/remotefm1/ai/LiteRtRuntimeManager.kt` | 193 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/ai/HexagonAiCompanion.kt` | 636 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/ai/HexagonQnnRunner.kt` | 491 | Already `Apache-2.0` in V1 |
| `app/src/main/java/com/quixotic7/remotefm1/ai/BasicPitchRunner.kt` | 1007 | Already `Apache-2.0` in V1 |
| `app/src/main/java/com/quixotic7/remotefm1/ai/RaveNeuralBridge.kt` | 640 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/ai/SymbolicGrooveBridge.kt` | 868 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/ai/OfflineTtsSynthesizer.kt` | 314 | Clean solo-authored |

### NPU Studio Forge v2 (`forge/` + TFLite build scripts) — `9` files / `2,650` LOC

| V1 Path (`RemoteFM1Android/`) | LOC | Porting Notes |
|---|---:|---|
| `app/src/main/java/com/quixotic7/remotefm1/forge/NpuForgeRunner.kt` | 722 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/forge/ForgeDeviceGuard.kt` | 72 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/forge/ForgeModelManifest.kt` | 246 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/forge/ForgeModelPackImporter.kt` | 156 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/forge/ForgeOfficialPackDownloader.kt` | 154 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/forge/ForgeWavExporter.kt` | 118 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/forge/MosaicEmbeddingIndexer.kt` | 196 | Clean solo-authored |
| `scripts/build_rave_tiny_tflite.py` | 402 | Clean solo-authored |
| `scripts/build_symbolic_groove_tflite.py` | 584 | Clean solo-authored |

### BLE MIDI, SMF & Hardware Controllers (`midi/` + Launchkey) — `9` files / `6,160` LOC

| V1 Path (`RemoteFM1Android/`) | LOC | Porting Notes |
|---|---:|---|
| `app/src/main/java/com/quixotic7/remotefm1/BleMidiManager.kt` | 312 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/midi/SmfCodec.kt` | 767 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/midi/MidiProjectMapper.kt` | 1377 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/midi/MidiFileBridge.kt` | 710 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/midi/MidiControllerProfiles.kt` | 929 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/midi/LaunchkeyProfile.kt` | 635 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/midi/LaunchkeyPadBanks.kt` | 433 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/midi/LaunchkeyEncoderBridge.kt` | 285 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/midi/LaunchkeyDawFeedback.kt` | 712 | Clean solo-authored |

### UserDSP WASM Android Host (`dsp/`) — `2` files / `1,255` LOC

| V1 Path (`RemoteFM1Android/`) | LOC | Porting Notes |
|---|---:|---|
| `app/src/main/java/com/quixotic7/remotefm1/dsp/UserDspNative.kt` | 909 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/dsp/UserDspSafScanner.kt` | 346 | Clean solo-authored |

### Presets, Packs, Storage, Bench & Utils — `10` files / `8,077` LOC

| V1 Path (`RemoteFM1Android/`) | LOC | Porting Notes |
|---|---:|---|
| `app/src/main/java/com/quixotic7/remotefm1/preset/PresetCatalog.kt` | 3121 | **Filter out** Surge XT GPL catalog entries |
| `app/src/main/java/com/quixotic7/remotefm1/preset/BundledDataPackInstaller.kt` | 911 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/preset/WavetableResolver.kt` | 616 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/preset/NamedSetlistStore.kt` | 120 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/preset/Cat2.kt` | 168 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/preset/FxpImporter.kt` | 2334 | Parser only for user-supplied `.fxp`; never redistribute GPL banks |
| `app/src/main/java/com/quixotic7/remotefm1/data/WorkspaceStorage.kt` | 209 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/firmware/TabletStressBenchmark.kt` | 558 | Clean solo-authored |
| `app/src/main/java/com/quixotic7/remotefm1/util/Coroutines.kt` | 20 | Already `MPL-2.0 OR GPL-3.0-only` (`runCatchingCancellable`) |
| `app/src/main/java/com/quixotic7/remotefm1/NativeLibs.kt` | 20 | Clean solo-authored |

### Native C++ Solo-Authored (`native/rfmcore/`) — `7` files / `1,749` LOC

| V1 Path (`RemoteFM1Android/`) | LOC | Porting Notes |
|---|---:|---|
| `native/rfmcore/RtNeuralInsert.h` | 49 | Already `MIT` in V1 |
| `native/rfmcore/RtNeuralInsert.cpp` | 247 | Already `MIT` in V1 |
| `native/rfmcore/UserDspWasm.h` | 94 | Already `MIT` in V1 |
| `native/rfmcore/SymbolicGrooveEngine.h` | 138 | Clean solo-authored |
| `native/rfmcore/SymbolicGrooveEngine.cpp` | 569 | Clean solo-authored |
| `native/rfmcore/AudioToMidiPyin.h` | 118 | pYIN (Mauch & Dixon 2014); decouple from `RFMEngine` |
| `native/rfmcore/AudioToMidiPyin.cpp` | 534 | pYIN (Mauch & Dixon 2014); decouple from `RFMEngine` |

---

## 4. DevKit (`.agents/`), Documentation, Website, CI/CD & Media Assets (`100%` Solo-Authored)

| Asset Category | Exact V1 Paths | Count / Size | Reuse Guidance |
|---|---|---:|---|
| **Antigravity DevKit Plugin** | `Felucca Unleashed/.agents/plugins/frankenlucca-devkit/` (`6` skills, `4` subagents, rules, `hooks.json`) | `16` files / `449` LOC | Adapt into `.agents/plugins/frankenlucca-v2-devkit/` (update to `Apache-2.0`, `org.frankenlucca.studiopro`, `fl_ui_core`, `audit_zero_gpl.py`, active Hexagon QNN NPU) |
| **Core & Studio Technical Docs** | `docs/MANUAL.md`, `WORKSTATION-MANUAL.md`, `DESIGN_GUIDELINES.md`, `ENGINE-SPEC-GUIDE.md`, `ROADMAP.md`, `ENGINE_ACADEMIC_REFERENCES.md`, `ENV_LFO_FX_ACADEMIC_AUDIT.md`, `SEQUENCER_ACADEMIC_REFERENCES.md`, `ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md`, `93` tutorials + `12` cookbooks | `193` Core + `72` Studio files (`14,072` LOC) | Study as functional specs, academic refs, and prose/depth benchmark (**exclude** the `10` upstream docs in Section 6) |
| **Website & Automation** | `site/{{index.html,app.js,docs_config.json}}`, `tools/{{sync_website_docs.py,audit_provenance.py,audit_static_invariants.py}}` | `6` files | Adapt to V2 metadata, Light/Dark theme switcher & `ZERO_GPL_STRICT` |
| **CI/CD, Lint, R8 & Versioning** | `.github/workflows/{{ci,pages,android-ci,sync-about}}.yml`, `config/detekt/detekt.yml`, `app/proguard-rules.pro`, `gradle/verifyVersions.gradle.kts` | `7` files | Direct baseline for V2 GitHub Actions (`ASan+UBSan+TSan`, `detekt 2.0`, R8) |
| **Branding & Live Screenshots** | `RemoteFM1Android/docs/assets/frankenlucca-studio-icon.{svg,png}`, `Felucca Unleashed/thumbs/frankenlucca.png`, `docs/images/*.png` | `73` Core + `60` Studio images | Exclusive `cibernakaq` visual identity & live `OPD2514` layout references |
| **CC0 / Public-Domain SoundFonts** | `Felucca Unleashed/data_pack_sf2/{ATTRIBUTION.txt,SOUND_PACK_MANIFEST.json,soundfonts/*.sf2}` | `19` `.sf2` files | Verify individual attribution entries in `ATTRIBUTION.txt` before bundling |
| **Original Factory Presets** | Musical parameters authored from scratch for the `47` original engines (`VITALIS`, `HYPER8`, `FAUNA`, `SEEDS`, `VOX PRO`, `COLLIDE-NL`, `TAPE-TRON`, etc.) | `47` engines | Export parameters cleanly to V2 TLV format; **zero** third-party GPL banks |

---

## 5. Bucket A — Permissive Third-Party Libraries (Reusable with Attribution)

Keep license texts and notices in `THIRD_PARTY_NOTICES.md`:
- **DAW & Plugin Wrappers:** `CLAP` (`MIT`), `clap-wrapper` (`MIT` → `VST3` / `AUv2` / Standalone), `lv2_abi.h` (`ISC`)
- **DSP & Audio:** `Mutable Instruments eurorack/stmlib` (`MIT`), `Dexed msfa` (`Apache-2.0`), `Hügelton Felucca-Engines` (`MIT`), `DaisySP` / `Airwindows` / `klattsch` (`MIT`), `Saadet P5` & `keytouch` (`MPL-2.0`), `signalsmith-dsp/linear/stretch` (`MIT`), `chowdsp_wdf` (`BSD-3`), `RTNeural` (`BSD-3`), `libebur128` (`MIT`), `libMTSClient` (`0BSD`), `wasm3` (`MIT`), `audio_decoders` (`MIT/PD`), `lzfse` (`BSD-3`)
- **Android & ML:** `Oboe` (`Apache-2.0`), `LiteRT` (`Apache-2.0`), `Basic Pitch` (`Apache-2.0`)

---

## 6. Global Strict Red List — NEVER Copy, Translate, or Relicense

- **Inherited `Felucca` Core / UI (`GPL-3.0-only`):** `firmware/src/*.c` legacy shell (`ui.c`, `ui_graph.c`, `ui_draw.c`, `ui_layer.c`, `ui_input.c`, `ui_menu.c`, `ui_name.c`, etc.), `tests/hostsim.c` + `109` other upstream tests/tools, and `3` upstream docs (`README.md`, `docs/trs-uart-events.md`, `docs/signed-audio-arithmetic.md`).
- **Inherited `RemoteFM1Android` / `RemoteFM1IOS` (`GPL-3.0-only`):** `32` UI files (`Faceplate*.kt`, `PanelFeed.kt`, `Parts.kt`, `Theme.kt`, `Skin.kt`, etc.), `59` upstream tests/scripts, `RFMEngine.cpp` host core, and `7` upstream docs (`README.md`, `docs/A1-DEVICE-TEST.md`, `docs/RELEASE-NOTES-0.1.0..0.3.0.md`).
- **Community `GPL-3.0-only` Ports & Data Packs:** `Surge XT` (`ul_surge_pack.h`, `data_pack/presets/`, `177` `.wt` wavetables, `sst-filters`, `sst-waveshapers`), `Tessera`, `Caravel`, `Stallion`, `Quantum GammaWave`, `Guru-600`, `DUELL`, `Skiff`, `FuMi-1`, `KARMA/LXR-02`.

---

## 7. Mandatory Clean-Room Porting & Verification Protocol

1. Verify the source file is **NOT** in Section 6 (nor any Red List in the companion inventories).
2. Decouple 100% from V1 globals, legacy `core.h`/`hostsim.c`, `PanelFeed`/`AppModel`/`FaceplateState`/`WorkstationSysEx`, and `com.quixotic7.remotefm1`.
3. Stamp SPDX & provenance headers within the first 5 lines:
   - **Core (`FrankenLucca V2`):** `SPDX-License-Identifier: Apache-2.0` + `FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)`
   - **Host (`FrankenLucca Studio Pro`):** `SPDX-License-Identifier: LicenseRef-FrankenLucca-Commercial` + `FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)`
4. Log every ported file (`V1 path -> V2 path`, commit SHA, date) in `docs/*_PROVENANCE_PORT_LOG.md`.
5. Pass `python tools/audit_zero_gpl.py` (Core) / `--commercial` (Studio Pro) with **`0 violations`**.
6. Pass strict compiler flags (`-Werror` / `/W4 /WX`), sanitizers (`ASan+UBSan+TSan`), `detekt 2.0`, `lintDebug`, `R8`, and audio QA gates (`BS.1770-4`, 20-dim MFCC, SFDR/THD/IMD).
7. Confirm final commercial relicensing / EULA / vendor SDK redistribution terms with an IP attorney prior to public commercial release.

---

## 8. W0 `git log` Forensic Audit Addendum (2026-12-31)

- **Verified solo-authored kernels pending port (`fl_orig/kernels/` → W5):** `grnsm_kernel.h`, `bs2_kernel.h`, `grimm_kernel.h`, `add64_kernel.h` (plus `neural_kernel.h`, `voxsing_g2p_kernel.h`, `voxsing_kernel.h` mapped to existing V2 engines or W5 expansions).
- **Verified solo-authored `unleashed/` files (`cibernakaq` sole git author, excl. Red List):** `lote06/eng_grnsm.c`, `lote20/{eng_bs2,eng_grimm,ul_wheel_b3}.c`, `lote22/eng_userdsp.c`, `lote23/eng_neural.c`, `gen/eng_hex.c`, `eng_{acid,cs80,cz,drone,dwave,juno,plaits,prophet,sid,stretch,strings,super,terrain,tone,vector,vps,wave,wseq}.c`, `x0x_drums.c`, `juno_dsp.h`, `p5_dsp.{h,c}`, `p600/eng_p600.c` — note: third-party `Bucket A` DSP inside `mi/`, `p5_saadet/`, and `Felucca-Engines` wrappers stays under its original permissive license (`MIT` / `MPL-2.0` / `Apache-2.0`) with full attribution in `THIRD_PARTY_NOTICES.md`.
- **Mandatory Signal Flow Law (added W0):** `MIDI / ARP / SEQ / WORK` → `OSC / ENGINE (A+B)` → `FILTERS (ZDF 1–2)` → `AMP & ENVS` → `MOD (LFO / SMAT / NPU)` → `INS FX 1–3 & SENDS` → `MIXER (T1–T8)` → `MASTER BUS (EQ / Comp / BS.1770-4 TP)`.
