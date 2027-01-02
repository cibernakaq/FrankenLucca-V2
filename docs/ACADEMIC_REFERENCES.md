<!-- SPDX-License-Identifier: Apache-2.0 -->
# Academic References & Mathematical Verification (`FrankenLucca V2`)

This document records the peer-reviewed literature, governing equations, discretization choices, numerical stability guards, and known limitations for every DSP algorithm and fast-math kernel introduced in `FrankenLucca V2`.

---

## 1. PolyBLEP Band-Limited Oscillator (`libs/fl_dsp/src/fl_polyblep.c`)

### Primary Citations
1. V. Välimäki and A. Huovilainen, "Antialiasing Oscillators in Subtractive Synthesis," *IEEE Signal Processing Magazine*, vol. 24, no. 2, pp. 116–125, Mar. 2007.
2. V. Välimäki, J. Pekonen, and J. Nam, "Perceptually Informed Synthesis of Bandlimited Classical Waveforms Using Integrated Polynomial Interpolation," *J. Acoust. Soc. Am. (JASA)*, vol. 131, no. 1, pp. 974–986, Jan. 2012.

### Governing Equations & Equation-to-Code Correspondence
- **Normalized phase & `FS` invariance:**
  Phase $t \in [0, 1)$ is stored in `double` (`osc->phase`) to preserve pitch accuracy at low frequencies and high sample rates up to `384 kHz`.
  The phase increment is clamped strictly at Nyquist:
  $$dt = \mathrm{clamp}\!\left(\frac{f_0}{f_s},\; 0.0,\; 0.5\right)$$
  Non-finite frequencies map to `0.0`.

- **2-point, 2nd-order PolyBLEP residual $p(t, dt)$:**
  When $dt > 0$:
  $$p(t, dt) = \begin{cases}
  2x - x^2 - 1, & t < dt,\quad x = \dfrac{t}{dt} \\[6pt]
  x^2 + 2x + 1, & t > 1 - dt,\quad x = \dfrac{t - 1}{dt} \\[6pt]
  0, & \text{otherwise}
  \end{cases}$$
  When $dt = 0$, $p(t, dt) = 0$.

- **Sine:**
  $$y_{\text{sine}}(t) = \sin(2\pi t)$$

- **Rising Sawtooth (discontinuity of $+2$ at wrap $t = 0$):**
  $$y_{\text{saw}}(t) = (2t - 1) - p(t, dt)$$

- **Zero-DC Variable-Width Pulse:**
  With duty cycle $w = \mathrm{clamp}(\text{pw}, 0.05, 0.95)$ and wrapped falling-edge phase $t_2 = t - w - \lfloor t - w \rfloor \in [0, 1)$:
  $$y_{\text{pulse}}(t) = s(t) + p(t, dt) - p(t_2, dt) - (2w - 1)$$
  where $s(t) = +1$ for $t < w$ and $-1$ otherwise.
  - Rising edge at $t = 0$ contributes $+p(t, dt)$ (step from $-1$ to $+1$).
  - Falling edge at $t = w$ contributes $-p(t_2, dt)$ (step from $+1$ to $-1$).
  - Subtracting $(2w - 1)$ removes the exact theoretical DC mean $w(+1) + (1 - w)(-1) = 2w - 1$ for any duty cycle $w$.

### Stability, Critique & Deviations
- All outputs are guarded with `isfinite()`; non-finite values return `0.0f`.
- **Published critique / known limitation:** The 2-point quadratic PolyBLEP residual achieves ~12 dB/oct alias suppression near Nyquist and exhibits slight passband droop at very high $f_0 / f_s$ ratios (Välimäki et al., 2012). This is intentional and sufficient for the Sprint 0.1 smoke engine; Fase 1 flagship subtractive engines (`VA PRO`, `HYPER8`) will employ higher-order PolyBLEP/DPW residuals or oversampled rendering.

---

## 2. SIMD Fast-Math Approximations (`libs/fl_simd/include/fl_v2/fl_simd.h`)

### Primary Citations
1. W. J. Cody and W. Waite, *Software Manual for the Elementary Functions*, Prentice-Hall, 1980.
2. J.-M. Muller, *Elementary Functions: Algorithms and Implementation*, 3rd ed., Birkhäuser, 2016.
3. G. A. Baker Jr. and P. Graves-Morris, *Padé Approximants*, 2nd ed., Cambridge University Press, 1996.

### Approximations & Accuracy Targets
- **`fl_vexp_4` (natural exponential $e^x$):**
  Uses Cody–Waite range reduction with split constant $\ln 2 \approx c_{\text{hi}} + c_{\text{lo}}$ (`0.693145752f + 1.42860677e-6f`):
  $$n = \left\lfloor x \log_2 e + 0.5 \right\rfloor, \qquad r = (x - n c_{\text{hi}}) - n c_{\text{lo}}, \qquad e^x \approx 2^{\,n + r \log_2 e}$$
  Input is clamped to $[-87.3, 88.7]$; inputs below $-87.3$ return exact `0.0f`. Relative error $< 10^{-5}$ over the valid float32 normal range.
- **`fl_vexp2_4` (base-2 exponential $2^x$):**
  Splits $x = n + f$ with $n = \lfloor x + 0.5 \rfloor$, $f \in [-0.5, 0.5]$, evaluates a degree-6 minimax polynomial in $f$ via Horner's scheme, and injects exponent $n$ directly into IEEE-754 biased exponent bits (via `memcpy` in the scalar fallback to avoid strict-aliasing UB). Inputs below $-126.0$ underflow cleanly to `0.0f`. Relative error $< 10^{-6}$ on $[-125, 126]$.
- **`fl_vsin_turns4` ($\sin(2\pi \phi)$):**
  Reduces phase $\phi$ in turns to $x = 2\pi (\phi - \lfloor \phi + 0.5 \rfloor) \in [-\pi, \pi]$, then evaluates a degree-13 odd minimax polynomial in $x$ using Horner's scheme in $x^2$. Max absolute error $< 10^{-6}$ over $[-0.5, 0.5]$ turns.
- **`fl_vfast_tanh4` (hyperbolic tangent):**
  Clamped $[5/4]$ Padé rational approximant:
  $$\tanh(x) \approx \frac{x\,(945 + 105 x^2 + x^4)}{945 + 420 x^2 + 15 x^4}$$
  with $x$ clamped to $[-4.5, 4.5]$ and output clamped to $[-1.0, 1.0]$. Max absolute error $< 2 \times 10^{-3}$ on $[-4.5, 4.5]$, exact $\pm 1.0$ outside.
- **`fl_vrsqrt4` (reciprocal square root $1/\sqrt{x}$, $x > 0$):**
  Hardware reciprocal square root estimate refined by 2 Newton–Raphson iterations $y_{k+1} = y_k (1.5 - 0.5 x y_k^2)$ (or `vrsqrtsq_f32` on NEON). Relative error $< 10^{-5}$ for positive normal inputs.
- **Denormal handling (`fl_audio_ftz_enter` / `fl_audio_ftz_leave`):**
  Enables `FPCR.FZ` (bit 24) on AArch64 and `MXCSR.FTZ | MXCSR.DAZ` (`0x8040`) on x86/x64 SSE2, saving and restoring the caller's FP control register to maintain strict audio-thread isolation.

---

## 3. DADSR & MSEG Envelopes (`libs/fl_dsp/src/fl_env.c`)

### Primary Citations
1. W. C. Pirkle, *Designing Software Synthesizer Plugins in C++*, 2nd ed., Focal Press / Routledge, 2021 (analog-modeled exponential RC envelope discretization with target overshoot).
2. U. Zölzer (ed.), *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011.

### Governing Equations
- **Target-overshoot exponential RC segments (`FL_ENV_ATTACK`, `FL_ENV_DECAY`, `FL_ENV_RELEASE`):**
  For segment time $T$ (seconds) and overshoot ratio $\varepsilon = 10^{-3}$ ($-60\text{ dB}$ settling threshold):
  $$\alpha = 1 - \exp\!\left(-\frac{\ln(1 + 1/\varepsilon)}{T\,f_s}\right)$$
  $$y[n] = y[n-1] + \alpha\,(y_{\text{target}} - y[n-1])$$
  - Attack: $y_{\text{target}} = 1 + \varepsilon$, transitions to `DECAY` when $y \ge 1.0$.
  - Decay: $y_{\text{target}} = S - \varepsilon$, transitions to `SUSTAIN` when $y \le S + 10^{-5}$.
  - Release: $y_{\text{target}} = -\varepsilon$, transitions to `IDLE` ($y = 0$) when $y \le 10^{-5}$.
  - `FS`-invariant across `8 kHz`–`384 kHz`. Retriggering from `gate_on` ramps cleanly from the current level (zero reset click).
- **Click-free steal fade (`FL_ENV_STEAL`):**
  Linear ramp to `0.0` over `3.0 ms` ($\Delta = y_{\text{cur}} / \max(1, 0.003 f_s)$).
- **MSEG piecewise power-curve segments:**
  With normalized segment progress $u \in [0, 1]$ and curvature exponent $\gamma = 2^c$ ($c \in [-4, 4]$):
  $$y(u) = y_0 + (y_1 - y_0)\,u^{\gamma}$$

---

## 4. LFO & Sample-and-Hold PRNG (`libs/fl_dsp/src/fl_lfo.c`)

### Primary Citations
1. G. Marsaglia, "Xorshift RNGs," *Journal of Statistical Software*, vol. 8, no. 14, pp. 1–6, 2003.

### Governing Equations
- Phase accumulator in normalized turns $t \in [0, 1)$ with `FS`-invariant increment $dt = \mathrm{clamp}(f / f_s, 0.0, 0.5)$.
- Per-instance deterministic 32-bit `xorshift32` state (triples `13, 17, 5`, zero mutable process globals) stepped on every phase wrap for Sample & Hold. Non-zero default seed `0x9E3779B9u` prevents the zero fixed point.
- Unipolar mapping: $y_{\text{uni}} = 0.5\,(y_{\text{bi}} + 1.0)$.

---

## 5. Equal-Power Stereo Panning (`libs/fl_core/src/fl_voice_mgr.c`)

### Primary Citations
1. M. A. Gerzon, "Panpot Laws for Multispeaker Stereo," *92nd AES Convention*, Preprint 3309, Mar. 1992.

### Governing Equations
- For pan position $p \in [-1, 1]$ and angle $\theta = \frac{\pi}{4}(p + 1) \in [0, \pi/2]$:
  $$g_L = \cos(\theta), \qquad g_R = \sin(\theta), \qquad g_L^2 + g_R^2 = 1$$
  Preserves constant acoustic power across the stereo field (center $p = 0 \Rightarrow g_L = g_R = \frac{\sqrt{2}}{2} \approx -3.01\text{ dB}$).

---

## 6. ADAA1 / ADAA2, PolyBLAMP & 2× HIIR Oversampling (`libs/fl_dsp/include/fl_v2/fl_orig_math.h`)

### Primary Citations
1. J. D. Parker, V. Zavalishin, and E. Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution," *Proc. DAFx-16*, Brno, pp. 137–144, Sept. 2016.
2. F. Esqueda, V. Välimäki, and S. Bilbao, "Rounding Corners with BLAMP," *Proc. DAFx-16*, Brno, pp. 121–128, Sept. 2016.
3. L. de Soras, *HIIR: Oversampling and Hilbert Transform Library* (polyphase allpass halfband elliptic filter coefficients; tbw = 0.08, −63.82 dB stopband).

### Governing Equations & Stability Guards
- **ADAA1:** $y[n] = \dfrac{F_1(x[n]) - F_1(x[n-1])}{x[n] - x[n-1]}$ with ill-conditioning fallback $f\!\left(\frac{x[n]+x[n-1]}{2}\right)$ when $|\Delta x| < \epsilon$.
- **ADAA2:** Second-order divided difference of $F_2(x)$ evaluated in `double` with 3-difference guard falling back to ADAA1/midpoint (zero catastrophic cancellation).
- **PolyBLAMP triangle:** Cubic residual $\frac{4}{3} dt (1 - d/dt)^3$ applied at slope discontinuities $p \in \{0, 0.5\}$.
- **IEEE-754 strict-aliasing safety:** `flm_exp_d` injects exponent bits using `memcpy` (zero `union` type-punning UB).

---

## 7. NR2 Nonlinear ZDF Filters & Matched Biquads (`libs/fl_dsp/include/fl_v2/fl_orig_wdf.h`)

### Primary Citations
1. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018.
2. M. Vicanek, "Matched One-Pole and Two-Pole Digital Filters," 2016.
3. S. J. Orfanidis, "Digital Parametric Equalizer Design with Prescribed Nyquist-Frequency Gain," *J. Audio Eng. Soc.*, vol. 45, no. 6, pp. 444–455, 1997.

### Governing Equations
- TPT trapezoidal integrators ($g = \tan(\pi f_c / f_s)$, $G = g / (1+g)$) coupled with 2-iteration Newton–Raphson (`NR2`) and analytic Jacobians for 4-pole Transistor Ladder, TB-303 Diode Ladder, Korg-35 Sallen-Key (LP/HP), and Oberheim SEM SVF.
- Zero-DC asymmetric saturation $f(x) = (\tanh(x+b) - \tanh(b)) / (1 - \tanh^2(b))$ preserves small-signal gain $f'(0) = 1$ and resonance threshold across bias sweeps.

---

## 8. Bilbao SAV Collision & LuGre Friction (`COLLIDE-NL`)

### Primary Citations
1. S. Bilbao, A. Torin, and V. Chatziioannou, "Numerical Modeling of Collisions in Musical Instruments," *Acta Acustica united with Acustica*, vol. 101, pp. 155–173, 2015.
2. C. Canudas de Wit, H. Olsson, K. J. Åström, and P. Lischinsky, "A New Model for Control of Systems with Friction," *IEEE Trans. Automatic Control*, vol. 40, no. 3, pp. 419–425, 1995.

### Governing Equations
- Energy-passive Scalar Auxiliary Variable (`SAV`) discretization of cubic Duffing spring ($V(d) = \frac{1}{4} k_3 d^4$) and one-sided Hertzian collision ($\frac{1}{3} K_c [d - g]_+^3$) coupled between two modal resonators (Body A: 6 modes, Body B: 4 modes) via 4-lane SIMD predictors/correctors.
- Optional LuGre bristle friction state $z$ for stick-slip excitation (`STK_SLP` topology).

---

## 9. Objective Audio Quality Gates (`tests/test_audio_quality_gate.c`)

### Primary Citations
1. ITU-R Recommendation BS.1770-4, "Algorithms to measure audio programme loudness and true-peak audio level," Oct. 2015.
2. S. B. Davis and P. Mermelstein, "Comparison of Parametric Representations for Monosyllabic Word Recognition in Continuously Spoken Sentences," *IEEE Trans. ASSP*, vol. 28, no. 4, pp. 357–366, Aug. 1980 (20-dim MFCC via Hann-windowed FFT, 26-band triangular Mel filterbank, log energy, DCT-II).
3. F. J. Harris, "On the Use of Windows for Harmonic Analysis with the Discrete Fourier Transform," *Proc. IEEE*, vol. 66, no. 1, pp. 51–83, Jan. 1978 (4-term Blackman–Harris window for SFDR aliasing measurement).

---

## 10. Spectral Morphing, PADsynth & Real 256-pt IFFT (`VITALIS`)

### Primary Citations
1. N. O. Paul, "PADsynth Algorithm," *ZynAddSubFX Technical Documentation*, 2005.
2. J. W. Cooley and J. W. Tukey, "An Algorithm for the Machine Calculation of Complex Fourier Series," *Math. Comp.*, vol. 19, no. 90, pp. 297–301, Apr. 1965.
3. F. Esqueda, V. Välimäki, and S. Bilbao, "Rounding Corners with BLAMP," *Proc. DAFx-16*, Brno, pp. 121–128, Sept. 2016.

### Governing Equations & Stability Guards
- **256-pt real IFFT via 128-pt complex radix-2 IFFT:** Hermite-packed spectrum bins $k \in [1, 127]$ with DC bin $0$ forced to zero, transformed via precomputed twiddle tables (`FL_VTL_TWID_COS/SIN[128]`) and 7-bit bit-reversal permutation.
- **PADsynth Gaussian harmonic spreading:** Each partial $k \in [1, 64]$ distributes energy across neighboring bins $b = k + d$ weighted by $G_k(b) \propto \exp(-d^2 / (2\sigma^2))$ with deterministic hash phases, preserving RMS energy across morph sweeps via clamped normalization ($[0.45, 1.90]$).
- **Strict band-limiting:** All harmonics above `max_h < 128` are zeroed prior to IFFT synthesis. Time-domain warps (Sync, Bend, PWM) apply PolyBLEP/PolyBLAMP residuals and 2× HIIR elliptic halfband decimation.

---

## 11. Mechanical Tape-Replay & Formant Body Synthesis (`TAPE-TRON`)

### Primary Citations
1. J. Chow, "Real-Time Physical Modelling for Analog Tape Machines," *Proc. DAFx-19*, Birmingham, pp. 1–7, Sept. 2019.
2. J. O. Smith III, *Physical Audio Signal Processing*, W3K Publishing, 2010.
3. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018 (TPT SVF resonators).

### Governing Equations & Stability Guards
- **Multi-strip formant body:** Each of the 10 tape strips combines PolyBLEP/PolyBLAMP oscillators (or 4-partial SIMD mallet bank) with 3 parallel TPT bandpass formant SVFs ($f_k, q_k, g_k$) and filtered attack chiff/air noise.
- **Mechanical transport modulation:** Instantaneous phase increment scales with wow/flutter sinusoidal LFOs + bounded random walk and polyphony-coupled capstan sag: $dt_{\text{eff}} = dt \cdot (1 - s_{\text{cap}}) \cdot (1 + w_0 s_w + w_1 s_f)$.
- **Tape head & saturation:** Highpass DC rolloff ($95\text{ Hz}$), head-bump ($82\text{ Hz}$), box-resonance ($860\text{ Hz}$), tone lowpass SVFs, and asymmetric cached `double` ADAA1 saturation with bias-DC cancellation and $5\text{e-}3$ midpoint fallback.

---

## 12. Coupled-Form Quadrature Additive Bank (`ADDITIVE-512`)

### Primary Citations
1. X. Serra and J. O. Smith III, "Spectral Modeling Synthesis: A Sound Analysis/Synthesis System Based on a Deterministic Plus Stochastic Decomposition," *Computer Music Journal*, vol. 14, no. 4, pp. 12–24, 1990.
2. A. Freed, X. Rodet, and P. Depalle, "Synthesis and Control of Hundreds of Sinusoidal Partials on a Desktop Computer without Custom Hardware," *Proc. ICMC*, Tokyo, pp. 102–104, 1993.
3. J. O. Smith III, *Digital Audio Signal Processing — Coupled-Form Oscillator*, W3K Publishing, 2010.

### Governing Equations & Stability Guards
- **4-wide SIMD coupled-form recurrence:** Each partial advances its quadrature phasor via
  $$c_{n+1} = c_n \cos\omega_k - s_n \sin\omega_k, \qquad s_{n+1} = s_n \cos\omega_k + c_n \sin\omega_k$$
- **Periodic Newton–Raphson radius renormalization:** Every 64 samples, radial drift is corrected via $g = 1.5 - 0.5(c^2 + s^2)$ (`c *= g`, `s *= g`), keeping amplitude drift negligible without per-sample `sqrt`/`div`.
- **Nyquist cutoff:** Partials with $f_k \ge 0.48 f_s$ are silenced with linear fade starting at $0.85 \times 0.48 f_s$.

---

## 13. Semi-Modular TZFM, Asymmetric Wavefolding & Vactrol LPG (`MODULAR-X`)

### Primary Citations
1. F. Esqueda, H. Pöntynen, J. D. Parker, and S. Bilbao, "Virtual Analog Models of the Lockhart and Serge Wavefolders," *Proc. DAFx-17*, Edinburgh, pp. 424–431, Sept. 2017.
2. J. D. Parker and S. D'Angelo, "A Digital Model of the Buchla Lowpass-Gate," *Proc. DAFx-13*, Maynooth, pp. 1–8, Sept. 2013.
3. R. Hordijk, "The Blippoo Box: A Chaotic Electronic Music Instrument, Bent by Design," *Leonardo Music Journal*, vol. 19, pp. 35–43, 2009 (Rungler shift-register chaos).

### Governing Equations & Stability Guards
- **Thru-Zero Linear FM (TZFM):** Signed phase increment $dt_{\text{eff}} = \mathrm{clamp}(dt\,(1 + \text{fm} \cdot I), -0.42, 0.42)$ wraps symmetrically across zero phase.
- **Asymmetric ADAA1 wavefolder & CP3 overdrive:** Sinusoidal folding with optional bias offset followed by ADAA1 `tanh`; CP3 mixer applies rail-biased ADAA1 saturation with exact `-tanh(bias)` DC cancellation.
- **Cycle-safe 16-cord patch matrix & Vactrol LPG:** All patch feedback paths read 1-sample delayed `z1[]` state (zero algebraic loops); LPG cutoff follows $f_c \propto v_{\text{cv}}^2$ bounded strictly inside $(0, 0.66)$.

---

## 14. Liljencrants–Fant Glottal Source, Parallel Formant & FOF Vocal Synthesis (`VOX PRO`)

### Primary Citations
1. G. Fant, *Acoustic Theory of Speech Production*, Mouton, The Hague, 1960.
2. G. Fant, J. Liljencrants, and Q. Lin, "A Four-Parameter Model of Glottal Flow," *STL-QPSR*, vol. 26, no. 4, pp. 1–13, 1985 (LF glottal derivative model).
3. X. Rodet, "Time-Domain Formant-Wave-Function Synthesis," *Computer Music Journal*, vol. 8, no. 3, pp. 9–14, 1984 (CHANT/FOF).

### Governing Equations & Stability Guards
- **Piecewise LF glottal pulse derivative:** Parameterized by open quotient $t_e$, peak flow time $t_p = 0.65 t_e$, and return phase $t_a$, with quadratic PolyBLEP correction applied whenever $t_a < 3.5\,dt$ to prevent closure aliasing.
- **Parallel formant SVF bank & FOF excitation:** 4-lane SIMD TPT SVFs ($F_1..F_4$) plus scalar $F_5$ driven by glottal excitation, pink aspiration noise, and consonant bursts, summed with pitch-synchronous damped FOF sinusoids and register-dependent vocal tract scaling (Chest/Mixed/Head/Falsetto/Fry + AUTO-SATB range mapping).
- **Stability:** All SVF states clamped to $[-6, 6]$ and flushed against denormals; output passed through paired ADAA1 `tanh` saturation and RMS-normalized envelope scaling.

---

## 15. Concatenative Corpus Granular Synthesis (`MOSAIC`)

### Primary Citations
1. D. Schwarz, G. Beller, B. Verbrugghe, and S. Britton, "Real-Time Corpus-Based Concatenative Synthesis with CataRT," *Proc. DAFx-06*, Montreal, pp. 279–282, Sept. 2006.
2. D. Schwarz, "Corpus-Based Concatenative Synthesis," *IEEE Signal Processing Magazine*, vol. 24, no. 2, pp. 92–104, Mar. 2007.

### Governing Equations & Stability Guards
- **2D descriptor-space kNN atom matching:** Each grain atom is indexed by spectral centroid, spectral flatness/brightness, zero-crossing rate, and attack energy descriptor coordinates `(x, y)` inside 8 procedural corpora × 64 atoms × 512 samples (`int16_t`). Query coordinates select the nearest neighborhood with configurable search radius and pitch-lock mode.
- **Hann-windowed overlap-add granulation:** Up to 16 simultaneous grains per voice overlap-add with raised-cosine Hann envelopes and stereo panning spread.
- **Antiderivative antialiasing:** Output passes through paired ADAA2 `tanh` saturation (`flm_adaa2_t`) with finite/denormal protection and clamped output range $[-1, 1]$.

---

## 16. Neural-Style Latent Spectral & DDSP Synthesis (`RAVE-AI`)

> [!IMPORTANT]
> **Honest Architectural Disclosure:** `RAVE-AI` is **NOT** a trained IRCAM RAVE variational autoencoder checkpoint or runtime neural network inference graph. It is a clean-room, CPU-light deterministic **latent-style DSP synthesizer** inspired by the *ergonomics* of neural latent-space navigation: a compact `10→12→21` tanh-MLP prototype decoder blends 12 hand-designed harmonic/formant timbre prototypes in `(lx, ly)` space, driving a 16-harmonic additive bank + 4 parallel SVF formant filters and stochastic noise residual. True on-device neural inference (when enabled) lives strictly off-RT inside `FrankenLucca Studio Pro` (`LiteRtRuntimeManager` on Hexagon HTP / NeuroPilot).

### Primary Citations
1. A. Caillon and P. Esling, "RAVE: A Variational Autoencoder for Fast and High-Quality Neural Audio Synthesis," *arXiv:2111.05011*, 2021 (conceptual inspiration for latent `(lx, ly)` timbre control only).
2. J. Engel, L. Hantrakul, C. Gu, and A. Roberts, "DDSP: Differentiable Digital Signal Processing," *Proc. ICLR*, 2020 (harmonic-plus-noise decomposition).

### Governing Equations & Stability Guards
- **Latent prototype interpolation:** Twelve learned-style timbre prototypes embedded in `(lx, ly)` latent coordinates interpolate harmonic spectral envelopes, inharmonicity, formant shifts, and stochastic noise profiles.
- **Deterministic + stochastic decomposition:** Harmonic additive oscillators sum with formant-filtered noise under TPT parameter smoothing (`flm_tpt_smooth_t`) and optional diffusion modulation.
- **Stability:** Bounded harmonic roll-off below Nyquist, denormal guards, and ADAA2 soft-clipping saturation.

---

## 17. Dynamic Stochastic Synthesis (`GENDYN`)

### Primary Citations
1. I. Xenakis, *Formalized Music: Thought and Mathematics in Composition*, rev. ed., Pendragon Press, 1992 (Ch. IX & XIII).
2. N. Collins, "Implementing GENDYN," *Computer Music Journal* / SuperCollider GENDYN technical reference.

### Governing Equations & Stability Guards
- **Breakpoint random walk:** A piecewise-linear waveform cycle of $K \in [6, 16]$ segments evolves via stochastic steps in segment duration ($\Delta t$) and breakpoint amplitude ($\Delta a$) drawn from 6 selectable distributions (Cauchy, Logistic, Hyperbolic Cosine, Arcsine, Exponential, Uniform).
- **Elastic mirror barriers & pitch lock:** Both time and amplitude excursions reflect symmetrically at configurable mirror boundaries to guarantee bounded period and amplitude. Pitch-lock quantizes total cycle duration toward the target MIDI fundamental.
- **Stability:** Total cycle length strictly clamped to audible bounds; TPT low-pass filter smoothing suppresses high-frequency foldover discontinuities.

---

## 18. Physical-Modeling String & Hammer Piano (`PIANO-PM`)

### Primary Citations
1. A. Chaigne and A. Askenfelt, "Numerical Simulations of Piano Strings. I. A Physical Model for a Struck String Using Finite Differences," *J. Acoust. Soc. Am.*, vol. 95, no. 2, pp. 1112–1118, Feb. 1994.
2. J. O. Smith III, *Physical Audio Signal Processing*, W3K Publishing, 2010.
3. B. Bank, S. Zambon, and F. Fontana, "A Modal-Based Real-Time Piano Synthesizer," *IEEE Trans. Audio, Speech, and Language Processing*, vol. 18, no. 4, pp. 809–821, May 2010.

### Governing Equations & Stability Guards
- **3-string unison waveguide:** Per-voice delay lines (`dl[3][2048]`) model slightly detuned unison string trichords with velocity-sensitive nonlinear felt-hammer excitation.
- **Inharmonicity dispersion:** First-order allpass dispersion filter shifts upper partials sharp according to string stiffness coefficient $B$.
- **Bridge/lid filtering & sympathetic feedback:** One-pole lid low-pass, loop loss damping strictly bounded $< 1$, and body/sympathetic coupling deliver realistic acoustic decay without instability.

---

## 19. 2D Kirchhoff–Love FDTD Plate & Modal Hybrid (`PLATE-2D`)

### Primary Citations
1. S. Bilbao, *Numerical Sound Synthesis: Finite Difference Schemes and Simulation in Musical Acoustics*, Wiley, 2009 (Ch. 12–13).

### Governing Equations & Stability Guards
- **2D biharmonic plate FDTD:** A $20 \times 20$ finite-difference mesh evolves transverse displacement $u^{n+1}$ under tension ($\lambda^2$), bending stiffness ($\mu^2$), and frequency-dependent/independent damping ($\sigma_0, \sigma_1$) with Neumann/clamped spatial masks.
- **CFL stability guard:** Explicit step coefficients enforce the strict Courant–Friedrichs–Lewy condition
  $$2\lambda^2 + 16\mu^2 + 8\sigma_1 \le 0.90$$
  guaranteeing passivity and bounded energy across all materials and macro settings.
- **Hybrid modal resonator & RT isolation:** Each voice owns an isolated $20 \times 20$ mesh (`fl_plate2d_voice_t`) paired with a 4-mode resonator bank and stereo pickup taps — zero mutable shared state and zero inter-voice locking.

---

## 20. Woodwind, Brass & Bowed-String Waveguide Models (`WIND-BOW`)

### Primary Citations
1. M. E. McIntyre, R. T. Schumacher, and J. Woodhouse, "On the Oscillations of Musical Instruments," *J. Acoust. Soc. Am.*, vol. 74, no. 5, pp. 1325–1345, Nov. 1983.
2. J. O. Smith III, "Physical Modeling Using Digital Waveguides," *Computer Music Journal*, vol. 16, no. 4, pp. 74–91, 1992.

### Governing Equations & Stability Guards
- **Unified 4-model nonlinear excitation:**
  - *Jet (Flute)*: Sigmoidal air-jet deflection coupled to delayed blowing pressure and breath turbulence.
  - *Single Reed (Clarinet/Sax)*: Pressure-difference reflection function saturating with reed-channel closure.
  - *Brass (Lip Reed)*: Second-order resonant lip oscillator modulated by bore pressure feedback.
  - *Bowed String (Helmholtz Stick-Slip)*: Hyperbolic/ADAA1 friction curve coupling bow velocity and force to string velocity.
- **Fractional bore waveguide:** **2nd-order Thiran allpass fractional delay** (`fl_wb_thiran2_step`, unit-magnitude maximally flat group delay) provides continuous pitch tracking across the coupled bore delay rings; loop gain clamped strictly passive with allpass dispersion, tone low-pass, and body resonance shaping. (Note: earlier documentation incorrectly cited `flm_hermite4`.)

---

## 21. Cascaded 2nd-Order Allpass Phase Disperser (`DISPR`)

### Primary Citations
1. V. Välimäki, J. S. Abel, and J. O. Smith III, "Spectral Delay Filters," *J. Audio Eng. Soc.*, vol. 57, no. 7/8, pp. 521–531, July/Aug. 2009.
2. J. S. Abel and D. P. Berners, "A Technique for Designing Higher-Order Allpass Filters," *Proc. DAFx-06*, Montreal, pp. 1–6, Sept. 2006.

### Governing Equations & Stability Guards
- **Cascaded biquad allpass chain:** $M \in [4, 32]$ identical 2nd-order sections with transfer function
  $$H(z) = \frac{b_2 + b_1 z^{-1} + z^{-2}}{1 + b_1 z^{-1} + b_2 z^{-2}}, \qquad b_1 = -2r\cos\omega_0, \quad b_2 = r^2$$
  where pole radius $r \in [0.25, 0.94]$ guarantees strict stability inside the unit circle.
- **Coefficient slewing & denormal guards:** $b_1, b_2$ slew linearly over 3 ms to prevent zipper noise; all delay states flushed against denormals and clamped to $[-4, 4]$.

---

## 22. Zero-Latency 8-Band SIMD Dynamic EQ (`DYNEQ`)

### Primary Citations
1. U. Zölzer, *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011.
2. R. Bristow-Johnson, "Cookbook Formulae for Audio EQ Biquad Filter Coefficients," 1994/2005.
3. D. Giannoulis, M. Massberg, and J. D. Reiss, "Digital Dynamic Range Compressor Design — A Tutorial and Analysis," *J. Audio Eng. Soc.*, vol. 60, no. 6, pp. 399–408, June 2012.

### Governing Equations & Stability Guards
- **4-wide SIMD sidechain analysis:** Eight log-spaced bandpass filters detect per-band peak envelopes relative to the mean band energy $e_{\text{ref}}$ with 6 ms attack and 65 ms release ballistics.
- **Soft-knee relative cut curve:** Excess above threshold (2.5 dB, 6 dB knee) applies up to $-12$ dB smooth peaking biquad attenuation; inactive bands are bypassed directly for zero coloration and minimal CPU.

---

## 23. ADAA1/ADAA2 Vacuum Tube Rack (`TUBE RACK`)

### Primary Citations
1. J. D. Parker, V. Zavalishin, and E. Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution," *Proc. DAFx-16*, Brno, pp. 137–144, Sept. 2016 (ADAA1).
2. S. Bilbao, F. Esqueda, J. D. Parker, and V. Välimäki, "Antiderivative Antialiasing for Memoryless Nonlinearities," *IEEE Signal Processing Letters*, vol. 24, no. 10, pp. 1564–1568, Oct. 2017 (ADAA2).
3. N. Koren, "Improved Vacuum Tube Models for Spice Simulations," *AES Convention*, 1996.

### Governing Equations & Stability Guards
- **Five tube topologies:** `12AX7 Warm`, `EL34 Pentode`, `6L6 Grid`, `Starved Plate`, and `Cascode`, each with asymmetric bias and exact DC offset cancellation.
- **Double-precision antiderivatives:** $F_1(x) = \frac{1}{g}\ln\cosh(g(x+b)) - x\tanh(gb)$ and $F_2(x)$ evaluated in `double` with singular-difference fallback when $|\Delta x| < 10^{-4}$ (ADAA2) or $10^{-5}$ (ADAA1).
- **Power-rail sag:** Envelope follower tracks rectified input and modulates effective rail gain $g_{\text{rail}} = 1 / (1 + \beta v_{\text{sag}})$.

---

## 24. 3D FEM Acoustic Cavity Resonator (`FEM 3D`)

### Primary Citations
1. J. F. O'Brien, C. Shen, and C. M. Gatchalian, "Synthesizing Sounds from Rigid-Body Simulations," *Proc. ACM SIGGRAPH/Eurographics SCA*, pp. 175–181, 2002.
2. S. Bilbao, *Numerical Sound Synthesis: Finite Difference Schemes and Simulation in Musical Acoustics*, Wiley, 2009.

### Governing Equations & Stability Guards
- **16-mode damped resonator banks:** Six precomputed eigenmode banks (`Violin`, `Dreadnought`, `Cathedral Bell`, `Organ Chamber`, `Concert Shell`, `Marimba Tube`) run as parallel 2-pole resonators $y[n] = a_1 y[n-1] + a_2 y[n-2] + b_0 x[n]$ evaluated 4-wide via SIMD.
- **Stability & Nyquist pruning:** Pole radius clamped $r \le 0.9999$; modes outside $[15\,\text{Hz}, 0.46 f_s]$ are zeroed cleanly.

---

## 25. 16-Band Log-Spaced Spectral Freeze (`SPFRZ`)

### Primary Citations
1. M. Puckette, *Theory and Technique of Electronic Music*, World Scientific, 2007 (filterbank spectral resynthesis and envelope freezing).

### Governing Equations & Stability Guards
- **Filterbank analysis-resynthesis:** Sixteen log-spaced resonant bandpass filters ($80..9600\,\text{Hz}$) track instantaneous amplitude envelopes, morphing smoothly toward a captured/held spectrum as freeze increases.
- **Pitch-shifted sinusoidal resynthesis:** Phase accumulators advance at shifted frequencies $f_k \cdot 2^{\Delta s / 12}$ (clamped $\le 0.42 f_s$), summed through `tanh` soft-limiting and a 1-pole DC blocker ($R = 0.996$).

---

## 26. YIN F0 Scale-Locked Pitch Correction (`HTUNE`)

### Primary Citations
1. A. de Cheveigné and H. Kawahara, "YIN, a fundamental frequency estimator for speech and music," *J. Acoust. Soc. Am.*, vol. 111, no. 4, pp. 1917–1930, Apr. 2002.

### Governing Equations & Stability Guards
- **CMND F0 estimation:** Every 128 samples, cumulative mean normalized difference finds the first dip below $0.14$ (fallback minimum $< 0.45$) across lags corresponding to $[100, 1000]\,\text{Hz}$.
- **Scale snapping & dual-tap pitch shifting:** Detected MIDI pitch snaps to the nearest active degree in a 12-bit scale mask with optional humanize deadzone; shift ratio is clamped to $[0.5, 2.0]$ and smoothed into two 180°-offset crossfaded fractional delay taps.

---

## 27. Ambisonics FOA/HOA2 & MagLS / VBAP Spatializer (`AMBI-VBAP`)

### Primary Citations
1. V. Pulkki, "Virtual Sound Source Positioning Using Vector Base Amplitude Panning," *J. Audio Eng. Soc.*, vol. 45, no. 6, pp. 456–466, June 1997.
2. C. Schörkhuber, M. Zaunschirm, and R. Höldrich, "Binaural Rendering of Ambisonic Signals via Magnitude Least Squares," *Proc. DAGA*, Munich, 2018.

### Governing Equations & Stability Guards
- **ACN/SN3D encoding:** First-order (`W,Y,Z,X`) and second-order (`W,Y,Z,X,V,T,R,S,U`) spherical harmonics normalized per SN3D convention.
- **MagLS binaural stereo decode:** Crossover at 1.5 kHz applies high-frequency magnitude boost ($1.28\times$) plus $181\,\mu\text{s}$ interaural time delay (ITD) crossfeed bounded strictly inside the 64-sample ring buffer.
- **2D/3D VBAP:** Vector-base inversion yields unit-norm non-negative speaker gains ($g_1^2 + g_2^2 (+ g_3^2) = 1$) with singular-determinant guard ($|\det| < 10^{-6}$).

---

## 28. ITU-R BS.1770-4 / EBU R128 & 4× FIR True-Peak Meter (`EBU R128 4× TP`)

### Primary Citations
1. ITU-R BS.1770-4, "Algorithms to Measure Audio Programme Loudness and True-Peak Audio Level," International Telecommunication Union, Oct. 2015 (Annex 1 & Annex 2).

### Governing Equations & Stability Guards
- **K-weighting cascade (double precision):** Stage-1 high-shelf pre-filter ($f_0 = 1681.97\,\text{Hz}$, $G = +4.00\,\text{dB}$) followed by Stage-2 revised low-frequency B-curve high-pass ($f_1 = 38.14\,\text{Hz}$), dynamically derived for any sample rate.
- **Dual-gate loudness:** 100 ms blocks populate a 3 s ring buffer for Momentary (400 ms) and Short-Term (3 s) LUFS, plus a 0.1 LU resolution histogram implementing absolute ($-70\,\text{LKFS}$) and relative ($-10\,\text{LU}$) gating.
- **49-tap 4× polyphase FIR True-Peak:** Three 12-tap interpolated polyphase branches plus direct sample tap evaluate inter-sample peaks with both decaying live meter (`true_peak_db`) and monotonic session hold (`true_peak_hold_db`).

---

## 29. Standalone Zavalishin ZDF Filter Suite (`libs/fl_dsp/src/fl_zdf_filter.c`)

### Primary Citations
1. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018.
2. S. D'Angelo and V. Välimäki, "Generalized Moog Ladder Filter: Part I & II — Analysis and Virtual Analog Realization," *IEEE/ACM Trans. Audio, Speech, and Language Process.*, vol. 22, no. 12, pp. 1873–1883, Dec. 2014.

### Governing Equations & Stability Guards
- **Exact bilinear prewarping:** $g = \tan(\pi f_c / f_s)$, $G = g / (1 + g)$, with $f_c$ clamped to $[20\,\text{Hz}, 0.45 f_s]$.
- **TPT SVF & Oberheim SEM morph:** Simultaneous LP/BP/HP/Notch outputs solved delay-free via $v_{\text{hp}} = (x - (2R + g) s_1 - s_2) / (1 + 2Rg + g^2)$.
- **4-pole Transistor Ladder (`NR2`):** 2-iteration Newton–Raphson with analytic Jacobian $J = 1 + k G^4 \operatorname{sech}^2(u_0)$ (guaranteed $J \ge 1$) and passband gain compensation $(1 + 0.45 k)$.
- **TB-303 Diode Ladder:** Coupled 4-pole asymmetric feedback network with $k \in [0, 16.5]$ and smooth `tanh` limiting inside each stage.
- **Korg-35 / MS-20 Sallen-Key (LP/HP):** 2-pole nonlinear feedback topology with $k \in [0, 1.96]$ and soft saturation inside the resonance loop.
- **Stability:** Subnormal flush and finite-state reset guarantee bounded output under arbitrary sweeps, `reso_01 = 0.995`, and `drive = 8.0`.

---

## 30. Through-Zero FM & Vactrol Lowpass Gate (`TZFM-LPG`, Engine 16)

### Primary Citations
1. J. Parker and S. D'Angelo, "A Digital Model of the Buchla Lowpass-Gate," *Proc. DAFx-13*, Maynooth, pp. 278–285, Sept. 2013.
2. B. Hutchins, "Through-Zero Linear Frequency Modulation," *Electronotes*, Preferred Circuits Series, 1978.

### Governing Equations & Stability Guards
- **Through-Zero phase accumulator:** Instantaneous carrier increment $\Delta\phi_c = \frac{f_c}{f_s}(1 + I \cdot m[n])$ may become negative, wrapping symmetrically via `while (phi < 0) phi += 1; while (phi >= 1) phi -= 1;`.
- **Dual-time-constant Vactrol LPG:** Parallel fast/slow RC decay states modulate both `FL_ZDF_SALLEN_KEY_LP` cutoff and soft-clipped VCA gain for organic West-Coast "plonk" transients.

---

## 31. Pulsar Formant Synthesis (`PULSAR`, Engine 17)

### Primary Citations
1. C. Roads, "Sound Composition with Pulsars," *J. Audio Eng. Soc.*, vol. 49, no. 3, pp. 134–147, Mar. 2001.

### Governing Equations & Stability Guards
- **Duty-cycle compressed pulsaret:** At fundamental phase $t \in [0, 1)$ with duty ratio $d = 1 / r$ ($r \in [1, 12]$), the active window $u = t / d \in [0, 1]$ excites a windowed pulsaret waveform (Hann, Gaussian, or exponential decay) and rests silently for $t > d$.
- **Burst masking & stereo alternation:** Deterministic bit-pattern masking gates consecutive pulsar cycles; alternating cycles pan left/right around a stereo `FL_ZDF_SVF_LP` formant shaper.

---

## 32. Lip-Reed Waveguide Brass (`BRASS-LIP`, Engine 18)

### Primary Citations
1. S. Adachi and M. Sato, "Trumpet sound simulation using a two-dimensional lip vibration model," *J. Acoust. Soc. Am.*, vol. 99, no. 2, pp. 1200–1209, Feb. 1996.
2. M. van Walstijn and M. Campbell, "Discrete-time modeling of woodwind instrument bores using wave variables," *J. Acoust. Soc. Am.*, vol. 113, no. 1, pp. 575–585, Jan. 2003.

### Governing Equations & Stability Guards
- **Coupled lip-reed oscillator + bore delay:** Second-order damped mass-spring lip state driven by blowing pressure minus bore reflection, coupled via smooth Bernoulli orifice flow into a fractional delay waveguide (`1024` samples fixed per voice) with DC blocker, bell highpass, and `FL_ZDF_SVF_LP`/`BP` mute blending.
- **Excitation & stability:** Initial brass chiff transient plus calibrated lip-buzz feedback ensures reliable self-excitation across MIDI `36..84` while remaining strictly bounded inside `[-2.5, +2.5]` via soft `tanh` clipping.

---

## 33. 3D Boids Flocking Micro-Swarm (`SWARM-3D`, Engine 19)

### Primary Citations
1. C. W. Reynolds, "Flocks, Herds, and Schools: A Distributed Behavioral Model," *Proc. ACM SIGGRAPH*, vol. 21, no. 4, pp. 25–34, July 1987.

### Governing Equations & Stability Guards
- **8-agent 3D Boids integration:** Updated every 16 audio samples under cohesion, alignment, and separation forces clamped to unit bounding sphere (`|p_i| <= 1`), preventing divergence.
- **Spatial micro-oscillator mapping:** Agent positions and velocities drive subtle pitch/Doppler detuning, harmonic interval attraction, equal-power azimuth panning, and stereo `FL_ZDF_OBERHEIM_SEM` morph filters.

---

## 34. Scanned Synthesis (`SCANNED`, Engine 20)

### Primary Citations
1. B. Verplank, M. Mathews, and R. Shaw, "Scanned Synthesis," *Proc. ICMC*, Berlin, pp. 1–4, Aug. 2000.
2. M. Mathews and B. Verplank, "Scanned Synthesis," *Proc. DAFx-01*, Limerick, pp. 1–4, Dec. 2001.

### Governing Equations & Stability Guards
- **1D damped mass-spring-damper ring ($N = 64$):** Coupled masses evolve at haptic sub-rate (every 32 audio samples) under symplectic Euler integration:
  $$v_i^{n+1} = (1 - d)\,v_i^n + k_{\text{stiff}}(x_{i-1}^n - 2x_i^n + x_{i+1}^n) - k_{\text{center}} x_i^n + f_i^{\text{ext}}, \qquad x_i^{n+1} = x_i^n + v_i^{n+1}$$
- **Strict CFL stability clamp:** $k_{\text{stiff}} \in [0.02, 0.24]$, $k_{\text{center}} \in [0.005, 0.15]$, damping $d \in [0.002, 0.18]$, and displacement soft-clamped to $[-2.0, +2.0]$ with periodic ring wrap.
- **Audio-rate scanning & stereo offset:** A phase accumulator advancing at $f_0 / f_s$ reads the ring via 4-point cubic Hermite interpolation (`L` at $\phi$, `R` at $\phi + \Delta\phi_{\text{stereo}}$) through a stereo `FL_ZDF_SVF_LP` tone shaper.

---

## 35. Chebyshev Polynomial Waveshaping (`CHEBYSHEV`, Engine 21)

### Primary Citations
1. M. Le Brun, "Digital Waveshaping Synthesis," *J. Audio Eng. Soc.*, vol. 27, no. 4, pp. 250–266, Apr. 1979.
2. J. A. Moorer, "The Synthesis of Complex Audio Spectra by Means of Discrete Summation Formulas," *J. Audio Eng. Soc.*, vol. 24, no. 9, pp. 717–727, Nov. 1976.

### Governing Equations & Stability Guards
- **First-kind Chebyshev recurrence ($k = 1..8$):**
  $$T_0(x) = 1, \quad T_1(x) = x, \quad T_k(x) = 2x\,T_{k-1}(x) - T_{k-2}(x)$$
  evaluated over a band-limited cosine carrier $x = \cos(2\pi\phi + \beta\sin(2\pi r\phi))$ with strict carrier amplitude bound $|x| \le 1$, yielding exact harmonic partials $T_k(\cos\theta) = \cos(k\theta)$ without foldover distortion.
- **Nyquist guard & spectral weighting:** Each order $k$ fades smoothly to zero when $k f_0 \ge 0.45 f_s$; odd/even balance and harmonic tilt sculpt timbres ahead of stereo `FL_ZDF_SALLEN_KEY_LP` filtering.

---

## 36. Physically Informed Stochastic Event Modeling (`PHISEM`, Engine 22)

### Primary Citations
1. P. R. Cook, "Physically Informed Sonic Modeling (PhISM): Synthesis of Percussive Sounds," *Computer Music Journal*, vol. 21, no. 3, pp. 38–49, Fall 1997.

### Governing Equations & Stability Guards
- **Stochastic particle collision process:** A per-voice `xorshift32` PRNG draws Bernoulli/Poisson impact impulses proportional to particle count/density, modulated by exponentially decaying system energy $E[n] = \gamma E[n-1]$ ($\gamma \in [0.992, 0.99995]$) and excitation shake recharge while gated.
- **Passive 4-mode resonant cavity bank:** Eight material ratio sets drive parallel 2-pole resonators $y_m[n] = 2 r_m \cos\omega_m\, y_m[n-1] - r_m^2\, y_m[n-2] + x[n]$ with pole radius strictly clamped $r_m \le 0.9992$ and frequencies clamped below $0.45 f_s$.
- **Pitched harmonic core blend:** A subtle pitched sine/triangle body tracks MIDI $f_0$ so melodic and sustained preset categories pass `ITU-R BS.1770-4` cleanly while preserving authentic granular/shaker/maraca/bamboo physics.

---

## 37. 1D Quantum Wavepacket Spectral Synthesis (`QUANTUM`, Engine 23)

### Primary Citations
1. C. Cohen-Tannoudji, B. Diu, and F. Laloë, *Quantum Mechanics*, vol. I, Wiley, 1977 (stationary eigenstates and time evolution in 1D potentials).
2. M. Puckette, *Theory and Technique of Electronic Music*, World Scientific, 2007 (additive complex-conjugate stereo resynthesis).

### Governing Equations & Stability Guards
- **Stationary eigenstate superposition ($n = 0..11$):**
  $$\Psi(x_0, t) = \sum_{n=0}^{11} c_n \psi_n(x_0)\, e^{-i\,\omega_n t}$$
  across 4 selectable potential-well dispersion laws:
  1. *Harmonic oscillator:* $r_n = n + 1$ (integer harmonic series; $n = 0..11$).
  2. *Morse anharmonic well:* $r_n = \max(0.5,\; (n + 1) - \chi n(n + 1))$ with $\chi = 0.015 + 0.065\,m_1$.
  3. *Infinite square well (musically compressed):* $r_n = 1 + n + 0.14(0.2 + 0.8\,m_1)n^2$ (note: deviates from pure textbook $(n+1)^2$ to keep 12 partials audible and melodic below Nyquist).
  4. *Double-well tunneling split:* paired symmetric/antisymmetric doublets $r_n = (\lfloor n/2 \rfloor + 1) \pm (0.004 + 0.032\,m_1)$ producing organic chorus/beating.
- **Unitary normalization & stereo conjugate readout:** Weights satisfy $\sum |c_n|^2 = 1$; modes with $\omega_n / (2\pi) \ge 0.45 f_s$ mute smoothly. Real and imaginary quadratures ($\text{Re}\,\Psi$, $\text{Im}\,\Psi$) feed stereo `FL_ZDF_SVF_LP` filters with optional decoherence drift.

---

## 38. Bioacoustic Syrinx Vocalizer (`FAUNA`, Engine 24)

### Primary Citations
1. N. H. Fletcher, "Bird song—A quantitative acoustic model," *J. Theoretical Biology*, vol. 135, no. 4, pp. 455–481, Dec. 1988.
2. G. B. Mindlin and R. Laje, *The Physics of Birdsong*, Springer, 2005.

### Governing Equations & Stability Guards
- **Coupled labial oscillator + trachea/beak formant:** Simplified pitch-tracked Hopf/van der Pol membrane oscillator driven by air-sac pressure $P$ and FM trill envelope drives a dual-resonance trachea/beak `FL_ZDF_SVF_BP` + `FL_ZDF_SVF_LP` cavity with breath turbulence noise.
- **Stability:** Oscillation amplitude softly saturated via `tanh`; resonator frequencies clamped to $[60\,\text{Hz}, 0.44 f_s]$ with passive Q bounds.

---

## 39. Multi-Resolution Wavelet Packet Synthesis (`WAVELET`, Engine 25)

### Primary Citations
1. S. Mallat, *A Wavelet Tour of Signal Processing: The Sparse Way*, 3rd ed., Academic Press, 2008.

### Governing Equations & Stability Guards
- **4-scale Morlet/Gabor wavelet bank:** At fundamental period phase $t \in [0, 1)$, four octave-scaled Gaussian-windowed cosine wavelets $\psi_s(t) = e^{-\frac{1}{2}((t - t_s)/\sigma_s)^2}\cos(2\pi k_s (t - t_s))$ sum with time-position shifts, chirp skew, and per-scale Nyquist muting ($k_s f_0 < 0.45 f_s$).
- **Stability:** Strict Gaussian envelope decay prevents boundary clicks; stereo spread offsets wavelet centers between L/R channels.

---

## 40. 3D Continuous Chaotic Attractor Synthesis (`ATTRACTOR`, Engine 26)

### Primary Citations
1. E. N. Lorenz, "Deterministic Nonperiodic Flow," *J. Atmospheric Sciences*, vol. 20, no. 2, pp. 130–141, Mar. 1963.
2. O. E. Rössler, "An equation for continuous chaos," *Physics Letters A*, vol. 57, no. 5, pp. 397–398, July 1976.
3. L. O. Chua, T. Matsumoto, and M. Komuro, "The double scroll," *IEEE Trans. Circuits and Systems*, vol. 32, no. 8, pp. 797–818, Aug. 1985.

### Governing Equations & Stability Guards
- **4-mode RK4 chaotic integrator:** Selectable Lorenz, Rössler, Chua double-scroll, and Halvorsen ODEs stepped with 4th-order Runge–Kutta at scaled audio rate $\Delta t \propto f_0 / f_s$.
- **Strict radius clamp & pitch-locked coupling:** State vector $(x, y, z)$ resets cleanly on NaN and clamps radial norm $\|s\| \le 40.0$; normalized trajectories modulate a pitch-locked carrier phase and stereo `FL_ZDF_SVF_LP` formant filter so melodic pitch stays musical across presets.

---

## 41. Symplectic Port-Hamiltonian Nonlinear Resonator (`PORT-HAM`, Engine 27)

### Primary Citations
1. A. van der Schaft and D. Jeltsema, "Port-Hamiltonian Systems Theory: An Introductory Overview," *Foundations and Trends in Systems and Control*, vol. 1, no. 2–3, pp. 173–378, 2014.
2. A. Falaize and T. Hélie, "Passive Guaranteed Simulation of Analog Audio Circuits: A Port-Hamiltonian Approach," *Applied Sciences*, vol. 6, no. 10, p. 273, 2016 (also *Proc. DAFx-16*).

### Governing Equations & Stability Guards
- **Duffing/cubic Hamiltonian:** $H(q, p) = \frac{p^2}{2} + \frac{\omega_0^2}{2}q^2 + \frac{\alpha}{4}q^4$ with linear damping $R \ge 0$ and external sinusoidal/impulse forcing.
- **Symplectic Störmer–Verlet integration:** Preserves energy bounds under nonlinear stiffness ($\alpha \ge 0$) with strict sub-stepping guard ($\omega_0 \Delta t \le 1.2$), soft state clamp, and passive damping $R > 0$.

---

## 42. 1D Gray–Scott Reaction-Diffusion Scanner (`MORPHO-RD`, Engine 28)

### Primary Citations
1. J. E. Pearson, "Complex Patterns in a Simple System," *Science*, vol. 261, no. 5118, pp. 189–192, July 1993.

### Governing Equations & Stability Guards
- **1D periodic Gray–Scott PDE ($N = 64$):**
  $$u' = D_u \nabla^2 u - u v^2 + F(1 - u), \qquad v' = D_v \nabla^2 v + u v^2 - (F + k)v$$
  updated at sub-rate every 32 audio samples with strict CFL clamp ($D_u \le 0.20, D_v \le 0.10, \Delta t \le 0.80$) and field bounds $u, v \in [0, 1]$.
- **Audio-rate scanning:** Deviations $(v - \bar{v})$ are read via cubic Hermite interpolation at pitch $f_0$ with L/R spatial offset and DC blocker.

---

## 43. Subharmonic Mixtur-Trautonium Divider (`SUBHARM`, Engine 29)

### Primary Citations
1. O. Sala, "Electronic Music and the Mixtur-Trautonium," *Gravesaner Blätter*, 1955; F. Trautwein, *Elektrische Musik*, 1930.

### Governing Equations & Stability Guards
- **4-voice integer subharmonic divider bank:** Phase-locked dividers generate $f_k = f_0 / d_k$ ($d_k \in \{1..16\}$) alongside fundamental saw/pulse cores using PolyBLEP-style soft edge smoothing, feeding parallel formant bandpass resonators and a stereo `FL_ZDF_SVF_LP`.
- **Stability:** All resonant poles strictly passive; outputs DC-blocked and `tanh`-limited.

---

## 44. Clean-Room 6-Model Electronic Drum & Percussion Synth (`DRUM-SYN`, Engine 30)

### Primary Citations
1. J. O. Smith III, *Physical Audio Signal Processing*, W3K Publishing, 2010.
2. U. Zölzer, *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011.

### Governing Equations & Stability Guards
- **Six orthogonal electronic percussion models:** (0) Bridged-T kick with exponential pitch sweep, (1) 2-op FM membrane tom/snare, (2) 6-oscillator inharmonic metallic hi-hat/cymbal through HPF, (3) multi-burst filtered-noise clap, (4) resonant dual-mode clave/rimshot, (5) sub-harmonic impact.
- **Harmonic tail / melodic usability:** Optional pitched body tail keeps sustained & melodic preset categories cleanly audible above `-42 LUFS` with `TP <= +1.0 dBTP`.

---

## 45. 9-Drawbar Tonewheel Organ & Stereo Rotary Speaker (`DRAWBAR-R`, Engine 31)

### Primary Citations
1. J. Pekonen, T. Pihlajamäki, and V. Välimäki, "Computationally Efficient Hammond Organ Synthesis," *Proc. DAFx-11*, Paris, pp. 305–312, Sept. 2011.
2. V. Välimäki, J. Parker, and J. S. Abel, "Parametric Spring Reverberation Effect" / Leslie Doppler rotating speaker delay-line model (*DAFx*).

### Governing Equations & Stability Guards
- **9-drawbar additive tonewheel bank:** Footage ratios $\{0.5, 1.5, 1, 2, 3, 4, 5, 6, 8\}\cdot f_0$ with per-partial Nyquist muting ($f_k < 0.45 f_s$), brief key-click transient, 2nd/3rd harmonic percussion decay, and warm tube overdrive.
- **Stereo Doppler rotary cabinet:** Modulated short fractional delay taps (`0.8..3.2 ms`) simulate dual-speed chorale/tremolo horn and woofer rotation with stereo amplitude panning.

---

## 46. Articulated Lyric Vocal Tract (`LYRIC-VOX`, Engine 32)

### Primary Citations
1. G. Fant, *Acoustic Theory of Speech Production*, Mouton, 1960.
2. D. H. Klatt, "Software for a cascade/parallel formant synthesizer," *J. Acoust. Soc. Am.*, vol. 67, no. 3, pp. 971–995, Mar. 1980.

### Governing Equations & Stability Guards
- **LF-style glottal excitation + consonant burst:** Soft asymmetric glottal pulse blended with gated sibilant noise onset feeds a 3-formant parallel `FL_ZDF_SVF_BP` bank interpolating smoothly between start and target vowel formants $(F_1, F_2, F_3)$ (diphthong trajectory).
- **Stability:** All formant centers strictly clamped to $[120\,\text{Hz}, 0.44 f_s]$ with bounded passive Q.

---

## 47. Schur-Cohn Lattice LPC Circuit-Bender (`LPC-BEND`, Engine 33)

### Primary Citations
1. J. D. Markel and A. H. Gray, *Linear Prediction of Speech*, Springer-Verlag, 1976.

### Governing Equations & Stability Guards
- **4-stage all-pole lattice synthesis filter:** Backward/forward prediction residuals update through reflection coefficients $k_m \in [-0.95, +0.95]$, guaranteeing strict Schur-Cohn pole stability inside the unit circle under arbitrary reflection warping ("circuit bending").
- **Clock-crush & excitation:** Sample-and-hold pitch-tracked pulse/noise excitation drives the lattice ahead of soft `tanh` limiting and non-finite state flushing.

---

## 48. Phase-Coherent Spectral Vocoder Oscillator (`PHASE-VOC`, Engine 34)

### Primary Citations
1. J. L. Flanagan and R. M. Golden, "Phase Vocoder," *Bell System Technical Journal*, vol. 45, no. 9, pp. 1493–1509, Nov. 1966.
2. M. Dolson, "The Phase Vocoder: A Tutorial," *Computer Music Journal*, vol. 10, no. 4, pp. 14–27, Winter 1986.

### Governing Equations & Stability Guards
- **Phase-coherent 12-bin spectral additive resynthesis:** Independent partial stretch ratio $\beta$, spectral smear phase modulation, and Gaussian formant-envelope center shift modulate 12 phase-locked sinusoids with Nyquist partial fade ($f_k < 0.45 f_s$).
- **Stability:** Strict amplitude normalization guarantees bounded RMS across extreme stretch/smear settings.

---

## 49. Sinusoidal + Residual Spectral Modeling (`SPECTRA-SMS`, Engine 35)

### Primary Citations
1. X. Serra and J. O. Smith III, "Spectral Modeling Synthesis: A Sound Analysis/Synthesis System Based on a Deterministic plus Stochastic Decomposition," *Computer Music Journal*, vol. 14, no. 4, pp. 12–24, Winter 1990.

### Governing Equations & Stability Guards
- **Deterministic + stochastic decomposition:** Ten pitch-tracked sinusoidal tracks with harmonic tilt and vibrato sum with an independent `FL_ZDF_SVF_BP`-shaped stochastic noise residual controlled by residual balance, bandwidth, and center tilt.

---

## 50. 1D Wasserstein-2 Optimal Transport Synth (`WASSERSTEIN`, Engine 36)

### Primary Citations
1. C. Villani, *Optimal Transport: Old and New*, Springer, 2009.
2. G. Peyré and M. Cuturi, "Computational Optimal Transport," *Foundations and Trends in Machine Learning*, vol. 11, no. 5–6, pp. 355–607, 2019.

### Governing Equations & Stability Guards
- **1D Wasserstein-2 barycenter spectral transport:** For sorted partial frequency supports $(f_k^A, f_k^B)$ and normalized weights $(w_k^A, w_k^B)$, transport interpolation $t \in [0, 1]$ continuously slides partial pitches $f_k(t) = (1 - t) f_k^A + t f_k^B$ and weights $w_k(t) = (1 - t) w_k^A + t w_k^B$ between contrasting harmonic/inharmonic spectra without spectral crossfade phasing artifacts.

---

## 51. Acid Diode-303 Bassline Synthesizer (`ACID-303`, Engine 37)

### Primary Citations
1. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, 2018.
2. T. Stilson and J. O. Smith III, "Alias-Free Digital Synthesis of Classic Analog Waveforms," *Proc. ICMC*, 1996.

### Governing Equations & Stability Guards
- **Band-limited PolyBLEP saw/square + accent diode ladder:** Authentic exponential filter envelope modulation, accent bump, resonance emphasis, and soft overdrive feeding `FL_ZDF_DIODE_303`.

---

## 52. Anti-Aliased Pitch-Tracked Bytebeat (`BYTEBEAT`, Engine 38)

### Primary Citations
1. V. Heikkilä, "Algorithmic Symphonies from One Line of Code," *Demoscene Technical Paper / Viznut*, 2011.

### Governing Equations & Stability Guards
- **8 deterministic bitwise integer formulas:** Evaluated at pitch-tracked clock $f_0 \cdot 2^k$ using **4× boxcar averaging** inside the pitch accumulator followed by a stereo `FL_ZDF_SVF_LP` anti-aliasing reconstruction filter and DC blocker to preserve gritty character while keeping C6 SFDR and bounds strictly clean.

---

## 53. Extended Karplus-Strong Fractional Waveguide (`WGUIDE-K`, Engine 39)

### Primary Citations
1. K. Karplus and A. Strong, "Digital Synthesis of Plucked-String and Drum Timbres," *Computer Music Journal*, vol. 7, no. 2, pp. 43–55, Summer 1983.
2. D. A. Jaffe and J. O. Smith III, "Extensions of the Karplus-Strong Plucked-String Algorithm," *Computer Music Journal*, vol. 7, no. 2, pp. 56–69, Summer 1983.

### Governing Equations & Stability Guards
- **Fractional dual-string waveguide (`2048`-sample fixed buffer/voice):** Cubic Hermite fractional delay read, pick-position comb excitation, 1-pole loop damping, passive feedback gain strictly $\le 0.996$, and sympathetic detuned second string with optional sustain excitation scaled by macro so both plucked and sustained presets remain passive and audible above `-42 LUFS`.

---

## 54. Glisson Microsound Granular Synthesizer (`GLISSON`, Engine 40)

### Primary Citations
1. C. Roads, *Microsound*, MIT Press, 2001 (Ch. 3: "Glisson Synthesis").

### Governing Equations & Stability Guards
- **4-grain overlapping microsound cloud:** Each grain uses a Hann window $w(u) = 0.5(1 - \cos(2\pi u))$ ($u \in [0, 1]$) with independent exponential/linear pitch trajectory $f(u) = f_0 \cdot 2^{\Delta s \cdot u / 12}$ ($\Delta s \in [-12, +12]$ semitones), grain trigger rate `[12, 90] Hz`, duration `[18, 160] ms`, and stereo pan alternation.
- **Onset & stability:** Grain 0 triggers immediately on `note_on` for crisp staccato energy; instantaneous phase increment strictly clamped to `< 0.45 f_s`.

---

## 55. Iterated Nonlinear Circle & Logistic Map Synthesizer (`ITER-MOD`, Engine 41)

### Primary Citations
1. M. J. Feigenbaum, "Quantitative Universality for a Class of Nonlinear Transformations," *J. Statistical Physics*, vol. 19, no. 1, pp. 25–52, 1978.
2. J. Pressing, "Nonlinear Maps as Generators of Musical Design," *Computer Music Journal*, vol. 12, no. 2, pp. 35–46, Summer 1988.

### Governing Equations & Stability Guards
- **Four discrete nonlinear maps:** (0) Arnold Circle Map $\theta_{n+1} = (\theta_n + \Omega - \frac{K}{2\pi}\sin(2\pi\theta_n)) \bmod 1$, (1) Coupled Sine-Map, (2) Tent-Logistic map, and (3) bounded 2D Hénon-style map.
- **Stability & anti-aliasing:** State variables strictly clamped inside $[0, 1)$ or $[-1, 1]$; pitch-tracked clock runs **4× boxcar averaging** into a stereo `FL_ZDF_SVF_LP` reconstruction filter and 1-pole DC blocker with L/R initial-condition offset.

---

## 56. Statistical Sound-Texture & Velvet-Noise Modal Cloud (`TEXTURA`, Engine 42)

### Primary Citations
1. J. H. McDermott and E. P. Simoncelli, "Sound Texture Perception via Statistics of the Auditory Periphery," *Neuron*, vol. 71, no. 5, pp. 926–940, Sept. 2011.
2. V. Välimäki, H.-M. Lehtonen, and M. Takanen, "A Perceptual Study on Velvet Noise and Its Variants at Different Pulse Densities," *IEEE Trans. Audio, Speech, and Language Processing*, vol. 21, no. 7, pp. 1481–1488, July 2013.

### Governing Equations & Stability Guards
- **Velvet-noise excitation + 6-band passive modal filterbank:** Sparse unit-impulse velvet noise drives 6 parallel `FL_ZDF_SVF_BP` spectral bands tuned to harmonic/inharmonic ratios around $f_0$, modulated by slow statistical amplitude envelopes and blended with a pitched tonal anchor.
- **Stability:** All bandpass centers clamped strictly to $[80\,\text{Hz}, 0.44 f_s]$ with bounded passive Q.

---

## 57. Precision Colored & Pitch-Comb Spectral Noise Workstation (`NOISE-PRO`, Engine 43)

### Primary Citations
1. M. S. Keshner, "$1/f$ Noise," *Proceedings of the IEEE*, vol. 70, no. 3, pp. 212–218, Mar. 1982.
2. R. Bristow-Johnson, "Cookbook Formulae for Audio EQ Biquad Filter Coefficients," 2005.

### Governing Equations & Stability Guards
- **Continuous $1/f^\alpha$ slope + passive pitch comb:** Paul Kellet 3-stage pink/brown shaping blended smoothly through white to first-difference blue/violet noise feeds a fixed `2048`-sample pitch-tracked comb delay ($\text{fb} \le 0.92$), dual resonant `FL_ZDF_SVF_BP` formants, LFSR metallic noise blend, and sample-and-hold clock crush.

---

## 58. Electro-Mechanical Tine Electric Piano (`FRODHES`, Engine 44)

### Primary Citations
1. G. Borin, G. De Poli, and D. Rocchesso, "Elimination of Delay-Free Loops in Discrete-Time Models of Nonlinear Acoustic Systems," *IEEE Trans. Speech and Audio Processing*, vol. 8, no. 5, pp. 597–606, Sept. 2000.
2. J. Pakarinen and D. T. Yeh, "A Review of Digital Techniques for Modeling Vacuum-Tube Guitar Amplifiers," *Computer Music Journal*, vol. 33, no. 2, pp. 85–100, Summer 2009.

### Governing Equations & Stability Guards
- **Tonebar + metallic tine + asymmetric pickup:** Warm fundamental/2nd/3rd tonebar harmonics combine with fast-decaying inharmonic tine chimes ($6.27 f_0$, $14.1 f_0$, Nyquist-gated $< 0.44 f_s$), brief key-thump transient, asymmetric soft pickup bark $f(x) = \frac{x + b}{1 + |x + b|} - \frac{b}{1 + |b|}$, and stereo suitcase tremolo.

---

## 59. Phase Distortion & Windowed Resonant PD Synthesizer (`PHASE-DIST`, Engine 45)

### Primary Citations
1. M. Ishibashi, "Electronic Musical Instrument," *U.S. Patent 4,658,691*, Apr. 1987.
2. V. Lazzarini, J. Timoney, and T. Lysaght, "The Generation of Natural-Synthetic Spectra by Means of Adaptive Frequency Modulation," *Computer Music Journal*, vol. 32, no. 2, pp. 9–22, Summer 2008.

### Governing Equations & Stability Guards
- **Piecewise-linear phase transfer + windowed resonant cosine:** Dual detuned phase accumulators pass through 7 selectable transfer functions (Saw, Square, Pulse, Double-Sine, Res-Saw, Res-Tri, Res-Trap) driven by an exponential DCW envelope, optional ring modulation, and stereo phase offset.

---

## 60. Kaegi VOSIM & Rodet FOF Time-Domain Formant Synthesizer (`VOSIM-FOF`, Engine 46)

### Primary Citations
1. W. Kaegi and S. Tempelaars, "VOSIM — A New Sound Synthesis System," *J. Audio Eng. Soc.*, vol. 26, no. 6, pp. 418–425, June 1978.
2. X. Rodet, "Time-Domain Formant-Wave-Function Synthesis," *Computer Music Journal*, vol. 8, no. 3, pp. 9–14, Fall 1984.

### Governing Equations & Stability Guards
- **Analytical time-domain formant wavelets:** Pitch-synchronous crossfade between VOSIM $\sin^2(\pi f_c t) \cdot b^k$ pulse bursts and Rodet FOF damped cosines with half-raised-cosine attack skirts across dual formants $(F_1, F_2)$ strictly clamped to `< 0.42 f_s`.

---

## 61. ADAA1 Anti-Aliased West-Coast Wavefolder (`WAVEFOLD-W`, Engine 47)

### Primary Citations
1. J. D. Parker, V. Zavalishin, and E. Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution," *Proc. DAFx-16*, Brno, pp. 137–144, Sept. 2016.
2. F. Esqueda, H. Pöntinen, V. Välimäki, and J. D. Parker, "Virtual Analog Buchla 259 Wavefolder," *Proc. DAFx-17*, Edinburgh, pp. 49–55, Sept. 2017.

### Governing Equations & Stability Guards
- **First-order antiderivative antialiasing (`ADAA1`) on $\sin(g x)$:** Using $F_1(u) = -\cos(g u)/g$ and ill-conditioned midpoint fallback $|x - x_1| < 10^{-4} \implies \sin(0.5 g (x + x_1))$, paired with DC symmetry bias, linear-FM timbre modulator, optional 2nd cascaded ADAA1 fold, analog sub-octave divider, and gentle lowpass tilt.

---

## 62. 2D Analytical Wave-Terrain Synthesizer (`TERRAIN-2D`, Engine 48)

### Primary Citations
1. A. Borgonovo and G. Haus, "Sound Synthesis by Means of Two-Variable Functions: Experimental Criteria and Results," *Computer Music Journal*, vol. 10, no. 3, pp. 57–71, Fall 1986.
2. C. Roads, *The Computer Music Tutorial*, MIT Press, 1996, ch. 6 ("Wave Terrain Synthesis").
3. S. James, "Creation of Complex Spectra Using Wave Terrain Synthesis," *Proc. ICMC*, Barcelona, pp. 243–246, 2005.

### Governing Equations & Stability Guards
- **Orbital/Lissajous trajectory over 2D surface $z(x,y)$:**
  With center $(c_x, c_y)$, radius $r \in [0.15, 1.35]$, eccentricity $e$, and integer/continuous ratio $k$:
  $$x(t) = c_x + r\cos(2\pi t), \qquad y(t) = c_y + r e \sin(2\pi k t)$$
- **Selectable analytical terrains (crossfaded):** (a) Trigonometric saddle $\sin(2x)\cos(2y)$, (b) Radial Gaussian-damped ripple $\cos(6\sqrt{x^2+y^2}) e^{-0.35(x^2+y^2)}$, (c) Chebyshev polynomial cross-surface $T_3(x) T_2(y) - 0.5\sin(x y)$, (d) Hyperbolic interference $\tanh(2.5\sin(2.5x + y) \cos(2.5y - x))$.
- **2× oversampling + DC blocker:** Evaluates terrain twice per output sample with simple average decimation and 1-pole DC blocker ($R = 0.996$) scaled to suppress foldover aliasing and zero-frequency offset.

---

## 63. 7-Voice Detuned Supersaw Synthesizer (`SUPERSAW-7`, Engine 49)

### Primary Citations
1. A. Szabo, "How to Emulate the Super Saw," Master's Thesis, KTH Royal Institute of Technology, Stockholm, 2010.
2. V. Välimäki and A. Huovilainen, "Antialiasing Oscillators in Subtractive Synthesis," *IEEE Signal Processing Magazine*, vol. 24, no. 2, pp. 116–125, Mar. 2007.

### Governing Equations & Stability Guards
- **7 PolyBLEP rising sawtooths with asymmetric Roland JP-8000 detune offsets:**
  Normalized relative frequency offsets $d_k \in \{-0.1100, -0.0629, -0.0195, 0.0, +0.0199, +0.0622, +0.1075\}$ scaled by curved detune depth $\alpha(\text{det})$ and slow per-voice thermal drift.
- **Center/side mix curve & highpass anchor:**
  $$y = g_c s_3 + g_s \sum_{k \ne 3} s_k, \qquad g_c = 1 - 0.55\,\text{mix}, \quad g_s = \frac{0.55\,\text{mix} + 0.18}{\sqrt{6}}$$
  followed by 1-pole HPF tracking $f_{hp} \approx 0.95 f_0$ (to eliminate beating sub-mud) and a stereo TPT lowpass filter with gentle soft saturation.

---

## 64. 12-Mode Euler–Bernoulli Beam & Circular Bell (`MODAL-BAR`, Engine 50)

### Primary Citations
1. N. H. Fletcher and T. D. Rossing, *The Physics of Musical Instruments*, 2nd ed., Springer, 1998, ch. 2–3.
2. J.-M. Adrien, "The Missing Link: Modal Synthesis," in *Representations of Musical Signals*, MIT Press, 1991, pp. 269–297.

### Governing Equations & Stability Guards
- **12 complex-conjugate 2-pole resonant modes:**
  $$y_k[n] = b_k x[n] + 2 r_k \cos(\omega_k)\,y_k[n-1] - r_k^2\,y_k[n-2]$$
  with frequency-dependent exponential decay $r_k = \exp(-d_k / f_s)$, material-morphable mode ratios (free-free marimba/wood bar $1, 2.756, 5.404, 8.933\dots$, vibraphone/steel beam, tubular bell, and Tibetan bowl), and mallet contact position weighting $\sin(\pi (k+1) p)$.
- **Nyquist guard & sustained energy:** Modes with $f_k \ge 0.45 f_s$ are smoothly muted; continuous subtle micro-brush shimmer keeps sustained chords musically alive and audibly balanced without blowup ($r_k \le 0.99985$).

---

## 65. 4-Corner Bilinear Vector Oscillator (`VECTOR-4P`, Engine 51)

### Primary Citations
1. D. Smith, *Sequential Circuits Prophet VS Technical Reference*, 1986.
2. J. Bowen, *Korg Wavestation Vector Synthesis Architecture*, 1990.
3. V. Välimäki, J. Pekonen, and J. Nam, "Perceptually Informed Synthesis of Bandlimited Classical Waveforms Using Integrated Polynomial Interpolation," *J. Acoust. Soc. Am.*, vol. 131, no. 1, pp. 974–986, Jan. 2012.

### Governing Equations & Stability Guards
- **Bilinear interpolation across 4 orthogonal corners $(A, B, C, D)$:**
  With clamped trajectory coordinates $(u, v) \in [0, 1]^2$ driven by manual Vector X/Y + 2D orbital LFO:
  $$y = (1-u)(1-v) A + u(1-v) B + (1-u)v C + u v D$$
  Corners are band-limited PolyBLEP/harmonic generators: (A) warm triangle/sine stack, (B) odd-harmonic hollow square, (C) glassy FM bell pair, (D) bright detuned saw. Followed by gentle stereo TPT lowpass filtering and power-preserving normalization.

---

## 66. Circular Bessel-Mode Acoustic Membrane (`MEMBRANE-DR`, Engine 52)

### Primary Citations
1. T. D. Rossing, *Science of Percussion Instruments*, World Scientific, 2000, ch. 2 ("Membranophones").
2. F. Avanzini and R. Marogna, "A Modular Physically Based Approach to the Sound Synthesis of Membrane Percussion Instruments," *IEEE Trans. Audio, Speech, and Language Processing*, vol. 18, no. 4, pp. 891–902, May 2010.

### Governing Equations & Stability Guards
- **10 Bessel-zero modes $j_{m,n}/j_{0,1}$:**
  Exact circular membrane frequency ratios $(1.000, 1.593, 2.136, 2.295, 2.652, 2.917, 3.155, 3.500, 3.600, 3.652)$ weighted by radial strike position $r_0$ and tension-coupled pitch bloom $\Delta f(t) = f_0 \cdot \beta e^{-t/\tau_p}$.
- **Exciter & body:** Short shaped noise burst + rim click + damped sinusoidal cavity + snare wire band-pass buzz, with Nyquist guard ($f_k < 0.44 f_s$) and bounded pole radii ($r_k \le 0.9998$).

---

## 67. Sympathetic Waveguide Sitar (`SYMP-SITAR`, Engine 53)

### Primary Citations
1. J. O. Smith III, "Physical Modeling Using Digital Waveguides," *Computer Music Journal*, vol. 16, no. 4, pp. 74–91, Winter 1992.
2. S. Siddiq, "A Physical Model of the Nonlinear Sitar String," *Archives of Acoustics*, vol. 37, no. 1, pp. 73–79, 2012.
3. V. Välimäki, J. Pakarinen, C. Erkut, and M. Karjalainen, "Discrete-Time Modelling of Musical Instruments," *Reports on Progress in Physics*, vol. 69, pp. 1–78, 2006.

### Governing Equations & Stability Guards
- **Fractional-delay waveguide + parabolic *jawari* bridge grazing:**
  A fixed `2048`-sample circular delay line (zero RT allocation) read via linear fractional interpolation feeds a 1-pole loop damping filter and soft *jawari* asymmetric grazing nonlinearity ($x_g = x + j \cdot \max(0, x - \theta)^2 / (1 + |x|)$) with DC blocking and energy clamp (`[-1.5, 1.5]`), guaranteeing passivity under sustained feedback (`fb <= 0.997`).
- **4 passive sympathetic drone resonators:** Tuned to $\{1, 1.5, 2, 3\} \cdot f_0$ (tonic, fifth, octave, twelfth) excited weakly by the primary string and a continuous subtle tanpura shimmer for authentic sympathetic sustain.

---

## 68. Fractional Brownian Motion Harmonic Drone (`FBM-DRONE`, Engine 54)

### Primary Citations
1. R. F. Voss and J. Clarke, "1/f Noise in Music: Music from 1/f Noise," *J. Acoust. Soc. Am.*, vol. 63, no. 1, pp. 258–263, Jan. 1978.
2. P. Kellet, "Pink Noise Filter Coefficients," *MusicDSP Archive*, 1999.

### Governing Equations & Stability Guards
- **Continuous $1/f^\beta$ noise shaping + 6-band high-Q harmonic TPT resonator bank:**
  Paul Kellet 3-stage pink/brown spectrum blended smoothly with white and slow fractal drift excites 6 parallel bandpass TPT resonators tuned to selectable chordal intervals (Root/Fifth, Minor 9, Major 7, Suspended, Quartal, Harmonic Series), summed with a warm sub-drone sine and stereo breath drift. All filter frequencies clamped strictly to $[40\,\text{Hz}, 0.44 f_s]$ with passive Q bounds.

---

## 69. 4-Note Chord Memory Workstation Engine (`CHORD-MEM`, Engine 55)

### Primary Citations
1. V. Välimäki and A. Huovilainen, "Antialiasing Oscillators in Subtractive Synthesis," *IEEE Signal Processing Magazine*, vol. 24, no. 2, pp. 116–125, Mar. 2007.
2. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018.

### Governing Equations & Stability Guards
- **12 musically curated 4-note voicings:** Major, Minor, Maj7, Min7, Dom7, Sus4, Sus2, Fifth+Oct, Min9, Maj9, Dim7, and Power+9th with selectable drop/inversion offsets (`0..3`), per-note PolyBLEP saw/pulse/tri morph, detuned unison chorus spread, and velocity/envelope-driven resonant TPT lowpass filter.
- **Equal-power scaling:** Normalized by $1/\sqrt{4} = 0.5$ to keep chord RMS aligned with mono-root engines across all voicings and registers.

---

## 70. `SEQ 1024` 17 Trig Conditions & Linear SMF `.mid` Player (`libs/fl_seq/`)

### Primary Citations
1. MIDI Manufacturers Association (MMA), *The Complete MIDI 1.0 Detailed Specification — Standard MIDI-File Spec. 1.0*, 1996.
2. Elektron Music Machines, *Deterministic Conditional Triggering Reference* (functional concept only; clean-room implementation).

### Governing Equations & Guarantees
- **17 Conditional Trigger Rules (`FL_TRIG_ALWAYS` through `FL_TRIG_4_4`):** Evaluated deterministically in `fl_seq_process_block()` prior to probability roll using per-track `loop_count` (incremented on wrap to step `0`), `last_step_fired`, neighbor track `t-1` state, and global `fill_active` flag. Persisted in `FLS2` TLV **version 2** (`21 B` sparse records) with backward-compatible decoding of `FLS2` **version 1** (`20 B`).
- **Standard MIDI File (Type 0 / Type 1) Parser & RT Player:** Parses `MThd` + `MTrk` chunks with bounds-checked 4-byte Variable-Length Quantities (VLQ), running status, Note On (`vel=0` -> Note Off), Note Off, CC1/CC123, Pitch Bend, Channel Pressure, SysEx skip, and Meta Tempo `0xFF 0x51`. Converts all ticks to sorted absolute `double time_sec` events during control-thread load (capped at `65,536` events) so audio-thread playback is strictly zero-malloc and lock-free.

---

## 71. Dual-Scene 12-Oscillator Hybrid Synthesizer (`TIDAL-DS`, Engine 56)

### Primary Citations
1. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018 (Ch. 4–5: TPT SVF, 4-pole Transistor Ladder, Ch. 5.3 Sallen-Key K35 with HPF feedback path, Ch. 5.5 coupled 4-pole Diode Ladder, passive SEM multimode SVF).
2. F. Fontana and M. Civolani, "Modeling of the EMS VCS3 Voltage-Controlled Filter as a Nonlinear Filter Network," *IEEE Trans. Audio, Speech, and Language Processing*, vol. 18, no. 4, pp. 760–772, May 2010.
3. W. C. Pirkle, *Designing Audio Effect Plugins in C++*, 2nd ed., Focal Press, 2019/2021 (ZDF K35 Sallen-Key topology).
4. V. Välimäki and A. Huovilainen, "Antialiasing Oscillators in Subtractive Synthesis," *IEEE Signal Processing Magazine*, vol. 24, no. 2, pp. 116–125, Mar. 2007 (PolyBLEP/BLAMP, pulse DC cancellation $-(2\,\text{pw}-1)$, hard-sync reset correction).
5. J. D. Parker, V. Zavalishin, and E. Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution," *Proc. DAFx-16*, Brno, pp. 137–144, Sept. 2016 (double-precision ADAA2 waveshaping).
6. L. de Soras, *HIIR — Oversampling and Hilbert Transform Library* (4-coefficient elliptic polyphase IIR halfband decimator, $-63.82\,\text{dB}$ stopband attenuation).
7. K. Karplus and A. Strong, "Digital Synthesis of Plucked-String and Drum Timbres," *Computer Music Journal*, vol. 7, no. 2, pp. 43–55, Summer 1983.
8. D. A. Jaffe and J. O. Smith, "Extensions of the Karplus-Strong Plucked-String Algorithm," *Computer Music Journal*, vol. 7, no. 2, pp. 56–69, Summer 1983 (first-order Thiran allpass fractional delay $a = (1 - \mu)/(1 + \mu)$ and pick-position comb).

### Mathematical Upgrades Over V1 Prototype
1. **Zero mutable process globals:** Per-voice Dual-Scene slab state (`voice_state_size`) and `sample_rate`-calibrated cutoff LUTs + 16 procedural band-limited wavetables (`shared_state_size`).
2. **Strict $f_s$ invariance:** Double-precision prewarping $g = \tan(\pi f_c / f_s)$ clamped to $f_c \le 0.45 f_s$; exact RC envelope coefficient $\alpha = 1 - \exp(-\ln(1001) / (T f_s))$; $f_s$-scaled analog drift and $3.0\,\text{ms}$ steal fade.
3. **Coupled 4-pole Diode Ladder (Zavalishin Ch. 5.5):** Replaces V1's heuristic feedback term with exact backward-coupled coefficients ($\gamma_1..\gamma_4, G_1..G_4, k \in [0, 17]$) and `tanh` stabilization.
4. **Sallen-Key K35 LPF (Zavalishin Ch. 5.3 / Pirkle):** Restores the missing HPF stage in the resonance feedback path ($S_{35} = G(s_1 - s_2)$ with diode `tanh` clipping, $k \in [0, 1.98]$).
5. **Ladder 4P & OB-Xd SEM:** Adds per-stage transistor `tanh` saturation, $k \in [0, 3.92]$ bound, and $(1 + 0.5k)$ passband compensation on Ladder; passive damping $R = 1/(2Q)$ continuous SEM multimode morph on OB-Xd.
6. **Pulse DC cancellation & stereo HIIR 2×:** Applies exact $-(2\,\text{pw} - 1)$ correction on PolyBLEP pulse, PolyBLEP hard-sync discontinuity correction, and elliptic HIIR 2× decimation on **both** Mid and Side channels in `MODRN`.
7. **Double-precision ADAA2 & DC blocker:** Uses `fl_orig_math.h` ADAA2 kernels plus an $f_s$-invariant stereo DC blocker ($f_c = 20\,\text{Hz}$) per scene and output stage.
8. **2048-sample Thiran Allpass Karplus-Strong & 1024-sample Comb:** Removes V1's stride octaver hack and no-op loop; reaches $\sim 24\,\text{Hz}$ at $48\,\text{kHz}$ with flat-magnitude Thiran fractional delay, pick-position comb, and `tanh`-guarded feedback (`|fb| <= 0.92`).

---

## 72. Missing Core Engine, Workstation & Wave 3 (`D-2`) Corrections

### 72.1 `VA PRO` (Engine 1 — `fl_engine_vapro.c`)
- **Citations:** V. Välimäki and A. Huovilainen, *IEEE SPM* 2007 (PolyBLEP); F. Esqueda et al., *DAFx-16* (PolyBLAMP); V. Zavalishin, *The Art of VA Filter Design*, 2018 (NR2 ZDF); J. D. Parker et al., *DAFx-16* (ADAA2); L. de Soras, *HIIR* 2× elliptic halfband.
- **Implementation:** 3 PolyBLEP/PolyBLAMP VCOs + Sub + Paul Kellet pink/white noise + slow thermal pitch/cutoff drift + 2× HIIR elliptic oversampling + NR2 nonlinear ZDF filters + cubic ADAA2 output saturation + DC blocker.

### 72.2 `SEEDS` (Engine 3 — `fl_engine_seeds.c`)
- **Citations:** X. Serra and J. O. Smith III, *CMJ* 1990 (additive/partials); J. D. Parker et al., *DAFx-16* (ADAA2); V. Zavalishin, 2018 (ZDF SVF).
- **Implementation:** 4-seed waypoint morphing synthesizer (`ADD`/`RM`/`FM`/`HYBRD`) with auto-trajectory (`loop`/`ping-pong`), per-seed envelope (`PLUCK`/`SWELL`/`SPARK`), 2× oversampled nonlinear ZDF SVF, ADAA2 saturation, HIIR decimation, and stereo grain side.

### 72.3 `HYPER8` (Engine 4 — `fl_engine_hyper8.c` + `fl_hyper8_*.c`)
- **Citations:** J. M. Chowning, "The Synthesis of Complex Audio Spectra by Means of Frequency Modulation," *J. Audio Eng. Soc.*, vol. 21, no. 7, pp. 526–534, Sept. 1973; M. Ishibashi, *U.S. Pat. 4,658,691* (PD).
- **Implementation:** 8-operator morphed DAG FM/PM/PW/Sync/PD synthesizer with 8-slot algorithm morphing, 8 wave tables, group envelopes, 3 LFOs, and dual filter stage.

### 72.4 `SMAT 40`, Voice `FLAVOUR` & Seamless Sound Switching (`SSS`)
- **Sources:** `libs/fl_core/src/fl_smat.c`, `fl_voice_mgr.c`, `fl_voice_render.c`, `fl_track_dsp.c`.
- **`SMAT 40`:** 40-slot modulation matrix per track with `via` secondary source scaling, selectable curves (linear, exp, S-curve, quantize), unipolar/bipolar polarity, and bypass flag (all finite/bounds guarded).
- **Voice `FLAVOUR` & `SSS`:** Deterministic per-voice analog spread (pitch/cutoff/pan variance seeded per voice) and seamless track-switching tail preservation so releasing notes complete naturally across preset/track changes.

### 72.5 Sequencer `micro_ticks` & Tempo-Dependent Swing (`fl_seq_engine.c`)
- **Primary Citation:** A. Friberg and A. Sundström, "Swing ratios and ensemble timing in jazz performance: Evidence for a common rhythmic pattern," *Music Perception*, vol. 19, no. 3, pp. 333–349, Spring 2002.
- **Equations Implemented (Wave 3 `D-2`):**
  - Positive `micro_ticks` (`+1..+48`): RT-safe static delayed queue (`pending_micro[64]`), $\Delta = T_{\text{step}} \cdot \text{micro\_ticks} / 96$.
  - Negative `micro_ticks` (`-48..-1`): per-track 1-step lookahead firing at $t_{\text{grid}} - T_{\text{step}} \cdot |\text{micro\_ticks}| / 96$, guarded by `early_fired_step[t]` to prevent double-triggers.
  - Tempo-compressed swing ratio: $s_{\text{eff}} = s \cdot \mathrm{clamp}(1 - 0.55 \cdot \max(0, \text{BPM} - 100) / 200,\; 0.45,\; 1.0)$.

### 72.6 Wave 3 (`D-2`) `FS`-Invariance Fixes & Deviations
- **`PHISEM` (Engine 22, `fl_engine_phisem.c`):** Converted `sys_decay`, `snd_decay` (added Cook 1997 secondary sound-decay envelope), `gate_smooth`, cavity pole radius $r = \exp(-\pi\,\text{BW}/f_s)$, Poisson collision probability ($\times 48000 / f_s$), and stereo DC blocker (now applied to **both** L & R) to strictly $f_s$-invariant formulas.
- **`PORT-HAM` (Engine 27, `fl_engine_portham.c`):** Replaced pitch-dependent damping `1 - (...)/sub` with $f_s$- and $f_0$-invariant resistive damping $\exp(-0.5\,\gamma / (f_s \cdot \text{sub}))$ yielding constant physical decay time in seconds.
- **`BRASS-LIP` (Engine 18, `fl_engine_brass_lip.c`):** Replaced fixed `0.985f` DC blocker with $\exp(-2\pi \cdot 35 / f_s)$ and upgraded bore fractional delay read from linear interpolation to 4-point cubic Hermite (Catmull-Rom) interpolation.

### 72.7 Wave 5 (`D-4`) Engine & Sequencer Parity Upgrades
- **`LYRIC-VOX` (Engine 32, `fl_engine_lyric_vox.c`):** Expanded parallel formant bank from 3 (`F1..F3`) to **6** (`F1..F5` + Sundberg singer's formant cluster near `2.95 kHz`; Sundberg, *The Science of the Singing Voice*, 1987).
- **`QUANTUM` (Engine 23, `fl_engine_quantum.c`):** Added optional **64-pt Split-Step Fourier** radix-2 FFT/IFFT wavepacket propagation mode (`m0 > 0.88`, preserving existing 4 wells for `m0 <= 0.88`; Feit, Fleck & Steiger, *J. Comput. Phys.* 47, 1982).
- **`PORT-HAM` (Engine 27, `fl_engine_portham.c`):** Added **6 selectable Port-Hamiltonian ODE potentials** (Duffing default for `m6 <= 0.35`, Van der Pol–Duffing, Pendulum, Morse, Double-Well, and Toda lattice) integrated with symplectic Störmer–Verlet.
- **`SEQ 1024` 8-Track & `FLS2` v3:** Expanded `FL_SEQ_MAX_TRACKS` from `4 → 8` with backward-compatible `FLS2` v1/v2/v3 loading, 64-bit non-isochronous `Aksak`, `FL-PAT v2` parser, and 5 priority `GEN LAB` engines (`ORACL`, `WITEK`, `XRONO`, `SERIS`, `MORPH` 1D OT).

---

## 73. Wave W3: Quad-Phase Slope Generator, Asymmetric SMAT Slew & Clean-Room Arpeggiator

### Primary Citations
1. U. Zölzer, *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011 (Ch. 2 & 4: asymmetric first-order RC attack/release smoothing / slew limiting).
2. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018 (exact $f_s$-invariant exponential RC coefficient $\alpha = 1 - e^{-\Delta t / \tau}$).
3. E. Bjorklund, *The Theory of Rep-Rate Pattern Generation in the SNS Timing System*, SNS-NOTE-CNTRL-99, Los Alamos National Laboratory, 2003 (Euclidean $(k, n)$ rhythm distribution).
4. A. Friberg and A. Sundström, "Swing ratios and ensemble timing in jazz performance," *Music Perception*, vol. 19, no. 3, pp. 333–349, Spring 2002 (tempo-dependent swing compression).
5. J. O. Smith III, *Physical Audio Signal Processing*, W3K Publishing, 2010 (quadrature phase offsets and piecewise shaped ramp functions).

### Governing Equations & Stability Guards
- **Quad-phase Slope Generator (`libs/fl_dsp/src/fl_slope_gen.c`):** Clean-room $f_s$-invariant C11 function generator supporting `AD_ONESHOT`, `AR_SUSTAIN`, and `LOOPING_LFO`. For normalized phase $u_k = \mathrm{frac}(\phi + k \cdot (0.05 + 0.25 s_{\text{shift}}))$ ($k \in \{0..3\}$) and rise breakpoint $r = \mathrm{clamp}(0.02 + 0.96\,s_{\text{shape}}, 0.02, 0.98)$:
  - Rise ($u_k < r$): $y_k = (u_k / r)^{\gamma}$, Fall ($u_k \ge r$): $y_k = ((1 - u_k) / (1 - r))^{\gamma}$, where $\gamma = 2^{-2 s_{\text{slope}}} \in [0.25, 4.0]$ morphs continuously from logarithmic to linear to exponential contours.
  - Optional corner-rounding low-pass smoother $\alpha_s = 1 - e^{-1 / (f_s \tau_s)}$ keeps outputs strictly finite and bounded inside $[0, 1]$.
- **Asymmetric per-slot SMAT slew (`fl_smat_eval_rt`):** Each modulation slot applies independent rise/fall RC time constants ($\tau_{\uparrow}, \tau_{\downarrow}$) via $\alpha = 1 - e^{-\Delta t / \tau}$, returning bit-identical values to `fl_smat_eval()` when both time constants are `0`.
- **Clean-room Arpeggiator (`libs/fl_seq/src/fl_arp.c`):** 8 deterministic modes (`UP`, `DOWN`, `UP_DOWN`, `DOWN_UP`, `RANDOM`, `AS_PLAYED`, `CHORD`, `EUCLID`), octaves `[1..4]`, latch, BPM sync (`[0..9]` subdivisions), gate `[5..100%]`, swing `[0..0.45]`, ratchet `[1..4]`, and Bjorklund Euclidean mask $(k, n)$ with `xorshift32` PRNG and `FLA3` v1 CRC-32 TLV serialization. Zero globals, zero RT allocation.

---

## 74. Wave W4: Expanded 30-FX Studio Suite, 24-Band Vocoder & 3 Global Send/Return Buses

### Primary Citations
1. R. Bristow-Johnson, "Cookbook Formulae for Audio EQ Biquad Filter Coefficients," 1994/2005; U. Zölzer, *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011 (4-band parametric EQ & soft-knee dynamics).
2. D. Giannoulis, M. Massberg, and J. D. Reiss, "Digital Dynamic Range Compressor Design — A Tutorial and Analysis," *J. Audio Eng. Soc.*, vol. 60, no. 6, pp. 399–408, June 2012 (stereo-linked VCA log-domain compressor with sidechain HPF).
3. D. K. Weaver, "A Third Method of Generation and Detection of Single-Sideband Signals," *Proc. IRE*, vol. 44, no. 12, pp. 1703–1705, Dec. 1956 (6-pole IIR allpass quadrature Hilbert transform for SSB frequency shifting).
4. J.-M. Jot and A. Chaigne, "Digital Delay Networks for Designing Artificial Reverberators," *Proc. 90th AES Convention*, Paris, 1991; M. A. Gerzon, "Synthetic Stereo Reverberation," *Studio Sound*, vol. 13, 1971 (orthogonal $4\times 4$ Householder feedback matrix $H = I - \frac{2}{N}\mathbf{1}\mathbf{1}^T$).
5. H. Dudley, "Remaking Speech," *J. Acoust. Soc. Am.*, vol. 11, no. 2, pp. 169–177, 1939; J. L. Flanagan, *Speech Analysis Synthesis and Perception*, 2nd ed., Springer, 1972 (24-band ZDF TPT channel vocoder).
6. K. J. Werner, V. Nangia, A. Bernardini, J. O. Smith III, and A. Sarti, "An Improved and Generalized Diode Clipper Model for Wave Digital Filters," *Proc. DAFx-15*, Trondheim, 2015; J. Chowdhury, `chowdsp_wdf` (`BSD-3-Clause`).
7. A. Wright, E.-P. Damskägg, L. Juvela, and V. Välimäki, "Real-Time Guitar Amplifier Emulation with Deep Learning," *Applied Sciences*, vol. 10, no. 3, p. 766, 2020 (recurrent GRU+MLP black-box preamp topology, `1→8→1`).
8. C. Roads, *Microsound*, MIT Press, 2001 (dual-tap Hann-windowed granular pitch shifting & orthogonal stereo diffusion via `signalsmith-dsp`, `MIT`).

### Governing Equations & Stability Guards
- **4-Band RBJ EQ (`FL_FX_EQ4B`):** Low-shelf ($100\,\text{Hz}$), two peaking mid bands ($600\,\text{Hz}$, $2.8\,\text{kHz}$), high-shelf ($8\,\text{kHz}$); gain clamped to $[-12, +12]\,\text{dB}$ with finite-state guards and `b0..a2` refreshed only on parameter delta.
- **Stereo VCA Bus Compressor (`FL_FX_BUS_COMP`):** 80 Hz one-pole sidechain HPF, stereo-linked peak detector in dB, smooth quadratic soft knee ($W = 6\,\text{dB}$), attack/release RC coefficients derived from $f_s$, bounded makeup gain.
- **6-Pole Hilbert SSB (`FL_FX_RING_HILB`):** Parallel 3-section allpass pair ($\pi/2$ phase difference across $[80\,\text{Hz}, 0.42 f_s]$) forming analytic signal $(I, Q)$ mixed with quadrature oscillator $(\cos\omega_s t, \sin\omega_s t)$.
- **Clean-Room 4×4 Householder Diffuse Reverb (`FL_FX_HOUSEHOLDER`):** Four cascaded stages of four mutually prime delay lines mixed by orthogonal $H_4 = I - \frac{1}{2}\mathbf{1}\mathbf{1}^T$ (strictly unit-norm preserving) with per-line one-pole LP damping.
- **24-Band ZDF Channel Vocoder (`FL_FX_VOCODER`):** Log-spaced TPT SVF bandpass pairs ($100..7500\,\text{Hz}$, clamped $< 0.44 f_s$); modulator band envelopes (external `mod_mono` or internal vowel-formant pulse/noise proxy when `mod_mono == NULL`) multiply carrier bands with controllable band shift, release decay, brightness tilt, and `tanh` safety limiting.
- **WDF Diode Clipper (`FL_FX_WDF_DIODE`):** `chowdsp::wdft` parallel RC + antiparallel `DiodePairT` wave digital filter solving the implicit Shockley nonlinearity without iterative algebraic loops; caller-owned `double` capacitor state keeps multi-instance RT execution zero-heap.
- **Neural GRU Preamp (`FL_FX_NN_PREAMP`):** Pure C11 + `fl_simd.h` 4-wide SIMD `1→8→1` gated GRU + `tanh` MLP morphing between baked Tube (triode asymmetric) and Tape (magnetic hysteresis) weights; zero globals, zero heap, denormal flush to `0.0f` below `1e-18f`.
- **Granular Pitch Shifter (`FL_FX_PITCH_STR`):** Caller-owned 4096-sample circular buffer with dual Hann-windowed fractional read taps (`-12..+12` semitones) feeding `signalsmith::mix::Hadamard<float, 2>` orthogonal stereo diffusion.
- **3 Global Send/Return Buses (`libs/fl_core/src/fl_send_bus.c`):** Each track carries atomic send levels `[0..1]` for 3 buses (defaults: `FDN8 REV`, `PING-PONG`, `SHIMMER`). Buses accumulate active non-muted track taps (+ `SMAT` `SEND1`/`SEND2`), silence-gate automatically after tail cooldown (`0%` CPU when all sends are `0`), and sum scaled returns ahead of the master BS.1770-4 limiter.

---

## 75. Wave W5: 11-Engine Synthesis Expansion (`57 → 68`)

### Primary Citations
1. X. Serra and J. O. Smith III, "Spectral Modeling Synthesis," *Computer Music Journal*, vol. 14, no. 4, pp. 12–24, 1990; A. Freed, X. Rodet, and P. Depalle, "Synthesis and Control of Hundreds of Sinusoidal Partials," *Proc. ICMC*, 1993 (`ADDITIVE-64`, Engine 57).
2. V. Välimäki and A. Huovilainen, *IEEE SPM*, vol. 24, no. 2, pp. 116–125, Mar. 2007; V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, 2018; J. D. Parker et al., *Proc. DAFx-16* (`BS-MONO`, Engine 58; `PROPHET-R4`, Engine 62).
3. J.-M. Jot and A. Chaigne, *Proc. 90th AES Conv.*, 1991; G. Fant, *Acoustic Theory of Speech Production*, 1960 (`GRIMM`, Engine 59).
4. C. Roads, *Microsound*, MIT Press, 2001; W. Verhelst and M. Roelands, "An Overlap-Add Technique Based on Waveform Similarity (WSOLA)," *Proc. IEEE ICASSP*, 1993 (`GRNSM`, Engine 60).
5. J. M. Chowning, "The Synthesis of Complex Audio Spectra by Means of Frequency Modulation," *J. Audio Eng. Soc.*, vol. 21, no. 7, pp. 526–534, Sept. 1973 (`FM6-DX`, Engine 61; 32 DX7 algorithms + 128/155/4104-byte `.syx` parser).
6. E. Gillet, *Mutable Instruments Eurorack DSP* (`MIT`, `third_party/mi`): `braids::MacroOscillator` (`MI-BRAIDS`, Engine 63), `rings::{Resonator,String,FMVoice}` (`MI-RINGS`, Engine 64), `warps::{Oscillator,Modulator}` (`MI-WARPS`, Engine 65), plus clean-room $f_s$-invariant macro engines `MI-PLAITS` (Engine 66, 16 paradigms) and `MI-ELEMENTS` (Engine 67, coupled blow/bow/strike exciter + 12-mode stereo modal/sympathetic resonator).

### Governing Equations & Stability Guards
- **Solo-authored kernels (`57..60`):** Ported cleanly from `fl_orig/kernels/` into zero-global, zero-heap multi-instance `fl_engine_vtable_t` TUs (`voice_state_size <= 24 KB`), with strict Nyquist muting, passive feedback bounds, and $f_s$-invariant damping/RC smoothing.
- **`FM6-DX` (`61`) & `PROPHET-R4` (`62`):** Implemented 100% clean-room in C11 (`Apache-2.0`, zero V1 GPL `p5_dsp.c`). `FM6-DX` evaluates all 32 classic 6-operator topologies via immutable `.rodata` routing masks with self-feedback on Op 6; `PROPHET-R4` couples dual PolyBLEP/BLAMP VCOs with hard sync, Poly-Mod (Osc B + Env → Pitch/PW/Cutoff), and a soft-saturated 4-pole Curtis-style ZDF ladder.
- **Mutable Instruments Adapters (`63..65`) & Clean-Room Macros (`66..67`):** Vendored pure `MIT` `braids`, `rings`, `warps` compile inside isolated `fl_mi_vendor` (`-DTEST=1`, zero warning leakage), wrapped with exact $f_s$ pitch compensation (`log2(96000/fs)*12*128`), 20 Hz DC blocking, and soft `tanh` headroom limiting.




---

## 76. SoundFont 2.01/2.04 Container, SFZ Mapping & Hermite Cubic Resampling (`libs/fl_audio_io/src/fl_sf2_sfz.c`, `libs/fl_engines/src/fl_engine_rompler_sf.c`)

### Primary Citations
1. E-mu Systems / Creative Technology, *SoundFont Technical Specification 2.01 / 2.04*, 1998–2005 (RIFF/`sfbk` hierarchy: `INFO`/`INAM`, `sdta`/`smpl` 16-bit PCM, `pdta`/`shdr`, `ibag`, `igen`).
2. O. Niemitalo, "Polynomial Interpolators for High-Quality Resampling of Oversampled Audio," *Musical Signal Processing Notes*, 2001 (4-point, 3rd-order Hermite / Catmull-Rom polynomial evaluation).

### Governing Equations & Correspondence
- **4-point Hermite cubic interpolation** on normalized fractional sample index $i_1 + \mu$, $\mu \in [0, 1)$:
  $$c_0 = y_1,\quad c_1 = \tfrac{1}{2}(y_2 - y_0),\quad c_2 = y_0 - \tfrac{5}{2}y_1 + 2y_2 - \tfrac{1}{2}y_3,\quad c_3 = \tfrac{1}{2}(y_3 - y_0) + \tfrac{3}{2}(y_1 - y_2)$$
  $$y(i_1 + \mu) = ((c_3 \mu + c_2)\mu + c_1)\mu + c_0$$
  Implemented with Horner's rule across 256-sample power-of-two tables (`3` band-limited octave zones: 24, 14, and 7 harmonics) for alias-free playback and `FS` invariance across `8 kHz`–`384 kHz`.
- **Bounds & Security Guards (`fl_sf2_load_memory`, `fl_sfz_parse_text`):** All RIFF chunk sizes, padded odd-byte lengths, `shdr` offsets, and `ibag`/`igen` index slices are strictly checked against input buffer length, capped at `128` zones and `16M` total frames, zero mutable globals, zero memory leaks on error.
- **Post-Saturation DC Blocker:** `45 Hz` 1-pole high-pass placed strictly *after* `tanh()` to cancel asymmetric harmonic DC offset across all 8 instrument zones.

---

## 77. Wave G1: `WSEQ`, `SLICE`, `MI-BEADS`, `USER-DSP`, Deep Modulation & 30-Mode ARP

### Primary Citations
1. J. P. Bello, L. Daudet, S. Abdallah, C. Duxbury, M. Davies, and M. B. Sandler, "A Tutorial on Onset Detection in Music Signals," *IEEE Trans. Speech Audio Process.*, vol. 13, no. 5, pp. 1035–1047, Sept. 2005 (`SLICE` spectral-flux / High-Frequency Content transient detector).
2. C. Roads, *Microsound*, MIT Press, 2001 (`MI-BEADS` polyphonic granular density/size/pitch/attenurandomizer cloud synthesis).
3. D. Phillips and Korg Wavestation Architecture (1990); U. Zölzer, *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011 (`WSEQ` equal-power cosine/sine crossfade wave sequencing).
4. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, 2018 (audio-rate filter FM: instantaneous bilinear prewarped gain $g[n] = \tan(\pi \operatorname{clamp}(f_c \cdot 2^{\beta x_{\text{fm}}[n]}, 20, 0.45 f_s) / f_s)$).

### Governing Equations & Stability Guards
- **`WSEQ` (#69):** 8-stage wave table cycle (Saw, Pulse, Tri, Sine, Organ, Bell, Vocal, Metallic) advancing by $f_{\text{step}} \in [0.25, 16]\,\text{Hz}$ with equal-power crossfade $a(u) = \cos(\tfrac{\pi}{2} u)$, $b(u) = \sin(\tfrac{\pi}{2} u)$ so RMS stays flat across transitions.
- **`SLICE` (#70):** Deterministic internal multi-transient 16-slice rhythmic/harmonic loop buffer indexed by $\text{slice} = (\text{midi\_note} + \lfloor 15 \cdot \text{offset}\rfloor) \bmod 16$; Hann-windowed edges prevent clicks on jump/reverse, plus stereo bit/rate-agnostic pitch shift.
- **`MI-BEADS` (#71):** Dual-buffer granular cloud engine with up to 4 overlapping Hann-windowed micro-grains inside a caller-owned ring buffer (no heap allocation, zero globals), deterministic xorshift32 attenurandomizer for grain start/pitch/pan, and soft-`tanh` scorched/tape feedback.
- **`USER-DSP` (#72):** First-class synthesis engine slot in `fl_engine_registry.c` providing clean-room sine/overtone carrier output on standalone voices and routing seamlessly to the per-track sandboxed `wasm3` slot when loaded in `fl_core_t`.
- **Audio-Rate ZDF Filter FM:** `fl_zdf_process_sample_fm(f, x, fm_oct)` clamps `fm_oct` to `[-4.0, +4.0]` and effective cutoff strictly below `0.45 * fs` before evaluating `tan()`.

---

## 78. Wave G2: Complete 59-FX Studio Suite (`31 → 59`) & Momentary Live Punch-In FX

### Primary Citations
1. J. D. Parker, V. Zavalishin, and E. Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution," *Proc. DAFx-16*, Brno, pp. 137–144, Sept. 2016 (`ADAA_CLIP`, `WAVEFOLDER`, `OVERDRIVE`, `FUZZ`).
2. D. T. Yeh, J. S. Abel, and J. O. Smith III, "Automated Physical Modeling of Nonlinear Audio Circuits for Real-Time Audio Effects — Part I: Theoretical Development," *IEEE Trans. Audio, Speech, and Language Processing*, vol. 18, no. 4, pp. 728–737, May 2010 (`AMP_CAB`, asymmetric soft clipping + speaker cab EQ).
3. J. Chowdhury, "Real-Time Physical Modelling for Analog Tape Machines," *Proc. DAFx-19*, Birmingham, pp. 1–8, Sept. 2019; D. C. Jiles and D. L. Atherton, "Theory of Ferromagnetic Hysteresis," *J. Magnetism and Magnetic Materials*, vol. 61, pp. 48–60, 1986 (`TAPE_PLUS` magnetic hysteresis + wow/flutter).
4. J. Dattorro, "Effect Design, Part 1: Reverberator and Other Filters," *J. Audio Eng. Soc.*, vol. 45, no. 9, pp. 660–684, Sept. 1997 (`PLATE_DATT` figure-eight tank topology).
5. J. Parker and S. Bilbao, "Spring Reverberation: A Physical Perspective," *Proc. DAFx-09*, Como, 2009 (`SPRING_REV` cascaded dispersive allpass chirp chain).
6. S. H. Linkwitz, "Active Crossover Networks for Noncoincident Drivers," *J. Audio Eng. Soc.*, vol. 24, no. 1, pp. 2–8, Jan. 1976 (`MB_SAT` 3-band phase-coherent crossover).
7. D. Giannoulis, M. Massberg, and J. D. Reiss, "Digital Dynamic Range Compressor Design — A Tutorial and Analysis," *J. Audio Eng. Soc.*, vol. 60, no. 6, pp. 399–408, June 2012 (`DE_ESSER`, `NOISE_GATE`, `PAR_COMP`, `TRANSIENT_PRO`).
8. D. K. Weaver, "A Third Method of Generation and Detection of Single-Sideband Signals," *Proc. IRE*, vol. 44, no. 12, pp. 1703–1705, Dec. 1956 (`FREQ_SHIFT`).
9. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018 (`AUTO_WAH`, `FORMANT`, `COMB`).
10. U. Zölzer, *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011 (`EXCITER`, `SUB_BASS`, `AUTOPAN_TREM`, `VIBRATO`, `STEP_GATE`, `LOFI_VINYL`, `STEREO_IMG`, `REV_DELAY`, `JUNO_CHORUS`, `SPACE_ECHO`, `DUB_DELAY`).

### Governing Equations & Stability Guards
- **Drive & Nonlinear Suite (`31..38`):**
  - `OVERDRIVE`: pre-emphasized soft asymmetric `tanh` + tone lowpass.
  - `FUZZ`: high-gain octave/hard-knee diode saturation with bias Sag clamp.
  - `WAVEFOLDER`: ADAA1 sine fold $F_1(u) = -\cos(g u)/g$ with ill-conditioned midpoint fallback $|x - x_1| < 10^{-4}$ plus DC blocker.
  - `AMP_CAB`: two-stage triode clip + 3-pole cabinet lowpass/presence/highpass voicing.
  - `EXCITER`: high-pass sidechain odd/even harmonic generator blended cleanly above cutoff.
  - `SUB_BASS`: zero-crossing polarity flip-flop / 1-pole smoothed sub-octave divider mixed below $140\,\text{Hz}$.
  - `ADAA_CLIP`: ADAA1 hard/soft cubic clipper with continuous knee morph.
  - `TAPE_PLUS`: compact Jiles-Atherton differential hysteresis state ($M_{n+1} = M_n + \Delta H \cdot (M_{\text{an}} - M_n) / (k(1-c) - \alpha(M_{\text{an}} - M_n))$) clamped to $[-1.5, 1.5]$ with slow sine wow/flutter delay modulation and head bump.
- **Filter & Modulation Suite (`39..46`):**
  - `AUTO_WAH`: envelope follower driving TPT SVF bandpass/lowpass center ($160\,\text{Hz}..4.2\,\text{kHz}$).
  - `FORMANT`: 3 parallel TPT SVF bandpass formants morphing continuously across vowels A–E–I–O–U.
  - `COMB`: pitch/time circular comb delay (`fb` clamped to `[-0.92, +0.92]`) with damping LPF.
  - `AUTOPAN_TREM`: quadrature sinusoidal/triangle LFO amplitude & equal-power stereo panning.
  - `VIBRATO`: pure-wet fractional linear delay line modulated by sine LFO (`0.5..12 Hz`).
  - `STEP_GATE`: 16-step rhythmic trance gate envelope with configurable pattern mask & edge smoothing (`>= 1 ms`).
  - `FREQ_SHIFT`: 6-pole allpass Hilbert quadrature pair modulated by $(\cos\omega_s t, \sin\omega_s t)$ for true linear Hz shifting.
  - `LOFI_VINYL`: wow/flutter pitch drift, dust crackle impulse generator (seeded PRNG), and vintage RIAA bandpass roll-off.
- **Dynamics & Imaging Suite (`47..52`):**
  - `DE_ESSER`: split-band 4–9 kHz TPT bandpass sibilance detector applying fast soft gain reduction only to upper band.
  - `NOISE_GATE`: hysteresis open/close threshold envelope follower with attack/hold/release smoothing.
  - `MB_SAT`: 2-band/3-band crossover with independent low/mid/high soft `tanh` saturation.
  - `PAR_COMP`: New York parallel fast-attack log-domain compressor blended cleanly against dry path.
  - `TRANSIENT_PRO`: dual fast/slow envelope differential boosting or taming attack & sustain separately.
  - `STEREO_IMG`: Haas micro-delay stereo widener + Mid/Side balance + sub-bass mono compatibility filter.
- **Space & Time Suite (`53..58`):**
  - `SPRING_REV`: cascaded 8-stage dispersive allpass chain inside damped feedback loop with metallic boing shimmer.
  - `PLATE_DATT`: compact Dattorro figure-eight tank (input diffusion allpasses, dual modulated delay loops, LP damping).
  - `REV_DELAY`: dual crossfading Hann-windowed reverse circular buffer taps synced to delay time.
  - `JUNO_CHORUS`: classic dual-phase BBD triangle-modulated stereo chorus (Modes I/II/I+II) with mild analog warmth.
  - `SPACE_ECHO`: multi-tap 3-head tape echo with head selector, bandpass feedback damping, wow, and soft saturation.
  - `DUB_DELAY`: stereo ping-pong delay with resonant TPT filter inside the feedback path and bounded `tanh` self-oscillation.
- **Memory & RT Guarantees:** Every new FX state is caller-owned inside `fl_fx_studio_mem_t`, zero mutable globals, zero heap allocation in `process()`, finite/bounded output clamp (`[-2.0, +2.0]`), and all 16 momentary Punch-In FX in `libs/fl_core/src/fl_perf_layer.c` (covering the 9 core live Punch-In FX + 7 extras) stay click-free and finite.

## 79. Wave H3: Wotja-Inspired Live Generative Music Engine (`libs/fl_seq/src/fl_live_gen*.c`, `fl_gen_rules.c`, `fl_text_seed.c`)
- **Provenance:** `Apache-2.0` (`CLEAN_ROOM_V2`). Inspired purely by high-level generative music concepts (global mix rules, loop-then-mutate cells, text-to-music seeding, shareable compact mix URIs) with zero proprietary code or assets.
- **Literature & Mathematical Basis:**
  1. B. Eno and P. Chilvers, generative ambient rule systems; T. Cole & P. Cole, *Generative Music Systems / Koan / Wotja* architectural concepts (global harmonic rules, follow-leader dependencies, controlled drift, loop-then-mutate repetition).
  2. D. Tymoczko, *A Geometry of Music: Harmony and Counterpoint in the Extended Common Practice*, Oxford Univ. Press, 2011 (Tonnetz P/L/R triadic voice-leading transforms).
  3. M. Rohrmeier, "Towards a generative syntax of tonal harmony," *J. Mathematics and Music*, vol. 5, no. 1, pp. 35–53, 2011.
  4. S. Vigna, "Further scramblings of Marsaglia's xorshift generators," *J. Comput. Appl. Math.*, vol. 315, pp. 175–181, 2017 (`xorshift64*` deterministic per-cell PRNG for `seed_lock` reproducibility).
- **Guarantees:** Zero mutable globals, zero heap allocation in `step()`/`process()`, compact `144 B` `FLMX` TLV validated with IEEE 802.3 CRC-32 and Base64URL `flmix://` URI round-tripping.

## 80. Singing Vocal Formant & G2P Syllable Engine (`VOXSING-G2P`, Engine 73)
- **Source:** `libs/fl_engines/src/fl_engine_voxsing.c` (`Apache-2.0`, `CLEAN_ROOM_V2`).
- **Literature:**
  1. G. Fant, *Acoustic Theory of Speech Production*, Mouton, 1960 (source–filter glottal excitation + vowel formant table F1–F4).
  2. D. H. Klatt, "Software for a cascade/parallel formant synthesizer," *J. Acoust. Soc. Am.*, vol. 67, no. 3, pp. 971–995, 1980 (parallel resonant formant bank + breath aspiration noise).
  3. J. Sundberg, *The Science of the Singing Voice*, Northern Illinois Univ. Press, 1987 (singer's formant cluster ~2.8–3.2 kHz and expressive vibrato modulation).
- **Discretization & Stability:** PolyBLEP glottal pulse with LF-inspired spectral tilt, 4 parallel ZDF/TPT SVF bandpass formants (`Q` bounded, center frequencies clamped to `< 0.42 * fs`), consonant noise burst gated by syllable clock, DC blocker, `FS`-invariant tuning.

## 81. 12-Piece Note-Mapped Analog Drum Kit (`X0X-KIT`, Engine 74)
- **Source:** `libs/fl_engines/src/fl_engine_x0x_kit.c` (`Apache-2.0`, `CLEAN_ROOM_V2`).
- **Literature:**
  1. J. O. Smith, *Physical Audio Signal Processing*, W3K Publishing, 2010 (damped modal resonators, bridged-T decay envelopes).
  2. K. Werner, J. Abel, and J. O. Smith, "A physically-informed, circuit-bendable, digital model of the Roland TR-808 bass drum circuit," *Proc. DAFx-14*, 2014 (kick pitch-drop envelope + harmonic click transient).
  3. V. Välimäki and A. Huovilainen, "Antialiasing oscillators in subtractive synthesis," *IEEE Signal Process. Mag.*, vol. 24, no. 2, pp. 116–125, 2007 (6-oscillator inharmonic metallic hi-hat/ride cluster with bandpass shaping).
- **Architecture:** GM-friendly chromatic mapping across 12 classic drum voices (BD, RS, SD, CP, LT, CH, MT, OH, HT, CY, CB, TM) with choked hi-hat state, global punch/drive/decay macros, soft `tanh` bus limiting, zero globals/heap.

## 82. 3-Voice Hybrid Chiptune Engine (`SID-8580`, Engine 75)
- **Source:** `libs/fl_engines/src/fl_engine_sid8580.c` (`Apache-2.0`, `CLEAN_ROOM_V2`).
- **Literature:**
  1. V. Välimäki and A. Huovilainen, "Oscillator and filter algorithms for virtual analog synthesis," *Comput. Music J.*, vol. 30, no. 2, pp. 19–31, 2006 (band-limited PolyBLEP sawtooth/pulse PWM, hard sync antialiasing).
  2. R. Yannes, MOS 6581/8580 architecture specifications (3 oscillators, triangle/saw/pulse/23-bit LFSR noise, ring modulation & hard-sync cross-voice matrix, fast chip-tracker arpeggiator, combined multi-mode resonant filter).
- **Discretization:** Exact 23-bit Galois LFSR noise (`taps` per 8580 spec scaled to `fs`), ZDF/TPT SVF emulating the cleaner 8580 LP/BP/HP filter blend without excessive DC offset, `FS`-invariant arpeggio tick clock.

## 83. Divide-Down String Machine & BBD Ensemble (`STRING-BBD`, Engine 76) and Spectral Time-Stretch Resynthesizer (`STRETCH-RESYN`, Engine 77)
- **Sources:** `libs/fl_engines/src/fl_engine_string_bbd.c`, `libs/fl_engines/src/fl_engine_stretch_resyn.c` (`Apache-2.0`, `CLEAN_ROOM_V2`).
- **Literature:**
  1. J. Dattorro, "Effect design, Part 2: Delay-line modulation and chorus," *J. Audio Eng. Soc.*, vol. 45, no. 10, pp. 764–788, 1997 (3-phase 120° quadrature BBD ensemble chorus for classic Solina/VP-330 shimmer).
  2. X. Serra and J. O. Smith, "Spectral modeling synthesis: A sound analysis/synthesis system based on a deterministic plus stochastic decomposition," *Comput. Music J.*, vol. 14, no. 4, pp. 12–24, 1990 (decoupled harmonic partials + filtered residual breath/noise resynthesis with independent time-stretch, spectral freeze, formant shift, and pitch offset).
- **Stability & Portability:** `STRING-BBD` uses a fixed circular BBD delay line (`<= 2048` floats/voice, zero heap) with 3-phase LFO modulation and VP-330 style vowel filter. `STRETCH-RESYN` runs an additive harmonic bank (16–32 partials) morphing smoothly across spectral snapshots with independent time position/freeze and zero heap allocation in `process()`.

## 84. v2.4.0 FX Expansion: 14-Band Fixed Filter Bank (`#59 914FB`) & Linkwitz-Riley 4th-Order 3-Band Splitter (`#60 MB-SPLT`)
- **Source:** `libs/fl_fx/src/fl_fx_914_mbsplt.c` (`Apache-2.0`, `CLEAN_ROOM_V2`).
- **Literature & Mathematical Basis:**
  1. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, Native Instruments, 2018 (Topology-Preserving Transform / Zero-Delay Feedback SVF).
  2. S. H. Linkwitz, "Active Crossover Networks for Noncoincident Drivers," *J. Audio Eng. Soc.*, vol. 24, no. 1, pp. 2–8, Jan./Feb. 1976 (`LR4`: two cascaded 2nd-order Butterworth filters with $Q = 1/\sqrt{2}$, yielding $-6\,\text{dB}$ at crossover, flat all-pass magnitude sum $|H_{\text{LP}}(j\omega) + H_{\text{HP}}(j\omega)| = 1$ with identical phase response at $f_c$).
- **Governing Equations & Stability Guards:**
  - **`914FB` (`FL_FX_914FB`):** 14 parallel bands following the classic half-octave resonant filter bank layout: 1 lowpass end-band ($125\,\text{Hz}$), 12 bandpass TPT SVFs ($125, 175, 250, 350, 500, 700, 1000, 1400, 2000, 2800, 4000, 5600\,\text{Hz}$), and 1 highpass end-band ($5600\,\text{Hz}$), with $f_c$ strictly clamped to $< 0.42 f_s$ and bounded resonance $R \in [0.18, 0.90]$. Parameters `p0` = spectral tilt, `p1` = resonance/Q, `p2` = odd/even comb balance.
  - **`MB-SPLT` (`FL_FX_MB_SPLT`):** Phase-coherent 3-band `LR4` crossover splitting input at $f_{\text{lo}} \in [80, 600]\,\text{Hz}$ and $f_{\text{hi}} \in [1200, 8000]\,\text{Hz}$ into Low, Mid, and High bands via cascaded Butterworth biquads (`Direct Form II Transposed`), applying independent soft `tanh` harmonic saturation + tilt/band gain (`p0` = crossover shift, `p1` = mid/high drive, `p2` = low/high balance) before coherent recombination and output clamping (`[-2.0, +2.0]`).
  - **RT Guarantees:** Zero mutable globals, zero heap allocation in `process()`, finite/denormal protection, `FS`-invariant bilinear warping $g = \tan(\pi f_c / f_s)$.

## 85. v2.6.0 Flagship Architecture: Dual-Engine Routing, Binaural Voice Spread, Per-Note Locks, Linear-Angle 1024-pt FFT & Playing Techniques
- **Sources:** `libs/fl_core/src/fl_voice_render.c`, `libs/fl_core/src/fl_play_artic.c`, `libs/fl_core/src/fl_arp.c`, `libs/fl_ui_core/src/fl_ui_fft.c`, `libs/fl_ui_core/src/fl_ui_vis3d.c` (`Apache-2.0`, `CLEAN_ROOM_V2`).
- **Literature & Mathematical Basis:**
  1. J. M. Chowning, "The Synthesis of Complex Audio Spectra by Means of Frequency Modulation," *J. Audio Eng. Soc.*, vol. 21, no. 7, pp. 526–534, 1973 (dual-engine `FM A→B`, `RING A×B`, and `FM Alg Morph` continuous crossfade).
  2. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, 2018 (bounded `tanh` saturation in `SERIES A→B` cascade & soft-limited cross-mod stability).
  3. C. Roads, *Microsound*, MIT Press, 2001 (per-grain pitch/pan stochastic scatter in `MI-BEADS`).
  4. J. Engel et al., "DDSP: Differentiable Digital Signal Processing," *ICLR*, 2020 (harmonic-plus-filtered-noise conceptual alignment in spectral/resynthesis workflows).
  5. J. W. Cooley and J. W. Tukey, "An algorithm for the machine calculation of complex Fourier series," *Math. Comp.*, vol. 19, pp. 297–301, 1965 (1024-pt Hann FFT yielding `46.875 Hz/bin` at `48 kHz` for accurate `32 Hz–16 kHz` acoustic mapping with parabolic low-bin interpolation).
- **Invariants & Bounds:**
  - **Linear-angle 3D Donut:** `u = |atan2(cos θ, sin θ)| / π ∈ [0, 1]` replaces the pole-bunching `sin θ` projection, mapping `32 Hz` bass linearly at front (`+π/2`) to `16 kHz` air at back (`−π/2`).
  - **Binaural Spread (`FL_PARAM_VOICE_BINAURAL`):** Even/odd voice pairs receive opposing `±6 cents` detune and `±0.45` pan offsets, strictly clamped to `[-1, +1]`.
  - **Per-Note `FLAV_LOCK` (`FL_TLV_TAG_FLAV_LOCK = 0x0013u`):** Sparse MIDI-note-indexed overrides (`cutoff_oct`, `detune_cents`, `macro0_off`, `pan_off`, `gain_db`) validated with `isfinite()` and zero RT allocation.
  - **6-bit SMAT Source Packing:** `FL_MOD_SRC_VOICE_ID = 32` uses 6-bit packing (`slot[5:0] | src[11:6] | dst[16:12] | via[21:17] | curve[24:22] | pol[26:25] | bypass[27] | trk[30:28]`) inside the lock-free SPSC event queue.


## 86. v2.6.1 — DDSP Zero-Phase Harmonics + Filtered Noise & Flagship Upgrades
- **DDSP (Differentiable Digital Signal Processing):** Engel, Hantrakul, Gu & Roberts (ICLR 2020), *DDSP: Differentiable Digital Signal Processing*. Implemented as a clean-room additive harmonic bank with differentiable power-law tilt ($a_k \propto k^{-\alpha}$, $\alpha \in [0.6, 2.4]$) plus 4-band time-varying ZDF-SVF filtered noise inside `RAVE-AI` (`model == 11`, `lx > 0.60`), preserving strict RT isolation and zero heap allocations.
- **Continuous FM/PM Algorithm Morphing:** Cross-interpolates adjacency matrices (`mod_in[dst]`, `carrier_mask`, `fb_op`) between adjacent DX7 algorithms `alg_idx` and `(alg_idx + 1) & 31` in `FM6-DX` via `FL_PARAM_FM_ALG_MORPH`, and extends DAG topology morphing in `HYPER8`.
- **Per-Grain Atomic Parameterisation (`MI-BEADS`):** Extends Roads (2001) *Microsound* grain descriptors with independent per-grain pitch trajectory (`pitch_slope`), skewed asymmetric Hann window (`env_skew`), and 1-pole TPT brightness filter (`lp_g`, `lp_z`).
- **Parallel Insert FX Routing (`FL_PARAM_FX_ROUTING = 71`):** Processes active `INS 1..3` slots from identical dry stack copies and sums with equal-power $1/\sqrt{N}$ normalization.

## 87. v2.7.0 — `LABYRINTH` (#78), `MICRO-LOOP` (#61), `WSEQ 2.0` (#69) & `TIDAL-DS` 64-WT Expansion
- **`LABYRINTH` (`libs/fl_engines/src/fl_engine_labyrinth.c`):** Parallel/series East/West-Coast topology combining a band-limited Sine VCO + Triangle MOD VCO (Cross-FM + Ring + Noise) routed through a `BLEND` mixer between an **ADAA2 Wavefolder** (Parker et al., *Proc. DAFx-16*, 2016) and a 2-pole morphing **ZDF Oberheim SEM** filter (`LP↔BP↔HP`, Zavalishin 2018), driven by dual snappy decay envelopes and dual 8-bit shift registers (`CORRUPT` bit-flip probability, `FREEZE` buffer lock).
- **`MICRO-LOOP` (`libs/fl_fx/src/fl_fx_microloop.c`):** Always-listening stereo circular buffer (`FL_MLOOP_BUF_LEN = 16384u` floats/channel) supporting `TAPE`, `STRETCH`, and `ENV` playback modes, 7 musical clock ratios, `OVERDUB` feedback, and `SLIP` read-head offset with smooth click-free windowing and zero heap allocation in `process()`.
- **`WSEQ 2.0` (`libs/fl_engines/src/fl_engine_wseq.c`):** 5-lane polymetric Wave Sequencer (`Wave`, `Timing`, `Pitch`, `Shape`, `Prob/Gate`), 4 `USR1..USR4` pattern slots, 32 procedural waveforms, `FWD/REV/PING/RND` playheads, and equal-power cosine/sine crossfading.
- **`TIDAL-DS` (`libs/fl_engines/src/fl_tidal_ds_osc.c`):** Expanded to `64` clean-room procedural bandlimited wavetables across 4 families (zero third-party `.wt` assets), independent Scene B oscillator rotation/filter swap/`+6.5 cent` detune offset, and `128` total audited presets (`+64` in `fl_presets_bank_v27.c`).
- **`VOX PRO` Clean-Room Gain Calibration:** Decoupled `mw01` from `macro[2]` to `ctx->aftertouch`, added growl deadzone (`< 0.08 → 0`), capped clean-mode pre-ADAA drive (`1.12`) and `norm_g` (`1.95`), and leveled all 20 presets (incl. `#183 VX Soprano Soloist` DC=`0.0001`, clip=`0.00%`).

## 88. v2.7.0 — `GEN LAB PRO` (54 Algorithms), `FL-ARCHITECT`, `TIDE` RK4 & `SWARM` Hurwitz $\varphi$
- **`GEN LAB PRO` (`libs/fl_seq/src/fl_gen_live_streams.c`, `fl_gen_classic_spatial.c`):** Unified 54-algorithm engine (`PRINT | LIVE | AUTO-S`) adding 10 live stream generators (`TURNG`, `BOUNC`, `CNSTL`, `SERIS`, `ANSWR`, `MORPH`, `AWAKE`, `QUAD`, `POLY`, `LABYRINTH` dual 8/16-bit SR) and 13 classic/math/spatial algorithms (`GRIDS`, `MARBL`, `TB3PO`, `CA 1D`, `CNTPT`, `SIEVE`, `MESSN`, `V-LDR`, `LIFE2`, `PENDL`, `BOIDS`, `RUNGL`, `GENET`).
  - Citations: P. Nørgård infinity series (`OEIS A004718`); B. Eno prime-length generative tape loops; F. Pachet *Continuator* Markov continuation; J. H. Conway *Game of Life* (toroidal 16×16); C. W. Reynolds "Flocks, herds and schools" (*SIGGRAPH*, 1987) for `BOIDS`.
- **`FL-ARCHITECT` (`libs/fl_seq/src/fl_architect.c`):** 15 curated 8-track generative styles (`AUTUMN..WILD`), 4 meters (`4/4`, `POLY 3457`, `AKSAK`, `AMB ENO`), non-destructive RAM `SWAP` (preserving style, meter, bars & seed), per-track `CMT 1B..64B` & `UNDO`. Expectation arc grounded in **D. Cope** `SPEAC` (*Computers and Musical Style*, 1991) and **D. Huron** `ITPRA` (*Sweet Anticipation*, MIT Press, 2006) triggering `auto_fill` on bar `N-1`.
- **Organic Modulators (`libs/fl_core/src/fl_organic_mod.c`):** `TIDE 1..3` bounded **Sprott RK4** chaotic jerk attractors (J. C. Sprott, *Phys. Rev. E*, 1994) and `SWARM 1..8` mutually irrational **Hurwitz golden-ratio ($\varphi$) LFOs** preventing phase lock.
- **`Scene Matrix 8×8` (`libs/fl_seq/src/fl_scene_matrix.c`):** Expanded `4×4 → 8×8` quantized clip launch matrix with per-row follow actions.

## 89. Wave A5 — Selective 2× Polyphase IIR Halfband ZDF Oversampling (`libs/fl_dsp/include/fl_v2/fl_zdf_oversample.h`, `libs/fl_dsp/src/fl_zdf_oversample.c`)

### Primary Citations
1. P. A. Regalia, S. K. Mitra, and P. P. Vaidyanathan, "The digital all-pass filter: A versatile signal processing building block," *Proc. IEEE*, vol. 76, no. 1, pp. 19–37, Jan. 1988.
2. P. P. Vaidyanathan, P. A. Regalia, and S. K. Mitra, "Design of doubly-complementary IIR digital filters using a single complex allpass filter, with multirate applications," *IEEE Trans. Circuits Syst.*, vol. CAS-34, no. 4, pp. 378–389, Apr. 1987.
3. R. Ansari and B. Liu, "Efficient sampling rate alteration using recursive (IIR) digital filters," *IEEE Trans. Acoust., Speech, Signal Process.*, vol. ASSP-31, no. 6, pp. 1366–1373, Dec. 1983.
4. L. Gazsi, "Explicit formulas for lattice wave digital filters," *IEEE Trans. Circuits Syst.*, vol. CAS-32, no. 1, pp. 68–88, Jan. 1985.
5. V. Välimäki and T. I. Laakso, "Principles of fractional delay filters," *Proc. IEEE ICASSP*, vol. 6, pp. 3870–3873, June 2000; and J. D. Parker, V. Zavalishin, and E. Le Bivic, "Reducing the aliasing of nonlinear waveshaping using continuous-time convolution," *Proc. DAFx-16*, pp. 137–144, Sept. 2016.

### Governing Equations & Stability Guards
- **17th-order bireciprocal equiripple polyphase halfband IIR (`4+4` real allpass sections in $z^{-2}$):**
  $$H(z) = \frac{1}{2}\Big(A_0(z^2) + z^{-1} A_1(z^2)\Big), \qquad A_b(z^2) = \prod_{k=0}^{3} \frac{a_{b,k} + z^{-2}}{1 + a_{b,k} z^{-2}}$$
  Each polyphase sub-branch executes at base rate $f_s$ (so $z^{-2}_{2f_s} = z^{-1}_{f_s}$) using the 1-multiply Regalia–Mitra lattice form $y[n] = a_{b,k}(x[n] - y[n-1]) + x[n-1]$.
  - Branch 0 coefficients: $a_0 = \{0.0268065456,\; 0.2144388512,\; 0.4893435189,\; 0.7736704685\}$.
  - Branch 1 coefficients: $a_1 = \{0.1024169021,\; 0.3477280618,\; 0.6316940020,\; 0.9208111767\}$.
  - Because $0 < a_{b,k} < 1$ strictly, all poles lie inside the unit circle at $z_p = \pm j\sqrt{a_{b,k}}$ (guaranteed BIBO stable, doubly-complementary $|H(e^{j\omega})|^2 + |H(e^{j(\pi-\omega)})|^2 = 1$).
- **Verified IEEE-754 `float32` Frequency & Multirate Performance:**
  - Passband `[0, 0.42 π]` (`0..20.16 kHz` at `48 kHz`): ripple `< 1e-7 dB`.
  - Stopband `[0.58 π, π]` (`27.84..48 kHz` at `48 kHz`): **`-125.45 dB`** attenuation (exceeding the `> 75 dB` requirement).
  - Upsampler `15 kHz` input → `33 kHz` image rejection: **`-131.27 dB`**. Downsampler `30 kHz` stopband rejection: **`-127.18 dB`**.
- **Polyphase Alignment & Selective Auto-Bypass:**
  - Upsampler emits even sample $u_0[n] = A_0(x[n])$ and odd sample $u_1[n] = A_1(x[n])$ directly (`0.00 dB` DC gain).
  - Downsampler computes $y[n] = \frac{1}{2}(A_0(y_0[n]) + A_1(y_1[n-1]))$, matching the exact $z^{-2}_{2f_s}$ delay of the odd polyphase branch.
  - Stereo path packs `(L/A0, L/A1, R/A0, R/A1)` into a single 4-lane `fl_f32x4_t` SIMD cascade (`libs/fl_simd/include/fl_v2/fl_simd.h`), automatically bypassing 2× oversampling when `sample_rate >= 88.2 kHz` to eliminate redundant CPU overhead at high sample rates.
  - Zero mutable globals, zero heap allocation, FTZ/DAZ guard enabled on block entry, non-finite input/output sanitization.
