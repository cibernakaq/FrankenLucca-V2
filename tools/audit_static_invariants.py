# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Check static clean-room invariants across portable Core V2 libraries."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CORE_DIRS = ("libs/fl_core", "libs/fl_dsp", "libs/fl_engines", "libs/fl_fx", "libs/fl_seq", "libs/fl_ui_core")
INCLUDE_C_RE = re.compile(r'^\s*#\s*include\s+"[^"]+\.c"', re.MULTILINE)
MAX_LOC_WARN = 1200


def main() -> int:
    errors: list[str] = []
    checked = 0
    for rel in CORE_DIRS:
        base = ROOT / rel
        if not base.exists():
            continue
        for path in sorted(base.rglob("*.c")):
            txt = path.read_text(encoding="utf-8", errors="ignore")
            checked += 1
            if INCLUDE_C_RE.search(txt):
                errors.append(f"Forbidden #include *.c in {path.relative_to(ROOT)}")
            loc = len(txt.splitlines())
            if loc > MAX_LOC_WARN:
                errors.append(f"Oversized TU ({loc} LOC > {MAX_LOC_WARN}) in {path.relative_to(ROOT)}")
    if errors:
        for e in errors:
            print(f"FAIL [audit_static_invariants]: {e}", file=sys.stderr)
        return 1
    print(f"OK   [audit_static_invariants]: {checked} Core C TUs passed modularity checks")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
