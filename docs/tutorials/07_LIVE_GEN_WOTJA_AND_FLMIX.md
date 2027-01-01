<!-- SPDX-License-Identifier: Apache-2.0 -->
# Tutorial 07 — Live Generative Music, Text Seed & `flmix://`

Create evolving, self-sustaining ambient beds, polyrhythmic grooves, and shareable seed URIs directly inside **FrankenLucca V2** (`libs/fl_seq/fl_live_gen.h`) — portable across Core Display (`960×600`), Studio Pro, DAW plugins, ARM64 SBCs, and the browser `/demo/`.

**Time:** ~8 minutes · **Level:** 🎛️ Moderate

## 1. Open the Core-First `LIVE` Subpage

All live generative logic runs inside the portable C11 core:

1. Press **`SEQ`** on the hardware panel or Studio Pro strip.
2. Select **`LIVE`** in the **`PAT | WORK | LIVE`** sub-view selector.
3. Choose one of 8 bar-quantized scenes (**`S1..S8`**) to queue mutes, density, root, scale, and evolution drift.

| Control | Role | Encoder |
|---|---|---|
| **Scenes `S1..S8`** | Bar-quantized scene snapshots with mute & density overrides | `E1` |
| **Drift (`0–100%`)** | Controls how strongly each bar mutates pitch/rhythm | `E2` |
| **Seed Lock** | Freezes the active musical state so drift pauses safely | `E3` |
| **Text Seed / Cut-Up** | Maps short phrases (`≤ 128` chars) into deterministic riffs | `E4` |
| **Apply Scene** | Immediately evaluates FOLLOW rules and updates `T1–T8` | Tap |

## 2. Inter-Track `FOLLOW` Roles & Archetypes

Each track (`T1–T8`) carries a **Role** and a **Voice Archetype**:

- **Roles:** `FREE`, `FOLLOW_PITCH` (contrapuntal delay + diatonic offset), `FOLLOW_CHORD` (locks to leader harmony), `FOLLOW_RHYTHM` (mirrors leader triggers).
- **Archetypes:** `PATTERN`, `AMBIENT`, `DRONE`, `RHYTHMIC`, and `REPEATER` (holds a motif for `1..16` bars, then mutates by `mutate_pct`).

> **Tip:** Set `T1` to `FREE` + `PATTERN` as your harmonic anchor, `T2` to `FOLLOW_CHORD` + `DRONE`, and `T3` to `FOLLOW_PITCH` + `REPEATER` with `step_delay = 2`. You get cohesive polyphony with zero manual step entry.

## 3. Try This Right Now: Text-to-Music & `flmix://`

1. In **`LIVE`** (or in the WebAssembly **`/demo/`** Live Gen bar), enter a phrase such as `neon horizon pulse`.
2. Toggle **`Cut-Up`** to permute word order deterministically with the active seed before vowels shape melodic contour and consonants drive accents.
3. Click **`Text Seed`** to write the motif to Track 1.
4. Click **`Copy flmix://`** to export a compact (`144 B` CRC-32 `FLMX` Base64URL) URI — paste it on another machine, SBC, or browser tab and click **`Load flmix://`** to recall the exact generative ecosystem.

---
**Navigation:** [← 06 — `ROMPLER-SF` & FX Sends](06_ROMPLER_SF2_AND_31_FX_SENDS.md) | [Tutorials Hub](INDEX.md) | [08 — Motion Lanes, `FL-AUTO` & NPU →](08_MOTION_LANES_FLAUTO_AND_NPU.md)
