#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Compares two clarity JSON reports and flags RMS, SFDR, DC, or peak regressions."""

from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path


def db_ratio(cand: float, base: float) -> float:
    safe_c = max(cand, 1e-9)
    safe_b = max(base, 1e-9)
    return 20.0 * math.log10(safe_c / safe_b)


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Diff baseline vs candidate engine clarity JSON.")
    p.add_argument("baseline", type=Path, help="Baseline JSON path.")
    p.add_argument("candidate", type=Path, help="Candidate JSON path.")
    p.add_argument("--max-rms-drop-db", type=float, default=3.0)
    p.add_argument("--max-sfdr-drop-db", type=float, default=4.0)
    p.add_argument("--max-dc", type=float, default=0.05)
    p.add_argument("--max-peak", type=float, default=1.45)
    return p.parse_args()


def main() -> int:
    args = parse_args()
    base_data = json.loads(args.baseline.read_text(encoding="utf-8"))
    cand_data = json.loads(args.candidate.read_text(encoding="utf-8"))
    base_map = {int(r["id"]): r for r in base_data.get("engines", [])}
    cand_map = {int(r["id"]): r for r in cand_data.get("engines", [])}

    regressions: list[str] = []
    for eid, crow in sorted(cand_map.items()):
        brow = base_map.get(eid)
        if brow is None:
            continue
        name = str(crow["name"])
        rms_delta = db_ratio(float(crow["rms_c4"]), float(brow["rms_c4"]))
        sfdr_delta = float(crow["sfdr_c6_db"]) - float(brow["sfdr_c6_db"])
        dc = abs(float(crow["dc_c4"]))
        peak = float(crow["peak_c4"])

        if rms_delta < -args.max_rms_drop_db:
            regressions.append(f"#{eid} {name}: RMS dropped {rms_delta:.2f} dB")
        if sfdr_delta < -args.max_sfdr_drop_db:
            regressions.append(f"#{eid} {name}: SFDR dropped {sfdr_delta:.2f} dB")
        if dc > args.max_dc and abs(float(brow["dc_c4"])) <= args.max_dc:
            regressions.append(f"#{eid} {name}: new DC offset {dc:.4f}")
        if peak > args.max_peak and float(brow["peak_c4"]) <= args.max_peak:
            regressions.append(f"#{eid} {name}: new peak clipping {peak:.3f}")

    if regressions:
        print(f"FAIL [diff_engine_audio_qa]: {len(regressions)} regression(s)")
        for r in regressions:
            print(f"  - {r}")
        return 1
    print(f"OK   [diff_engine_audio_qa]: {len(cand_map)} engines compared, 0 regressions")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
