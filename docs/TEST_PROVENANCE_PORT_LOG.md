# FrankenLucca V2 Core — Test & QA Tool Provenance Port Log

> **Target License:** `Apache-2.0` (`Copyright 2026 cibernakaq`)
> **Policy:** Only files verified `100% ORIGINAL_SOLO_AUTHORED` in [TEST_REUSE_INVENTORY.md](TEST_REUSE_INVENTORY.md) (`0` lines from the `110`-file upstream Red List, zero `tests/hostsim.c`, zero `felucca.c`, zero `core.h`) are ported here. Every C test targets `fl_v2/fl_core.h` directly and compiles cleanly under MSVC `/W4 /WX` and GCC/Clang `-Wall -Wextra -Wpedantic -Werror`.

## Ported `QA-1` Core Tests & Quality Gates

| Tier | V1 Path (`Felucca Unleashed/`) | V2 Path (`FrankenLucca V2/`) | Decoupling Notes | Date |
|---|---|---|---|---|
| `QA-1` | `tests/test_engine_clarity_distortion_qa.c` | `tests/test_engine_clarity_distortion_qa.c` | Clean `fl_core_t*` harness, all `56` engines, RMS/TP/DC/NaN/SFDR + `--json` dump | 2026-12-31 |
| `QA-1` | `tests/test_preset_diversity_matrix.c` | `tests/test_preset_diversity_matrix.c` | Clean `fl_core_t*` + `fl_preset_*`, 20-dim MFCC diversity across `56` engines (`112` presets) | 2026-12-31 |
| `QA-1` | `tests/test_dsp_cpu_bench.c` | `tests/test_dsp_cpu_bench.c` | Portable C11 `timespec_get` 4-voice RT CPU% benchmark across all `56` engines | 2026-12-31 |
| `QA-1` | `tools/audit_audio_clarity.py` | `tools/audit_audio_clarity.py` | Validates JSON clarity report (DC/peak/RMS/SFDR) across all `56` engines | 2026-12-31 |
| `QA-1` | `tools/diff_engine_audio_qa.py` | `tools/diff_engine_audio_qa.py` | Baseline vs candidate regression diff (RMS `-3 dB`, SFDR `-4 dB`, DC/clip flags) | 2026-12-31 |
| `QA-1` | `tools/run_qa.py` | `tools/run_qa.py` | Unified Core V2 QA orchestrator (`audit_zero_gpl` + `ctest` + `clarity` audit) | 2026-12-31 |
