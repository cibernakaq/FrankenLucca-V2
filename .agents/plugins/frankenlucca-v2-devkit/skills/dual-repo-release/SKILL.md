---
name: dual-repo-release
description: Open-Core release checklist separating Apache-2.0 FrankenLucca V2 public releases from proprietary commercial FrankenLucca Studio Pro releases.
---
# Dual-Repo Open-Core Release (`FrankenLucca V2` + `Studio Pro`)

1. **Licensing Separation:** `FrankenLucca V2` publishes `Apache-2.0` Core, `CLAP`/`VST3`/`AUv2`, SBC host, WASM `/demo/`, and GitHub Pages docs. `FrankenLucca Studio Pro` (`LicenseRef-FrankenLucca-Commercial`) keeps commercial signing keys and release APKs strictly separate.
2. **Pre-Release Audits:** Run `python tools/audit_zero_gpl.py` (Core), `python tools/audit_zero_gpl.py --commercial` (Studio Pro), verify `THIRD_PARTY_NOTICES.md`, and run `python tools/check_v2_sync.py`.
3. **Fresh Docs & Screenshots:** Regenerate `docs/reference/ENGINES_AND_PARAMS.md` + `site/data/catalog.json` via `python tools/gen_docs_catalog.py` and refresh headless `fl_ui_core` + `OPD2514` screenshots via `python tools/render_manual_screens.py`.
4. **Full QA Gates:** Core `python tools/run_qa.py --build-dir <dir>` + `test_preset_bank_audit --full-*`; Studio Pro `tools/run_tablet_qa.ps1 -Serial 1b0f0788` (Law #8 Release-only).
5. **Version & Tag (only when user authorizes push/release):** Confirm clean `git status`, matching tags, and release notes. Never execute `git push` without explicit user confirmation.
