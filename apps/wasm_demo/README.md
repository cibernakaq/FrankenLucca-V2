# FrankenLucca V2 — WebAssembly `/demo/` V2

Clean-room `Apache-2.0` browser build exposing all **24 engines**, **480 presets**, master Zavalishin ZDF filters, `G3:GEN LAB`, 1024-step sequencer, and microtuning via `AudioWorklet`.

## Build with Emscripten

```bash
emcmake cmake -B build-wasm -DCMAKE_BUILD_TYPE=Release -DFL_V2_BUILD_TESTS=OFF -DFL_V2_BUILD_PLUGINS=OFF
cmake --build build-wasm --target FrankenLuccaV2_demo -j
cp build-wasm/apps/wasm_demo/frankenlucca_v2_demo.{js,wasm} apps/wasm_demo/web/
```

## Serve Locally

```bash
python3 -m http.server 8080 --directory apps/wasm_demo/web
```
Open `http://localhost:8080/` in any modern browser with `AudioWorklet` support.
