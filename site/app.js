/* SPDX-License-Identifier: Apache-2.0 */
(function () {
  "use strict";

  const GH_BASE = "https://github.com/cibernakaq/FrankenLucca-V2/blob/main/";

  const STAGE_VIEWS = {
    ws: {
      src: "assets/studio_pro_ws.png",
      title: "Studio Pro WS (v2.1.0 · OPD2514)",
      caption: "Studio Pro WS (v2.1.0, OPD2514) — Clean ≡ CONTROLS | WS | DECK topbar, Dark STELLAR_FREAK + Light DAYLIGHT 960×600 Core LCD & QNN Hexagon HTP NPU."
    },
    deck: {
      src: "assets/studio_pro_deck.png",
      title: "Studio Pro DECK (v2.1.0 · OPD2514)",
      caption: "Deep-edit STUDIO DECK — Signal-flow tabs 1·SEQ/GEN → 7·MIX/MST, LIVE/AUTO tools drawer, CMP A/B, T1–T8 tracks & embedded 960×600 Core LCD."
    },
    seq: {
      src: "assets/studio_pro_seq.png",
      title: "SEQ 1024 & G3:GEN LAB (v2.0.0 Gold · OPD2514)",
      caption: "8-track 1024-step polymetric sequencer with 17 conditional triggers, SMF .mid Export/Play, 72 Pattern Phrases & G3:GEN LAB."
    },
    arp: {
      src: "assets/studio_pro_arp.png",
      title: "30-Mode Arpeggiator FLA3 v2 (v2.0.0 Gold · OPD2514)",
      caption: "Real-time 30-mode arpeggiator with Strum, Humanize, Octave Spread, Latch & Chord Memory directly in Core V2."
    },
    core_home: {
      src: "assets/core_pages/00_home.png",
      title: "Core V2 fl_ui_core HOME (960×600 16:10 DAYLIGHT)",
      caption: "Zero-malloc portable 16:10 vector Core Display (shared across RPi 5, CLAP/VST3 GUI, Android Studio Pro & WASM /demo/)."
    },
    core_fx: {
      src: "assets/core_pages/05_fx.png",
      title: "Core V2 fl_ui_core FX & Master Bus (960×600 16:10)",
      caption: "INS 1–3 slots across 59 studio FX + 16 Live Punch-In FX, 8-band DYNEQ GR meters & BS.1770-4 True-Peak Limiter."
    }
  };

  const GALLERY_ITEMS = [
    {
      cat: "pro",
      src: "assets/studio_pro_ws.png",
      title: "Studio Pro WS Faceplate (OPD2514)",
      desc: "Dark STELLAR_FREAK chassis paired with Light DAYLIGHT 960×600 Core LCD, QNN Hexagon HTP NPU badge, 3D Ring visualizer & 8 rotary encoders."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_deck.png",
      title: "Studio Pro DECK Deep Edit",
      desc: "Signal-flow tabs (1·SEQ/GEN → 7·MIX/MST), LIVE/AUTO tools drawer, T1–T8 tracks, microtuning, NPU assist, CMP A/B, live waveform & harmonic spectrum."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_seq.png",
      title: "SEQ 1024, 17 Trigs & G3:GEN LAB",
      desc: "Polymetric 1024-step sequencer with 17 conditional triggers, SMF .mid import/export, 72 Pattern Phrases & Neo-Riemannian Tonnetz."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_arp.png",
      title: "30-Mode Arpeggiator (FLA3 v2)",
      desc: "Full 30-mode real-time ARP modal with Strum, Humanize, Spread, Octave range (1–4) & built-in Chord Memory."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_controls.png",
      title: "Controls & Settings Hub (v2.1.0)",
      desc: "1,604 presets · 78 engines · .fxp, Audio-to-MIDI (pYIN / Basic Pitch AI), WORK/FORM Arranger, Oboe 48 kHz, HTP NPU & 27 independent themes."
    },
    {
      cat: "core",
      src: "assets/core_pages/00_home.png",
      title: "Core LCD PG 1/9 — HOME & 3D Ring",
      desc: "Portable C11 960×600 DAYLIGHT render: T1–T8 console mixer, BS.1770-4 LUFS/TP readout, 8 engine macros & 3D Ring visualizer."
    },
    {
      cat: "core",
      src: "assets/core_pages/02_flt.png",
      title: "Core LCD PG 3/9 — Dual ZDF Bode",
      desc: "Real-time Dual Zero-Delay Feedback filter transfer curve with Series/Parallel/Split L-R routing & interactive XY node."
    },
    {
      cat: "core",
      src: "assets/core_pages/05_fx.png",
      title: "Core LCD PG 6/9 — 59 FX & TP Limiter",
      desc: "INS 1–3 rack, DISPR group-delay phase view, 8-band DYNEQ GR telemetry & BS.1770-4 LUFS / GR history."
    },
    {
      cat: "core",
      src: "assets/core_pages/06_seq.png",
      title: "Core LCD PG 7/9 — SEQ, WORK & GEN",
      desc: "Standalone embedded sequencer view: PAT/WORK switch, AKSak, FL-PAT, Groove, Poly, Canon, Fill & GEN LAB on 16:10 hardware screens."
    }
  ];

  const DOC_ITEMS = [
    { cat: "manual", badge: "Manual", title: "User Manual Hub", path: "docs/manual/INDEX.md", desc: "System map and chapter index across Desktop, Android, Web & SBC." },
    { cat: "manual", badge: "Quick Start", title: "01 — Quick Start", path: "docs/manual/01_QUICK_START.md", desc: "Build CLAP/VST3, launch Studio Pro, run WASM /demo/, or flash RPi5." },
    { cat: "manual", badge: "78 Engines", title: "Synthesis Engine Guide", path: "docs/reference/ENGINE_GUIDE.md", desc: "Sumilla, key features, best instruments & uses, 8 macros, and honest limitations for all 78 engines." },
    { cat: "manual", badge: "Synthesis", title: "02 — Synthesis & Master ZDF", path: "docs/manual/02_SYNTHESIS_AND_ZDF.md", desc: "All 78 engines by family, 8T multitimbral, Dual ZDF, 59 FX, SMAT 40 & BS.1770-4 limiter." },
    { cat: "manual", badge: "Sequencer", title: "03 — Seq, GEN LAB & Live Gen", path: "docs/manual/03_SEQUENCER_GENLAB_TUNING.md", desc: "1024-step sequencer, Wotja-inspired live generative core (flmix://), 72 Phrases, 25 GEN LAB algos & Scala .scl." },
    { cat: "manual", badge: "Cookbook", title: "06 — Cookbook & Recipes", path: "docs/manual/06_COOKBOOK_AND_RECIPES.md", desc: "5 hands-on recipes: morph pads, 17-trig techno, sitar raga, RPi5 & FLM2." },
    { cat: "pro", badge: "Studio Pro", title: "04 — Studio Pro & Active NPU", path: "docs/manual/04_STUDIO_PRO_AND_NPU.md", desc: "WS + DECK faceplate, GPU-native 16:10 Core Display, 27 independent themes & Hexagon HTP." },
    { cat: "pro", badge: "Benchmark", title: "V1 vs V2 Parity Matrix", path: "docs/V1_VS_V2_PARITY_MATRIX.md", desc: "Direct benchmark vs. Felucca Unleashed V1 & FrankenLucca Studio V1." },
    { cat: "hw", badge: "RPi5 / CM5", title: "Hardware SBC Architecture", path: "docs/HARDWARE_SBC_ARCHITECTURE.md", desc: "PREEMPT_RT, SCHED_FIFO, 12 encoders, DRM/KMS+GLES3 & fl_hw_panel_t." },
    { cat: "hw", badge: "Embedded", title: "05 — UserDspWasm & Dev Gates", path: "docs/manual/05_USER_DSP_WASM_AND_DEV.md", desc: "Sandboxed wasm3 authoring, sanitizers, Zero-GPL & CI workflows." },
    { cat: "audit", badge: "Reference", title: "Auto-Generated Engine Catalog", path: "docs/reference/ENGINES_AND_PARAMS.md", desc: "Exact IDs, families, TLV tags, 67 params, 59 FX & 1,604 preset counts." },
    { cat: "audit", badge: "83 Sections", title: "Academic DSP References", path: "docs/ACADEMIC_REFERENCES.md", desc: "Peer-reviewed equations, stability proofs & CFL bounds for all 78 engines, live gen & 59 FX." },
    { cat: "pro", badge: "Roadmap", title: "V2 Master Plan & Separation", path: "docs/V2_MASTER_PLAN.md", desc: "Open-Core product boundary, WS vs DECK rule, 78-engine roadmap & quality gates." }
  ];

  let catalog = { engines: [], presets: [], categories: [], fx: [] };
  let activeStageMode = "ws";
  let activeFamily = "ALL";
  let selectedEngineId = 37; /* ACID-303 showcase default */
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

  /* ---------- Hero Stage Real Screenshot Switcher ---------- */
  const heroImg = document.getElementById("heroImg");
  const stageCaption = document.getElementById("stageCaption");
  document.querySelectorAll(".stage-tab").forEach(function (btn) {
    btn.addEventListener("click", function () {
      document.querySelectorAll(".stage-tab").forEach(function (b) { b.classList.remove("active"); });
      btn.classList.add("active");
      activeStageMode = btn.dataset.mode;
      const view = STAGE_VIEWS[activeStageMode] || STAGE_VIEWS.ws;
      heroImg.src = view.src;
      heroImg.alt = view.title;
      stageCaption.textContent = view.caption;
    });
  });

  /* ---------- Real Screenshot Gallery ---------- */
  function renderGallery(filterCat) {
    const grid = document.getElementById("galleryGrid");
    grid.innerHTML = "";
    GALLERY_ITEMS.filter(function (it) { return filterCat === "all" || it.cat === filterCat; }).forEach(function (it) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "gallery-card";
      btn.innerHTML = '<img src="' + it.src + '" alt="' + it.title + '" loading="lazy"><div class="gbody"><strong>' + it.title + '</strong><p>' + it.desc + '</p></div>';
      btn.addEventListener("click", function () { openLightbox(it.src, it.title, it.desc); });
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

  /* ---------- Lightbox Full-Resolution Image Zoom ---------- */
  const lb = document.getElementById("lightbox");
  const lbImg = document.getElementById("lbImg");
  function openLightbox(src, title, desc) {
    document.getElementById("lbTitle").textContent = title;
    document.getElementById("lbDesc").textContent = desc;
    lbImg.src = src;
    lbImg.alt = title;
    if (typeof lb.showModal === "function") lb.showModal();
  }
  document.getElementById("lbClose").addEventListener("click", function () { lb.close(); });
  lb.addEventListener("click", function (ev) { if (ev.target === lb) lb.close(); });
  document.getElementById("stageZoom").addEventListener("click", function () {
    const view = STAGE_VIEWS[activeStageMode] || STAGE_VIEWS.ws;
    openLightbox(view.src, view.title, view.caption);
  });

  /* ---------- Docs Grid ---------- */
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

  /* ---------- Instant WebAudio Preview Synth for Engine Cards ---------- */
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

  /* ---------- Engine & Preset Explorer ---------- */
  function renderInspector(shouldFlash) {
    const eng = catalog.engines.find(function (e) { return e.id === selectedEngineId; }) || catalog.engines[0];
    if (!eng) return;
    const insp = document.getElementById("engineInspector");
    document.getElementById("inspFamily").textContent = "E" + String(eng.id).padStart(2, "0") + " · " + (eng.family || "Synth");
    document.getElementById("inspTitle").textContent = eng.name;
    document.getElementById("inspDesc").textContent = eng.summary || eng.description || "";

    const featEl = document.getElementById("inspFeatures");
    featEl.innerHTML = "";
    (eng.features || []).forEach(function (f) {
      const li = document.createElement("li");
      li.textContent = f;
      featEl.appendChild(li);
    });

    const bestEl = document.getElementById("inspBestFor");
    bestEl.innerHTML = "";
    (eng.bestFor || []).forEach(function (b) {
      const chip = document.createElement("span");
      chip.className = "insp-chip";
      chip.textContent = b;
      bestEl.appendChild(chip);
    });

    const limEl = document.getElementById("inspLimits");
    limEl.innerHTML = "";
    (eng.limitations || []).forEach(function (lim) {
      const p = document.createElement("p");
      p.textContent = lim;
      limEl.appendChild(p);
    });

    const mg = document.getElementById("inspMacros");
    mg.innerHTML = "";
    (eng.macros || []).forEach(function (label, idx) {
      const chip = document.createElement("div");
      chip.className = "macro-chip";
      chip.innerHTML = "<small>M" + (idx + 1) + "</small><strong>" + label + "</strong>";
      mg.appendChild(chip);
    });
    renderPresets();

    if (shouldFlash && insp) {
      insp.classList.remove("flash");
      void insp.offsetWidth;
      insp.classList.add("flash");
      if (window.innerWidth <= 960) {
        insp.scrollIntoView({ behavior: "smooth", block: "start" });
      }
    }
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
      if (q) {
        const hay = [
          e.name, e.description, e.summary || "", e.family || "",
          (e.bestFor || []).join(" "), (e.features || []).join(" ")
        ].join(" ").toLowerCase();
        if (hay.indexOf(q) < 0) return false;
      }
      return true;
    });
    filtered.forEach(function (e) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "eng-card" + (e.id === selectedEngineId ? " active" : "");
      btn.innerHTML = '<div class="meta"><span>#' + String(e.id).padStart(2, "0") + '</span><span>' + (e.family || "") + '</span></div>' +
        '<div class="name">' + e.name + '</div><div class="fam">' + ((e.bestFor && e.bestFor.length) ? e.bestFor.slice(0, 2).join(" · ") : (e.macros ? e.macros.slice(0, 3).join(" · ") : "")) + '</div>';
      btn.addEventListener("click", function () {
        selectedEngineId = e.id;
        renderEngines();
        renderInspector(true);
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
}());
