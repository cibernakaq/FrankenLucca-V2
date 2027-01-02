#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 frankenlucca-devkit by sole author cibernakaq)
"""Stop hook: emits at most one soft reminder per dirty gate before idle stop."""

from __future__ import annotations

import json
import sys
from pathlib import Path


def _state_file(payload: dict) -> Path | None:
    art_dir = payload.get("artifactDir") or payload.get("scratchDir") or ""
    if art_dir:
        p = Path(str(art_dir)) / "scratch" / ".fl_v2_hook_state.json"
        return p if p.exists() else None
    p = Path.cwd() / ".fl_hook_tmp" / ".fl_v2_hook_state.json"
    return p if p.exists() else None


def main() -> int:
    try:
        payload = json.loads(sys.stdin.read() or "{}")
    except json.JSONDecodeError:
        return 0

    if payload.get("continuationActive"):
        return 0
    reason = str(payload.get("stopReason") or "NO_TOOL_CALL")
    if reason != "NO_TOOL_CALL":
        return 0
    if payload.get("fullyIdle") is False:
        return 0

    sf = _state_file(payload)
    if sf is None:
        return 0
    try:
        state = json.loads(sf.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return 0

    reminders: list[str] = []
    if state.get("zero_gpl_dirty") and not state.get("reminded_gpl"):
        reminders.append("Run python tools/audit_zero_gpl.py (and --commercial for Studio Pro).")
        state["reminded_gpl"] = True
    if state.get("dsp_dirty") and not state.get("reminded_dsp"):
        reminders.append("Core DSP/libs changed: run python tools/run_qa.py --build-dir <dir>.")
        state["reminded_dsp"] = True
    if state.get("loc_warning"):
        reminders.append(f"LOC guardrail: {state['loc_warning']}.")
        state.pop("loc_warning", None)
    if state.get("unwired_header"):
        reminders.append(f"Check end-to-end wiring for new header: {state['unwired_header']}.")
        state.pop("unwired_header", None)
    if state.get("android_test_dirty") and not state.get("reminded_tablet"):
        reminders.append(
            "Law #8: restore signed Release APK on OPD2514 (org.frankenlucca.studiopro, no DEBUGGABLE)."
        )
        state["reminded_tablet"] = True

    if not reminders:
        return 0

    try:
        sf.write_text(json.dumps(state, indent=2), encoding="utf-8")
    except OSError:
        pass

    print(
        json.dumps(
            {
                "decision": "continue",
                "reason": "[FrankenLucca V2 DevKit] Pending verification: " + " ".join(reminders),
            }
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
