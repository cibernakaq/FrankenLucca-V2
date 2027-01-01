<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 — Envelope, LFO, Filter & FX Academic Audit

> Clean-room verification of `libs/fl_dsp/` and `libs/fl_fx/` against peer-reviewed literature (`Apache-2.0`, zero globals, zero RT allocations).

---

## 1. Envelopes (`libs/fl_dsp/src/fl_env.c`)

- **Model:** Analog RC capacitor-charge DADSR (`DELAY → ATTACK → DECAY → SUSTAIN → RELEASE → IDLE`) plus click-free `3.0 ms` linear voice-steal fade (`FL_ENV_STEAL`).
- **Equation:** $\alpha = 1 - \exp\!\left(-\frac{\ln(1 + 1/\varepsilon)}{T_{\text{ms}} \cdot 10^{-3} \cdot f_s}\right)$ with overshoot target $\varepsilon = 0.001$ so stages reach `1.0` / `sustain` / `0.0` in finite exact time independent of $f_s$.
- **References:**
  1. B. Hutchins, *Electronotes* (RC exponential envelope generators).
  2. U. Zölzer, *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011.
- **Wave 5 Upgrade Queue:** Optional Hold stage (`DAHDSR`) and exponential/logarithmic curve shaping (`curve = 0` default preserves all `1,184` presets identically).

---

## 2. LFOs (`libs/fl_dsp/src/fl_lfo.c`)

- **Model:** Double-precision phase accumulator (`[0, 1)`) supporting `SINE`, `TRI`, `SAW_UP`, `SAW_DOWN`, `SQUARE`, and deterministic per-instance `xorshift32` Sample-and-Hold (`SH`), with bipolar/unipolar output mode.
- **Stability & Determinism:** Nyquist-clamped increment `rate_hz / sr <= 0.5`, non-finite guard returning `0.0f`, zero shared PRNG globals.
- **Wave 5 Upgrade Queue:** Optional BPM sync divisions (`1/64..8 bars`), `SWARM` (multi-phase drifting sine ensemble), and `TIDE` (asymmetric skewed wave).

---

## 3. Standalone ZDF Filters (`libs/fl_dsp/src/fl_zdf_filter.c`)

- **Topologies:** TPT SVF (LP/BP/HP/Notch), Oberheim SEM continuous morph, 4-pole Transistor Ladder (`NR2` Newton–Raphson with analytic Jacobian $J \ge 1$), TB-303 Diode Ladder, and Korg-35 / MS-20 Sallen-Key (LP/HP).
- **References:**
  1. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018.
  2. S. D'Angelo and V. Välimäki, *IEEE/ACM TASLP*, vol. 22, no. 12, pp. 1873–1883, Dec. 2014.
- **Critiques & Guards:** Cutoff clamped to `[20 Hz, 0.45 f_s]`, bilinear prewarp `g = tan(pi * fc / fs)`, denormal flush + finite reset on every sample path.

---

## 4. Stereo FX Rack (`libs/fl_fx/src/`)

| ID | Processor | File | Reference | `FS`-Invariance & Stability |
|---:|---|---|---|---|
| 0 | `Bypass` | `fl_fx_rack.c` | — | Zero CPU overhead when `mix == 0` |
| 1 | `DISPR` | `fl_fx_dispr.c` | Välimäki, Abel & Smith (*JAES* 2009); Abel & Berners (*DAFx-06*) | Cascaded 2nd-order allpass, pole radius $r \in [0.25, 0.94]$, 3 ms coefficient slew |
| 2 | `DYNEQ` | `fl_fx_dyneq.c` | Bristow-Johnson (2005); Giannoulis et al. (*JAES* 2012) | 8-band SIMD dynamic peaking EQ, 6 ms atk / 65 ms rel, inactive bypass |
| 3 | `TUBE RACK` | `fl_fx_tube_rack.c` | Parker et al. (*DAFx-16* ADAA1); Bilbao et al. (*IEEE SPL* 2017 ADAA2); Koren (1996) | 5 topologies, `double` ADAA1/ADAA2 w/ midpoint fallback, exact DC cancellation, rail sag |
| 4 | `FEM 3D` | `fl_fx_fem3d.c` | O'Brien et al. (*SCA* 2002); Bilbao (2009) | 6×16 eigenmode banks, 4-wide SIMD, $r \le 0.9999$, Nyquist pruning |
| 5 | `SPFRZ` | `fl_fx_spfrz.c` | Puckette (*Theory & Technique*, 2007) | 16-band log filterbank freeze + sinusoidal resynthesis, 1-pole DC blocker |
| 6 | `HTUNE` | `fl_fx_htune.c` | de Cheveigné & Kawahara (*JASA* 2002 YIN) | CMND F0 estimator, 12-bit scale mask, dual-tap crossfaded shifter clamped `[0.5, 2.0]` |
| 7 | `AMBI-VBAP` | `fl_fx_ambi_vbap.c` | Pulkki (*JAES* 1997); Schörkhuber et al. (*DAGA* 2018 MagLS) | ACN/SN3D FOA/HOA2, 1.5 kHz MagLS crossover + ITD, unit-norm VBAP |
| 8 | `FDN8 REV` | `fl_fx_fdn8.c` | Jot & Chaigne (*AES* 1991); Smith (*PASP* 2010) | 8-line coprime Householder FDN ($I - \frac{2}{8}\mathbf{1}\mathbf{1}^T$), 1-pole HF damping, modulated taps, `tanh` passive guard |
| 9 | `BBD MOD` | `fl_fx_mod_bbd.c` | Dattorro (*JAES* 1997); Smith (*PASP* 2010) | 3-mode Chorus / Flanger / 6-stage Allpass Phaser, quadrature LFO, bounded feedback |
| 10 | `TAPE DLY` | `fl_fx_delay.c` | Chow (*DAFx-19*); Zölzer (*DAFX* 2011) | Q15 stereo ping-pong tape ring (`64 KB`), wow modulation, 1-pole tone, `tanh` saturation |
| 11 | `OTT3B` | `fl_fx_ott.c` | Giannoulis et al. (*JAES* 2012) | 3-band upward + downward multiband compressor (`160 Hz / 2.6 kHz`), clamped gain `[0.15, 3.8]` |
| 12 | `UPOLS CNV` | `fl_fx_conv.c` | Gardner (*JAES* 1995); Wefers (2015) | Zero-RT-malloc 256-tap stereo convolution across 4 procedural room/plate/spring/hall IRs |
| Master | `EBU R128 4× TP` | `fl_fx_ebur128.c` + `fl_fx_limiter.c` | ITU-R BS.1770-4 (2015) | Double-precision K-weighting, dual-gate LUFS, 49-tap 4× FIR true-peak meter & limiter |

- **Rack Output Guard:** Every active effect clamps non-finite values to `0.0f` and bounds peaks to `[-2.0, +2.0]` ahead of the master BS.1770-4 True-Peak limiter.
- **Memory Guard:** Effects `8..12` share a `union fl_fx_studio_mem` (~64 KB) per rack/insert slot, re-zeroed on `active_type` transitions (zero heap allocation in RT).
