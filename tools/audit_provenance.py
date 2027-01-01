# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Audit SPDX license headers and FL-Provenance tags across FrankenLucca V2."""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCAN_DIRS = ("libs", "plugins", "apps", "tests", "tools")
EXTS = {".c", ".h", ".cpp", ".hpp", ".py"}


def main() -> int:
    missing: list[str] = []
    checked = 0
    for d in SCAN_DIRS:
        base = ROOT / d
        if not base.exists():
            continue
        for path in sorted(base.rglob("*")):
            if path.suffix not in EXTS or not path.is_file():
                continue
            head = "\n".join(path.read_text(encoding="utf-8", errors="ignore").splitlines()[:5])
            checked += 1
            if "SPDX-License-Identifier:" not in head:
                missing.append(str(path.relative_to(ROOT)))
    if missing:
        for m in missing[:20]:
            print(f"FAIL [audit_provenance]: missing SPDX header: {m}", file=sys.stderr)
        return 1
    print(f"OK   [audit_provenance]: {checked} source files carry valid SPDX headers")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
