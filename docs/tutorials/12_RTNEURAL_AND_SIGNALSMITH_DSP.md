<!-- SPDX-License-Identifier: Apache-2.0 -->
# Tutorial 12 — Real `RTNeural`, `SignalsmithStretch` STFT & `LZFSE` Compression

**Level:** 🚀 Complex · **Signal Flow:** `ENG (#70/#77) → STRETCH STFT → FX (RTNEURAL) → FLLZ`

Learn how FrankenLucca V2 integrates three permissive C/C++17 industry libraries inside its strict zero-copyleft, multi-instance architecture — with **0 warnings** across MSVC, Android NDK `arm64-v8a`, and Emscripten WASM.

## 1. `RTNeural` Analog Preamp (`NN-PREAMP`, BSD-3-Clause)
- Backed by a real compile-time **`RTNeural::ModelT<float, 1, 1, DenseT<1,8>, TanhActivationT<8>, DenseT<8,1>>`** running on the pure-STL backend (`RTNEURAL_USE_STL=1`, zero Eigen/XSIMD dependencies).
- **4 Deterministic Profiles:**
  - `0.00–0.25`: **Warm Triode** (asymmetric even harmonics)
  - `0.25–0.50`: **British Crunch** (tight mid punch)
  - `0.50–0.75`: **Tape Sat** (magnetic compression + HF rolloff)
  - `0.75–1.00`: **Modern HiGain** (saturated upper harmonics)
- **Zero DC Offset & RT-Safe:** Subtracts exact zero-input static DC output before the post-nonlinearity filter (`DC < 1e-4` on silence), uses zero heap allocations in audio callbacks, and survives `memset` resets cleanly.

## 2. Live `SignalsmithStretch` STFT (`v2.9.0`, MIT)
- Powered by the new optional **`shared_destroy`** hook on `fl_engine_vtable_t`, each `fl_core_t*` instance owns pre-warmed `fl_stretch_t*` STFT/FFT instances for **`STRETCH-RESYN` (#77)** and **`SLICE` (#70)** `TIME-LOCK` — freed deterministically in `fl_voice_mgr_destroy()` with zero leaks.
- All `std::vector` FFT planning runs inside `shared_init` (control thread); `voice_render` uses strictly zero-malloc chunked stack buffers (`<= 256` frames) with smooth dry-floor continuity during latency warmup.

## 3. Lossless State & Pack Compression (`LZFSE` `"FLLZ"` + `FLZ1`)
- Alongside our zero-dependency **`FLZ1`** (LZSS+RLE + CRC-32), Core v2.9.0 ships official Apple **`lzfse`** (`BSD-3-Clause`, isolated `fl_lzfse_vendor` static library).
- Use `fl_compress_lzfse()` / `fl_decompress_lzfse()` (16-byte `"FLLZ"` header with uncompressed length + IEEE 802.3 CRC-32) for fast, high-ratio archival of multi-track TLV snapshots, preset banks, and user packs — strictly on control/storage threads (never inside RT audio callbacks).

---
**Navigation:** [← 11 — FL-ARCHITECT & Scene Matrix](11_FL_ARCHITECT_AND_SCENE_MATRIX.md) | [Tutorials Hub](INDEX.md)
