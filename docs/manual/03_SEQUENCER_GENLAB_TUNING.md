# 03 — Sequencer, G3:GEN LAB & Microtuning

[← Synthesis & ZDF](02_SYNTHESIS_AND_ZDF.md) | [Hub](INDEX.md) | [Next: Studio Pro & NPU →](04_STUDIO_PRO_AND_NPU.md)

**FrankenLucca V2** includes a sample-accurate real-time sequencer (`libs/fl_seq`), deterministic generative suite (**G3:GEN LAB**), sparse **FLS2** TLV persistence, and per-instance microtuning.

## 1024-Step × 4-Track Polymetric Sequencer

- **Independent track lengths:** Set each track anywhere from `1` to `1024` steps for evolving polymetric cycles.
- **Clock multipliers & dividers:** Run individual tracks at `1:1`, `2:1`, `1:2`, `3:2`, or `4:3` ratios against the global BPM (`20..300`).
- **Per-step expression:** Toggle steps, adjust velocity, gate length, **ratchets (`1..8`)**, deterministic probability, and parameter locks.
- **FLS2 persistence:** Compact sparse little-endian TLV with IEEE CRC-32 validation—only active steps are serialized.

## G3:GEN LAB Generative Algorithms

Every generator is **seed-deterministic** (`xoshiro128+` per instance), so identical seeds reproduce identical musical patterns everywhere.

| Category | Algorithms | Musical Role |
|---|---|---|
| **Rhythm** | `Aksak`, `FL-PAT v2` (Bjorklund Euclidean), `Symbolic Groove`, `Polyrhythm` | Asymmetric meters, Euclidean pulse spreads, swing grooves |
| **Harmony** | `Canon`, `ChordCond`, **Neo-Riemannian / Tonnetz (`P`/`L`/`R`)** | Imitative voices, functional chords, hexatonic/octatonic progressions up to 1024 steps |
| **Frontier** | `Markov` (1st/2nd order), bounded `L-System` (DOL), `Chaos` (logistic attractor + p-locks) | Evolving motifs, fractal phrase growth, organic modulation locks |

### Non-Destructive Editor (`gen_editor`)

Transform the selected track immediately without destroying your seed workflow:
- `ROTATE`, `INVERT`, `RETROGRADE`, `DENSITY`, `HUMANIZE`, `MUTATE`, `QUANTIZE_SCALE`.

## Per-Instance Microtuning

- **7 built-in temperaments:** `12-TET`, `Just 5-Limit`, `Pythagorean`, `19-TET`, `24-TET`, `31-TET`, and `Bohlen-Pierce`.
- **Scala `.scl` parser:** Zero-`malloc` parser supporting cents and ratio intervals (e.g., Slendro 5, Pelog 7, or your own custom scale).
- **MTS-ESP (`0BSD`) client:** Optional runtime dynamic loader for live master tuning tables across your DAW.

## Try This Right Now

1. Open **Seq & Gen**, pick **Tonnetz**, and tap **Generate Ensemble** to populate all 4 tracks with a `P`/`L`/`R` harmonic loop.
2. Select Track 1, switch to **FL-PAT v2**, and tap **Rotate** or **Quantize Scale**.
3. Paste a Scala `.scl` tuning (such as `Slendro 5`) and tap **Apply .scl**, then hit **Play**!

[← Synthesis & ZDF](02_SYNTHESIS_AND_ZDF.md) | [Hub](INDEX.md) | [Next: Studio Pro & NPU →](04_STUDIO_PRO_AND_NPU.md)
