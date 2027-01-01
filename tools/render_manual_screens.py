# SPDX-License-Identifier: Apache-2.0
"""Render all 9 headless 960x600 fl_ui_core pages to PNG and stage OPD2514 captures."""

from __future__ import annotations

import argparse
import shutil
import struct
import subprocess
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

PAGE_NAMES = [
    "00_home",
    "01_edit",
    "02_flt",
    "03_env",
    "04_mod",
    "05_fx",
    "06_seq",
    "07_presets",
    "08_sys",
]


def read_ppm_p6(path: Path) -> tuple[int, int, bytes]:
    data = path.read_bytes()
    idx = 0
    tokens: list[bytes] = []
    while len(tokens) < 4:
        while idx < len(data) and data[idx : idx + 1] in b" \t\r\n":
            idx += 1
        if data[idx : idx + 1] == b"#":
            while idx < len(data) and data[idx : idx + 1] != b"\n":
                idx += 1
            continue
        start = idx
        while idx < len(data) and data[idx : idx + 1] not in b" \t\r\n":
            idx += 1
        tokens.append(data[start:idx])
    if tokens[0] != b"P6" or tokens[3] != b"255":
        raise ValueError(f"Unsupported PPM format in {path}")
    w, h = int(tokens[1]), int(tokens[2])
    idx += 1  # skip single whitespace after 255
    rgb = data[idx : idx + w * h * 3]
    if len(rgb) != w * h * 3:
        raise ValueError(f"Truncated PPM data in {path}")
    return w, h, rgb


def write_png_rgb(path: Path, width: int, height: int, rgb: bytes) -> None:
    def chunk(tag: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(tag + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + tag + payload + struct.pack(">I", crc)

    raw_rows = bytearray()
    stride = width * 3
    for y in range(height):
        raw_rows.append(0)
        raw_rows.extend(rgb[y * stride : (y + 1) * stride])

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw_rows), 6)) + chunk(b"IEND", b"")
    path.write_bytes(png)


def main() -> int:
    ap = argparse.ArgumentParser(description="Capture all 9 fl_ui_core 960x600 pages via fl_sbc_host")
    ap.add_argument("--host", required=True, help="Path to fl_sbc_host executable")
    ap.add_argument("--palette", type=int, default=0, help="Palette index (0..13)")
    ap.add_argument("--out-dir", default=str(ROOT / "docs/manual/assets/core_pages"))
    ap.add_argument("--ws-png", default="", help="Optional OPD2514 WS screenshot to copy")
    ap.add_argument("--deck-png", default="", help="Optional OPD2514 DECK screenshot to copy")
    args = ap.parse_args()

    host = Path(args.host)
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    tmp_ppm = out_dir / "_tmp_page.ppm"

    for page_idx, slug in enumerate(PAGE_NAMES):
        subprocess.run(
            [str(host), "--render-ui-ppm", str(tmp_ppm), "--ui-page", str(page_idx), "--ui-palette", str(args.palette)],
            check=True,
            stdout=subprocess.DEVNULL,
        )
        w, h, rgb = read_ppm_p6(tmp_ppm)
        write_png_rgb(out_dir / f"{slug}.png", w, h, rgb)
    if tmp_ppm.exists():
        tmp_ppm.unlink()

    for src_arg, dst_name in ((args.ws_png, "studio_pro_ws.png"), (args.deck_png, "studio_pro_deck.png")):
        if src_arg:
            src = Path(src_arg)
            if src.exists():
                for target_dir in (ROOT / "docs/manual/assets", ROOT / "site/assets"):
                    target_dir.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(src, target_dir / dst_name)

    print(f"OK [render_manual_screens]: rendered {len(PAGE_NAMES)} core pages to {out_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
