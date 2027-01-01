# SPDX-License-Identifier: Apache-2.0
"""Generate docs/reference/ENGINES_AND_PARAMS.md and site/data/catalog.json from C sources."""

from __future__ import annotations

import json
import re
from pathlib import Path

from engine_guide_data import ENGINE_GUIDE_DATA

ROOT = Path(__file__).resolve().parent.parent

ENGINE_NOTES = {
    "polyblep": "Band-limited PolyBLEP VA reference oscillator (Saw/Pulse/Tri).",
    "vapro": "Classic dual-oscillator virtual analog synthesizer with zero-delay feedback feel.",
    "collide_nl": "Nonlinear coupled-oscillator percussion and metallic resonator.",
    "seeds": "Organic physical seed-grain and resonant excitation engine.",
    "hyper8": "8-operator configurable DAG FM/PM synthesizer.",
    "vitalis": "FFT-driven spectral wavetable and harmonic morphing engine.",
    "tapetron": "Vintage tape-loop replay and pitch-flutter character engine.",
    "add512": "512-partial additive harmonic synthesizer.",
    "modularx": "Semi-modular West-Coast / patchable DSP voice engine.",
    "voxpro": "Formant and glottal vocal tract synthesizer.",
    "mosaic": "Concatenative kNN descriptor-space granular engine.",
    "rave_ai": "Latent-space neural-style harmonic/noise spectral morph engine.",
    "gendyn": "Xenakis stochastic breakpoint random-walk synthesizer.",
    "piano_pm": "3-string unison physical-modeling piano with dispersion & felt hammer.",
    "plate2d": "2D Kirchhoff-Love FDTD vibrating plate + modal hybrid.",
    "wind_bow": "Unified flute/reed/brass/bowed-string waveguide physical model.",
    "tzfm_lpg": "Through-zero linear FM with dual-RC vactrol Sallen-Key lowpass gate.",
    "pulsar": "Roads pulsar formant synthesis with burst masking and stereo alternation.",
    "brass_lip": "Coupled 2D lip-reed brass waveguide with bore reflection & mute filter.",
    "swarm3d": "8-agent 3D Boids flocking micro-swarm with Doppler & SEM morphing.",
    "scanned": "64-mass damped ring scanned synthesis with cubic Hermite stereo scan.",
    "chebyshev": "8-order Chebyshev polynomial waveshaper with Nyquist partial fade.",
    "phisem": "Stochastic Poisson particle collision synth with 4-mode passive cavities.",
    "quantum": "12-eigenstate 1D quantum wavepacket synth across 4 potential wells.",
    "fauna": "Bioacoustic coupled syrinx oscillator & trachea/beak formant filter.",
    "wavelet": "4-scale Morlet/Gabor multi-resolution wavelet packet synthesizer.",
    "attractor": "RK4 3D chaotic attractor ODEs (Lorenz, Rossler, Chua, Halvorsen).",
    "port_ham": "Symplectic Stormer-Verlet Port-Hamiltonian Duffing resonator.",
    "morpho_rd": "1D Gray-Scott reaction-diffusion PDE ring scanned at audio rate.",
    "subharm": "Mixtur-Trautonium 4-voice integer subharmonic divider bank.",
    "drum_syn": "6-model electronic drum synth (kick, FM tom, hat, clap, rim, impact).",
    "drawbar_r": "9-drawbar tonewheel organ with key-click, percussion & Doppler rotary.",
    "lyric_vox": "3-formant diphthong vocal tract with LF glottal pulse & consonant onset.",
    "lpc_bend": "Schur-Cohn stable 4-stage all-pole lattice LPC circuit-bender.",
    "phase_voc": "Phase-coherent 12-bin spectral vocoder oscillator with stretch & smear.",
    "spectra_sms": "Deterministic sinusoidal tracks + filtered stochastic residual (SMS).",
    "wasserstein": "1D Optimal Transport (W2 barycenter) geodesic spectral morph.",
    "acid_303": "PolyBLEP saw/square + accent envelope driving ZDF Diode 303 ladder.",
    "bytebeat": "Anti-aliased pitch-tracked bitwise formulas (4x boxcar + ZDF LP).",
    "wguide_k": "Extended Karplus-Strong fractional dual-string sympathetic waveguide.",
    "glisson": "Microsound granular cloud with per-grain exponential pitch glissando.",
    "iter_mod": "Anti-aliased discrete nonlinear maps (Arnold circle, sine, logistic, Henon).",
    "textura": "Sparse velvet-noise statistical texture driving 6 passive modal bands.",
    "noise_pro": "Continuous 1/f^a colored noise with passive pitch-comb & LFSR blend.",
    "frodhes": "Electro-mechanical tine electric piano with asymmetric pickup bark.",
    "phase_dist": "Piecewise-linear & windowed resonant phase distortion synthesizer.",
    "vosim_fof": "Time-domain Kaegi VOSIM & Rodet FOF dual-formant wavelet synthesizer.",
    "wavefold_w": "ADAA1 anti-aliased West-Coast sine wavefolder with linear FM & sub.",
    "terrain2d": "2D analytical wave-terrain synthesizer with 2x oversampling & DC blocker.",
    "supersaw7": "7-voice JP-style PolyBLEP detuned supersaw with tracking HPF & stereo spread.",
    "modal_bar": "12-mode Euler-Bernoulli beam & circular bell complex-conjugate resonator bank.",
    "vector4p": "4-corner bilinear X/Y vector wave synthesizer with 2D orbital modulation.",
    "membrane_dr": "10-mode Bessel circular acoustic membrane drum with tension pitch bloom & snare.",
    "symp_sitar": "Fractional-delay waveguide string with curved jawari bridge & 4 sympathetic drones.",
    "fbm_drone": "Continuous 1/f^beta pink/brown spectral noise driving 6 resonant harmonic TPT bands.",
    "chord_mem": "4-note chord memory workstation (12 voicings, inversions, PolyBLEP & TPT filter).",
    "tidal_ds": "Dual-Scene 12-oscillator hybrid synth (16 procedural wavetables, stereo HIIR 2x, Thiran KS, 11 ZDF filters, 8 ADAA2 shapers, 8 routes & clean AUDIN).",
    "add64": "64-partial SIMD harmonic/inharmonic additive synth (shape, tilt, odd/even, stretch, comb, warp, decay).",
    "bs_mono": "Dual PolyBLEP/BLAMP DCO bass/acid synth with sub, DCO2-to-filter FM, OTA/303 ZDF ladder & wobble LFO.",
    "grimm": "Dark ambient & dungeon synth with ghost-choir formants, vinyl dust, tape wow & 4-line Hadamard FDN.",
    "grnsm": "Polyphonic granular/WSOLA engine over 8 procedural corpora with 6 overlapping Hann grains & ZDF SVF.",
    "fm6_dx": "Clean-room 6-operator 32-algorithm FM synth with DX7 128/155/4104-byte .syx voice parser.",
    "prophet_r4": "Clean-room dual-VCO polyphonic VA with hard sync, Poly-Mod, Curtis 4-pole ZDF ladder & vintage slop.",
    "mi_braids": "Vendored MIT Mutable Instruments Braids macro oscillator (24 digital/analog shapes, DC-blocked).",
    "mi_rings": "Vendored MIT Mutable Instruments Rings modal, sympathetic string & FM resonator voice.",
    "mi_warps": "Vendored MIT Mutable Instruments Warps cross-modulation meta-oscillator (fold/ring/XOR/cmp).",
    "mi_plaits": "Clean-room 16-paradigm FS-invariant macro oscillator (VA, folder, FM, formant, chords, perc).",
    "mi_elements": "Clean-room coupled blow/bow/strike exciter feeding a 12-mode stereo passive modal resonator bank.",
    "rompler_sf": "Clean-room 8-instrument multi-zone Hermite rompler with CC0/SF2/SFZ control-thread loader via fl_audio_io.",
    "wseq": "Clean-room 8-step wave sequencer with equal-power crossfade morphing, rhythmic swing, and per-step pitch/timbre.",
    "slice": "Clean-room transient/beat loop slicer with zero-crossing Hermite playback, reverse, stutter roll, and lo-fi chop.",
    "mi_beads": "Clean-room Roads 2001 polyphonic granular texture cloud with seed lock, pitch drift, freeze, and stereo scatter.",
    "user_dsp": "Sandboxed fuel-metered WebAssembly (wasm3) user DSP oscillator host with fallback clean FM carrier.",
    "voxsing": "Clean-room singing vocal synthesizer with LF glottal pulse, 5-band Klatt formants, G2P syllables & choir spread.",
    "x0x_kit": "12-piece note-mapped analog/FM drum kit (BD to TM) with choked hi-hats and soft-limited drum bus.",
    "sid8580": "3-voice hybrid chiptune engine with 23-bit LFSR noise, ring/sync cross-mod, chip arp & 8580 ZDF filter.",
    "string_bbd": "Divide-down string & VP-330 choir machine feeding a classic 3-phase 120-degree BBD ensemble chorus.",
    "stretch_resyn": "Spectral time-stretch & residual SMS resynthesizer with independent position, speed, pitch & instant freeze.",
}

CATEGORIES = [
    "Bass",
    "Lead",
    "Pad",
    "Keys",
    "Pluck",
    "Percussion",
    "Vocal/Organic",
    "FX/Texture",
]


def parse_meta() -> tuple[list[str], list[list[str]], list[dict]]:
    text = (ROOT / "libs/fl_engines/src/fl_engine_meta.c").read_text(encoding="utf-8")
    fam_block = re.search(r"k_engine_families\[[^\]]+\]\s*=\s*\{(.*?)\};", text, re.S)
    families = re.findall(r'"([^"]+)"', fam_block.group(1)) if fam_block else []

    mac_block = re.search(r"k_engine_macros\[[^\]]+\]\[8\]\s*=\s*\{(.*?)\};", text, re.S)
    macros: list[list[str]] = []
    if mac_block:
        for row in re.findall(r"\{([^}]+)\}", mac_block.group(1)):
            macros.append(re.findall(r'"([^"]+)"', row))

    fx_names = [
        "BYPASS", "DISPR", "DYNEQ", "TUBE RACK", "FEM 3D", "SPFRZ", "HTUNE", "AMBI-VBAP",
        "FDN8 REV", "BBD MOD", "TAPE DLY", "OTT3B", "UPOLS CNV",
        "EQ 4-BAND", "BUS COMP", "BITCRUSH", "RING/HILB", "TRANSIENT", "ROTARY", "M-S WIDTH",
        "PHASER 8P", "TZ-FLANGE", "DIM CHORUS", "PING-PONG", "SHIMMER", "AIR-VERB", "VOCODER 24",
        "WDF CLIP", "NN-PREAMP", "STRETCH", "GRAN CLOUD",
        "OVERDRIVE", "FUZZ", "WAVEFOLD", "AMP / CAB", "EXCITER", "SUB-BASS", "ADAA CLIP", "TAPE+",
        "AUTO-WAH", "FORMANT", "COMB FLT", "PAN / TREM", "VIBRATO", "STEP GATE", "FREQ SHFT", "VINYL LOFI",
        "DE-ESSER", "NOISE GATE", "MB SAT", "PAR COMP", "TRANS PRO", "STEREO IMG",
        "SPRING REV", "PLATE DATT", "REV DELAY", "JUNO CHOR", "SPACE ECHO", "DUB DELAY",
    ]
    fx_block = re.search(r"k_fx_param_names\[\w+\]\[3\]\s*=\s*\{(.*?)\};", text, re.S)
    fx_list: list[dict] = []
    if fx_block:
        for idx, row in enumerate(re.findall(r"\{([^}]+)\}", fx_block.group(1))):
            fx_list.append({
                "id": idx,
                "name": fx_names[idx] if idx < len(fx_names) else f"FX {idx}",
                "params": re.findall(r'"([^"]+)"', row),
            })
    return families, macros, fx_list


def parse_engines() -> list[dict]:
    families, macros, _ = parse_meta()
    vtable_names: dict[str, tuple[str, str]] = {}
    sources = (
        list((ROOT / "libs/fl_engines/src").glob("*.c"))
        + list((ROOT / "libs/fl_engines/src").glob("*.cpp"))
        + [ROOT / "libs/fl_core/src/fl_engine_polyblep.c"]
    )
    pat = re.compile(
        r"const\s+fl_engine_vtable_t\s+(fl_vtable_\w+)\s*=\s*\{[^}]*?\"([^\"]+)\"\s*,\s*\"([^\"]+)\"",
        re.S,
    )
    for src in sources:
        text = src.read_text(encoding="utf-8")
        for m in pat.finditer(text):
            vtable_names[m.group(1)] = (m.group(2), m.group(3))

    reg_text = (ROOT / "libs/fl_engines/src/fl_engine_registry.c").read_text(encoding="utf-8")
    order = re.findall(r"&(fl_vtable_\w+)", reg_text)
    engines = []
    for idx, sym in enumerate(order):
        slug, label = vtable_names.get(sym, (sym, sym.upper()))
        key = slug.removeprefix("fl.").replace("polyblep.smoke", "polyblep").replace("plate_2d", "plate2d")
        guide = ENGINE_GUIDE_DATA.get(idx)
        if guide is None:
            raise ValueError(f"Missing ENGINE_GUIDE_DATA entry for engine ID {idx} ({label})")
        summary = str(guide["summary"])
        desc = ENGINE_NOTES.get(key, ENGINE_NOTES.get(slug, summary))
        engines.append(
            {
                "id": idx,
                "slug": slug,
                "name": label,
                "family": families[idx] if idx < len(families) else "Other",
                "macros": macros[idx] if idx < len(macros) else [f"M{i+1}" for i in range(8)],
                "description": desc,
                "summary": summary,
                "features": list(guide["features"]),
                "bestFor": list(guide["bestFor"]),
                "limitations": list(guide["limitations"]),
            }
        )
    return engines


def parse_params() -> list[dict]:
    text = (ROOT / "libs/fl_core/src/fl_params.c").read_text(encoding="utf-8")
    pat = re.compile(
        r"\{\s*(FL_PARAM_\w+)\s*,\s*(0x[0-9A-Fa-f]+u)\s*,\s*\"([^\"]+)\"\s*,\s*\"([^\"]+)\"\s*,"
        r"\s*([-0-9.]+f)\s*,\s*([-0-9.]+f)\s*,\s*([-0-9.]+f)\s*,\s*([-0-9.]+f)\s*,\s*([^}]+)\}",
    )
    params = []
    for idx, m in enumerate(pat.finditer(text)):
        params.append(
            {
                "id": idx,
                "enum": m.group(1),
                "tag": m.group(2).rstrip("u"),
                "name": m.group(3),
                "unit": m.group(4),
                "min": float(m.group(5).rstrip("f")),
                "max": float(m.group(6).rstrip("f")),
                "default": float(m.group(7).rstrip("f")),
            }
        )
    return params


def parse_presets(engines: list[dict]) -> list[dict]:
    eng_map = {e["id"]: e["name"] for e in engines}
    pat = re.compile(
        r"\{\s*(\d+)u\s*,\s*(\d+)u\s*,\s*(\d+)u\s*,\s*(\d+)u\s*,\s*(\d+)u\s*,\s*\"([^\"]+)\"",
    )
    presets = []
    for path in sorted((ROOT / "libs/fl_presets/src").glob("fl_presets_bank_*.c")):
        text = path.read_text(encoding="utf-8")
        for m in pat.finditer(text):
            eid = int(m.group(2))
            cid = int(m.group(3))
            presets.append(
                {
                    "id": int(m.group(1)),
                    "engineId": eid,
                    "engineName": eng_map.get(eid, f"Engine {eid}"),
                    "categoryId": cid,
                    "category": CATEGORIES[cid] if 0 <= cid < len(CATEGORIES) else "Other",
                    "fxType": int(m.group(4)),
                    "name": m.group(6),
                }
            )
    presets.sort(key=lambda p: p["id"])
    return presets


def write_markdown(engines: list[dict], params: list[dict], presets: list[dict]) -> None:
    out_path = ROOT / "docs/reference/ENGINES_AND_PARAMS.md"
    out_path.parent.mkdir(parents=True, exist_ok=True)
    counts: dict[int, int] = {}
    cat_counts: dict[str, int] = {c: 0 for c in CATEGORIES}
    for p in presets:
        counts[p["engineId"]] = counts.get(p["engineId"], 0) + 1
        cat_counts[p["category"]] = cat_counts.get(p["category"], 0) + 1

    lines = [
        "# FrankenLucca V2 — Engines, Parameters & Preset Reference",
        "",
        "> Auto-generated from C sources by `tools/gen_docs_catalog.py`. Do not edit manually.",
        "",
        f"- **Registered Engines:** `{len(engines)}`",
        f"- **Typed Core Parameters (`fl_param_id_t`):** `{len(params)}`",
        f"- **Factory Presets (`.rodata`):** `{len(presets)}`",
        "",
        "## Synthesis Engines",
        "",
        "| ID | Slug | Display Name | Family | Presets | Architecture |",
        "|---:|---|---|---|---:|---|",
    ]
    for e in engines:
        lines.append(
            f"| {e['id']} | `{e['slug']}` | **{e['name']}** | {e['family']} | {counts.get(e['id'], 0)} | {e['description']} |"
        )

    lines += [
        "",
        "## Typed Parameter Bus (`fl_param_id_t`)",
        "",
        "| ID | Enum | TLV Tag | Name | Range | Default | Unit |",
        "|---:|---|---|---|---:|---:|---|",
    ]
    for p in params:
        lines.append(
            f"| {p['id']} | `{p['enum']}` | `{p['tag']}` | {p['name']} | `{p['min']:g}..{p['max']:g}` | `{p['default']:g}` | {p['unit']} |"
        )

    lines += [
        "",
        "## Preset Distribution by Category",
        "",
        "| Category | Count |",
        "|---|---:|",
    ]
    for cat in CATEGORIES:
        lines.append(f"| {cat} | {cat_counts.get(cat, 0)} |")

    lines.append("")
    out_path.write_text("\n".join(lines), encoding="utf-8")


def write_json(engines: list[dict], params: list[dict], presets: list[dict], fx_list: list[dict]) -> None:
    out_path = ROOT / "site/data/catalog.json"
    out_path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "engineCount": len(engines),
        "paramCount": len(params),
        "presetCount": len(presets),
        "categories": CATEGORIES,
        "fx": fx_list,
        "engines": engines,
        "params": params,
        "presets": presets,
    }
    out_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")


def write_engine_guide(engines: list[dict], presets: list[dict]) -> None:
    out_path = ROOT / "docs/reference/ENGINE_GUIDE.md"
    out_path.parent.mkdir(parents=True, exist_ok=True)
    counts: dict[int, int] = {}
    for p in presets:
        counts[p["engineId"]] = counts.get(p["engineId"], 0) + 1

    lines = [
        "# FrankenLucca V2 — Synthesis Engine Specification Guide (All 78 Engines)",
        "",
        "> Auto-generated from `libs/fl_engines/`, `tools/engine_guide_data.py`, and `libs/fl_presets/` by `tools/gen_docs_catalog.py`. Do not edit manually.",
        "",
        "Complete reference sheet covering **Sumilla (Summary)**, **Características (Key Features)**, **Mejores Usos e Instrumentos (Best For)**, **8 Macros (`M1–M8`)**, and **Limitaciones (Limitations & Pairing Tips)** for every clean-room `Apache-2.0` synthesis engine.",
        "",
        f"- **Engines:** `{len(engines)}` orthogonal clean-room synthesis engines (`#00..#{len(engines)-1:02d}`)",
        f"- **Audited Presets:** `{len(presets)}` factory `.rodata` presets",
        "- **Verification:** ITU-R BS.1770-4 Dual-Regime loudness, 20-dim MFCC diversity, SFDR/no-click QA, `-Werror` / `/W4 /WX`, `0%` GPL.",
        "",
        "## Quick-Selector Matrix",
        "",
        "| # | Engine | Family | Best Instruments & Uses | Key Limitation / Pairing Tip |",
        "|---:|---|---|---|---|",
    ]
    for e in engines:
        best = ", ".join(e["bestFor"][:4])
        lim = e["limitations"][0].replace("|", "/")
        lines.append(f"| {e['id']:02d} | **{e['name']}** | {e['family']} | {best} | {lim} |")

    fams: list[str] = []
    for e in engines:
        if e["family"] not in fams:
            fams.append(e["family"])

    for fam in fams:
        lines += ["", f"## Family: {fam}", ""]
        for e in engines:
            if e["family"] != fam:
                continue
            macs = " · ".join(f"`M{i+1} {m}`" for i, m in enumerate(e["macros"]))
            lines += [
                f"### #{e['id']:02d} — {e['name']} (`{e['slug']}`)",
                "",
                f"- **Sumilla / Summary:** {e['summary']}",
                f"- **Presets:** `{counts.get(e['id'], 0)}` audited factory presets",
                f"- **Best Instruments & Uses:** {', '.join(f'**{b}**' for b in e['bestFor'])}",
                f"- **Macros:** {macs}",
                "- **Key Features:**",
            ]
            for feat in e["features"]:
                lines.append(f"  - {feat}")
            lines.append("- **Limitations & Pairing Tips:**")
            for lim in e["limitations"]:
                lines.append(f"  - {lim}")
            lines.append("")

    out_path.write_text("\n".join(lines), encoding="utf-8")


def main() -> int:
    _, _, fx_list = parse_meta()
    engines = parse_engines()
    params = parse_params()
    presets = parse_presets(engines)
    write_markdown(engines, params, presets)
    write_engine_guide(engines, presets)
    write_json(engines, params, presets, fx_list)
    print(f"OK [gen_docs_catalog]: {len(engines)} engines, {len(params)} params, {len(presets)} presets, {len(fx_list)} fx")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
