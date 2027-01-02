#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 frankenlucca-devkit by sole author cibernakaq)
"""PostToolUse hook: tracks dirty DSP/SBC/Zero-GPL/tablet-test state per conversation."""

from __future__ import annotations

import json
import sys
from pathlib import Path

DSP_MARKERS = (
    "/libs/fl_core/",
    "/libs/fl_dsp/",
    "/libs/fl_engines/",
    "/libs/fl_fx/",
    "/libs/fl_presets/",
    "/libs/fl_seq/",
    "/libs/fl_simd/",
    "/libs/fl_wasm/",
)

SBC_MARKERS = (
    "/libs/fl_hal/",
    "/libs/fl_ui_core/",
    "/apps/sbc_host/",
    "/apps/wasm_demo/",
    "/plugins/fl_clap/",
    "/cmake/",
)

CODE_EXTS = (".c", ".h", ".cpp", ".hpp", ".kt", ".kts", ".py")


def _state_file(payload: dict) -> Path:
    art_dir = payload.get("artifactDir") or payload.get("scratchDir") or ""
    if art_dir:
        base = Path(str(art_dir)) / "scratch"
    else:
        base = Path.cwd() / ".fl_hook_tmp"
    base.mkdir(parents=True, exist_ok=True)
    return base / ".fl_v2_hook_state.json"


def _load(path: Path) -> dict:
    if not path.exists():
        return {
            "dsp_dirty": False,
            "sbc_dirty": False,
            "zero_gpl_dirty": False,
            "android_test_dirty": False,
            "reminded_dsp": False,
            "reminded_gpl": False,
            "reminded_tablet": False,
        }
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {
            "dsp_dirty": False,
            "sbc_dirty": False,
            "zero_gpl_dirty": False,
            "android_test_dirty": False,
            "reminded_dsp": False,
            "reminded_gpl": False,
            "reminded_tablet": False,
        }


def _norm(s: str) -> str:
    n = s.replace("\\", "/").lower()
    return n if n.startswith("/") else ("/" + n)


def main() -> int:
    try:
        payload = json.loads(sys.stdin.read() or "{}")
    except json.JSONDecodeError:
        return 0

    sf = _state_file(payload)
    state = _load(sf)
    tool = str(payload.get("toolName") or "")
    args = payload.get("toolInput") or {}
    if not isinstance(args, dict):
        return 0

    changed = False
    if tool in ("edit_file", "write_file"):
        raw_path = str(args.get("Path") or "")
        path = _norm(raw_path)
        if any(path.endswith(ext) for ext in CODE_EXTS):
            state["zero_gpl_dirty"] = True
            state["reminded_gpl"] = False
            changed = True
            try:
                fp = Path(raw_path)
                if fp.is_file():
                    loc = len(fp.read_text(encoding="utf-8", errors="ignore").splitlines())
                    if loc > 750:
                        state["loc_warning"] = f"{fp.name} is at {loc} LOC (split before 800)"
                        changed = True
            except OSError:
                pass
        if any(m in path for m in DSP_MARKERS):
            state["dsp_dirty"] = True
            state["reminded_dsp"] = False
            changed = True
        if any(m in path for m in SBC_MARKERS):
            state["sbc_dirty"] = True
            changed = True

    elif tool == "run_command":
        cmd = _norm(str(args.get("CommandLine") or ""))
        exit_code = payload.get("exitCode")
        ok = (exit_code is None or exit_code == 0)
        if ok:
            if "audit_zero_gpl.py" in cmd:
                state["zero_gpl_dirty"] = False
                state["reminded_gpl"] = False
                changed = True
            if "run_qa.py" in cmd:
                state["dsp_dirty"] = False
                state["sbc_dirty"] = False
                state["reminded_dsp"] = False
                changed = True
            if "connecteddebugandroidtest" in cmd:
                state["android_test_dirty"] = True
                state["reminded_tablet"] = False
                changed = True
            if "run_tablet_qa.ps1" in cmd or "deploy_tablet_release.ps1" in cmd or "app-release.apk" in cmd:
                state["android_test_dirty"] = False
                state["reminded_tablet"] = False
                changed = True

    if changed:
        try:
            sf.write_text(json.dumps(state, indent=2), encoding="utf-8")
        except OSError:
            pass
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
