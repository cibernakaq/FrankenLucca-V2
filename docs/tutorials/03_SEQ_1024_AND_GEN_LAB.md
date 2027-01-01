<!-- SPDX-License-Identifier: Apache-2.0 -->
# 03 — `SEQ 1024`, `micro_ticks` & `GEN LAB` (🎛️ Moderate)

Build evolving polymetric patterns without leaving the audio thread:

1. **Polymetric Track Lengths:** Set Track 0 to `16`, Track 1 to `11`, Track 2 to `7`, and Track 3 to `1024` steps — each track wraps independently.
2. **17 Conditional Triggers:** Assign `FILL`, `!FILL`, `PRE`, `!PRE`, `NEI`, `1ST`, or `1:2..4:4` to turn a 16-step loop into a 64-bar arrangement.
3. **Human Timing:** Offset any step by `micro_ticks` in `[-48..+48]` (pushed/laid-back hits), and dial global `swing` (`0..0.45`) with **Friberg–Sundström (2002)** tempo-dependent compression.
4. **Export & Play `.mid`:** Generate a full motif with `G3:GEN LAB`, export Standard MIDI File (Type 0/1), and loop it live inside the RT-safe SMF player.

---
**Navigation:** [← 02 — `TIDAL-DS` Dual-Scene](02_TIDAL_DS_DUAL_SCENE.md) | [Hub](INDEX.md) | [04 — DAW & RPi 5 SBC →](04_DAW_AND_SBC_RPI5.md)
