#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Validates per-engine clarity JSON emitted by test_engine_clarity_distortion_qa."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Audit 56-engine audio clarity JSON metrics.")
    p.add_argument("json_path", type=Path, help="Path to clarity JSON report.")
    p.add_argument("--min-rms", type=float, default=0.005, help="Minimum C4 RMS.")
    p.add_argument("--max-dc", type=float, default=0.065, help="Maximum |DC offset|.")
    p.add_argument("--max-peak", type=float, default=1.45, help="Maximum abs peak.")
    p.add_argument(
        "--min-sfdr-db",
        type=float,
        default=0.0,
        help="Minimum C6 SFDR (dB); default 0.0 since multi-harmonic/chord/noise engines are valid.",
    )
    return p.parse_args()


def main() -> int:
    args = parse_args()
    data = json.loads(args.json_path.read_text(encoding="utf-8"))
    engines = data.get("engines", [])
    if not engines:
        print("FAIL [audit_audio_clarity]: no engine entries found")
        return 1

    failures: list[str] = []
    print(f"{'ID':>3}  {'ENGINE':<18}  {'RMS':>7}  {'PEAK':>6}  {'DC':>7}  {'SFDR dB':>8}  STATUS")
    print("-" * 70)
    for row in engines:
        eid = int(row["id"])
        name = str(row["name"])
        rms = float(row["rms_c4"])
        peak = float(row["peak_c4"])
        dc = float(row["dc_c4"])
        sfdr = float(row["sfdr_c6_db"])
        nans = int(row.get("nans", 0))

        errs: list[str] = []
        if nans > 0:
            errs.append(f"nans={nans}")
        if rms < args.min_rms:
            errs.append(f"low_rms={rms:.5f}")
        if abs(dc) > args.max_dc:
            errs.append(f"dc={dc:.4f}")
        if peak > args.max_peak:
            errs.append(f"peak={peak:.3f}")
        if sfdr < args.min_sfdr_db:
            errs.append(f"sfdr={sfdr:.1f}")

        status = "OK" if not errs else f"FAIL({','.join(errs)})"
        if errs:
            failures.append(f"#{eid} {name}: {status}")
        print(f"{eid:3d}  {name:<18}  {rms:7.4f}  {peak:6.3f}  {dc:7.4f}  {sfdr:8.2f}  {status}")

    print("-" * 70)
    if failures:
        print(f"FAIL [audit_audio_clarity]: {len(failures)}/{len(engines)} engine(s) failed")
        for f in failures:
            print(f"  - {f}")
        return 1
    print(f"OK   [audit_audio_clarity]: {len(engines)}/{len(engines)} engines clean")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
