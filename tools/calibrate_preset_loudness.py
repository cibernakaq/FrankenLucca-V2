# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Offline ITU-R BS.1770-4 preset bank loudness calibration helper."""
from __future__ import annotations

import argparse
import math
import re
import subprocess
import sys
from pathlib import Path

TARGET_LUFS = -16.0
CEILING_DBTP = -1.0
MIN_GAIN = 0.060
MAX_GAIN = 2.000
ROW_RE = re.compile(r'^(\s*\{\s*(\d+)u,[^"]*"[^"]*",\s*)(\d+\.\d+)f')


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


def apply_dump_to_banks(dump_path: Path, bank_dir: Path) -> int:
    measured: dict[int, tuple[float, float]] = {}
    for line in dump_path.read_text(encoding="utf-8").splitlines():
        if line.startswith("PRESET_LUFS "):
            _, idx_s, _eng_s, lufs_s, tp_s = line.split()
            measured[int(idx_s)] = (float(lufs_s), float(tp_s))
    updated = 0
    clamped_lo = 0
    clamped_hi = 0
    for path in sorted(bank_dir.glob("fl_presets_bank_*.c")):
        raw = path.read_text(encoding="utf-8")
        newline = "\r\n" if "\r\n" in raw else "\n"
        changed = False
        out_lines: list[str] = []
        for line in raw.splitlines():
            m = ROW_RE.match(line)
            if not m or int(m.group(2)) not in measured:
                out_lines.append(line)
                continue
            idx = int(m.group(2))
            old_g = float(m.group(3))
            lufs, tp = measured[idx]
            if not (math.isfinite(lufs) and math.isfinite(tp)) or lufs <= -65.0:
                out_lines.append(line)
                continue
            delta_db = min(TARGET_LUFS - lufs, CEILING_DBTP - tp)
            new_g = old_g * (10.0 ** (delta_db / 20.0))
            if new_g < MIN_GAIN:
                new_g = MIN_GAIN
                clamped_lo += 1
            elif new_g > MAX_GAIN:
                new_g = MAX_GAIN
                clamped_hi += 1
            new_line = f"{m.group(1)}{new_g:.3f}f{line[m.end():]}"
            if new_line != line:
                changed = True
            updated += 1
            out_lines.append(new_line)
        if changed:
            path.write_text(newline.join(out_lines) + newline, encoding="utf-8")
    print(f"Applied LUFS trim: updated={updated} clamped_lo={clamped_lo} clamped_hi={clamped_hi}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Report or apply preset bank loudness trim.")
    parser.add_argument("--audit-bin", type=Path, help="Path to test_preset_bank_audit binary")
    parser.add_argument("--apply-dump", type=Path, help="PRESET_LUFS dump file to apply")
    parser.add_argument("--bank-dir", type=Path, default=Path("libs/fl_presets/src"))
    parser.add_argument("--lufs", type=float, help="Measured integrated LUFS for single calculation")
    parser.add_argument("--tp", type=float, default=-1.0, help="Measured true peak (dBTP)")
    args = parser.parse_args()

    if args.apply_dump and args.apply_dump.is_file():
        return apply_dump_to_banks(args.apply_dump, args.bank_dir)
    if args.lufs is not None:
        print(f"trim_db={compute_trim_db(args.lufs, args.tp):+.2f} dB (target={TARGET_LUFS} LUFS, ceil={CEILING_DBTP} dBTP)")
        return 0
    if args.audit_bin and args.audit_bin.is_file():
        proc = subprocess.run([str(args.audit_bin), "--full"], capture_output=True, text=True, check=False)
        for v in parse_audit_output(proc.stdout + "\n" + proc.stderr).values():
            print(v)
        return proc.returncode

    print("Usage: calibrate_preset_loudness.py --apply-dump <dump> [--bank-dir <dir>] | --lufs -18.5 --tp -2.0")
    return 0


if __name__ == "__main__":
    sys.exit(main())
