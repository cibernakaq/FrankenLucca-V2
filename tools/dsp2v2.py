# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
"""Clean-room V2 UserDSP C-to-WASM compilation helper targeting libs/fl_wasm ABI."""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path


def main() -> int:
    ap = argparse.ArgumentParser(description="Compile a clean-room UserDSP C chip to .wasm for FrankenLucca V2")
    ap.add_argument("source", help="Path to C chip source (e.g. examples/user_dsp/wood_knock_modal.c)")
    ap.add_argument("-o", "--output", required=True, help="Output .wasm file path")
    ap.add_argument("--include", default=str(Path(__file__).resolve().parent.parent / "examples/user_dsp"))
    args = ap.parse_args()

    clang = shutil.which("clang")
    if clang is None:
        print("ERROR: clang with wasm32 target not found in PATH", file=sys.stderr)
        return 2

    cmd = [
        clang,
        "--target=wasm32-unknown-unknown",
        "-O3",
        "-nostdlib",
        "-Wall",
        "-Wextra",
        "-Werror",
        f"-I{args.include}",
        "-Wl,--no-entry",
        "-Wl,--export-all",
        args.source,
        "-o",
        args.output,
    ]
    subprocess.run(cmd, check=True)
    print(f"OK [dsp2v2]: built {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
