# 01 — Quick Start

Get your first sound out of **FrankenLucca V2** on Desktop, Web, Raspberry Pi 5, or **FrankenLucca Studio Pro** (Android tablet) in minutes.

## 1. Try Immediately in Your Browser (Zero Install)

Serve the `site/` folder locally (Web AudioWorklet requires HTTP rather than `file://`):

```bash
python -m http.server 8080 --directory site
```

1. Open `http://localhost:8080/demo/index.html`.
2. Wait for `Core Display LIVE` — the real C11 `16:10` Core Screen renders inside the browser from the `809 KB` WebAssembly build.
3. Click **Start Audio**, choose any of the **78 engines**, **1,641+ presets**, **61 FX**, or **16 FLM2 meta-presets**, and play using the on-screen keys or QWERTY row (`Z S X D C V G B H N J M ,`). Use the 11 group keys (`HOME..SYS`), `PG-/+`, `[NAV]`, and all 27 palettes directly in the browser.

## 2. Build Desktop CLAP Plugin (with Native `16:10` GUI) & CLI Host

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFL_V2_BUILD_VST3=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

This builds:
- `build/plugins/fl_clap/FrankenLuccaV2.clap` — Multi-instance `CLAP 1.2.9` plugin with native resizable `CLAP_EXT_GUI` (`960×600`, locked `16:10`).
- `build/apps/sbc_host/fl_sbc_host` — Standalone WAV renderer, 12-encoder hardware panel host & `DRM/KMS + GLES3` display backend.

### Try This Right Now: Render Audio & Inspect the Core Screen

```bash
./build/apps/sbc_host/fl_sbc_host --preset 960 --bpm 124 --duration 4 --render-wav terrain_demo.wav
./build/apps/sbc_host/fl_sbc_host --drm-self-test
./build/apps/sbc_host/fl_sbc_host --render-ui-ppm home.ppm --ui-page 0 --ui-palette 0
```

## 3. Launch on Android Tablet (`FrankenLucca Studio Pro`)

- Package ID is `org.frankenlucca.studiopro`, so it installs safely **side-by-side** with V1 (`org.frankenlucca.studio`) without touching V1 presets or SysEx folders.
- Tap **START AUDIO** in the pinned top bar, verify the green **HEXAGON HTP NPU ACTIVE** badge (or clean GPU/CPU fallback badge on non-NPU devices), and play via the bottom PlayBay (`PADS | KEYS | 2ROW | SKIFF | XYZ`).

## 4. Deploy on Raspberry Pi 5 / CM5 (`PREEMPT_RT`)

```bash
cmake -B build-rpi5 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/rpi5-aarch64.cmake \
  -DCMAKE_BUILD_TYPE=Release -DFL_V2_SBC_ALSA=ON -DFL_V2_SBC_DRM_GLES=ON
cmake --build build-rpi5 --target fl_sbc_host -j
./build-rpi5/apps/sbc_host/fl_sbc_host --self-test
```

See [Hardware SBC Architecture](../HARDWARE_SBC_ARCHITECTURE.md) for `isolcpus`, `SCHED_FIFO`, and 12-encoder panel wiring.

---
**Navigation:** [Hub](INDEX.md) | [Next: 02 — Synthesis & Master ZDF →](02_SYNTHESIS_AND_ZDF.md)
