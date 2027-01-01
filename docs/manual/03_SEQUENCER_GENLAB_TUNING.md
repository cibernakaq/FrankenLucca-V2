# 03 — Sequencer, G3:GEN LAB, SMF `.mid` & Tuning

`libs/fl_seq` combines a **1024-step polymetric sequencer**, **17 conditional triggers**, an **8-mode Euclidean Arpeggiator (`FLA3`)**, the **Macro Arranger (`WORK/FORM`, `FLA2`)**, **25 generative algorithms (`G3:GEN LAB` + 9 solo-authored kernels)**, a **linear Standard MIDI File (`.mid`) player/exporter**, and **Scala `.scl` / `MTS-ESP` microtuning**—all zero-allocation on the audio thread.

## 1. 1024-Step Polymetric Sequencer (`FLS2` TLV v2)

- Each of the 4 sequencer tracks supports lengths from `1` to `1024` steps, independent clock multipliers/dividers (`1..16`), per-track mute/transpose, odd-step swing (`0–45%`), and micro-timing (`-48..+48` ticks).
- Every step carries **note, velocity, gate %, ratchet (`1..8`), probability (`0–100%`), parameter lock (`P-LOCK`)**, and **1 of 17 Trig Conditions**.
- Patterns serialize cleanly to CRC-32-protected **`FLS2` v2** TLV (`21 B` sparse records) while remaining backward-compatible with `FLS2` v1 (`20 B`).

## 2. Complete Reference: 17 Trig Conditions

| Condition | Fires When | Typical Musical Use |
|---|---|---|
| `ALWAYS` | Every pass | Core anchor kick, bass, or drone |
| `FILL` / `!FILL` | Global `FILL` button is active / inactive | Live snare rolls, build-ups, muting breaks |
| `PRE` / `!PRE` | Previous active step on same track fired / skipped | Call-and-response fills |
| `NEI` / `!NEI` | Neighbor track (`t-1`) last active step fired / skipped | Cross-track interlocking rhythms |
| `1ST` / `!1ST` | First loop pass only / passes 2+ | One-shot intro impacts vs. steady groove |
| `1:2` / `2:2` | Odd / even loop passes | Alternating snare accents every 2 bars |
| `1:3` / `2:3` / `3:3` | Loop 1, 2, or 3 of every 3 | Polyrhythmic 3-bar turnaround |
| `1:4` / `2:4` / `4:4` | Loop 1, 2, or 4 of every 4 | Rare crash cymbal or melodic coda |

## 3. `G3:GEN LAB` Generative Algorithms

Generate instant musical patterns per track or as a harmonized 4-track ensemble with deterministic seeds:
- **Rhythm:** `Aksak`, `FL-PAT v2` (Euclidean Bjorklund), `Symbolic Groove`, `Polyrhythm`.
- **Harmony & Counterpoint:** `Canon` (invert/retrograde/transpose), `ChordCond`, `Tonnetz Macro` (Neo-Riemannian `P/L/R` walks).
- **Frontier & Algorithmic:** `Markov` (order 1/2), `L-System` (depth `1..6`), `Frontier Chaos` (logistic map).
- **Non-Destructive Editors:** `ROTATE`, `INVERT`, `RETROGRADE`, `DENSITY`, `HUMANIZE`, `MUTATE`, and `QUANTIZE_SCALE`.

## 4. Linear `.mid` (SMF Type 0/1) Player & Exporter

- Load standard **Type 0** or **Type 1** `.mid` files up to `65,536` events with full VLQ validation, running status, tempo-map meta events (`0xFF 0x51`), Note On/Off, CC1 (Mod Wheel), CC123 (Panic), Pitch Bend, and Channel Pressure.
- Playback runs lock-free and zero-malloc with **loop**, **seek (seconds)**, and **tempo scale (`0.25×..4.0×`)**.
- Export any `fl_seq_t` pattern as a valid Type 1 `.mid` file via `fl_midi_export_seq()`.

## 5. `FLM2` Meta-Presets & Microtuning

- **`FLM2` Bundles:** Package an entire core sound (`FLV2` TLV) plus its sequencer pattern (`FLS2` v2 TLV) and CRC-32 checksum into one instant kit. **16 curated factory Meta-Presets** ship ready to play (including `Terrain Pulse Kit`, `Supersaw Anthem Seq`, `Sitar Jawari Raga`, and `ChordMem Deep House`).
- **Microtuning:** Switch instantly across 7 built-in temperaments (`12-TET`, `Just 5-Limit`, `Pythagorean`, `19-TET`, `24-TET`, `31-TET`, `Bohlen-Pierce`), import custom **Scala `.scl`** scales, or slave to **`MTS-ESP`** (`0BSD`).

## 6. Clean-Room Macro Arranger (`WORK/FORM`) & 30-Mode Arpeggiator

- **`fl_macro_arranger` (`FLA2` TLV):** Compose multi-section song forms (`ABA`, `Verse-Chorus`, `Rondo`, `Prog Build`) with per-section bars, time signature (`Aksak`/odd meters), tempo ramps, tension curves, auto-fills, and direct export to `1024`-step `fl_seq_t` or Type 1 SMF `.mid`.
- **`fl_arp` (`FLA3 v2` TLV):** 30 arpeggiator modes with Strum, Humanize, Octave Spread, Bjorklund Euclidean masks, ratchets (`1..4`), latch, 12 Chord Memory modes, and Friberg swing.

## 7. Wotja-Inspired Live Generative Engine (`fl_live_gen`, `FLMX` / `flmix://`)

- **Global Mix Rules (`fl_gen_rules.c`):** Root pitch class, scale, Markov `next_note_weights[12]`, `avoid_pc_mask`, Tonnetz `P/L/R` voice-leading, `evolve_drift`, and deterministic `seed_lock` (`xorshift64*`).
- **Voice Roles & Archetypes (`fl_live_gen.c`):** `FREE`, `FOLLOW_PITCH`, `FOLLOW_CHORD`, `FOLLOW_RHYTHM` paired with `PATTERN`, `AMBIENT`, `DRONE`, `RHYTHMIC`, and loop-then-mutate `REPEATER` across 8 bar-quantized scenes.
- **Text-to-Music & Cut-Up (`fl_text_seed.c`):** Deterministically converts ASCII/UTF-8 phrases into melodic/rhythmic patterns with optional Burroughs/Eno word permutation.
- **Shareable Seed URIs (`fl_live_gen_tlv.c`):** Exports the complete live generative state into a compact `144 B` CRC-32-verified `FLMX` TLV encoded as a `flmix://<base64url>` URI.

## Try This Right Now

1. Load factory Meta-Preset **`#5 Sitar Jawari Raga`** in the WASM `/demo/` or Studio Pro.
2. Press **Play Seq** and toggle **FILL** to hear conditional accents enter dynamically.
3. Switch tuning to **Just 5-Limit** (`A4 = 440 Hz`) and compare the sympathetic ring.

---
**Navigation:** [← Prev: 02 — Synthesis & Master ZDF](02_SYNTHESIS_AND_ZDF.md) | [Hub](INDEX.md) | [Next: 04 — Studio Pro & On-Device NPU →](04_STUDIO_PRO_AND_NPU.md)
