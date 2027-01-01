/* SPDX-License-Identifier: Apache-2.0 */
(function () {
  "use strict";

  const GH_BASE = "https://github.com/cibernakaq/FrankenLucca-V2/blob/main/";

  const STAGE_MODES = {
    cockpit: "Studio Pro Cockpit — Non-scrolling dual-zone tablet deck with OLED scope, 8 Pigments-style rotary encoders & PADS/KEYS/XY.",
    hardware: "RPi5 / CM5 Hardware Panel — Dedicated fl_hw_panel_t with 8 physical rotary encoders, SHIFT fine mode, A/B TLV & DRM/KMS OLED.",
    zdf: "Master Stereo ZDF Bus — Interactive TPT frequency response (Ladder 4P NR2, Diode 303, Sallen-Key, SEM Morph) & live scope.",
    seq: "1024-Step Seq & G3:GEN LAB — 4 polymetric tracks, Euclidean/Tonnetz/Markov/L-System generators & Scala .scl microtuning.",
    daw: "Multi-Instance CLAP & VST3 — Zero-global fl_core_t* instances verified under MSVC /W4 /WX, Clang -Werror & ASan.",
    wasm: "WebAssembly /demo/ V2 — Real AudioWorklet + WASM core running all 73 engines, 1,504 presets, 59 FX, 72 phrases & live 16:10 fl_ui_core."
  };

  const GALLERY_ITEMS = [
    { mode: "cockpit", cat: "pro", title: "Studio Pro Dual-Zone Cockpit", desc: "Non-scrolling tablet deck: live OLED scope, engine-named rotary knobs & expressive play surface." },
    { mode: "hardware", cat: "hw", title: "RPi5 / CM5 8-Encoder Soft-Bar", desc: "Dedicated DRM/KMS GPU display contract fed by fl_hw_panel_snapshot() with zero heap allocations." },
    { mode: "zdf", cat: "dsp", title: "Zavalishin ZDF 9-Mode Curve", desc: "TPT virtual-analog filter transfer curve with Ladder 4P NR2 self-oscillation and Diode 303 drive." },
    { mode: "seq", cat: "seq", title: "1024-Step Polymetric Sequencer", desc: "4 independent clock-ratio tracks with Tonnetz P/L/R harmony and CRC-32 FLS2 TLV state." },
    { mode: "daw", cat: "dsp", title: "Zero-Global Multi-Instance Core", desc: "Isolated fl_core_t* instances with lock-free SPSC queues and 256-sample atomic scope ring." },
    { mode: "wasm", cat: "seq", title: "NPU Assist & WASM3 Sandbox", desc: "Hexagon HTP / NeuroPilot timbre inference in Studio Pro + fuel-metered wasm3 DSP modules." }
  ];

  const DOC_ITEMS = [
    { cat: "manual", badge: "Manual", title: "User Manual Hub", path: "docs/manual/INDEX.md", desc: "System map and chapter index across Desktop, Android, Web & SBC." },
    { cat: "manual", badge: "Quick Start", title: "01 — Quick Start", path: "docs/manual/01_QUICK_START.md", desc: "Build CLAP/VST3, launch Studio Pro, run WASM /demo/, or flash RPi5." },
    { cat: "manual", badge: "Synthesis", title: "02 — Synthesis & Master ZDF", path: "docs/manual/02_SYNTHESIS_AND_ZDF.md", desc: "All 73 engines by family, 8T multitimbral, Dual ZDF, 59 FX, SMAT 40 & BS.1770-4 limiter." },
    { cat: "manual", badge: "Sequencer", title: "03 — Seq, GEN LAB & Tuning", path: "docs/manual/03_SEQUENCER_GENLAB_TUNING.md", desc: "1024-step sequencer, 17 trig conditions, SMF .mid, FLM2 kits & Scala .scl." },
    { cat: "manual", badge: "Cookbook", title: "06 — Cookbook & Recipes", path: "docs/manual/06_COOKBOOK_AND_RECIPES.md", desc: "5 hands-on recipes: morph pads, 17-trig techno, sitar raga, RPi5 & FLM2." },
    { cat: "pro", badge: "Studio Pro", title: "04 — Studio Pro & Active NPU", path: "docs/manual/04_STUDIO_PRO_AND_NPU.md", desc: "WS + DECK faceplate, GPU-native 16:10 Core Display, 5 themes & Hexagon HTP." },
    { cat: "pro", badge: "Benchmark", title: "V1 vs V2 Parity Matrix", path: "docs/V1_VS_V2_PARITY_MATRIX.md", desc: "Direct benchmark vs. Felucca Unleashed V1 & FrankenLucca Studio V1." },
    { cat: "hw", badge: "RPi5 / CM5", title: "Hardware SBC Architecture", path: "docs/HARDWARE_SBC_ARCHITECTURE.md", desc: "PREEMPT_RT, SCHED_FIFO, 12 encoders, DRM/KMS+GLES3 & fl_hw_panel_t." },
    { cat: "hw", badge: "Embedded", title: "05 — UserDspWasm & Dev Gates", path: "docs/manual/05_USER_DSP_WASM_AND_DEV.md", desc: "Sandboxed wasm3 authoring, sanitizers, Zero-GPL & CI workflows." },
    { cat: "audit", badge: "Reference", title: "Auto-Generated Engine Catalog", path: "docs/reference/ENGINES_AND_PARAMS.md", desc: "Exact IDs, families, TLV tags, 67 params, 59 FX & 1,504 preset counts." },
    { cat: "audit", badge: "78 Sections", title: "Academic DSP References", path: "docs/ACADEMIC_REFERENCES.md", desc: "Peer-reviewed equations, stability proofs & CFL bounds for all 73 engines & 59 FX." },
    { cat: "pro", badge: "Roadmap", title: "V2 Master Plan & Separation", path: "docs/V2_MASTER_PLAN.md", desc: "Open-Core product boundary, 56-engine strategy & quality gates." }
  ];

  let catalog = { engines: [], presets: [], categories: [], fx: [] };
  let activeStageMode = "cockpit";
  let activeFamily = "ALL";
  let selectedEngineId = 37; /* ACID-303 showcase default */
  let animPhase = 0;
  let audioCtx = null;

  /* ---------- Theme & Mobile Nav Toggle ---------- */
  const root = document.documentElement;
  const themeBtn = document.getElementById("themeToggle");
  themeBtn.addEventListener("click", function () {
    const next = root.getAttribute("data-theme") === "dark" ? "light" : "dark";
    root.setAttribute("data-theme", next);
    themeBtn.textContent = next === "dark" ? "Light" : "Dark";
  });
  const menuBtn = document.getElementById("menuToggle");
  const navLinks = document.getElementById("navLinks");
  if (menuBtn && navLinks) {
    menuBtn.addEventListener("click", function () {
      navLinks.classList.toggle("open");
    });
    navLinks.querySelectorAll("a").forEach(function (a) {
      a.addEventListener("click", function () { navLinks.classList.remove("open"); });
    });
  }

  /* ---------- Interactive Canvas Renderer (Zero External Images) ---------- */
  function drawSurface(canvas, mode, phase) {
    const ctx = canvas.getContext("2d");
    const w = canvas.width;
    const h = canvas.height;
    ctx.clearRect(0, 0, w, h);

    /* OLED chassis backdrop + subtle grid */
    ctx.fillStyle = "#070b10";
    ctx.fillRect(0, 0, w, h);
    ctx.strokeStyle = "rgba(45, 212, 191, 0.08)";
    ctx.lineWidth = 1;
    for (let x = 0; x < w; x += 32) { ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, h); ctx.stroke(); }
    for (let y = 0; y < h; y += 32) { ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke(); }

    /* Top bar label */
    ctx.fillStyle = "#121a26";
    ctx.fillRect(0, 0, w, 28);
    ctx.fillStyle = "#ff7a33";
    ctx.font = "700 11px ui-monospace, monospace";
    ctx.fillText("FRANKENLUCCA // " + mode.toUpperCase(), 14, 18);
    ctx.fillStyle = "#2dd4bf";
    ctx.fillText("56 ENG · 1120 PST · 0% GPL", w - 196, 18);

    if (mode === "cockpit" || mode === "wasm") {
      /* Left OLED scope */
      ctx.fillStyle = "#0c131e";
      ctx.fillRect(14, 40, w * 0.43, 128);
      ctx.strokeStyle = "#243449";
      ctx.strokeRect(14, 40, w * 0.43, 128);
      ctx.beginPath();
      ctx.strokeStyle = "#2dd4bf";
      ctx.lineWidth = 2.2;
      for (let i = 0; i <= 90; i++) {
        const px = 22 + (i / 90) * (w * 0.43 - 16);
        const env = Math.sin((i / 90) * Math.PI);
        const py = 104 + Math.sin(i * 0.28 + phase) * 34 * env + Math.sin(i * 0.62 - phase * 1.4) * 14 * env;
        if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
      }
      ctx.stroke();

      /* Right 2x4 rotary knobs */
      const kx0 = w * 0.48 + 16;
      const kw = (w - kx0 - 18) / 4;
      const labels = ["Cutoff", "Reso", "EnvMod", "Decay", "Drive", "Accent", "Morph", "Width"];
      for (let r = 0; r < 2; r++) {
        for (let c = 0; c < 4; c++) {
          const idx = r * 4 + c;
          const cx = kx0 + c * kw + kw * 0.5;
          const cy = 68 + r * 62;
          const val = 0.35 + 0.45 * (0.5 + 0.5 * Math.sin(phase * 0.7 + idx * 0.9));
          ctx.beginPath(); ctx.strokeStyle = "#223044"; ctx.lineWidth = 5;
          ctx.arc(cx, cy, 19, Math.PI * 0.75, Math.PI * 2.25); ctx.stroke();
          ctx.beginPath(); ctx.strokeStyle = idx % 2 === 0 ? "#ff7a33" : "#2dd4bf"; ctx.lineWidth = 5;
          ctx.arc(cx, cy, 19, Math.PI * 0.75, Math.PI * 0.75 + val * Math.PI * 1.5); ctx.stroke();
          ctx.fillStyle = "#c8d6ea"; ctx.font = "600 10px ui-monospace, monospace";
          ctx.textAlign = "center"; ctx.fillText(labels[idx], cx, cy + 31);
        }
      }
      ctx.textAlign = "left";

      /* Bottom play surface pads */
      const py0 = 182;
      const cols = 8, rows = 4;
      const pw = (w - 42) / cols, ph = 22;
      for (let r = 0; r < rows; r++) {
        for (let c = 0; c < cols; c++) {
          const on = ((c + r * 2 + Math.floor(phase * 1.8)) % 9) === 0;
          ctx.fillStyle = on ? "#2dd4bf" : ((c % 4 === 0) ? "#242c3b" : "#151d2b");
          ctx.fillRect(14 + c * (pw + 2), py0 + r * (ph + 4), pw - 2, ph);
        }
      }
    } else if (mode === "hardware") {
      ctx.fillStyle = "#95a4bc";
      ctx.font = "600 11px ui-monospace, monospace";
      ctx.fillText("RPi5 / CM5 · DRM/KMS + GLES 3.1 · PREEMPT_RT SCHED_FIFO 95", 16, 50);
      const cw = (w - 36) / 8;
      const names = ["Fold", "Bias", "Ratio", "FM", "Casc", "Sub", "Tilt", "Width"];
      for (let i = 0; i < 8; i++) {
        const cx = 18 + i * cw + cw * 0.5;
        const val = 0.25 + 0.65 * (0.5 + 0.5 * Math.sin(phase * 0.9 + i * 0.7));
        ctx.fillStyle = "#111926";
        ctx.fillRect(18 + i * cw + 2, 70, cw - 4, 150);
        ctx.strokeStyle = "#29384e";
        ctx.strokeRect(18 + i * cw + 2, 70, cw - 4, 150);
        ctx.beginPath(); ctx.strokeStyle = "#263449"; ctx.lineWidth = 5;
        ctx.arc(cx, 126, 20, Math.PI * 0.75, Math.PI * 2.25); ctx.stroke();
        ctx.beginPath(); ctx.strokeStyle = i < 4 ? "#ff7a33" : "#2dd4bf"; ctx.lineWidth = 5;
        ctx.arc(cx, 126, 20, Math.PI * 0.75, Math.PI * 0.75 + val * Math.PI * 1.5); ctx.stroke();
        ctx.fillStyle = "#f1f5fb"; ctx.font = "700 11px ui-monospace, monospace"; ctx.textAlign = "center";
        ctx.fillText(names[i], cx, 172);
        ctx.fillStyle = "#2dd4bf"; ctx.font = "600 10px ui-monospace, monospace";
        ctx.fillText(Math.round(val * 100) + "%", cx, 192);
      }
      ctx.textAlign = "left";
      ctx.fillStyle = "#ff7a33";
      ctx.fillRect(18, 240, 120, 32);
      ctx.fillStyle = "#091114"; ctx.font = "700 11px ui-monospace, monospace";
      ctx.fillText("SLOT A / B TLV", 30, 260);
      ctx.fillStyle = "#182233"; ctx.fillRect(150, 240, w - 168, 32);
      ctx.fillStyle = "#c4b5fd"; ctx.fillText("SHIFT FINE: 0.2x  ·  MIDI DIN-5 + ALSA 64f (<5 ms)", 164, 260);
    } else if (mode === "zdf") {
      const cutX = w * (0.28 + 0.35 * (0.5 + 0.5 * Math.sin(phase * 0.6)));
      ctx.beginPath();
      ctx.moveTo(20, h - 38);
      for (let x = 20; x < w - 20; x += 4) {
        const ratio = Math.pow(10, ((x - cutX) / (w * 0.35)));
        const peak = 1 / Math.sqrt(Math.pow(1 - ratio * ratio, 2) + Math.pow(ratio * 0.32, 2));
        const y = (h - 90) - Math.min(peak, 3.2) * 38;
        ctx.lineTo(x, y);
      }
      ctx.strokeStyle = "#ff7a33"; ctx.lineWidth = 3; ctx.stroke();
      ctx.lineTo(w - 20, h - 38); ctx.closePath();
      ctx.fillStyle = "rgba(255, 122, 51, 0.16)"; ctx.fill();
      ctx.fillStyle = "#2dd4bf"; ctx.font = "700 11px ui-monospace, monospace";
      ctx.fillText("ZDF LADDER 4P (NR2) · DIODE 303 · SALLEN-KEY · SEM MORPH", 22, h - 18);
    } else if (mode === "seq") {
      const activeStep = Math.floor(phase * 3) % 16;
      const trackColors = ["#ff7a33", "#2dd4bf", "#c4b5fd", "#34d399"];
      const tNames = ["T1 EUCLID", "T2 TONNETZ", "T3 AKSAK", "T4 MARKOV"];
      for (let t = 0; t < 4; t++) {
        const y = 60 + t * 52;
        ctx.fillStyle = "#c8d6ea"; ctx.font = "700 10px ui-monospace, monospace";
        ctx.fillText(tNames[t], 16, y + 20);
        for (let s = 0; s < 16; s++) {
          const hit = ((s * (t + 3) + t * 2) % 5 === 0) || (s % 4 === 0 && t === 0);
          ctx.fillStyle = s === activeStep ? "#ffffff" : (hit ? trackColors[t] : "#161f2e");
          ctx.fillRect(104 + s * ((w - 122) / 16), y, (w - 150) / 16, 30);
        }
      }
      ctx.fillStyle = "#95a4bc"; ctx.font = "600 10px ui-monospace, monospace";
      ctx.fillText("1024-STEP POLYMETRIC · CRC-32 FLS2 TLV · SCALA .SCL / MTS-ESP", 16, h - 16);
    } else {
      /* DAW multi-instance nodes */
      const boxes = ["fl_core_t* #1", "fl_core_t* #2", "fl_core_t* #3", "wasm3 Sandbox"];
      for (let i = 0; i < boxes.length; i++) {
        const bx = 24 + i * ((w - 48) / 4);
        ctx.fillStyle = "#141c2a"; ctx.fillRect(bx, 72, 132, 128);
        ctx.strokeStyle = i % 2 === 0 ? "#2dd4bf" : "#ff7a33"; ctx.lineWidth = 2;
        ctx.strokeRect(bx, 72, 132, 128);
        ctx.fillStyle = "#f1f5fb"; ctx.font = "700 11px ui-monospace, monospace";
        ctx.fillText(boxes[i], bx + 12, 98);
        ctx.fillStyle = "#95a4bc"; ctx.font = "600 10px ui-monospace, monospace";
        ctx.fillText("Zero Globals", bx + 12, 122);
        ctx.fillText("SPSC Atomic", bx + 12, 140);
        ctx.fillText("FTZ / DAZ RT", bx + 12, 158);
        ctx.fillStyle = "#34d399";
        ctx.fillRect(bx + 12, 174, 20 + 75 * (0.5 + 0.5 * Math.sin(phase * 1.3 + i)), 8);
      }
      ctx.fillStyle = "#2dd4bf"; ctx.font = "700 11px ui-monospace, monospace";
      ctx.fillText("CLAP 1.2.9 · VST3 · MSVC /W4 /WX · CLANG -Werror · ASAN PASS", 24, h - 22);
    }
  }

  const heroCanvas = document.getElementById("heroCanvas");
  const stageCaption = document.getElementById("stageCaption");
  document.querySelectorAll(".stage-tab").forEach(function (btn) {
    btn.addEventListener("click", function () {
      document.querySelectorAll(".stage-tab").forEach(function (b) { b.classList.remove("active"); });
      btn.classList.add("active");
      activeStageMode = btn.dataset.mode;
      stageCaption.textContent = STAGE_MODES[activeStageMode];
    });
  });

  function renderGallery(filterCat) {
    const grid = document.getElementById("galleryGrid");
    grid.innerHTML = "";
    GALLERY_ITEMS.filter(function (it) { return filterCat === "all" || it.cat === filterCat; }).forEach(function (it) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "gallery-card";
      btn.innerHTML = '<canvas width="420" height="190"></canvas><div class="gbody"><strong>' + it.title + '</strong><p>' + it.desc + '</p></div>';
      const cv = btn.querySelector("canvas");
      drawSurface(cv, it.mode, 0.9);
      btn.addEventListener("click", function () { openLightbox(it.mode, it.title, it.desc); });
      grid.appendChild(btn);
    });
  }

  document.querySelectorAll("#galleryFilters .fpill").forEach(function (pill) {
    pill.addEventListener("click", function () {
      document.querySelectorAll("#galleryFilters .fpill").forEach(function (p) { p.classList.remove("active"); });
      pill.classList.add("active");
      renderGallery(pill.dataset.gcat);
    });
  });

  /* Lightbox */
  const lb = document.getElementById("lightbox");
  const lbCanvas = document.getElementById("lbCanvas");
  function openLightbox(mode, title, desc) {
    document.getElementById("lbTitle").textContent = title;
    document.getElementById("lbDesc").textContent = desc;
    drawSurface(lbCanvas, mode, animPhase);
    if (typeof lb.showModal === "function") lb.showModal();
  }
  document.getElementById("lbClose").addEventListener("click", function () { lb.close(); });
  document.getElementById("stageZoom").addEventListener("click", function () {
    openLightbox(activeStageMode, activeStageMode.toUpperCase() + " Surface Preview", STAGE_MODES[activeStageMode]);
  });

  /* Docs Grid */
  function renderDocs(filterCat) {
    const grid = document.getElementById("docGrid");
    grid.innerHTML = "";
    DOC_ITEMS.filter(function (d) { return filterCat === "all" || d.cat === filterCat; }).forEach(function (d) {
      const a = document.createElement("a");
      a.className = "card doc-card";
      a.href = GH_BASE + d.path;
      a.innerHTML = '<span class="tag purple" style="align-self:flex-start">' + d.badge + '</span><h3>' + d.title + '</h3><p>' + d.desc + '</p><code>' + d.path + '</code>';
      grid.appendChild(a);
    });
  }
  document.querySelectorAll("#docFilters .fpill").forEach(function (pill) {
    pill.addEventListener("click", function () {
      document.querySelectorAll("#docFilters .fpill").forEach(function (p) { p.classList.remove("active"); });
      pill.classList.add("active");
      renderDocs(pill.dataset.dcat);
    });
  });

  /* Instant WebAudio Preview Synth for Engine Cards */
  function auditionEngine(eng) {
    const AudioCtor = window.AudioContext || window.webkitAudioContext;
    if (!AudioCtor) return;
    if (!audioCtx) audioCtx = new AudioCtor();
    if (audioCtx.state === "suspended") audioCtx.resume();
    const now = audioCtx.currentTime;
    const osc = audioCtx.createOscillator();
    const osc2 = audioCtx.createOscillator();
    const flt = audioCtx.createBiquadFilter();
    const gain = audioCtx.createGain();
    const f0 = 110 * Math.pow(2, ((eng.id % 12) + 12) / 12);
    osc.type = eng.family.indexOf("VA") >= 0 ? "sawtooth" : (eng.family.indexOf("FM") >= 0 ? "triangle" : "square");
    osc2.type = "sine";
    osc.frequency.setValueAtTime(f0, now);
    osc2.frequency.setValueAtTime(f0 * (eng.family.indexOf("Physical") >= 0 ? 3.01 : 1.5), now);
    flt.type = "lowpass";
    flt.Q.setValueAtTime(eng.name === "ACID-303" ? 11 : 4, now);
    flt.frequency.setValueAtTime(2800, now);
    flt.frequency.exponentialRampToValueAtTime(260, now + 0.55);
    gain.gain.setValueAtTime(0.001, now);
    gain.gain.linearRampToValueAtTime(0.18, now + 0.015);
    gain.gain.exponentialRampToValueAtTime(0.001, now + 0.65);
    osc.connect(flt); osc2.connect(flt); flt.connect(gain); gain.connect(audioCtx.destination);
    osc.start(now); osc2.start(now);
    osc.stop(now + 0.7); osc2.stop(now + 0.7);
  }

  /* Engine & Preset Explorer */
  function renderInspector() {
    const eng = catalog.engines.find(function (e) { return e.id === selectedEngineId; }) || catalog.engines[0];
    if (!eng) return;
    document.getElementById("inspFamily").textContent = "E" + String(eng.id).padStart(2, "0") + " · " + (eng.family || "Synth");
    document.getElementById("inspTitle").textContent = eng.name;
    document.getElementById("inspDesc").textContent = eng.description;
    const mg = document.getElementById("inspMacros");
    mg.innerHTML = "";
    (eng.macros || []).forEach(function (label, idx) {
      const chip = document.createElement("div");
      chip.className = "macro-chip";
      chip.innerHTML = "<small>M" + (idx + 1) + "</small><strong>" + label + "</strong>";
      mg.appendChild(chip);
    });
    renderPresets();
  }

  function renderPresets() {
    const q = document.getElementById("searchInput").value.trim().toLowerCase();
    const cat = document.getElementById("categoryFilter").value;
    const list = catalog.presets.filter(function (p) {
      if (p.engineId !== selectedEngineId) return false;
      if (cat && p.category !== cat) return false;
      if (q && p.name.toLowerCase().indexOf(q) < 0 && p.engineName.toLowerCase().indexOf(q) < 0) return false;
      return true;
    });
    document.getElementById("presetCountLabel").textContent = list.length + " audited preset(s) for this engine";
    const pl = document.getElementById("presetList");
    pl.innerHTML = "";
    list.forEach(function (p) {
      const el = document.createElement("div");
      el.className = "preset-item";
      el.innerHTML = "<strong>" + p.name + "</strong><small>#" + p.id + " · " + p.category + "</small>";
      pl.appendChild(el);
    });
  }

  function renderEngines() {
    const q = document.getElementById("searchInput").value.trim().toLowerCase();
    const grid = document.getElementById("engineGrid");
    grid.innerHTML = "";
    const filtered = catalog.engines.filter(function (e) {
      if (activeFamily !== "ALL" && e.family !== activeFamily) return false;
      if (q && e.name.toLowerCase().indexOf(q) < 0 && e.description.toLowerCase().indexOf(q) < 0 && (e.family || "").toLowerCase().indexOf(q) < 0) return false;
      return true;
    });
    filtered.forEach(function (e) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "eng-card" + (e.id === selectedEngineId ? " active" : "");
      btn.innerHTML = '<div class="meta"><span>#' + String(e.id).padStart(2, "0") + '</span><span>' + (e.family || "") + '</span></div>' +
        '<div class="name">' + e.name + '</div><div class="fam">' + (e.macros ? e.macros.slice(0, 4).join(" · ") : "") + '</div>';
      btn.addEventListener("click", function () {
        selectedEngineId = e.id;
        renderEngines();
        renderInspector();
      });
      grid.appendChild(btn);
    });
  }

  document.getElementById("btnAudition").addEventListener("click", function () {
    const eng = catalog.engines.find(function (e) { return e.id === selectedEngineId; });
    if (eng) auditionEngine(eng);
  });
  document.getElementById("searchInput").addEventListener("input", function () { renderEngines(); renderPresets(); });
  document.getElementById("categoryFilter").addEventListener("change", renderPresets);

  fetch("data/catalog.json")
    .then(function (r) { return r.json(); })
    .then(function (data) {
      catalog = data;
      document.getElementById("statEngines").textContent = data.engineCount;
      document.getElementById("statPresets").textContent = data.presetCount;

      const catSel = document.getElementById("categoryFilter");
      (data.categories || []).forEach(function (c) {
        const opt = document.createElement("option");
        opt.value = c; opt.textContent = c; catSel.appendChild(opt);
      });

      const famSet = ["ALL"];
      data.engines.forEach(function (e) { if (e.family && famSet.indexOf(e.family) < 0) famSet.push(e.family); });
      const fp = document.getElementById("familyPills");
      famSet.forEach(function (fam) {
        const b = document.createElement("button");
        b.type = "button";
        b.className = "fpill" + (fam === "ALL" ? " active" : "");
        b.textContent = fam === "ALL" ? "All (" + data.engineCount + ")" : fam;
        b.addEventListener("click", function () {
          document.querySelectorAll("#familyPills .fpill").forEach(function (p) { p.classList.remove("active"); });
          b.classList.add("active");
          activeFamily = fam;
          renderEngines();
        });
        fp.appendChild(b);
      });

      renderEngines();
      renderInspector();
    })
    .catch(function () {
      document.getElementById("presetCountLabel").textContent = "Catalog unavailable (serve via HTTP).";
    });

  renderGallery("all");
  renderDocs("all");

  function tick() {
    animPhase += 0.04;
    drawSurface(heroCanvas, activeStageMode, animPhase);
    requestAnimationFrame(tick);
  }
  tick();
}());
