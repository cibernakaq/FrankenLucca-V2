// SPDX-License-Identifier: Apache-2.0
(() => {
  const root = document.documentElement;
  const themeBtn = document.getElementById("themeToggle");
  const saved = localStorage.getItem("fl_theme");
  if (saved === "light" || saved === "dark") {
    root.setAttribute("data-theme", saved);
    themeBtn.textContent = saved === "dark" ? "Light" : "Dark";
  }
  themeBtn.addEventListener("click", () => {
    const next = root.getAttribute("data-theme") === "dark" ? "light" : "dark";
    root.setAttribute("data-theme", next);
    localStorage.setItem("fl_theme", next);
    themeBtn.textContent = next === "dark" ? "Light" : "Dark";
  });

  const engineGrid = document.getElementById("engineGrid");
  const presetList = document.getElementById("presetList");
  const presetCountLabel = document.getElementById("presetCountLabel");
  const searchInput = document.getElementById("searchInput");
  const categoryFilter = document.getElementById("categoryFilter");
  let catalog = null;
  let selectedEngineId = null;

  function render() {
    if (!catalog) return;
    const q = searchInput.value.trim().toLowerCase();
    const cat = categoryFilter.value;

    engineGrid.innerHTML = "";
    catalog.engines.forEach((e) => {
      if (q && !e.name.toLowerCase().includes(q) && !e.description.toLowerCase().includes(q)) {
        const hasPreset = catalog.presets.some(
          (p) => p.engineId === e.id && p.name.toLowerCase().includes(q)
        );
        if (!hasPreset) return;
      }
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "eng-card" + (selectedEngineId === e.id ? " active" : "");
      btn.innerHTML =
        `<div class="id">ENGINE ${String(e.id).padStart(2, "0")}</div>` +
        `<div class="name">${e.name}</div>` +
        `<div class="desc">${e.description}</div>`;
      btn.addEventListener("click", () => {
        selectedEngineId = selectedEngineId === e.id ? null : e.id;
        render();
      });
      engineGrid.appendChild(btn);
    });

    const filtered = catalog.presets.filter((p) => {
      if (selectedEngineId !== null && p.engineId !== selectedEngineId) return false;
      if (cat && p.category !== cat) return false;
      if (q && !p.name.toLowerCase().includes(q) && !p.engineName.toLowerCase().includes(q)) return false;
      return true;
    });

    presetCountLabel.textContent =
      `Showing ${Math.min(filtered.length, 120)} of ${filtered.length} matching presets` +
      (selectedEngineId !== null ? ` (Engine #${selectedEngineId})` : "");

    presetList.innerHTML = "";
    filtered.slice(0, 120).forEach((p) => {
      const div = document.createElement("div");
      div.className = "preset-item";
      div.innerHTML = `<strong>${p.name}</strong><small>#${p.id} · ${p.engineName} · ${p.category}</small>`;
      presetList.appendChild(div);
    });
  }

  searchInput.addEventListener("input", render);
  categoryFilter.addEventListener("change", render);

  fetch("data/catalog.json")
    .then((r) => r.json())
    .then((data) => {
      catalog = data;
      document.getElementById("statEngines").textContent = String(data.engineCount);
      document.getElementById("statPresets").textContent = String(data.presetCount);
      document.getElementById("statParams").textContent = String(data.paramCount);
      data.categories.forEach((c) => {
        const opt = document.createElement("option");
        opt.value = c;
        opt.textContent = c;
        categoryFilter.appendChild(opt);
      });
      render();
    })
    .catch(() => {
      presetCountLabel.textContent = "Run python tools/gen_docs_catalog.py and serve site/ over HTTP.";
    });
})();
