#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 frankenlucca-devkit by sole author cibernakaq)
"""SessionStart hook: reports live FrankenLucca V2 & Studio Pro versions + QA entrypoints."""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path


def _read_versions(workspace_paths: list[str]) -> tuple[str, str]:
    core_ver = "unknown"
    studio_ver = "unknown"
    for wp in workspace_paths:
        p = Path(wp)
        for cand in (p, p.parent / "FrankenLucca V2"):
            cm = cand / "CMakeLists.txt"
            if cm.exists() and core_ver == "unknown":
                txt = cm.read_text(encoding="utf-8", errors="ignore")
                m = re.search(r"project\s*\(\s*FrankenLuccaV2\s+VERSION\s+([0-9.]+)", txt)
                if m:
                    core_ver = m.group(1)
        for cand in (p, p.parent / "FrankenLucca Studio Pro"):
            gr = cand / "app" / "build.gradle.kts"
            if gr.exists() and studio_ver == "unknown":
                txt = gr.read_text(encoding="utf-8", errors="ignore")
                vn = re.search(r'versionName\s*=\s*"([^"]+)"', txt)
                vc = re.search(r"versionCode\s*=\s*(\d+)", txt)
                if vn and vc:
                    studio_ver = f"{vn.group(1)} (code {vc.group(1)})"
                elif vn:
                    studio_ver = vn.group(1)
    return core_ver, studio_ver


def main() -> int:
    try:
        payload = json.loads(sys.stdin.read() or "{}")
    except json.JSONDecodeError:
        payload = {}
    workspaces = payload.get("workspacePaths") or []
    core_ver, studio_ver = _read_versions(workspaces)
    msg = (
        f"[FrankenLucca V2 DevKit] Core V2={core_ver} (Apache-2.0) | "
        f"Studio Pro={studio_ver} (Commercial) | "
        f"Gates: python tools/audit_zero_gpl.py [--commercial], "
        f"python tools/run_qa.py --build-dir <dir>, tools/run_tablet_qa.ps1"
    )
    print(json.dumps({"systemMessage": msg}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
