#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Unified FrankenLucca V2 Core QA runner (Zero-GPL + CTest + 56-engine clarity audit)."""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Run Core V2 QA-1 verification suite.")
    p.add_argument("--build-dir", type=Path, required=True, help="CMake Release build directory.")
    p.add_argument("--ctest-exe", type=str, default="ctest", help="Path to ctest executable.")
    p.add_argument("--json-out", type=Path, default=None, help="Optional clarity JSON output path.")
    p.add_argument("--quick", action="store_true", help="Skip clarity JSON audit step.")
    return p.parse_args()


def find_exe(build_dir: Path, stem: str) -> Path:
    candidates = [
        build_dir / "tests" / f"{stem}.exe",
        build_dir / "tests" / stem,
        build_dir / "tests" / "Release" / f"{stem}.exe",
        build_dir / stem,
    ]
    for c in candidates:
        if c.exists():
            return c
    raise FileNotFoundError(f"Could not locate built binary '{stem}' under {build_dir}")


def run_step(title: str, cmd: list[str], cwd: Path) -> None:
    print(f"=== {title} ===")
    res = subprocess.run(cmd, cwd=str(cwd), check=False)
    if res.returncode != 0:
        raise RuntimeError(f"Step failed ({res.returncode}): {title}")


def main() -> int:
    args = parse_args()
    repo_root = Path(__file__).resolve().parent.parent
    build_dir = args.build_dir.resolve()

    run_step("1/3 Zero-GPL Audit", [sys.executable, str(repo_root / "tools" / "audit_zero_gpl.py")], repo_root)
    run_step(
        "2/3 CTest Full Suite",
        [args.ctest_exe, "--test-dir", str(build_dir), "--output-on-failure"],
        repo_root,
    )

    if not args.quick:
        tmp_dir: Path | None = None
        try:
            json_path = args.json_out
            if json_path is None:
                tmp_dir = Path(tempfile.mkdtemp(prefix="fl_qa1_"))
                json_path = tmp_dir / "clarity_56.json"
            clarity_bin = find_exe(build_dir, "test_engine_clarity_distortion_qa")
            run_step(
                "3/3 56-Engine Clarity & SFDR Audit",
                [str(clarity_bin), "--json", str(json_path)],
                repo_root,
            )
            run_step(
                "3b/3 Clarity Threshold Validation",
                [sys.executable, str(repo_root / "tools" / "audit_audio_clarity.py"), str(json_path)],
                repo_root,
            )
        finally:
            if tmp_dir is not None:
                shutil.rmtree(tmp_dir, ignore_errors=True)

    print("OK   [run_qa]: ALL Core V2 QA-1 gates passed!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
