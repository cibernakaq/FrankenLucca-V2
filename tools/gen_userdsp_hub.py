#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: CLEAN_ROOM_V2
"""Generate docs/USERDSP_CHIP_HUB.md and site/data/userdsp_chips.json from compiled WASM chips & PlugData patches."""

from __future__ import annotations

import json
from pathlib import Path

V2_ROOT = Path(__file__).resolve().parents[1]
STUDIO_DSP_DIR = V2_ROOT.parent / "FrankenLucca Studio Pro" / "app" / "src" / "main" / "assets" / "dsp"
PLUGDATA_DIR = V2_ROOT / "examples" / "plugdata"
OUT_MD = V2_ROOT / "docs" / "USERDSP_CHIP_HUB.md"
OUT_JSON = V2_ROOT / "site" / "data" / "userdsp_chips.json"


def abi_for(name: str) -> str:
    if name.endswith("_faust"):
        return "Faust DSP"
    if name.endswith("_hvcc"):
        return "Heavy / PlugData (hvcc)"
    return "C11 fl_dsp"


def main() -> int:
    chips = []
    if STUDIO_DSP_DIR.is_dir():
        for wasm in sorted(STUDIO_DSP_DIR.glob("*.wasm")):
            meta_file = wasm.with_suffix(".json")
            meta = {}
            if meta_file.exists():
                try:
                    meta = json.loads(meta_file.read_text(encoding="utf-8"))
                except json.JSONDecodeError:
                    meta = {}
            stem = wasm.stem
            chips.append({
                "id": stem,
                "name": meta.get("name", stem.replace("_", " ").title()),
                "abi": abi_for(stem),
                "wasm_file": wasm.name,
                "size_bytes": wasm.stat().st_size,
                "has_manifest": meta_file.exists(),
                "params": len(meta.get("params", [])) if isinstance(meta.get("params"), list) else 0,
            })

    pd_patches = []
    if PLUGDATA_DIR.is_dir():
        for pd in sorted(PLUGDATA_DIR.glob("*.pd")):
            c_pair = pd.with_suffix(".c")
            pd_patches.append({
                "id": pd.stem,
                "pd_file": pd.name,
                "c_file": c_pair.name if c_pair.exists() else None,
                "size_bytes": pd.stat().st_size,
            })

    payload = {
        "schema_version": 1,
        "chip_count": len(chips),
        "plugdata_patch_count": len(pd_patches),
        "chips": chips,
        "plugdata_patches": pd_patches,
    }
    OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")

    lines = [
        "<!-- SPDX-License-Identifier: Apache-2.0 -->",
        "# FrankenLucca V2 — UserDSP WASM Chip Hub",
        "",
        f"Indexed **{len(chips)} compiled `.wasm` chips** (3 ABIs: `C11 fl_dsp`, `Faust DSP`, `Heavy/PlugData hvcc`) and **{len(pd_patches)} PlugData source patches**.",
        "Every chip runs inside the fuel-metered, memory-capped `wasm3` sandbox (`libs/fl_wasm/`, zero WASI).",
        "",
        "## Compiled `.wasm` Chips",
        "",
        "| Chip ID | ABI | Size (B) | Manifest | Params |",
        "|---|---|---:|:---:|---:|",
    ]
    for ch in chips:
        man = "JSON" if ch["has_manifest"] else "—"
        lines.append(f"| `{ch['id']}` | {ch['abi']} | {ch['size_bytes']} | {man} | {ch['params']} |")

    lines += [
        "",
        "## PlugData / Heavy Source Patches (`examples/plugdata/`)",
        "",
        "| Patch | C Source | Size (B) |",
        "|---|---|---:|",
    ]
    for p in pd_patches:
        c_col = f"`{p['c_file']}`" if p["c_file"] else "—"
        lines.append(f"| `{p['pd_file']}` | {c_col} | {p['size_bytes']} |")

    lines.append("")
    OUT_MD.parent.mkdir(parents=True, exist_ok=True)
    OUT_MD.write_text("\n".join(lines), encoding="utf-8")
    print(f"OK [gen_userdsp_hub]: {len(chips)} WASM chips, {len(pd_patches)} PlugData patches")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
