<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 & Studio Pro `v2.9.0` — Release Highlights (ES / EN)

> **Metrics (Synced):** `79` orthogonal engines · `2,597` audited presets · `62 + 16` Studio & Punch-In FX · `112` Core Display pages (`11×112`) · `33` palettes · `12` tutorials · `12` cookbooks · `Apache-2.0` Open-Core + Hexagon NPU

---

## English

**FrankenLucca V2 & Studio Pro `v2.9.0` — Live STFT, 6-Bit SMAT, Apple LZFSE & Full Studio Wiring**

- **Live `SignalsmithStretch` STFT + Safe `shared_destroy`:** Added `shared_destroy` lifecycle hook across all 79 engines in `fl_engine_vtable_t`, powering pre-warmed zero-malloc `SignalsmithStretch<float>` STFT in `STRETCH-RESYN` (#77) and `SLICE` (#70) `TIME-LOCK` with constant-power dry/wet warmup crossfade.
- **Full 6-Bit `SMAT 39×64` & RT `fl_midi_player`:** Expanded `fl_rt_event_t` (`aux`, 20 bytes) for collision-free 6-bit `slot`/`src`/`dst`/`via` (`0..63`) routing. Added lock-free seqlock Loop A/B range and GM16 channel mute mask (with clean note-off transitions on mute) over hardened JNI to `MidiFileSheet`.
- **Official Apple `lzfse` (`BSD-3-Clause`):** Vendored portable C `lzfse` in `third_party/lzfse/` as an isolated `fl_lzfse_vendor` static library with `"FLLZ"` 16-byte header + CRC-32 helpers (`fl_compress_lzfse` / `fl_decompress_lzfse`).
- **Studio Pro Full Callback & Test Modernization:** Wired `onRunCoreBench`, `onApplyFxpMacro`, `onWavetableLoaded` (safe header validation & explicit staging notice pending `fl_vitalis_set_user_wt` ABI), `onTtsWavReady` (RIFF/WAVE PCM16 mono decoder → `pushMicMonoSamples`), `seekMidiPlayer`, `setMidiLoopRange`, and `setMidiChannelMask`. Modernized `androidTest` suites to `TRIM_MEMORY_BACKGROUND` and `junit4.v2.createAndroidComposeRule`.
- **3 New Deep Tutorials & Website Sync:** Added Tutorials `10` (`SYNTH-DSL` & Organic Mod), `11` (`FL-ARCHITECT` & `8×8` Scene Matrix), and `12` (`RTNeural`, `SignalsmithStretch` & `LZFSE`). Updated website, `README.md`, `V1_VS_V2_PARITY_MATRIX.md`, and live `OPD2514` captures (`63/63` CTest PASS, WASM `/demo/` `217/217` synced).

**Hashtags:** `#FrankenLuccaV2` `#OpenSourceSynth` `#SignalsmithStretch` `#RTNeural` `#LZFSE` `#HexagonNPU` `#CLAP` `#VST3` `#WebAssembly` `#RaspberryPi5` `#Apache2`

---

## Español

**FrankenLucca V2 y Studio Pro `v2.9.0` — STFT en Vivo, SMAT 6-Bit, Apple LZFSE y Cableado Completo**

- **STFT `SignalsmithStretch` en Vivo + `shared_destroy` Seguro:** Nuevo hook `shared_destroy` en los 79 motores de `fl_engine_vtable_t`, habilitando `SignalsmithStretch<float>` precalentado sin `malloc` en `STRETCH-RESYN` (#77) y `SLICE` (#70) `TIME-LOCK` con crossfade de potencia constante.
- **`SMAT 39×64` de 6 Bits y `fl_midi_player` RT:** `fl_rt_event_t` ampliado (`aux`, 20 bytes) para empaquetar `slot`/`src`/`dst`/`via` (`0..63`) sin colisiones. Nuevo seqlock libre de bloqueos para rango Loop A/B y máscara de mute GM16 (con note-off limpios) expuesto por JNI hacia `MidiFileSheet`.
- **Apple `lzfse` Oficial (`BSD-3-Clause`):** Integrado en `third_party/lzfse/` como librería estática aislada `fl_lzfse_vendor` con cabecera `"FLLZ"` de 16 bytes + CRC-32 (`fl_compress_lzfse` / `fl_decompress_lzfse`).
- **Cableado Completo y Modernización `androidTest`:** Conectados `onRunCoreBench`, `onApplyFxpMacro`, `onWavetableLoaded` (validación y aviso explícito de staging a la espera de `fl_vitalis_set_user_wt`), `onTtsWavReady` (decodificador PCM16 mono WAV → `pushMicMonoSamples`), `seekMidiPlayer`, `setMidiLoopRange` y `setMidiChannelMask`. `androidTest` migrado a `TRIM_MEMORY_BACKGROUND` y `junit4.v2.createAndroidComposeRule`.
- **3 Nuevos Tutoriales y Sitio Web Actualizado:** Añadidos tutoriales `10` (`SYNTH-DSL` y Modulación Orgánica), `11` (`FL-ARCHITECT` y Matriz `8×8`) y `12` (`RTNeural`, `SignalsmithStretch` y `LZFSE`), junto con capturas frescas de `OPD2514` (`63/63` CTest PASS, WASM `/demo/` `217/217` sincronizado).

**Hashtags:** `#FrankenLuccaV2` `#Sintetizador` `#OpenSource` `#DSP` `#SignalsmithStretch` `#RTNeural` `#LZFSE` `#HexagonNPU` `#WebAssembly` `#RaspberryPi5`
