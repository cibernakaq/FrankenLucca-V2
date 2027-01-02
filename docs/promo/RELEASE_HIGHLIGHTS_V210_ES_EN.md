<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 & Studio Pro `v2.10.0` — Release Highlights (ES / EN)

> **Metrics (Synced):** `79` orthogonal engines (`10` visual families) · `2,597` audited presets · `62 + 16` FX (`8` functional visualizers) · `8` `HOME` visualizers (`HYBRID PRO` default) · `112` Core Display pages (`11×112`, 2-row `SEQ`) · `33` palettes · `64/64` CTest PASS · `Apache-2.0` Open-Core + Hexagon NPU

---

## English

**FrankenLucca V2 & Studio Pro `v2.10.0` — Flagship Visual Suite (`MODERN PRO` / `CLASSIC`)**

- **`HYBRID PRO` Default on `HOME` (Option A):** Opens directly on a layered Scope L/R + translucent 1024-pt RTA-24B + peak dBFS + M/S correlation bar. Tap to cycle **8 modes**: `HYBRID PRO`, `SONOGRAM` (20×16 thermal), `3D RING`, `HARMONICS` (Mid/Side + spectral centroid), `WATERFALL`, `SCOPE`, `RTA 24B`, and `XY PHASE`.
- **10 Contextual Visual Families Covering All 79 Engines:** Dedicated visualizers in `EDIT` for `WSEQ 2.0`, `TONEWHEEL B3`, `LABYRINTH`, `TIDAL-DS` Dual-Scene, `VOX / Formant`, Analog/VA Scope + Unison fan, FM/PM Operator Matrix, Wavetable/Spectral/Additive/Vector-4P, Granular/Slice/Stretch, and Physical/Modal/Chaos/Neural — with `CLASSIC` 16-band fallback.
- **8 Functional FX Classes (All 62 FX) & Scrolling `MASTER BUS`:** Added I/O knee + live GR curve for Dynamics, `y=f(x)` transfer curve for Drive/Tube/Tape/RTNeural, Filter/EQ + FFT, Delay taps / `MICRO-LOOP`, Reverb ER + RT60, Stereo Mod orbit, plus scrolling BS.1770-4 Momentary LUFS + Limiter GR dual trace in `MASTER` and peak-hold + dB ticks in `HOME > MIXER`.
- **Real DSP Modulation Telemetry:** New lock-free atomic `fl_core_get_mod_vis_telemetry()` drives genuine live phase & level cursors in `MSEG-16` and `LFO 1–2` (zero fake frame-counter motion).
- **Persistent `Modern Pro / Classic` Control in Studio Pro:** Exposed **`Visualizer suite`** and **`Home visualizer`** right inside `≡ CONTROLS > DISPLAY & THEME` (persisted via `SharedPreferences` + `SavedStateHandle`, synced to `STUDIO DECK` Bode/EQ cards), split `[NAV]` `SEQ` into 2 clean rows, synced `fl_core_version_string()` to `2.10.0`, and fixed `LABYRINTH` `SR-A`/`SR-B` label wrap.

**Hashtags:** `#FrankenLuccaV2` `#OpenSourceSynth` `#Visualizer` `#Spectrogram` `#DSP` `#CLAP` `#VST3` `#WebAssembly` `#HexagonNPU` `#Apache2`

---

## Español

**FrankenLucca V2 y Studio Pro `v2.10.0` — Suite Visual Flagship (`MODERN PRO` / `CLASSIC`)**

- **`HYBRID PRO` por Defecto en `HOME` (Opción A):** Abre directamente en el visor combinado Scope L/R + RTA-24B (FFT 1024) + pico dBFS + correlación M/S. Un toque rota entre **8 modos**: `HYBRID PRO`, `SONOGRAM` (20×16 térmico), `3D RING`, `HARMONICS` (Mid/Side + centroide), `WATERFALL`, `SCOPE`, `RTA 24B` y `XY PHASE`.
- **10 Familias Visuales para los 79 Motores:** Vistas dedicadas en `EDIT` para `WSEQ 2.0`, `TONEWHEEL B3`, `LABYRINTH`, `TIDAL-DS` Dual-Scene, `VOX / Formantes`, Analog/VA Scope + Unison, Matriz de Operadores FM/PM, Wavetable/Espectral/Aditivo/Vector-4P, Granular/Slice/Stretch y Físico/Modal/Caos/Neural — con alternativa `CLASSIC` de 16 bandas.
- **8 Clases Funcionales de FX (62 FX) y `MASTER BUS` Desplazable:** Curva I/O + GR en Dinámica, curva `y=f(x)` en Saturación/Tube/Tape/RTNeural, Filtro/EQ + FFT, Taps de Delay / `MICRO-LOOP`, ER + RT60 en Reverb, Órbita Estéreo en Modulación, más historial BS.1770-4 LUFS + GR en `MASTER` y *peak-hold* + escala dB en `HOME > MIXER`.
- **Telemetría DSP Real:** Nueva API atómica `fl_core_get_mod_vis_telemetry()` para cursores reales de fase y nivel en `MSEG-16` y `LFO 1–2`.
- **Selector Persistente `Modern Pro / Classic` en Studio Pro:** Añadidos **`Visualizer suite`** y **`Home visualizer`** en `≡ CONTROLS > DISPLAY & THEME` (persistentes en `SharedPreferences` + `SavedStateHandle`, sincronizados con `STUDIO DECK`), fila `SEQ` dividida en 2 filas limpias en `[NAV]`, `fl_core_version_string()` en `2.10.0` y etiquetas `SR-A`/`SR-B` corregidas en `LABYRINTH`.

**Hashtags:** `#FrankenLuccaV2` `#Sintetizador` `#OpenSource` `#DSP` `#Espectrograma` `#Visualizadores` `#WebAssembly` `#HexagonNPU` `#Apache2`
