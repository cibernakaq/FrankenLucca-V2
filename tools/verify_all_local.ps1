# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: CLEAN_ROOM_V2
# Single-command local verification pipeline for FrankenLucca V2 (Core + Audits + Optional WASM).
param(
    [switch]$SkipWasm,
    [switch]$SkipCTest
)
$ErrorActionPreference = "Stop"

$vsDev = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
$cmake = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$ctest = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe"

Write-Host "[1/5] Building Core (/W4 /WX)..." -ForegroundColor Cyan
cmd /c "call `"$vsDev`" >nul && `"$cmake`" --build build --parallel"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $SkipCTest) {
    Write-Host "[2/5] Running CTest..." -ForegroundColor Cyan
    & $ctest --test-dir build --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "[3/5] Running Zero-GPL, LOC & Sync audits..." -ForegroundColor Cyan
python tools/audit_zero_gpl.py; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
python tools/audit_static_invariants.py; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
python tools/gen_docs_catalog.py; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
python tools/check_v2_sync.py; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $SkipWasm -and (Test-Path "C:\emsdk\emsdk_env.bat") -and (Test-Path "build-wasm\CMakeCache.txt")) {
    Write-Host "[4/5] Rebuilding WASM /demo/..." -ForegroundColor Cyan
    cmd /c "call `"C:\emsdk\emsdk_env.bat`" >nul 2>&1 && `"$cmake`" --build build-wasm --target FrankenLuccaV2_demo --parallel && copy /Y build-wasm\apps\wasm_demo\frankenlucca_v2_demo.js site\demo\ && copy /Y build-wasm\apps\wasm_demo\frankenlucca_v2_demo.wasm site\demo\"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "[5/5] ALL LOCAL CORE CHECKS PASSED!" -ForegroundColor Green
