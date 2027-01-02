<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 — Design Guidelines (`16:10` Core Screen & Hardware Ergonomics)

Normative visual and ergonomic standard shared by **`libs/fl_ui_core`** (`960×600`, `Apache-2.0`) and **`FrankenLucca Studio Pro`** (`org.frankenlucca.studiopro`).

## 1. Two Surfaces, One Core Truth

| Surface | Target | Geometry | Primary Input |
|---|---|---|---|
| **Core Screen (`fl_ui_core`)** | `CLAP_EXT_GUI`, WASM `/demo/`, RPi 5 `DRM/KMS+GLES3`, center viewport of Studio Pro | Locked `16:10` (`960×600` logical px) | Touch + 12 physical encoders (`E1..E8`, `Q1..Q4`) |
| **Studio Pro Faceplate** | Landscape Android tablets (`>= 720 dp`, e.g. `OPD2514`) | Full-bleed non-scrolling Dual-Zone (`WS` + `DECK`) | Direct multi-touch, MPE ribbons, USB/BLE MIDI |

## 2. Zero-Scroll & Readability Laws

1. **Zero Vertical Scroll on Primary Performance Views:** `WS`, `DECK`, and all 9 `fl_ui_core` pages must fit 100% of their controls inside the active viewport at `1.0x` scale.
2. **Minimum Legible Sizes:** Core Display telemetry values `14..16 px` bold, labels `>= 9.5 px`; Android faceplate labels `>= 10 sp`, button text `>= 10.5 sp`. Zero clipping against divider lines or card edges.
3. **Unboxed Metallic Hardware Feel:** Prefer open OLED telemetry panels (`2×4` readout + underline bar) and 3D knurled metallic rotary caps (16 radial ribs, drop shadow, specular rim) over heavy nested boxes.
4. **High-Contrast Signal Colors:** Pair one warm accent (`amber`/`orange` for primary/tracks/analog) with one cool accent (`cyan`/`teal` for filter/mod/digital) on deep obsidian or daylight matte surfaces across all **14 synced themes**.
5. **Deterministic Feedback:** Every parameter drag shows live value text + ring angle, `JOIN` pickup displays a ghost target ring, and active modulation displays live ring offsets derived from `fl_core_get_mod_telemetry()`.

## 3. Core Display Page Grid (`960×600`)

| Band | `y` Range | Role |
|---|---:|---|
| **Top Status Bar** | `0..36` | Active track badge, 9 page tabs (`HOME..SYS`), BPM, voices, Slot `A/B`, `LUFS` & `TP` |
| **Open Telemetry Strip** | `40..130` | Left `2×4` active encoder bank (`x=12..662`, divider at `y=85`) + right 4-tile summary (`LVL`, `REL`, `FX MIX`, `MODE`) |
| **Main Page Canvas** | `136..548` | Interactive page content (3D Ring / Mixer, Bode XY, DAHDSR, `SMAT 40`, FX Rack, `SEQ 1024`, Browser, System) |
| **Footer Status Bar** | `554..600` | Active track pill, engine & preset name, page index (`PG x/9`) |

## 4. Accessibility & Stage Safety

- **`LIVE LOCK` Mode:** Hides destructive theme/layout actions on stage.
- **High-Contrast & Daylight Themes:** Maintain clear figure-ground contrast for both dark studio rooms and outdoor sunlit stages.
- **Hardware Coexistence:** Zero reliance on hover states; every action has a touch target `>= 32 px` logical (or `>= 36 dp` on Android) plus encoder parity.

## 5. Signal Flow & `WS` vs. `DECK` Separation Law

Every view, tab strip, `DECK` cockpit, and Core page must follow two combined ergonomic laws:
1. **Strict `WS` (Thin Hardware Stage Interface) vs. `DECK` (Flagship Deep Design & Composition Studio) Separation:** Top bars expose only `≡ CONTROLS` plus **two** surface switches (`WS` | `DECK`). Never clutter the top bar with redundant `SEQ`, `MOD`, `PRST`, or `NPU` tabs.
   - **`WS` Mode:** Strictly a thin hardware-emulation interface controlling `FrankenLucca V2` Core (`960×600` LCD + perimeter knobs, 11 independent group keys with repeated-press cycling, `< | ENG | >` engine selector, transport, `T1..T8`, `MUTATE` tap=mutate / long-press=Core page, play surface). Zero redundant Android-only deep-editing modals; 1:1 parity with RPi 5 SBC / dedicated hardware.
   - **`DECK` Mode:** Rich, visual flagship studio cockpit with interactive graphs, tactile editors, and specialized composition widgets (Dual Bode+FFT, Draw-EQ 16B, DAHDSR/MSEG-16, Tap-to-Map color-coded modulation with live rings, contextual motor editors, visual FX rack, `WORK/FORM` timeline, 8-ch mixer + BS.1770-4 mastering, NPU Hexagon Forge) while maintaining strict zero-DSP-in-Kotlin thin-host JNI boundaries over `fl_core_*` / `fl_seq_*`.
2. **Natural Acoustic Signal Flow Order:** Order `DECK` tabs left-to-right as:
   `1·SEQ/GEN` (`MIDI / ARP / SEQ / WORK / Wotja Rules`) → `2·OSC` (`ENGINE A+B / Keyzone`) → `3·FLT` (`ZDF 1–2`) → `4·ENV` (`AMP & ENVS`) → `5·MOD/NPU` (`LFO / SMAT / Motion / NPU`) → `6·FX` (`INS 1–3 & SENDS`) → `7·MIX/MST` (`T1–T8 / EQ / Comp / BS.1770-4 TP`).
