<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 02 — Generative Ambient (`WOTJA LIVE` + `TIDE/SWARM` + `MI-BEADS`)

**Level:** 🎛️ Moderate · **Signal Flow:** `LIVEGEN → ENG → TIDE/SWARM → FX → MASTER`

## Goal
Create a self-evolving ambient soundscape that never repeats identically, driven by Sprott chaotic attractors and Hurwitz golden-ratio LFOs.

## Recipe
1. **Texture Bed (`T1`):** Load **`#71 MI-BEADS`** (granular) or **`#29 TEXTURA`**. Set long AMP ENV (`A = 1.8 s`, `R = 3.6 s`).
2. **Organic Modulation (`LFO > TIDE 1-3` & `SWARM 8`):**
   - Route `FL_MOD_SRC_TIDE1` → `FILTER_CUTOFF` (`+24%`) for slow, non-periodic Sprott RK4 breathing.
   - Route `FL_MOD_SRC_TIDE2` → `PAN` (`±35%`).
   - Route `FL_MOD_SRC_SWARM` → `ENGINE_MORPH` (`+18%`) for anti-synchronous drift across 8 voices.
3. **Harmonic Rain (`T2`):** Load **`#66 MI-RINGS`** (sympathetic resonator). Drive it from **`SEQ > GENLAB 3`** using **`CNSTL`** or **`BOUNC`** in `LIVE` mode (`DENSITY 28%`, `SCALE: LYDIAN`).
4. **Live Gen (`WOTJA`):** Enable `LIVEGEN` with `FOLLOW` rules so `T2` stays harmonically locked to `T1` root changes.
5. **Space:** Send both tracks to `SEND 2` (`SHIMMER` + `FDN8` hall, decay `8.5 s`, low-cut `180 Hz`).

## Export & Share
Share the full generative ruleset via `flmix://` URI from `SAVE > EXPORT` or `DECK > WOTJA`.

---
**Navigation:** [← 01 — Acid / Techno](01_TECHNO_ACID_303.md) | [Cookbook Hub](INDEX.md) | [03 — Expressive Strings →](03_EXPRESSIVE_STRINGS.md)
