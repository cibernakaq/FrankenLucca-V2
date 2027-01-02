/* SPDX-License-Identifier: Apache-2.0 */
(function () {
  "use strict";

  const GH_BASE = "https://github.com/cibernakaq/FrankenLucca-V2/blob/main/";

  const STAGE_VIEWS = {
    ws: {
      src: "assets/studio_pro_ws.png",
      title: "Studio Pro WS (v3.0.0 · OPD2514)",
      caption: "Studio Pro WS (v3.0.0, OPD2514) — MODERN PRO Visual Suite (HYBRID PRO default), 16-ch GM Bus, MIDI 2.0 UMP 1.1, 2× ZDF halfband oversampling & Dusk Slate LCD (11×112 pages)."
    },
    pads: {
      src: "assets/studio_pro_ws_pads.png",
      title: "Redesigned 56%/44% Split PADS Bay (v3.0.0)",
      caption: "Compact near-square 4×4 RGB pads (X→slide, Y→vel/AT) paired with Micro-Pad X/Y, Note Repeat/Flam/Swing, FULL LVL, 16LVL, CHK, HOLD, BK A..D, FILL & MUTATE."
    },
    deck: {
      src: "assets/studio_pro_deck.png",
      title: "Studio Pro DECK (v3.0.0 · OPD2514)",
      caption: "Redesigned 21%|58%|21% STUDIO DECK — WS-sized 566×354 dp 16:10 LCD, 8 encoders directly beneath, 0 dp dead void, dense signal-flow side tabs & active HTP NPU."
    },
    eng: {
      src: "assets/studio_pro_eng_picker.png",
      title: "8-Family 79-Engine Picker (OPD2514)",
      caption: "Short tap on ENG opens the live searchable 8-family 79-engine modal (10 dedicated visualizers in EDIT); long press opens Core EDIT › ENG DEEP."
    },
    nav: {
      src: "assets/studio_pro_nav_map.png",
      title: "11 Groups × 112 Pages [NAV] Map (v3.0.0 · OPD2514)",
      caption: "Full-canvas Core Signal-Flow Map with crisp 2-row SEQ layout — zero overlap across all 112 Core pages incl. SYS>MIDI, MIDI LIB & MIDI MIX."
    },
    deck_tools: {
      src: "assets/studio_pro_midi_mix.png",
      title: "16-CH GM MIXER & SMF .MID Suite (v3.0.0 · OPD2514)",
      caption: "Dedicated 16-channel GM Bus mixer (vol/pan/mute/solo, Ch 10 drum highlight), SMF→8T import, .MID export, 24-PPQN clock PLL, BLE MIDI & Basic Pitch LiteRT."
    }
  };

  const GALLERY_ITEMS = [
    {
      cat: "pro",
      src: "assets/studio_pro_deck.png",
      title: "Studio Pro DECK — 21%|58%|21% WS-Sized LCD (v3.0.0 · OPD2514)",
      desc: "Massive 566×354 dp 16:10 LCD matching WS scale, 8 encoders directly beneath, 0 dp void, dense signal-flow side tabs & active Hexagon HTP NPU."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_midi_mix.png",
      title: "16-CH GM MIXER & SMF .MID Suite (v3.0.0 · OPD2514)",
      desc: "Dedicated 16-ch GM Bus (32-voice cap), SMF→8T import, .MID export, MIDI 2.0 UMP 1.1, true Poly AT, BLE scan/battery & 6 bundled CC0 .mid demos."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_ws.png",
      title: "Studio Pro WS Faceplate — HYBRID PRO (v3.0.0 · OPD2514)",
      desc: "Fullscreen Immersive Dusk Slate 960×600 Core LCD opening on HYBRID PRO (Scope + RTA-24B + M/S), 8 HOME visualizers, 10 engine families & CLASSIC fallback."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_controls.png",
      title: "≡ CONTROLS — Core V2 3.0.0 · HTP NPU & Visual Suite",
      desc: "Persistent Modern Pro / Classic visualizer suite & 8-mode HOME selector synced with Core V2 3.0.0, plus MIDI FILE (.MID), Audio to MIDI (Basic Pitch LiteRT) & HTP NPU."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_ws_pads.png",
      title: "Split 56%/44% PADS Bay & Companion Panel (v2.9.0)",
      desc: "Compact near-square 4×4 RGB pads (X→slide, Y→vel/AT) paired with Micro-Pad X/Y, Repeat/Flam/Swing, FULL/16LVL/CHK/HOLD, BK A..D, FILL & MUTATE."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_v27_pro.png",
      title: "DECK V2.9 PRO — DSL, WSEQ 2.0, LABYRINTH & ARCHITECT",
      desc: "Dedicated thin DECK cards for SYNTH-DSL, WSEQ 2.0 (5-lane), LABYRINTH (#78 dual SR), SLICE PRO (TIME-LOCK STFT) and FL-ARCHITECT (15 styles, 4 meters)."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_eng_picker.png",
      title: "8-Family 79-Engine Picker (OPD2514)",
      desc: "Short tap on ENG opens the searchable 8-family picker modal; long press (>= 400 ms) opens Core EDIT › ENG DEEP."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_nav_map.png",
      title: "Signal-Flow Map [NAV] — 2-Row SEQ (v2.10.0 · OPD2514)",
      desc: "Crisp 11 groups × 112 pages overview map with balanced 2-row SEQ layout — zero overlapping chips across Core V2 v2.10.0."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_draweq.png",
      title: "16-Band Draw-EQ Real DSP (OPD2514)",
      desc: "Biquad cascade 16-band Draw-EQ inside Core V2 with touch-editable bands, E1–E8 readout & FLAT/TILT+/SCOOP/VOCAL presets."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_deck.png",
      title: "Studio Pro DECK Flagship Cockpit",
      desc: "Signal-flow tabs synced to Core Display, live waveform & spectrum analyzer, 8 unboxed 3D knobs, CMP A/B & T1–T8 tracks."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_deck_flt.png",
      title: "DECK 3·FLT — Bode + 16B Draw-EQ",
      desc: "Dual ZDF Bode curve paired with finger-drawable 16-band parametric EQ & synced Core FLT page."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_deck_mod.png",
      title: "DECK 5·MOD/NPU — Tap-to-Map & SMAT 39×64",
      desc: "Color-coded modulation sources (LFO1–3/ENV3/MSEG/SLOPE/TIDE/SWARM/VOICE_ID/MOTION 1..4/NPU) wired directly to 6-bit Core SMAT 39×64."
    },
    {
      cat: "pro",
      src: "assets/studio_pro_deck_fx.png",
      title: "DECK 6·FX — 3-Slot Rack & HOLD=FX Pads",
      desc: "Visual insert chain paired with 8 momentary HOLD=FX punch-in pads synced to Core's 62-FX browser (incl. RTNeural, WDF & MICRO-LOOP #61)."
    },
    {
      cat: "core",
      src: "assets/core_pages/00_home.png",
      title: "Core LCD 16:10 — HOME & 3D Ring",
      desc: "Portable C11 960×600 DUSK SLATE render: T1–T8 console mixer, BS.1770-4 LUFS/TP readout, 8 engine macros & 1024-pt FFT Donut visualizer."
    }
  ];

  const DOC_ITEMS = [
    { cat: "manual", badge: "Manual", title: "User Manual Hub", path: "docs/manual/INDEX.md", desc: "System map and chapter index across Desktop, Android, Web & SBC." },
    { cat: "manual", badge: "Quick Start", title: "01 — Quick Start", path: "docs/manual/01_QUICK_START.md", desc: "Build CLAP/VST3, launch Studio Pro, run WASM /demo/, or flash RPi5." },
    { cat: "manual", badge: "79 Engines", title: "Synthesis Engine Guide", path: "docs/reference/ENGINE_GUIDE.md", desc: "Sumilla, key features, best instruments & uses, 8 macros, and honest limitations for all 79 engines." },
    { cat: "manual", badge: "Synthesis", title: "02 — Synthesis & Master ZDF", path: "docs/manual/02_SYNTHESIS_AND_ZDF.md", desc: "All 79 engines by family, 8T multitimbral, Dual ZDF, 62 FX (Series/Par), SMAT 39×64 & BS.1770-4 limiter." },
    { cat: "manual", badge: "Sequencer", title: "03 — Seq, GEN LAB & Live Gen", path: "docs/manual/03_SEQUENCER_GENLAB_TUNING.md", desc: "1024-step sequencer, Wotja-inspired live generative core (flmix://), 72 Phrases, 54 GEN LAB PRO algos & Scala .scl." },
    { cat: "manual", badge: "Cookbook", title: "06 — Cookbook & Recipes", path: "docs/manual/06_COOKBOOK_AND_RECIPES.md", desc: "5 hands-on recipes: morph pads, 17-trig techno, sitar raga, RPi5 & FLM2." },
    { cat: "pro", badge: "Install", title: "09 — Install Studio Pro (Android)", path: "docs/tutorials/09_INSTALL_STUDIO_PRO.md", desc: "Install signed APK side-by-side with V1, adb deploy, 66% master & NPU probe." },
    { cat: "pro", badge: "Studio Pro", title: "04 — Studio Pro & Active NPU", path: "docs/manual/04_STUDIO_PRO_AND_NPU.md", desc: "WS + DECK faceplate, GPU-native 16:10 Core Display, 33 independent themes (Dusk Slate) & Hexagon HTP." },
    { cat: "pro", badge: "Benchmark", title: "V1 vs V2 Parity Matrix", path: "docs/V1_VS_V2_PARITY_MATRIX.md", desc: "Direct benchmark vs. Felucca Unleashed V1 & FrankenLucca Studio V1." },
    { cat: "hw", badge: "RPi5 / CM5", title: "Hardware SBC Architecture", path: "docs/HARDWARE_SBC_ARCHITECTURE.md", desc: "PREEMPT_RT, SCHED_FIFO, 12 encoders, DRM/KMS+GLES3 & fl_hw_panel_t." },
    { cat: "hw", badge: "Embedded", title: "05 — UserDspWasm & Dev Gates", path: "docs/manual/05_USER_DSP_WASM_AND_DEV.md", desc: "Sandboxed wasm3 authoring, sanitizers, SPDX permissive audit & CI workflows." },
    { cat: "audit", badge: "Reference", title: "Auto-Generated Engine Catalog", path: "docs/reference/ENGINES_AND_PARAMS.md", desc: "Exact IDs, families, TLV tags, 72 params, 62 FX & 2,597 preset counts." },
    { cat: "audit", badge: "88 Sections", title: "Academic DSP References", path: "docs/ACADEMIC_REFERENCES.md", desc: "Peer-reviewed equations, stability proofs & CFL bounds for all 79 engines, LABYRINTH, GEN LAB PRO & 62 FX." },
    { cat: "manual", badge: "12 Tutorials", title: "Deep Tutorials (10–12 New)", path: "docs/tutorials/INDEX.md", desc: "SYNTH-DSL & Organic Mod, FL-ARCHITECT & Scene Matrix 8×8, RTNeural, SignalsmithStretch STFT & Apple LZFSE." },
    { cat: "pro", badge: "Roadmap", title: "V2 Master Plan & Separation", path: "docs/V2_MASTER_PLAN.md", desc: "Open-Core product boundary, WS vs DECK rule, 79-engine roadmap & quality gates." }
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
