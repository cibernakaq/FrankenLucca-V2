#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: CLEAN_ROOM_V2
"""Generate bilingual ES/EN 1080x1350 promo flyers from verified v2.2.0 Core Display captures."""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

V2_ROOT = Path(__file__).resolve().parents[1]
ASSETS_DIR = V2_ROOT / "docs" / "manual" / "assets" / "core_pages"
OUT_DIR = V2_ROOT / "docs" / "promo"
W, H = 1080, 1350


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    candidates = [
        V2_ROOT / "assets" / "fonts" / "InterTight[wght].ttf",
        Path("C:/Windows/Fonts/segoeuib.ttf" if bold else "C:/Windows/Fonts/segoeui.ttf"),
        Path("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"),
    ]
    for path in candidates:
        if path.exists():
            try:
                return ImageFont.truetype(str(path), size=size)
            except OSError:
                continue
    return ImageFont.load_default()


def draw_flyer(lang: str, home_png: Path, seq_png: Path, out_png: Path) -> None:
    img = Image.new("RGB", (W, H), (12, 15, 21))
    dr = ImageDraw.Draw(img)

    # Subtle accent header stripe
    dr.rectangle([0, 0, W, 10], fill=(255, 122, 47))
    dr.rectangle([0, H - 8, W, H], fill=(45, 212, 191))

    f_badge = load_font(22, bold=True)
    f_title = load_font(56, bold=True)
    f_sub = load_font(28, bold=False)
    f_kpi = load_font(34, bold=True)
    f_kpi_lbl = load_font(18, bold=False)
    f_bullet = load_font(24, bold=False)
    f_foot = load_font(20, bold=True)

    is_es = lang == "es"
    dr.rounded_rectangle([54, 42, 452, 84], radius=10, fill=(24, 34, 48), outline=(45, 212, 191), width=2)
    dr.text((74, 50), "APACHE-2.0 CORE  ·  0% GPL" if not is_es else "CORE APACHE-2.0  ·  0% GPL",
            fill=(45, 212, 191), font=f_badge)

    dr.text((54, 108), "FrankenLucca V2", fill=(237, 242, 247), font=f_title)
    dr.text((54, 174), "v2.2.0 — Core-First & Live Ergonomics" if not is_es
            else "v2.2.0 — Core-First y Ergonomía en Vivo",
            fill=(255, 122, 47), font=f_sub)

    # Paste verified 16:10 captures side-by-side/stacked
    if home_png.exists():
        shot = Image.open(home_png).convert("RGB").resize((972, 608), Image.Resampling.LANCZOS)
        dr.rounded_rectangle([50, 232, 1030, 848], radius=14, fill=(28, 36, 48))
        img.paste(shot, (54, 236))

    # KPI strip
    kpis = [
        ("78", "Engines" if not is_es else "Motores"),
        ("1,641", "Presets"),
        ("59+16", "FX Suite"),
        ("27", "Palettes" if not is_es else "Paletas"),
    ]
    kx = 54
    kw = 230
    for val, lbl in kpis:
        dr.rounded_rectangle([kx, 876, kx + kw, 976], radius=12, fill=(22, 29, 41), outline=(44, 54, 72), width=2)
        dr.text((kx + 22, 892), val, fill=(255, 122, 47), font=f_kpi)
        dr.text((kx + 22, 938), lbl, fill=(142, 156, 178), font=f_kpi_lbl)
        kx += kw + 17

    bullets = [
        "• Core-First ARP 30 + LIVE GEN (8 scenes, flmix://)" if not is_es
        else "• Core-First ARP 30 + LIVE GEN (8 escenas, flmix://)",
        "• Native 16-step Motion Lanes & 64-pt FL-AUTO TLV" if not is_es
        else "• Motion Lanes 16 pasos y FL-AUTO 64 pts en TLV",
        "• Acoustic 3D donut, live preset name & 10x long-press" if not is_es
        else "• Dona 3D acústica, preset en vivo y 10x pulsación larga",
        "• +37 MIT factory presets adapted from Hügelton" if not is_es
        else "• +37 presets MIT adaptados de Hügelton Instruments",
    ]
    by = 1006
    for b in bullets:
        dr.text((62, by), b, fill=(226, 232, 240), font=f_bullet)
        by += 44

    # Small corner preview of SEQ/ARP page
    if seq_png.exists():
        mini = Image.open(seq_png).convert("RGB").resize((240, 150), Image.Resampling.LANCZOS)
        dr.rounded_rectangle([782, 1020, 1030, 1178], radius=10, fill=(45, 212, 191))
        img.paste(mini, (786, 1024))

    dr.line([(54, 1228), (1026, 1228)], fill=(44, 54, 72), width=2)
    dr.text((54, 1252), "cibernakaq.github.io/FrankenLucca-V2/demo/", fill=(45, 212, 191), font=f_foot)
    dr.text((1026, 1252), "CLAP · VST3 · WASM · RPi5 · Android",
            fill=(142, 156, 178), font=f_kpi_lbl, anchor="ra")

    out_png.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_png, format="PNG")
    print(f"OK [gen_promo_flyers]: wrote {out_png}")


def main() -> int:
    home = ASSETS_DIR / "00_home.png"
    seq = ASSETS_DIR / "06_seq.png"
    draw_flyer("en", home, seq, OUT_DIR / "flyer_v22_en_1080x1350.png")
    draw_flyer("es", home, seq, OUT_DIR / "flyer_v22_es_1080x1350.png")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
