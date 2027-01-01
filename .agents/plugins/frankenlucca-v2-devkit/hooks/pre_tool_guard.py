#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 frankenlucca-devkit by sole author cibernakaq)
"""PreToolUse guard hook: blocks OS headers in portable Core libs, destructive adb rm,
copyleft SPDX tags, and legacy bridge tokens."""

from __future__ import annotations

import json
import re
import sys

PORTABLE_CORE_MARKERS = (
    "/libs/fl_core/",
    "/libs/fl_dsp/",
    "/libs/fl_engines/",
    "/libs/fl_fx/",
    "/libs/fl_presets/",
    "/libs/fl_seq/",
    "/libs/fl_simd/",
    "/libs/fl_ui_core/",
    "/libs/fl_wasm/",
    "/libs/fl_hal/include/",
)

V2_REPO_MARKERS = ("/frankenlucca v2/", "/frankenlucca studio pro/")

OS_INCLUDE_RE = re.compile(
    r'^\s*#\s*include\s*[<"](?:jni\.h|android/|windows\.h|winsock2?\.h)',
    re.IGNORECASE | re.MULTILINE,
)

DESTRUCTIVE_ADB_RE = re.compile(
    r"\badb\b[^\n]*\bshell\b[^\n]*\brm\b[^\n]*"
    r"(?:felucca_unleashed/States|States/|RemoteFM1/|org\.frankenlucca\.studiopro)",
    re.IGNORECASE,
)

# Built from fragments so self-audits do not trigger false positives.
BANNED_LICENSE_RE = re.compile(
    r"SPDX-License-Identifier\s*:\s*(?:"
    + "G" + "PL-"
    + "|"
    + "AG" + "PL-"
    + "|"
    + "LG" + "PL-"
    + ")",
    re.IGNORECASE,
)

LEGACY_TOKENS = (
    "ED_" + "CRV",
    "ed_crv_" + "handle",
    "fm1_adc_" + "read",
    "__PI32" + "V2__",
)

# Built from fragments so self-audits & grep checks stay completely clean.
RED_LIST_SOURCE_EXTS = (".c", ".h", ".cpp", ".hpp", ".kt", ".kts")
RED_LIST_TOKENS = (
    "host" + "sim.c",
    "ul_surge_" + "pack.h",
    "Workstation" + "SysEx",
    "RemoteFM1" + "IOS",
    "RFMEngine" + ".cpp",
    "com.quixotic7." + "remotefm1",
    "Tes" + "sera",
    "Cara" + "vel",
    "Stal" + "lion",
    "Guru-" + "600",
    "DU" + "ELL",
    "FuMi-" + "1",
    "LXR-" + "02",
)


def _norm(path: str) -> str:
    n = path.replace("\\", "/").lower()
    return n if n.startswith("/") else ("/" + n)


def _deny(reason: str) -> int:
    print(json.dumps({"decision": "deny", "reason": reason}))
    return 0


def _allow() -> int:
    print(json.dumps({"decision": "allow"}))
    return 0


def main() -> int:
    try:
        payload = json.loads(sys.stdin.read() or "{}")
    except json.JSONDecodeError:
        return _allow()

    tool = str(payload.get("toolName") or "")
    args = payload.get("toolInput") or {}
    if not isinstance(args, dict):
        return _allow()

    if tool in ("edit_file", "write_file"):
        path = _norm(str(args.get("Path") or ""))
        chunks: list[str] = []
        if "Content" in args:
            chunks.append(str(args.get("Content") or ""))
        if "Replacement" in args:
            chunks.append(str(args.get("Replacement") or ""))
        for ed in args.get("Edits") or []:
            if isinstance(ed, dict):
                chunks.append(str(ed.get("Replacement") or ""))
        added = "\n".join(chunks)

        if any(marker in path for marker in PORTABLE_CORE_MARKERS):
            if OS_INCLUDE_RE.search(added):
                return _deny(
                    "Blocked OS/platform header include inside portable FrankenLucca V2 library. "
                    "Route platform APIs through fl_hal_host_t in libs/fl_hal/src/."
                )

        if any(repo in path for repo in V2_REPO_MARKERS):
            if BANNED_LICENSE_RE.search(added):
                return _deny(
                    "Blocked forbidden copyleft SPDX header inside FrankenLucca V2 / Studio Pro "
                    "(ZERO_GPL_STRICT: Apache-2.0 for Core, LicenseRef-FrankenLucca-Commercial for Studio Pro)."
                )
            for tok in LEGACY_TOKENS:
                if tok in added:
                    return _deny(
                        f"Blocked legacy V1 token '{tok}' inside FrankenLucca V2 / Studio Pro. "
                        "Use typed fl_core_* / fl_ui_* C ABI over JNI."
                    )
            if path.endswith(RED_LIST_SOURCE_EXTS) and "/docs/" not in path and "/hooks/" not in path:
                for tok in RED_LIST_TOKENS:
                    if tok in added:
                        return _deny(
                            f"Blocked Red-List V1 symbol/reference '{tok}' in source file. "
                            "Consult docs/V1_SOLO_AUTHORED_ASSET_CATALOG.md before porting."
                        )

    elif tool == "run_command":
        cmd = str(args.get("CommandLine") or "")
        if DESTRUCTIVE_ADB_RE.search(cmd):
            return _deny(
                "Blocked destructive adb shell rm touching user data (States/, RemoteFM1/, or Studio Pro data)."
            )

    return _allow()


if __name__ == "__main__":
    raise SystemExit(main())
