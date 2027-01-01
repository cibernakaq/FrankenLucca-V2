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

## 6. Variable-Order Markov Melodic Generation (`seq_gen_acad`)
- **Citation:** D. Conklin and I. H. Witten, *"Multiple Viewpoint Systems for Music Prediction,"* *Journal of New Music Research*, vol. 24, no. 1, pp. 51–73, 1995.
- **Model:** 1st- and 2nd-order scale-degree transition distributions with softmax-style temperature shaping:
  $$P_\tau(s' \mid h) = \frac{p(s' \mid h)^{1/\tau}}{\sum_j p(j \mid h)^{1/\tau}}, \quad \tau \in [0.25, 2.5]$$
  where context $h$ is the previous degree (order 1) or `(prev2, prev1)` delta class (order 2).
- **Stability / Guards:** Row-normalized probabilities summing to `1.0`, deterministic per-instance PRNG (`xoshiro128+`), strictly quantized to `(root_note, scale)` inside `[0, 127]`.

## 7. Bounded Lindenmayer Systems (`seq_gen_acad`)
- **Citations:**
  - A. Lindenmayer, *"Mathematical Models for Cellular Interaction in Development,"* *Journal of Theoretical Biology*, vol. 18, no. 3, pp. 280–315, 1968.
  - P. Prusinkiewicz, *"Score Generation with L-Systems,"* Proc. *ICMC*, pp. 455–457, 1986.
- **Model:** Deterministic context-free DOL-system rewriting symbols `F`, `+`, `-`, `[`, `]`, `R` with turtle interpretation mapped to scale degree, rest, and push/pop melodic state.
- **Stability / Guards:** Expansion depth clamped to `[1, 6]`, ping-pong fixed stack buffers capped at `FL_SEQ_MAX_STEPS` (`1024` bytes, zero heap alloc), turtle stack depth capped at `16`.

## 8. Expressive Micro-Timing & Symbolic Groove (`Symbolic Groove`)
- **Citations:**
  - A. Friberg and A. Sundström, *"Swing Ratios and Ensemble Timing in Jazz Performance: Evidence for a Common Rhythmic Pattern,"* *Music Perception*, vol. 19, no. 3, pp. 333–349, 2002.
  - H. Honing and W. B. de Haas, *"Swing Once More: Relating Timing and Tempo in Expert Jazz Drumming,"* *Music Perception*, vol. 25, no. 5, pp. 471–476, 2008.
- **Model:** Metric velocity hierarchy across beat/offbeat subdivisions paired with asymmetric swing/pocket offsets (`micro_ticks`) and subtle bounded deterministic jitter.
- **Stability / Guards:** `micro_ticks` strictly clamped to `[-48, +48]`, velocities in `[1, 127]`.

## 9. Contrapuntal Canon & Modal Voice-Leading (`Canon`, `ChordCond`)
- **Citations:**
  - G. Assayag, C. Rueda, M. Laurson, C. Agon, and O. Delerue, *"Computer-Assisted Composition at IRCAM: From PatchWork to OpenMusic,"* *Computer Music Journal*, vol. 23, no. 3, pp. 59–72, 1999.
  - D. Tymoczko, *A Geometry of Music: Harmony and Counterpoint in the Extended Common Practice*, Oxford University Press, 2011.
- **Model:**
  - **Canon:** Time-shifted (`rotation`), transposed (`canon_transpose`), optionally pitch-inverted and/or retrograded copy of a source track.
  - **ChordCond:** 4-voice progression selecting octave placements that minimize aggregate $L_1$ displacement $\sum_{v=0}^{3} |p_v(t) - p_v(t-1)|$ subject to non-crossing $p_0 \le p_1 \le p_2 \le p_3$ in `[36, 88]`.
- **Stability / Guards:** Self-source canon safely snapshots/synthesizes before clearing destination; all output MIDI notes clamped to `[0, 127]`.

## 10. Chaotic Dynamical Attractors (`seq_gen_frontier`)
- **Citations:**
  - R. M. May, *"Simple Mathematical Models with Very Complicated Dynamics,"* *Nature*, vol. 261, pp. 459–467, 1976.
  - J. Pressing, *"Nonlinear Maps as Generators of Musical Design,"* *Computer Music Journal*, vol. 12, no. 2, pp. 35–46, 1988.
- **Model:** One-dimensional logistic map $x_{n+1} = r x_n (1 - x_n)$ with $r \in [3.57, 3.999]$, 32-step transient warm-up, mapping $x_n$ and velocity $|x_n - x_{n-1}|$ to density-gated pitch, velocity, probability, ratchet, and optional sanitized parameter lock.
- **Stability / Guards:** Extinction/fixed-point guard perturbs $x_n$ out of `(0, 0.001)` or `(0.999, 1.0)`; all parameter locks validated finite via `fl_param_from_normalized`.

## 11. Wave M1–M3 Clean-Room Macro Arranger (`fl_macro_arranger`) & Extended Kernels
- **Strict Clean-Room Boundary:** Zero code from any third-party GPL sequencer shell. Only the 9 `ORIGINAL_SOLO_AUTHORED` `fl_orig/seq/*.h` kernels (relicensed to `Apache-2.0`) plus peer-reviewed literature below:
  - **Hierarchical Musical Form (`WORK/FORM`):** F. Lerdahl & R. Jackendoff, *A Generative Theory of Tonal Music (GTTM)*, MIT Press, 1983 (`AB`, `ABA`, `AABA`, `ABAC`, `Rondo ABACA`, `Sonata`, `Progressive Build`, custom `FORM` blueprints up to `16` sections × `64` bars).
  - **Recursive Tonal Harmony (`PCFG`):** M. Rohrmeier, *"Towards a Generative Syntax of Tonal Harmony,"* *J. Math. & Music*, vol. 5, no. 1, 2011 (`T → T D`, `D → S D`, secondary dominants with bounded recursion depth `3`).
  - **Tension Arcs (`SPEAC`):** D. Cope, *Experiments in Musical Intelligence*, A-R Editions, 1987–2005 (`STMT`, `EXT`, `ANT`, `CLMX`, `CONS` mapped onto continuous tension curves `LINEAR`, `ARCH`, `RAMP_UP`, `RAMP_DOWN`, `WAVE`).
  - **Cadential Anticipation Fill (`ITPRA`):** D. Huron, *Sweet Anticipation*, MIT Press, 2006 (automatic cadential `FILL` flag asserted on final bar `bars - 1` of each section when enabled).
  - **Multi-Agent Density Allocation:** A. Eigenfeldt & P. Pasquier, *"Negotiated Content: Generative Soundscape Composition by Autonomous Musical Agents,"* *Proc. ICCC*, 2010–2013 (role-aware 8-track mask invariant ensuring `>= 1` active track).
  - **Temporal Canons & Live Polymetry:** K. Gann, *The Music of Conlon Nancarrow*, 1995; S. Reich, *Music as a Gradual Process*, 1968 (`4` independent Q16 playheads with `10` ratios incl. `4:5`, `5:4`, `√2`, `φ` and `drift_pct`).
  - **Academic & Frontier Generators (`15..24`):** Assayag & Dubnov (2004) Factor Oracle, Raphael & Stoddard (2004) HMM Viterbi, Schillinger (1941), Hawkes (1971, stability `α/β < 1`), Xenakis (1992) Weibull/Cauchy, Voss & Clarke (1975) `1/f`, Mouret & Clune (2015) MAP-Elites `6×6`, Abrams & Strogatz (2004) Kuramoto Chimera + Izhikevich (2003), Hilbert (1891) `d2xy`, Haus & Sametti (1991) Petri Net.
