# Builds build\novusc.exe from the checked-in C snapshot (needs gcc or clang on PATH).
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$out = if ($env:NOVUS_OUT) { $env:NOVUS_OUT } else { Join-Path $root "build" }
$cc = if ($env:NOVUS_CC) { $env:NOVUS_CC } else { "gcc" }
$env:NOVUS_CC = $cc
New-Item -ItemType Directory -Force -Path $out | Out-Null

Write-Host "stage0: $cc bootstrap\novusc.c -> $out\novusc0.exe"
& $cc -O1 -ffp-contract=off (Join-Path $root "bootstrap\novusc.c") -o (Join-Path $out "novusc0.exe") -lm -lws2_32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "stage1: compiling compiler\main.nv with the snapshot"
$prevFlags = $env:NOVUS_CFLAGS
$env:NOVUS_CFLAGS = "-O1"
& (Join-Path $out "novusc0.exe") build (Join-Path $root "compiler\main.nv") -o (Join-Path $out "novusc1.exe") | Out-Null
$env:NOVUS_CFLAGS = $prevFlags
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "stage2: compiling compiler\main.nv with stage1"
& (Join-Path $out "novusc1.exe") build (Join-Path $root "compiler\main.nv") -o (Join-Path $out "novusc.exe") | Out-Null
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $out "novusc0.exe"), (Join-Path $out "novusc1.exe")
$ver = & (Join-Path $out "novusc.exe") version
Write-Host "ok: $out\novusc.exe ($ver)"
