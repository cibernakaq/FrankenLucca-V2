# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 frankenlucca-devkit by sole author cibernakaq)
param(
    [string]$Serial = "1b0f0788"
)

$ErrorActionPreference = "Stop"
$StudioQa = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..\..\..\..\FrankenLucca Studio Pro\tools\run_tablet_qa.ps1")).Path
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File $StudioQa -Serial $Serial
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
