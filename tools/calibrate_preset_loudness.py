# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Offline ITU-R BS.1770-4 preset bank loudness calibration report helper."""
from __future__ import annotations

import argparse
import math
import subprocess
import sys
from pathlib import Path

TARGET_LUFS = -16.0
CEILING_DBTP = -1.0


def parse_audit_output(text: str) -> dict[str, str]:
    summary: dict[str, str] = {}
    for line in text.splitlines():
        if "LUFS" in line or "dBTP" in line or "failed=" in line:
            summary[f"line_{len(summary)}"] = line.strip()
    return summary


def compute_trim_db(measured_lufs: float, peak_dbtp: float) -> float:
    if not math.isfinite(measured_lufs) or not math.isfinite(peak_dbtp):
        return 0.0
    desired = TARGET_LUFS - measured_lufs
    headroom = CEILING_DBTP - peak_dbtp
    return round(max(-12.0, min(12.0, min(desired, headroom))), 2)


def main() -> int:
    parser = argparse.ArgumentParser(description="Report preset bank loudness trim guidance.")
    parser.add_argument("--audit-bin", type=Path, help="Path to test_preset_bank_audit binary")
    parser.add_argument("--lufs", type=float, help="Measured integrated LUFS for single calculation")
    parser.add_argument("--tp", type=float, default=-1.0, help="Measured true peak (dBTP)")
    args = parser.parse_args()

    if args.lufs is not None:
        print(f"trim_db={compute_trim_db(args.lufs, args.tp):+.2f} dB (target={TARGET_LUFS} LUFS, ceil={CEILING_DBTP} dBTP)")
        return 0

    if args.audit_bin and args.audit_bin.is_file():
        proc = subprocess.run([str(args.audit_bin), "--full-1184"], capture_output=True, text=True, check=False)
        info = parse_audit_output(proc.stdout + "\n" + proc.stderr)
        for v in info.values():
            print(v)
        return proc.returncode

    print("Usage: calibrate_preset_loudness.py --lufs -18.5 --tp -2.0  OR  --audit-bin <path>")
    return 0


if __name__ == "__main__":
    sys.exit(main())
