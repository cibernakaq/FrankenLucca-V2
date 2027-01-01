---
name: tablet-release-deploy
description: Physical OPD2514 tablet QA and Law #8 signed Release-only deployment for FrankenLucca Studio Pro (org.frankenlucca.studiopro), preserving V1 coexistence.
---
# Tablet Release Deploy & QA (`OPD2514` / `1b0f0788`)

## Rules (Law #6 & Law #8)
- Distinct package: **`org.frankenlucca.studiopro`** — never uninstall or alter V1 `org.frankenlucca.studio`, `States/`, or `RemoteFM1/`.
- After **any** `connectedDebugAndroidTest` run, always uninstall `.test` and debug APKs, install the signed Release APK, and confirm **no `DEBUGGABLE` flag** in `dumpsys package org.frankenlucca.studiopro`.

## Scripts
- **Full QA + Release Restore:** `scripts/run_tablet_qa.ps1` (delegates directly to `FrankenLucca Studio Pro/tools/run_tablet_qa.ps1`).
- **Release-Only Install:** `scripts/deploy_tablet_release.ps1` (builds signed Release, removes `.test`/debug, installs Release, verifies zero `DEBUGGABLE` and V1 intact).
