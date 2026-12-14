# Copyright (c) 2026 StackByteLabs. SPDX-License-Identifier: MIT
param(
    [Parameter(Mandatory = $true)][string]$TccPath,
    [switch]$StartupOnly,
    [switch]$FiveMinutes,
    [switch]$TenMinutes
)
$ErrorActionPreference = 'Stop'
if (($StartupOnly -and ($FiveMinutes -or $TenMinutes)) -or ($FiveMinutes -and $TenMinutes)) {
    throw 'Select only one timing option.'
}
$repoRootPath = Split-Path $PSScriptRoot -Parent
$testExePath = Join-Path $repoRootPath 'dist\AltXTimerIntegration.exe'
New-Item -ItemType Directory -Force -Path (Split-Path $testExePath -Parent) | Out-Null
$compilerPath = (Resolve-Path -LiteralPath $TccPath).Path
& $compilerPath '-Wall' (Join-Path $repoRootPath 'tests\AltXTimerIntegration.c') '-luser32' '-lgdi32' '-o' $testExePath
if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
$testArguments = @()
if ($StartupOnly) { $testArguments = @('--startup-only') }
if ($FiveMinutes) { $testArguments = @('--five-minutes') }
if ($TenMinutes) { $testArguments = @('--ten-minutes') }
& $testExePath @testArguments
if ($LASTEXITCODE -ne 0) { throw 'Integration tests failed.' }
