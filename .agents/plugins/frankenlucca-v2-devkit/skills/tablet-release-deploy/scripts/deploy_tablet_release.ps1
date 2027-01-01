# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 frankenlucca-devkit by sole author cibernakaq)
param(
    [string]$Serial = "1b0f0788"
)

$ErrorActionPreference = "Stop"
$StudioRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..\..\..\..\FrankenLucca Studio Pro")).Path
$Adb = "C:\Users\leonh\AppData\Local\Android\Sdk\platform-tools\adb.exe"
$env:JAVA_HOME = "C:\Program Files\Android\Android Studio\jbr"

Set-Location $StudioRoot
python tools/audit_zero_gpl.py --commercial
if ($LASTEXITCODE -ne 0) { throw "Zero-GPL commercial audit failed" }

.\gradlew.bat :app:assembleRelease --console=plain
if ($LASTEXITCODE -ne 0) { throw "assembleRelease failed" }

$ReleaseApk = Join-Path $StudioRoot "app\build\outputs\apk\release\app-release.apk"
& $Adb -s $Serial uninstall org.frankenlucca.studiopro.test | Out-Null
& $Adb -s $Serial uninstall org.frankenlucca.studiopro | Out-Null
& $Adb -s $Serial install $ReleaseApk
if ($LASTEXITCODE -ne 0) { throw "Release APK install failed" }

$PkgDump = & $Adb -s $Serial shell dumpsys package org.frankenlucca.studiopro
if ($PkgDump | Select-String "DEBUGGABLE") {
    throw "Law #8 violation: DEBUGGABLE flag found on org.frankenlucca.studiopro"
}
$PkgDump | Select-String "versionCode|versionName" | ForEach-Object { Write-Host $_ }
$V1Ver = & $Adb -s $Serial shell dumpsys package org.frankenlucca.studio | Select-String "versionName"
Write-Host "V1 intact: $V1Ver"
Write-Host "Release-only deploy verified on $Serial."
