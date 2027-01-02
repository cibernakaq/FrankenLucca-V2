<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 + Studio Pro `v3.0.0` — Release Highlights (ES / EN)

## English
**FrankenLucca V2 `v3.0.0`** & **Studio Pro `v3.0.0` (`versionCode = 37`)** — *Deep Coherence, MIDI 2.0 UMP & Flagship DECK LCD Parity.*

- **Redesigned `DECK` (`21% | 58% | 21%`):** Massive WS-sized **`566.1 × 353.8 dp`** `16:10` Core LCD with 8 compact rotary encoders directly beneath (`0 dp` dead void), dense signal-flow side tabs (`1·SEQ → 7·MIX`), compact bottom dual analyzer, and active **Qualcomm QNN Hexagon HTP NPU** badge.
- **Real-Time Hardening & Orphaned DSP Wired:** Lock-free atomic WASM slot CAS refcount (zero TOCTOU UAF), atomic `fl_mod_sync_t` UI→RT shadow staging (fixes MSEG `sync==0`), Conv IR dirty retention, clean-room DX7 `.syx` parser + macro mapping, acyclic bridges for `LABYRINTH`, `ROMPLER-SF` & `VITALIS` user wavetables, `fl_dsl_tick` voice-gated in RT, and **2× polyphase IIR halfband ZDF oversampling** (`-125.45 dB` stopband).
- **Complete MIDI 1.0 + MIDI 2.0 UMP 1.1 Ecosystem:** Embedded **16-ch / 32-voice GM Bus** + `16-CH GM MIXER` modal, full SMF player routing (`0xC0`, `0xA0`, 12 CCs, `tempo_scale`), true per-note Poly AT (`CLAP` + Core + Android), `CLAP_EVENT_NOTE_EXPRESSION` & `PARAM_MOD`, 9-ch `HOA2` binaural aux, lock-free **24-PPQN MIDI Clock PLL** in `onAudioReady()`, USB+BLE Clock Out, API 33+ UMP RX, `Launchkey` suite, **Web MIDI** `/demo/`, and `11×112` `sbc_host` (`FL_V2_SBC_ALSA`).
- **Basic Pitch LiteRT + 6 CC0 `.mid` Demos:** Real LiteRT 2.4.1 `CompiledModel` inference over `basic_pitch.tflite` (`[1,43844,1]` → `note/onset/contour`) with graceful pYIN fallback, plus 6 original CC0-1.0 `.mid` files in `assets/midi/`.
- **Verified Quality:** Core **`65/65` CTest PASS**, `226` TUs `<= 800 LOC`, `0` SPDX violations, `0` drift; Studio Pro **`91/91` JVM PASS**, `detekt 0`, `lint 0`, **`OPD2514` instrumented PASS**, Law #8 signed Release `vc=37` restored.

## Español
**FrankenLucca V2 `v3.0.0`** y **Studio Pro `v3.0.0` (`versionCode = 37`)** — *Coherencia Profunda, MIDI 2.0 UMP y Paridad de LCD en `DECK`.*

- **`DECK` Rediseñado (`21% | 58% | 21%`):** Pantalla LCD `16:10` de **`566.1 × 353.8 dp`** (tamaño `WS` completo) con 8 encoders rotativos directamente debajo (`0 dp` de vacío muerto), pestañas laterales densas por flujo de señal (`1·SEQ → 7·MIX`), analizador inferior compacto y **NPU Qualcomm QNN Hexagon HTP** activa.
- **Blindaje RT y DSP Huérfano Conectado:** Refcount atómico CAS para hot-swap WASM, staging atómico UI→RT `fl_mod_sync_t` (corrige MSEG `sync==0`), retención de Conv IR, parser limpio DX7 `.syx`, puentes acíclicos para `LABYRINTH`, `ROMPLER-SF` y wavetables de usuario de `VITALIS`, `fl_dsl_tick` en RT por voz activa y **oversampling ZDF halfband IIR 2×** (`-125.45 dB` stopband).
- **Ecosistema MIDI 1.0 + MIDI 2.0 UMP 1.1 Completo:** **Bus GM de 16 canales / 32 voces** integrado + modal **`16-CH GM MIXER`**, reproductor SMF completo (`0xC0`, `0xA0`, 12 CCs, `tempo_scale`), Poly AT real por nota (`CLAP` + Core + Android), `CLAP_EVENT_NOTE_EXPRESSION` y `PARAM_MOD`, aux binaural `HOA2` 9-ch, **PLL de reloj MIDI 24-PPQN** lock-free en `onAudioReady()`, salida de clock USB+BLE, RX UMP API 33+, suite `Launchkey`, **Web MIDI** en `/demo/` y `sbc_host` `11×112` (`FL_V2_SBC_ALSA`).
- **Basic Pitch LiteRT + 6 Demos `.mid` CC0:** Inferencia real `CompiledModel` (LiteRT 2.4.1) sobre `basic_pitch.tflite` (`[1,43844,1]` → `note/onset/contour`) con fallback pYIN y 6 archivos `.mid` originales CC0-1.0 en `assets/midi/`.
- **Calidad Verificada:** Core **`65/65` CTest PASS**, `226` TUs `<= 800 LOC`, `0` violaciones SPDX, `0` drift; Studio Pro **`91/91` JVM PASS**, `detekt 0`, `lint 0`, **pruebas instrumentadas en `OPD2514` PASS** y APK Release firmado `vc=37` restaurado (Ley #8).
