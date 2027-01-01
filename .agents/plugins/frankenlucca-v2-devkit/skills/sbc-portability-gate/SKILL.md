---
name: sbc-portability-gate
description: Portability and multi-platform verification gate across ARM64 SBC (Raspberry Pi 5), CLAP/VST3/AUv2 DAW plugins, WebAssembly /demo/, and fl_hal_host_t.
---
# SBC & Multi-Platform Portability Gate (`FrankenLucca V2`)

## Checklist
1. Verify zero OS headers (`jni.h`, `android/`, `windows.h`, `winsock`) inside `libs/fl_{core,dsp,engines,fx,presets,seq,simd,ui_core,wasm}/` and `libs/fl_hal/include/`.
2. Confirm all audio/MIDI/clock/log/storage/thread calls route through `fl_hal_host_t` with explicit `void *ctx`.
3. Build and test Core + SBC + WASM API + CLAP (`test_clap_multi_instance`, `fl_sbc_host --self-test`, `test_wasm_demo_api`, `test_ui_core`) under `/W4 /WX` or `-Wall -Wextra -Wpedantic -Werror`.
4. Run `python tools/audit_zero_gpl.py` (`0` violations) and confirm `THIRD_PARTY_NOTICES.md` covers all permissive third-party dependencies.
