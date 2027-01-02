<!-- SPDX-License-Identifier: Apache-2.0 -->
# 05b — Compiling Faust & PlugData / PureData to `wasm3`

Turn high-level **Faust `.dsp`** patches and visual **PlugData / PureData `.pd`** graphs into portable, sandboxed WebAssembly synthesis chips that run inside **`FrankenLucca V2`** across Desktop, Web, Raspberry Pi 5, and `FrankenLucca Studio Pro`.

## Architecture Overview

```text
  Faust (.dsp) ──► faust2wasm / faust -lang c ──┐
                                                 ├──► clang wasm32 ──► .wasm + .json ──► wasm3 sandbox
  PlugData (.pd) ──► Heavy (hvcc) C output ──────┘
```

## A. From Faust `.dsp` to FrankenLucca WASM
1. **Install Faust** (`faust --version >= 2.68`) and **Clang (`wasm32`)**.
2. **Generate clean C11 DSP code** (or compile directly with `faust2wasm`):
   ```bash
   faust -lang c -single -a fl_faust_shim.c -o my_synth.c my_synth.dsp
   ```
   Map `hslider("Macro 0", ...)`..`hslider("Macro 7", ...)` directly to macros **`M0..M7`** and `freq`/`gate` to voice pitch & gate.
3. **Compile freestanding WebAssembly** (zero WASI / zero SIMD traps for max `wasm3` portability):
   ```bash
   clang --target=wasm32 -O3 -nostdlib -fno-builtin \
     -Wl,--no-entry -Wl,--export-all -Wl,--initial-memory=65536 \
     -o my_synth_faust.wasm my_synth.c
   ```

## B. From PlugData / PureData `.pd` via Heavy (`hvcc`)
1. Open your patch in **PlugData** (avoid non-Vanilla externals not supported by Heavy).
2. Expose parameters using standard `[r freq]`, `[r gate]`, `[r macro0]`..`[r macro7]`, and stereo output `[dac~]`.
3. Export C source using Heavy:
   ```bash
   hvcc my_patch.pd -o build_hvcc -n my_patch -g c
   ```
4. Compile the generated `build_hvcc/c/` files targeting `wasm32` using `clang --target=wasm32 -O3 -nostdlib -Wl,--no-entry -Wl,--export-all` into **`my_patch_hvcc.wasm`**.

## C. Test & Deploy
- Check the compiled chips in `FrankenLucca Studio Pro/app/src/main/assets/dsp/` (`fl_dsp_*`, `*_faust`, `*_hvcc`) as live references.
- Load your `.wasm` on **`SYS › ASSETS`** (available on Core `960×600` LCD and Studio Pro) and test extreme macro sweeps for finite output and CPU headroom.
- Unload anytime with one tap on **`UNLOAD WASM`** — zero audio glitches, zero RT heap leaks.

> [!NOTE]
> All `wasm3` chips run strictly offline inside a **fuel-metered sandbox** (`FL_WASM_MAX_MEM_PAGES` cap) with denormals flushed to zero (FTZ/DAZ). Keep per-sample `powf`/`sinf` calls modest for smooth 8-voice polyphony on Raspberry Pi 5.

---
**Navigation:** [← 05a — C11 UserDSP WASM](05a_USER_DSP_C11_WASM.md) | [Hub](INDEX.md) | [Cookbook Hub →](cookbook/INDEX.md)
