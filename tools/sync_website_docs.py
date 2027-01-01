# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Synchronizes documentation assets and generated manifest into site/ for GitHub Pages."""
from __future__ import annotations

import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SITE = ROOT / "site"
CONFIG = SITE / "docs_config.json"


def main() -> int:
    if not CONFIG.is_file():
        print(f"ERROR: missing {CONFIG}", file=sys.stderr)
        return 1
    cfg = json.loads(CONFIG.read_text(encoding="utf-8"))

    # Copy headless 960x600 manual captures into site/assets/core_pages/
    src_pages = ROOT / "docs" / "manual" / "assets" / "core_pages"
    dst_pages = SITE / "assets" / "core_pages"
    dst_pages.mkdir(parents=True, exist_ok=True)
    copied = 0
    if src_pages.is_dir():
        for png in sorted(src_pages.glob("*.png")):
            shutil.copy2(png, dst_pages / png.name)
            copied += 1

    # Emit compact generated manifest consumed by site/app.js
    docs_out = []
    for entry in cfg.get("docs", []):
        doc_path = (SITE / entry["path"]).resolve()
        docs_out.append({
            "id": entry["id"],
            "title": entry["title"],
            "exists": doc_path.is_file(),
            "lines": len(doc_path.read_text(encoding="utf-8").splitlines()) if doc_path.is_file() else 0,
        })

    manifest = {
        "project": cfg["project"],
        "version": cfg["version"],
        "engines": cfg["engines"],
        "params": cfg["params"],
        "presets": cfg["presets"],
        "fxModules": cfg["fxModules"],
        "tracks": cfg["tracks"],
        "coreDisplay": cfg["coreDisplay"],
        "screenshotsCopied": copied,
        "docs": docs_out,
    }
    (SITE / "docs_manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8"
    )
    print(f"SYNCED: {copied} core page PNG(s), {len(docs_out)} doc entries -> site/docs_manifest.json")
    return 0


if __name__ == "__main__":
    sys.exit(main())
