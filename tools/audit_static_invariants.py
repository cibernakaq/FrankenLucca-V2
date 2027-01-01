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
MAX_LOC_WARN = 800


def _check_tree(root: Path, rel_dirs: tuple[str, ...], exts: tuple[str, ...], errors: list[str]) -> int:
    count = 0
    for rel in rel_dirs:
        base = root / rel
        if not base.exists():
            continue
        for ext in exts:
            for path in sorted(base.rglob(f"*{ext}")):
                txt = path.read_text(encoding="utf-8", errors="ignore")
                count += 1
                if ext in (".c", ".cpp") and INCLUDE_C_RE.search(txt):
                    errors.append(f"Forbidden #include *.c in {path.relative_to(root)}")
                loc = len(txt.splitlines())
                if loc > MAX_LOC_WARN:
                    errors.append(f"Oversized TU ({loc} LOC > {MAX_LOC_WARN}) in {path.relative_to(root)}")
    return count


def main() -> int:
    errors: list[str] = []
    if "--studio-pro" in sys.argv:
        sp_root = ROOT.parent / "FrankenLucca Studio Pro"
        if not sp_root.exists():
            print("FAIL [audit_static_invariants]: Studio Pro repo not found", file=sys.stderr)
            return 1
        checked = _check_tree(sp_root, ("app/src/main/java", "app/src/main/cpp"), (".kt", ".cpp", ".c", ".h"), errors)
        label = "Studio Pro"
    else:
        checked = _check_tree(ROOT, CORE_DIRS, (".c",), errors)
        label = "Core C"
    if errors:
        for e in errors:
            print(f"FAIL [audit_static_invariants]: {e}", file=sys.stderr)
        return 1
    print(f"OK   [audit_static_invariants]: {checked} {label} TUs passed modularity checks (<= {MAX_LOC_WARN} LOC)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
