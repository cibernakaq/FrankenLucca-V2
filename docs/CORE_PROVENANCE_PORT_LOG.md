<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 Core — Provenance & Port Log

> **Target License:** `Apache-2.0` (`Copyright 2026 cibernakaq`)
> **Catalog Reference:** [V1_SOLO_AUTHORED_ASSET_CATALOG.md](V1_SOLO_AUTHORED_ASSET_CATALOG.md)
> **Rule:** Every non-test/non-UI asset ported from `Felucca Unleashed` (`100% ORIGINAL_SOLO_AUTHORED` by `cibernakaq`) must be logged below with exact mapping, license header, and verification date. Zero Red-List files permitted.

| Wave | V1 Path (`Felucca Unleashed/`) | V2 Path (`FrankenLucca V2/`) | Notes | Date |
|---|---|---|---|---|
| `Pre` | `firmware/src/unleashed/lote11/eng_surge.c` (L1–1474 ONLY) | `libs/fl_engines/src/fl_tidal_ds_*.c` + `fl_engine_tidal_ds.c` | Clean-room Dual-Scene 12-osc hybrid renamed `TIDAL-DS`, zero presets/`.wt`/`sst-filters` (`02a4c23`) | 2026-12-31 |
| `D-1` | `.agents/plugins/frankenlucca-devkit/` | `.agents/plugins/frankenlucca-v2-devkit/` | Adapted to 12 Clean-Room Laws, `Apache-2.0`, `audit_zero_gpl.py`, active Hexagon NPU (`baca11a`) | 2026-12-31 |
| `P0` | V1 catalog baseline | `docs/V1_SOLO_AUTHORED_ASSET_CATALOG.md` + `AGENTS.md` + `pre_tool_guard.py` | Permanent catalog consultation rule & Red-List guard hook | 2026-12-31 |
