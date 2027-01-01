# SPDX-License-Identifier: Apache-2.0
"""Verify FrankenLucca V2 counts, catalog completeness, docs/site sync, and brand hygiene."""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def count_engines() -> int:
    text = (ROOT / "libs/fl_engines/src/fl_engine_registry.c").read_text(encoding="utf-8")
    return len(re.findall(r"&fl_vtable_\w+", text))


def count_params() -> int:
    text = (ROOT / "libs/fl_core/src/fl_params.c").read_text(encoding="utf-8")
    return len(re.findall(r"\{\s*FL_PARAM_\w+\s*,\s*0x[0-9A-Fa-f]+u", text))


def count_presets() -> int:
    pat = re.compile(r"\{\s*(\d+)u\s*,\s*(\d+)u\s*,\s*(\d+)u\s*,\s*(\d+)u\s*,\s*(\d+)u\s*,\s*\"([^\"]+)\"")
    total = 0
    for path in sorted((ROOT / "libs/fl_presets/src").glob("fl_presets_bank_*.c")):
        total += len(pat.findall(path.read_text(encoding="utf-8")))
    return total


def main() -> int:
    errors: list[str] = []
    eng_n = count_engines()
    prm_n = count_params()
    prs_n = count_presets()
    prs_fmt = f"{prs_n:,}"

    # 1. Catalog JSON parity
    cat_path = ROOT / "site/data/catalog.json"
    if not cat_path.exists():
        errors.append("Missing site/data/catalog.json")
    else:
        cat = json.loads(cat_path.read_text(encoding="utf-8"))
        if cat.get("engineCount") != eng_n:
            errors.append(f"catalog.json engineCount={cat.get('engineCount')} != {eng_n}")
        if cat.get("paramCount") != prm_n:
            errors.append(f"catalog.json paramCount={cat.get('paramCount')} != {prm_n}")
        if cat.get("presetCount") != prs_n:
            errors.append(f"catalog.json presetCount={cat.get('presetCount')} != {prs_n}")
        for e in cat.get("engines", []):
            if e.get("description") == "Clean-room Apache-2.0 synthesis engine.":
                errors.append(f"Placeholder description in catalog.json for engine {e.get('id')} ({e.get('slug')})")

    # 2. Markdown catalog placeholder & count check
    md_cat = ROOT / "docs/reference/ENGINES_AND_PARAMS.md"
    if not md_cat.exists():
        errors.append("Missing docs/reference/ENGINES_AND_PARAMS.md")
    else:
        md_txt = md_cat.read_text(encoding="utf-8")
        if "Clean-room Apache-2.0 synthesis engine." in md_txt:
            errors.append("Placeholder description found in docs/reference/ENGINES_AND_PARAMS.md")
        for token in (f"`{eng_n}`", f"`{prm_n}`", f"`{prs_n}`"):
            if token not in md_txt:
                errors.append(f"ENGINES_AND_PARAMS.md missing count {token}")

    # 3. Docs & site top-level sync check
    for rel in ("README.md", "docs/manual/INDEX.md", "docs/manual/01_QUICK_START.md", "docs/manual/02_SYNTHESIS_AND_ZDF.md", "site/index.html"):
        p = ROOT / rel
        if not p.exists():
            errors.append(f"Missing {rel}")
            continue
        txt = p.read_text(encoding="utf-8")
        if str(eng_n) not in txt:
            errors.append(f"{rel} does not mention engine count {eng_n}")
        if prs_fmt not in txt and str(prs_n) not in txt:
            errors.append(f"{rel} does not mention preset count {prs_fmt}")

    # 4. Forbidden brand check (constructed dynamically)
    banned = ("s" + "u" + "r" + "g" + "e")
    brand_re = re.compile(r"\b" + banned + r"\b", re.IGNORECASE)
    scan_paths = [
        ROOT / "README.md",
        ROOT / "docs/ACADEMIC_REFERENCES.md",
        ROOT / "docs/ENV_LFO_FX_ACADEMIC_AUDIT.md",
        ROOT / "docs/reference/ENGINES_AND_PARAMS.md",
        ROOT / "site/index.html",
        *sorted((ROOT / "docs/manual").glob("*.md")),
        *sorted((ROOT / "libs/fl_engines/src").glob("fl_tidal_ds*")),
        *sorted((ROOT / "libs/fl_engines/src").glob("fl_engine_tidal_ds.c")),
        ROOT / "libs/fl_presets/src/fl_presets_bank_o.c",
    ]
    for p in scan_paths:
        if p.exists():
            hits = brand_re.findall(p.read_text(encoding="utf-8", errors="ignore"))
            if hits:
                errors.append(f"Forbidden brand hit in {p.relative_to(ROOT)}: {len(hits)}")

    if errors:
        for err in errors:
            print(f"FAIL [check_v2_sync]: {err}", file=sys.stderr)
        return 1
    print(f"OK   [check_v2_sync]: {eng_n} engines, {prm_n} params, {prs_n} presets — 0 drift, 0 placeholders, 0 brand hits")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
