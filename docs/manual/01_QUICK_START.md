# 01 — Quick Start

[Hub](INDEX.md) | [Next: Synthesis & ZDF →](02_SYNTHESIS_AND_ZDF.md)

Get your first sound out of **FrankenLucca V2** on your preferred platform in under five minutes.

## Option A — Desktop Build & DAW Plugins (`CLAP` / `VST3`)

```powershell
# 1. Verify Zero-GPL compliance
python tools/audit_zero_gpl.py

# 2. Configure, build & test
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Load the compiled `FrankenLuccaV2.clap` or `FrankenLuccaV2.vst3` in any compatible DAW. Multiple simultaneous instances run completely isolated with zero shared mutable globals.

## Option B — FrankenLucca Studio Pro (Android Tablet)

1. Install the signed Release build of `org.frankenlucca.studiopro`.
2. Tap **START AUDIO** in the top bar to activate the low-latency Oboe stream.
3. Play the **4×8 Isomorphic Pad Grid** on the **Perform** tab.
4. Check the top status badge:
   - Green vendor badge → **Qualcomm QNN Hexagon HTP** or **MediaTek NeuroPilot** NPU is active.
   - `NPU UNAVAILABLE — GPU/CPU MODE` → graceful GPU/CPU fallback is active.

## Option C — WebAssembly Browser Demo (`/demo/`)

Build with Emscripten and serve locally:

```bash
emcmake cmake -B build-wasm -DCMAKE_BUILD_TYPE=Release -DFL_V2_BUILD_TESTS=OFF -DFL_V2_BUILD_PLUGINS=OFF
cmake --build build-wasm --target FrankenLuccaV2_demo -j
cp build-wasm/apps/wasm_demo/frankenlucca_v2_demo.{js,wasm} apps/wasm_demo/web/
python3 -m http.server 8080 --directory apps/wasm_demo/web
```

Open `http://localhost:8080/`, click **Start Audio**, choose any of the 640 factory presets, and play the keyboard strip.

## Option D — Linux ARM64 SBC (Raspberry Pi 5 / CM5)

```bash
cmake -B build-sbc -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/rpi5-aarch64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-sbc --target fl_sbc_host -j
./build-sbc/apps/sbc_host/fl_sbc_host --self-test
```

[Hub](INDEX.md) | [Next: Synthesis & ZDF →](02_SYNTHESIS_AND_ZDF.md)
