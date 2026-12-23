# Runs every check that can run on a PC with Python 3 (no JavaFX SDK / Symbian SDK is needed or used):
#   1. contract check of the client source against the live backend (+ -Mutate proves the checker can fail)
#   2. the backend's own Python tests (unchanged copy of the PINS backend)
param([switch]$Mutate)
$ErrorActionPreference = 'Stop'
$env:PYTHONDONTWRITEBYTECODE = '1'
$root = Join-Path $PSScriptRoot '..'
$m = @(); if ($Mutate) { $m = @('--mutate') }
& python -W ignore -I (Join-Path $root 'tools\qa\contract-check.py') @m; if ($LASTEXITCODE) { throw 'contract check failed' }
Push-Location (Join-Path $root 'tests\py'); try { & python -W ignore -I -m unittest discover -s . -p 'test_*.py'; if ($LASTEXITCODE) { throw 'backend python tests failed' } } finally { Pop-Location }
Write-Host 'Reminder: nothing above compiles or runs the app in JavaFX or on the S60 emulator/device. See docs/STATUS.md for what is and is not verified.'
