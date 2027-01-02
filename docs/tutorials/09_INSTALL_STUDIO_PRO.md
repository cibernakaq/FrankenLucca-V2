<!-- SPDX-License-Identifier: Apache-2.0 -->
# Tutorial 09 — Installing FrankenLucca Studio Pro (Android)

Install the flagship **FrankenLucca Studio Pro** Android tablet host (`org.frankenlucca.studiopro`) alongside V1 safely in under 3 minutes.

**Time:** ~3 minutes · **Level:** 🌱 Simple

## 1. Check Compatibility

- **OS:** Android 10 (`API 29`) or newer (`API 34–36` recommended).
- **ABI:** `arm64-v8a` (tablets/phones) or `x86_64` (emulators).
- **Storage:** ~250 MB free (500 MB+ recommended for user patches & SMF files).
- **NPU:** Optional — Qualcomm QNN Hexagon HTP & MediaTek NeuroPilot accelerate AI morphing; unsupported devices fall back gracefully to GPU/CPU mode.

## 2. Install from GitHub Releases (Easiest)

1. Open [FrankenLucca Studio Pro Releases](https://github.com/cibernakaq/FrankenLucca-Studio-Pro/releases).
2. Download the latest signed APK (e.g., `FrankenLucca-Studio-Pro-v2.5.0-release.apk`).
3. Tap the APK in your browser or **Files** app.
4. Allow **Install unknown apps** if Android prompts, then tap **Install**.
5. Launch **FrankenLucca Studio Pro**.

> **Safe coexistence with V1:** Studio Pro uses `applicationId = org.frankenlucca.studiopro`, completely separate from V1 (`org.frankenlucca.studio`). Your V1 `States/` and `RemoteFM1/` directories stay untouched.

## 3. Install Over USB (`adb`)

If you prefer desktop deployment:

```bash
adb devices
adb install -r FrankenLucca-Studio-Pro-v2.5.0-release.apk
```

Verify the installed version and confirm it is a Release build (no `DEBUGGABLE` flag):

```powershell
adb shell dumpsys package org.frankenlucca.studiopro | Select-String "versionCode=|versionName=|flags="
```

## 4. First-Run Sound & Surface Check

1. **Master Volume:** Defaults to **`66%`** and stays locked when switching presets (`PR+`/`PR-`) or engines.
2. **`WS` vs. `DECK`:**
   - **`WS`** gives you the tactile live faceplate over the portable `11×53` Core LCD, `CONTEXT | DEEP | MACROS` encoders, and `OCT- / OCT+` well.
   - **`DECK`** opens deep sound-design tools (Dual ZDF + 16B Draw-EQ, `SMAT 32×64`, `WORK/FORM`, `GEN LAB`, 61 FX, and NPU Forge).
3. **Optional NPU Check:** Open `DECK → TOOLS → MORPH / AI` and tap **`PROBE SILICON`** to inspect Hexagon HTP / NeuroPilot status.

## 5. Build From Source (Developers)

Keep `FrankenLucca V2/` and `FrankenLucca Studio Pro/` as sibling directories, then run:

```powershell
python tools/audit_zero_gpl.py --commercial
.\gradlew.bat testDebugUnitTest detekt lintRelease assembleRelease --no-daemon
```

For full signing and troubleshooting notes, see [Studio Pro `docs/INSTALL.md`](https://github.com/cibernakaq/FrankenLucca-Studio-Pro/blob/main/docs/INSTALL.md).

---
**Navigation:** [← 08 — Motion Lanes & NPU](08_MOTION_LANES_FLAUTO_AND_NPU.md) | [Tutorials Hub](INDEX.md) | [Manual Hub](../manual/INDEX.md)