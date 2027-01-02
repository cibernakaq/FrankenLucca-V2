<!-- SPDX-License-Identifier: Apache-2.0 -->
# Cookbook 12 — Live Stage Rig (`WS` Fullscreen, Setlists, Launchkey & RPi5 SBC)

**Level:** 🌱 Simple → 🚀 Complex · **Signal Flow:** `SETLIST → WS / LAUNCHKEY / RPi5 → TP LIMITER`

## Goal
Lock down a rock-solid, zero-distraction live performance rig on Android tablet or dedicated Raspberry Pi 5 hardware.

## Recipe
1. **Fullscreen `WS` Mode:** Switch top bar to **`WS`**. Android system bars hide automatically (Immersive Mode), maximizing `960×600` Core LCD readability (`Dusk Slate` theme) and pad ergonomics.
2. **Build a Setlist (`PRESETS > SETLISTS`):** Save ordered performance patches using `NamedSetlistStore`; step instantly between songs with `PREV / NEXT` (Seamless Sound Switching keeps tails alive).
3. **Hardware Controller Sync:** Plug in a **Novation Launchkey MK4** (or any of the 8 profiles). `LaunchkeyDawFeedback` pushes real RGB track/pad states and transport LEDs back to the hardware.
4. **Safety Locks:** Engage **`LIVE LOCK`** to prevent accidental preset wipes, verify `VuHealthPill` stays green (`TP <= -1.0 dBTP`), and keep `RST` handy to snap any tweaked patch back to its clean baseline.
5. **Dedicated RPi 5 / CM5 Panel:** Flash `apps/sbc_host` (`CONFIG_PREEMPT_RT`, `SCHED_FIFO 95`, ALSA 64f, `DRM/KMS+GLES3`). The exact same **112 Core Display pages** run natively with 12 physical rotary encoders (`E1..E8` + `Q1..Q4`).

---
**Navigation:** [← 11 — Macro Composition](11_MACRO_ARRANGER_AND_ARCHITECT.md) | [Cookbook Hub](INDEX.md)
