# Sequencer, Generative Rhythm & Microtuning Academic References (`FrankenLucca V2`)

> **Mandatory Academic Mathematical Verification Gate (`AGENTS.md`):**
> All Fase 3 rhythm, harmonic, and microtonal engines are clean-room implementations derived strictly from peer-reviewed literature and open permissive specifications (`0%` GPL/AGPL/LGPL code).

---

## 1. Euclidean & Bjorklund Rhythm Distribution
- **Citation:** G. T. Toussaint, *"The Euclidean Algorithm Generates Traditional Musical Rhythms,"* Proc. *Bridges: Mathematical Connections in Art, Music, and Science*, pp. 47–56, 2005.
- **Equation:** Given `k` onsets across `n` steps (`0 <= k <= n`), Bjorklund's iterative partition (equivalently Bresenham floor-difference):
  $$x[i] = \begin{cases} 1 & \text{if } \lfloor (i \cdot k) / n \rfloor \ne \lfloor ((i - 1) \cdot k) / n \rfloor \\ 0 & \text{otherwise} \end{cases}, \quad i \in \{0,\dots,n-1\}$$
  with cyclic rotation `r mod n`.
- **Stability / Invariants:** Exact `sum(x) == k`, periodic with length `n`, deterministic zero-allocation execution.

## 2. Aksak Asymmetric Meter Subdivision
- **Citations:**
  - C. Brăiloiu, *"Le rythme aksak,"* *Revue de Musicologie*, vol. 33, pp. 71–108, 1951.
  - S. Arom, *African Polyphony and Polyrhythm*, Cambridge University Press, 1991.
- **Model:** Additive meter partitions using short (`S = 2`) and long (`L = 3`) elementary pulses (e.g., `5 = 2+3`, `7 = 2+2+3`, `9 = 2+2+2+3`, `11 = 2+2+3+2+2`).
- **Invariants:** Sum of group durations strictly equals total cycle length `N`; all accent indices remain inside `[0, N-1]`.

## 3. Polyrhythm, Polymeter & Phase-Shifting Canon
- **Citation:** J. Pressing, *"Cognitive Isomorphisms between Pitch and Rhythm in World Musics: West Africa, the Balkans and Western Tonality,"* *Studies in Music*, vol. 17, pp. 38–61, 1983.
- **Timing Equation (`fl_seq_engine.c`):** Sample-rate-invariant 16th-note step period per track:
  $$T_{\text{step}}(f_s, \text{BPM}, m, d) = \frac{60 \cdot f_s}{4 \cdot \text{BPM}} \cdot \frac{d}{m}$$
  with odd-step swing offset $\Delta = s \cdot T_{\text{step}}$, $s \in [0, 0.45]$, and ratchet subdivision $T_{\text{sub}} = T_{\text{step}} / r$ for $r \in \{1,\dots,8\}$.
- **Stability / Guards:** `BPM` clamped to `[20, 300]`, track length in `[1, 1024]`, clock multiplier/divisor in `[1, 16]`, double-precision step accumulators (`double`) prevent drift across long sessions; note-off and ratchet queues are fixed-capacity (zero heap alloc on audio thread).

## 4. Neo-Riemannian `P`/`L`/`R` & Tonnetz Harmonic Voice-Leading
- **Citations:**
  - R. Cohn, *"Introduction to Neo-Riemannian Theory: A Survey and a Historical Perspective,"* *Journal of Music Theory*, vol. 42, no. 2, pp. 167–180, 1998.
  - D. Tymoczko, *A Geometry of Music*, Oxford University Press, 2011.
- **Operations on consonant triads `(root, quality)` in $\mathbb{Z}_{12}$:**
  - **Parallel (`P`):** `(r, M) <-> (r, m)` (moves third by 1 semitone).
  - **Leading-tone (`L`):** `(r, M) -> (r+4, m)`, `(r, m) -> (r-4, M)`.
  - **Relative (`R`):** `(r, M) -> (r+9, m)`, `(r, m) -> (r+3, M)`.
- **Invariants:** Involutions ($P^2 = L^2 = R^2 = I$), parsimonious voice-leading (total displacement $\le 2$ semitones per step), 100% clean-room for Sprint 3.2.

## 5. Microtuning: Scala `.scl` & `MTS-ESP` (`0BSD`)
- **Specifications:**
  - Scala `.scl` file format (Huygens-Fokker Foundation): `!` comment lines, description, degree count `N <= 128`, followed by `N` interval entries as cents (`contains '.'`: $2^{c/1200}$) or rational ratio (`p/q`, $p > 0, q > 0$). Period ratio is entry `N-1`.
  - OddsSound `MTS-ESP` dynamic client ABI (`0BSD`, runtime-optional shared library lookup via `libs/fl_hal/src/fl_mts_esp.c`).
- **Continuous Pitch Mapping (`fl_tuning_midi_to_hz`):**
  - Exact table lookup at integer MIDI note $n \in \{0,\dots,127\}$.
  - Log-frequency interpolation for continuous portamento / MPE glides:
    $$f(n + \alpha) = f_n \cdot \left(\frac{f_{n+1}}{f_n}\right)^\alpha, \quad \alpha \in [0, 1]$$
- **Stability / Guards:** Zero heap allocations during parsing and lookup; rejects negative/zero ratios, zero denominators, non-finite values, and empty scales; clamps frequencies to `[1.0, 24000.0] Hz`.
