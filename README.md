# FrankenLucca V2

Clean-room, modular, **multi-instance** C11/C++17 synthesizer core (`Apache-2.0`).

- **Core License:** `Apache-2.0` (`LICENSE`, `THIRD_PARTY_NOTICES.md`)
- **Open-Core Companion Host:** `FrankenLucca Studio Pro` (Proprietary Commercial Android + Qualcomm QNN Hexagon NPU / MediaTek NeuroPilot host, `org.frankenlucca.studiopro`)
- **Copyleft Policy:** **0% GPL / AGPL / LGPL** enforced by `tools/audit_zero_gpl.py`

## Current Status — Day-0 Bootstrap
- Minimal opaque multi-instance C11 core (`fl_core_t*`) with context-bearing `fl_hal_host_t`
- Strict warning hygiene (`/W4 /WX`, `-Wall -Wextra -Wpedantic -Werror`)
- Multi-instance isolation unit test (`test_v2_multi_instance`)
- Continuous CI workflow (`zero-gpl-audit`, `linux-x64-strict`, `linux-x64-sanitizers`)

## Build, Test & Audit

```powershell
# 1. Zero-GPL & clean-room hygiene audit
python tools/audit_zero_gpl.py

# 2. Configure, build & test (CMake + CTest)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Staged Roadmap (Open-Core)

| Phase | Deliverable | Est. Effort vs. V1 Wave 1 |
|---|---|---:|
| **Fase 0** | Multi-instance `fl_core_t*`, `fl_hal_host_t`, SPSC atomics, `fl_simd.h`, voices/ENV/LFO/SMAT, TLV, `CLAP` + `clap-wrapper`, CI sanitizers | `2.5×–4×` |
| **Fase 1** | `16–20` flagship engines (`fl_orig/` + permissive Bucket A) + FX + `UserDspWasm` + BS.1770-4 audited presets | `2×–3.5×` |
| **Fase 2** | `FrankenLucca Studio Pro` Android MVVM + **active Qualcomm QNN Hexagon NPU** (`OPD2514`) | `5×–8×` |
| **Fase 3** | 1024-step sequencer + `G3:GEN LAB` (`fl_orig/seq/`) + clean-room macro composer + `MTS-ESP` | `2×–3×` |
| **Fase 4+** | Remaining `fl_orig/` kernels, ZDF filters, Wasm `/demo/` V2, Raspberry Pi 5 / CM5 SBC | `1×–2×`/mod |

See [`docs/V2_MASTER_PLAN.md`](docs/V2_MASTER_PLAN.md) and [`AGENTS.md`](AGENTS.md).
