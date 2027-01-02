#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: CLEAN_ROOM_V2
"""Generate bilingual ES/EN 1080x1350 promo flyers for v3.0.0 Deep Coherence & MIDI 2.0."""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

V2_ROOT = Path(__file__).resolve().parents[1]
SITE_ASSETS = V2_ROOT / "site" / "assets"
CATALOG_JSON = V2_ROOT / "site" / "data" / "catalog.json"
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


def load_metrics() -> tuple[str, str, str, str]:
    data = json.loads(CATALOG_JSON.read_text(encoding="utf-8"))
    return f"{data['engineCount']}", f"{data['presetCount']:,}", f"{len(data.get('fx', []))}+16", "112"


def fit_paste(img: Image.Image, src_path: Path, box: tuple[int, int, int, int]) -> None:
    x0, y0, x1, y1 = box
    bw, bh = x1 - x0, y1 - y0
    if not src_path.exists():
        return
    shot = Image.open(src_path).convert("RGB")
    scale = min(bw / shot.width, bh / shot.height)
    rw, rh = max(1, int(shot.width * scale)), max(1, int(shot.height * scale))
    shot = shot.resize((rw, rh), Image.Resampling.LANCZOS)
    img.paste(shot, (x0 + (bw - rw) // 2, y0 + (bh - rh) // 2))


def draw_flyer(lang: str, main_png: Path, inset_png: Path, out_png: Path) -> None:
    engines, presets, fx_count, pages = load_metrics()
    img = Image.new("RGB", (W, H), (12, 15, 21))
    dr = ImageDraw.Draw(img)

    dr.rectangle([0, 0, W, 10], fill=(255, 122, 47))
    dr.rectangle([0, H - 8, W, H], fill=(45, 212, 191))

    f_badge = load_font(20, bold=True)
    f_title = load_font(54, bold=True)
    f_sub = load_font(25, bold=False)
    f_kpi = load_font(34, bold=True)
    f_kpi_lbl = load_font(17, bold=False)
    f_bullet = load_font(22, bold=False)
    f_foot = load_font(20, bold=True)

    is_es = lang == "es"
    dr.rounded_rectangle([54, 38, 560, 80], radius=10, fill=(24, 34, 48), outline=(45, 212, 191), width=2)
    dr.text(
        (72, 47),
        "APACHE-2.0 OPEN-CORE  ·  HEXAGON NPU" if not is_es else "OPEN-CORE APACHE-2.0  ·  NPU HEXAGON",
        fill=(45, 212, 191),
        font=f_badge,
    )

    dr.text((54, 102), "FrankenLucca V2 + Studio Pro", fill=(237, 242, 247), font=f_title)
    dr.text(
        (54, 168),
        "v3.0.0 — Deep Coherence, MIDI 2.0 UMP & DECK LCD Parity"
        if not is_es
        else "v3.0.0 — Coherencia Profunda, MIDI 2.0 UMP y LCD DECK",
        fill=(255, 122, 47),
        font=f_sub,
    )

    dr.rounded_rectangle([48, 224, 1032, 840], radius=14, fill=(18, 24, 34), outline=(44, 54, 72), width=2)
    fit_paste(img, main_png, (56, 232, 1024, 832))

    kpis = [
        (engines, "Engines · 10 Vis" if not is_es else "Motores · 10 Vis"),
        (presets, "Presets"),
        (fx_count, "FX · 8 Classes" if not is_es else "FX · 8 Clases"),
        (pages, "LCD Pages" if not is_es else "Páginas LCD"),
    ]
    kx = 54
    kw = 230
    for val, lbl in kpis:
        dr.rounded_rectangle([kx, 868, kx + kw, 968], radius=12, fill=(22, 29, 41), outline=(44, 54, 72), width=2)
        dr.text((kx + 22, 884), val, fill=(255, 122, 47), font=f_kpi)
        dr.text((kx + 22, 930), lbl, fill=(142, 156, 178), font=f_kpi_lbl)
        kx += kw + 17

    bullets = (
        [
            "• DECK 21|58|21: WS-sized 566×354 dp 16:10 LCD",
            "• 16-ch / 32-voice GM Bus + 16-CH MIX modal",
            "• MIDI 2.0 UMP 1.1, Poly AT, Web MIDI & 6 CC0 .mid",
            "• 2× ZDF OS (-125 dB) · 65/65 CTest · 91/91 JVM",
        ]
        if not is_es
        else [
            "• DECK 21|58|21: LCD 16:10 de 566×354 dp (tamaño WS)",
            "• Bus GM 16 ch / 32 voces + mezclador 16-CH MIX",
            "• MIDI 2.0 UMP 1.1, Poly AT, Web MIDI y 6 .mid CC0",
            "• OS ZDF 2× (-125 dB) · 65/65 CTest · 91/91 JVM",
        ]
    )
    by = 1002
    for b in bullets:
        dr.text((58, by), b, fill=(226, 232, 240), font=f_bullet)
        by += 44

    if inset_png.exists():
        dr.rounded_rectangle([740, 1006, 1026, 1188], radius=10, fill=(18, 24, 34), outline=(45, 212, 191), width=2)
        fit_paste(img, inset_png, (746, 1012, 1020, 1182))

    dr.line([(54, 1226), (1026, 1226)], fill=(44, 54, 72), width=2)
    dr.text((54, 1252), "cibernakaq.github.io/FrankenLucca-V2/", fill=(45, 212, 191), font=f_foot)
    dr.text(
        (1026, 1254),
        "CLAP · VST3 · WASM · RPi5 · Android NPU",
        fill=(142, 156, 178),
        font=f_kpi_lbl,
        anchor="ra",
    )

    out_png.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_png, format="PNG")
    print(f"OK [gen_promo_flyers]: wrote {out_png}")


def main() -> int:
    deck_png = SITE_ASSETS / "studio_pro_deck.png"
    mix_png = SITE_ASSETS / "studio_pro_midi_mix.png"
    draw_flyer("en", deck_png, mix_png, OUT_DIR / "flyer_v30_en_1080x1350.png")
    draw_flyer("es", deck_png, mix_png, OUT_DIR / "flyer_v30_es_1080x1350.png")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
