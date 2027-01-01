#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Zero-GPL / Clean-Room hygiene audit for FrankenLucca V2 repositories."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

SKIP_DIRS = {
    ".git",
    "build",
    "out",
    "third_party",
    ".gradle",
    ".cxx",
    ".idea",
    "__pycache__",
}

SCANNED_EXTS = {".c", ".h", ".cpp", ".hpp", ".kt", ".kts", ".py"}
C_EXTS = {".c", ".h", ".cpp", ".hpp"}
CODE_FORBIDDEN_TOKEN_EXTS = {".c", ".h", ".cpp", ".hpp", ".kt", ".kts"}

BASE_ALLOWED_SPDX = {
    "Apache-2.0",
    "MIT",
    "BSD-2-Clause",
    "BSD-3-Clause",
    "ISC",
    "0BSD",
    "CC0-1.0",
    "Zlib",
    "MPL-2.0",
}

COMMERCIAL_SPDX = "LicenseRef-FrankenLucca-Commercial"

SPDX_RE = re.compile(r"SPDX-License-Identifier:\s*([A-Za-z0-9.\-+_ ]+)")
COPYLEFT_RE = re.compile(r"\b(?:A?GPL|LGPL)\b", re.IGNORECASE)
UNITY_INCLUDE_RE = re.compile(r'^\s*#\s*include\s*["<][^">]+\.c[">]', re.MULTILINE)
LEGACY_TOKENS = ("__PI32V2__", "ED_CRV", "ed_crv_handle", "fm1_adc_read")
OS_HEADER_RE = re.compile(
    r'^\s*#\s*include\s*[<"](?:windows\.h|jni\.h|android/[^">]+)[">]',
    re.IGNORECASE | re.MULTILINE,
)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Enforce ZERO_GPL_STRICT and clean-room Day-1 invariants."
    )
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Repository root directory to scan.",
    )
    parser.add_argument(
        "--commercial",
        action="store_true",
        help=f"Also allow {COMMERCIAL_SPDX} SPDX identifiers.",
    )
    return parser.parse_args()


def extract_spdx_tokens(raw_value: str) -> list[str]:
    cleaned = raw_value.strip().rstrip("*/").strip()
    parts = re.split(r"\s+(?:OR|AND)\s+", cleaned)
    return [p.strip() for p in parts if p.strip()]


def should_check_os_leaks(rel_posix: str) -> bool:
    return (
        rel_posix.startswith("libs/fl_core/")
        or rel_posix.startswith("libs/fl_seq/")
        or rel_posix.startswith("libs/fl_engines/")
        or rel_posix.startswith("libs/fl_presets/")
        or rel_posix.startswith("libs/fl_dsp/")
        or rel_posix.startswith("libs/fl_fx/")
        or rel_posix.startswith("libs/fl_wasm/")
        or rel_posix.startswith("libs/fl_simd/")
        or rel_posix.startswith("libs/fl_hal/include/")
        or rel_posix.startswith("plugins/fl_clap/")
        or rel_posix.startswith("include/fl_v2/")
        or rel_posix.startswith("src/fl_core/")
    )


def main() -> int:
    args = parse_args()
    root = args.root.resolve()
    allowed = set(BASE_ALLOWED_SPDX)
    if args.commercial:
        allowed.add(COMMERCIAL_SPDX)

    violations: list[str] = []
    scanned = 0

    for path in sorted(root.rglob("*")):
        if not path.is_file():
            continue
        rel = path.relative_to(root)
        if any(part in SKIP_DIRS or part.startswith("build-") for part in rel.parts):
            continue
        if path.suffix.lower() not in SCANNED_EXTS:
            continue

        scanned += 1
        rel_posix = rel.as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        head = "\n".join(text.splitlines()[:5])

        # 1 & 2. SPDX presence & whitelist check (no copyleft).
        match = SPDX_RE.search(head)
        if not match:
            violations.append(f"{rel_posix}: missing SPDX-License-Identifier in first 5 lines")
        else:
            raw_spdx = match.group(1).strip().rstrip("*/").strip()
            if COPYLEFT_RE.search(raw_spdx):
                violations.append(f"{rel_posix}: forbidden copyleft SPDX '{raw_spdx}'")
            else:
                tokens = extract_spdx_tokens(raw_spdx)
                disallowed = [t for t in tokens if t not in allowed]
                if not tokens or disallowed:
                    violations.append(
                        f"{rel_posix}: disallowed SPDX '{raw_spdx}' (unknown: {disallowed})"
                    )

        # Skip self-content scans for audit_zero_gpl.py rule literals.
        if path.name == "audit_zero_gpl.py":
            continue

        # 3. Zero unity-build #include "*.c".
        if path.suffix.lower() in C_EXTS:
            if UNITY_INCLUDE_RE.search(text):
                violations.append(f"{rel_posix}: forbidden unity-build #include \"*.c\"")

        # 4. Zero legacy V1 / FM-1 tokens.
        if path.suffix.lower() in CODE_FORBIDDEN_TOKEN_EXTS:
            for token in LEGACY_TOKENS:
                if token in text:
                    violations.append(f"{rel_posix}: forbidden legacy token '{token}'")

        # 5. Zero OS header leaks inside portable core headers/sources.
        if path.suffix.lower() in C_EXTS and should_check_os_leaks(rel_posix):
            leak = OS_HEADER_RE.search(text)
            if leak:
                violations.append(f"{rel_posix}: OS header leak '{leak.group(0).strip()}'")

    mode = "COMMERCIAL+PERMISSIVE" if args.commercial else "PERMISSIVE"
    if violations:
        print(f"FAIL [audit_zero_gpl]: {len(violations)} violation(s) in {scanned} file(s) ({mode})")
        for v in violations:
            print(f"  - {v}")
        return 1

    print(f"OK   [audit_zero_gpl]: {scanned} file(s) clean, 0 violations ({mode})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
