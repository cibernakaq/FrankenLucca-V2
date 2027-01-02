# 05 — UserDspWasm Sandbox & Developer Workflow

[← Studio Pro & NPU](04_STUDIO_PRO_AND_NPU.md) | [Hub](INDEX.md)

Extend **FrankenLucca V2** safely with custom WebAssembly DSP modules or contribute new clean-room engines under strict `Apache-2.0` engineering gates.

## Fuel-Metered `UserDspWasm` Sandbox

`libs/fl_wasm` embeds `wasm3` (`MIT`) with hardened real-time isolation:

- **Zero OS access:** No WASI, no filesystem, no network imports.
- **Preemptive fuel metering:** Infinite loops abort cleanly before starving the audio callback.
- **Capped memory growth:** Hard limits prevent runaway `memory.grow` allocation attacks.
- **Explicit instance context:** Every module instance is completely isolated per `fl_core_t*`.

## Mandatory Quality Gates

Every change runs these verification checks before merging:

| Gate | Command | Requirement |
|---|---|---|
| **Zero-GPL Hygiene** | `python tools/audit_zero_gpl.py` | `0` violations; valid `SPDX-License-Identifier` in lines 1–5 |
| **Strict Warnings** | CMake Release (`/W4 /WX`, `-Wall -Wextra -Wpedantic -Werror`) | Zero warnings across Core, Engines, Seq, WASM, CLAP, VST3 |
| **Sanitizers** | `ASan + UBSan` & `TSan` | Zero memory errors, undefined behavior, or data races |
| **Audio Quality Gate** | `test_audio_quality_gate` | ITU-R BS.1770-4 loudness, SFDR aliasing, MFCC-20 diversity |
| **Factory Preset Audit** | `test_preset_bank_audit` | All presets within Dual-Regime LUFS & True-Peak bounds |

## Declarative `FL-SCRIPT` & `SYNTH-DSL` VM

- **`FL-SCRIPT` (`libs/fl_core/src/fl_script.c`):** Safe text directives (`ENGINE`, `PARAM`, `MACRO`, `FILTER`, `FX`, `SMAT`, `PARTS`, `MUTATE`) for reproducible patch scripting with zero RT heap allocation.
- **`SYNTH-DSL` (`libs/fl_core/src/fl_synth_dsl.c`):** Bounded `<= 32`-node float32 audio graph VM (`CONST/SIN/SAW/TRI/NOISE/ADD/MUL/LPF/FOLD/TANH/OUT`) compiled straight into pre-allocated voice buffers.

## Regenerating Reference Sheets & Website Data

Whenever you add an engine, parameter, or factory preset, regenerate the catalog automatically:

```powershell
python tools/gen_docs_catalog.py
```

This updates both [`docs/reference/ENGINES_AND_PARAMS.md`](../reference/ENGINES_AND_PARAMS.md) and [`site/data/catalog.json`](../../site/data/catalog.json) directly from the C source files—keeping documentation and the website 100% accurate.

## Contributing a Clean-Room Engine

1. Log peer-reviewed equations, stability/CFL bounds, and citations in [`docs/ACADEMIC_REFERENCES.md`](../ACADEMIC_REFERENCES.md) first.
2. Add `libs/fl_engines/src/fl_engine_<name>.c` with zero mutable globals and `/* SPDX-License-Identifier: Apache-2.0 */` on line 1.
3. Register the `fl_engine_vtable_t` in `fl_engines.h`, `fl_engine_registry.c`, and `CMakeLists.txt`.
4. Author 20 diverse presets across the 8 categories and run `test_preset_bank_audit` + `gen_docs_catalog.py`.

[← Studio Pro & NPU](04_STUDIO_PRO_AND_NPU.md) | [Hub](INDEX.md)
