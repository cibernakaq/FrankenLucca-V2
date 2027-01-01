---
globs: "**/libs/fl_core/**,**/libs/fl_dsp/**,**/libs/fl_engines/**,**/libs/fl_fx/**,**/libs/fl_presets/**,**/libs/fl_seq/**,**/libs/fl_simd/**,**/libs/fl_wasm/**"
---
# Core DSP & Real-Time Audio Rules (`FrankenLucca V2`)

- **License & Provenance:** Every `.c`/`.h`/`.cpp`/`.hpp` file begins with `/* SPDX-License-Identifier: Apache-2.0 */` within lines 1–5.
- **Multi-Instance Safety (Law #1):** Zero mutable process globals. All per-voice state lives in `fl_engine_vtable_t.voice_state_size` and `sample_rate`-dependent tables in `shared_state_size`.
- **Real-Time Isolation (Law #4):** Zero heap allocations, zero blocking mutexes, zero filesystem/logging/UI calls inside `voice_render` or `fl_core_process*`. Guard FTZ/DAZ once at audio/worker entry via `fl_simd.h`.
- **Cross-Thread Atomics (Law #5):** Use C11 `_Atomic` (`FL_ATOMIC_*`) with explicit `acquire`/`release` ordering — never plain `volatile`.
- **Portability & SIMD:** Zero OS headers (`jni.h`, `android/`, `windows.h`, `winsock`). Vectorize 4-lane hot loops with `libs/fl_simd/include/fl_v2/fl_simd.h`. Keep strict `FS` invariance across `44.1 / 48 / 96 kHz` (and `8–384 kHz`).
- **Warnings & Quality Gates:** Must compile clean under `/W4 /WX` (MSVC) and `-Wall -Wextra -Wpedantic -Werror` (GCC/Clang). Verify with `python tools/run_qa.py --build-dir <dir>` (CTest, BS.1770-4 Dual-Regime, 20D MFCC diversity, SFDR/DC clarity, CPU `< 35% RT`).
