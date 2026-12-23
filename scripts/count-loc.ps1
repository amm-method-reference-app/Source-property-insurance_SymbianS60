# Reproducible line counts. "code lines" = non-blank lines that are not comment-only.
# Comment-only rules: Python/PowerShell '#', SQL '--', C++/resource '//' and lines inside /* ... */ blocks.
# Groups: Client application (Symbian C++, src + inc) / Backend (shared PINS Python backend, unchanged) / Tests (client self-test + backend tests) / QA tooling / SQL / Scripts / Project files (group, sis).
# The scale figure: application + tests code lines, where application = client + backend.
param([switch]$Inventory)
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
function Measure-File([string]$path, [string]$kind) {
    $lines = [IO.File]::ReadAllLines($path); $code = 0; $inBlock = $false
    foreach ($l in $lines) {
        $t = $l.Trim(); if ($t -eq '') { continue }
        if ($inBlock) { if ($t -match '\*/$') { $inBlock = $false }; continue }
        $skip = $false
        if ($kind -eq 'hash' -and $t.StartsWith('#')) { $skip = $true }
        elseif ($kind -eq 'sql' -and $t.StartsWith('--')) { $skip = $true }
        elseif ($kind -eq 'slash') {
            if ($t.StartsWith('//')) { $skip = $true }
            elseif ($t.StartsWith('/*')) { $skip = $true; if ($t -notmatch '\*/$') { $inBlock = $true } }
        }
        if (-not $skip) { $code++ }
    }
    [pscustomobject]@{ Physical = $lines.Count; Code = $code }
}
$groups = @(
    @{ Name = 'Client application (Symbian C++)'; Files = @(Get-ChildItem "$root\src","$root\inc" -Recurse -Include *.cpp,*.h,*.hrh); Kind = 'slash' },
    @{ Name = 'Backend application (Python, shared)'; Files = @(Get-ChildItem "$root\backend" -Recurse -Filter *.py); Kind = 'hash' },
    @{ Name = 'Tests (client self-test + backend Python tests)'; Files = @(Get-ChildItem "$root\tests" -Recurse -Include *.cpp,*.py); Kind = 'mixed' },
    @{ Name = 'QA tooling (Python)'; Files = @(Get-ChildItem "$root\tools" -Recurse -Filter *.py); Kind = 'mixed' },
    @{ Name = 'SQL schema'; Files = @(Get-ChildItem "$root\db" -Filter *.sql); Kind = 'sql' },
    @{ Name = 'Scripts (PowerShell)'; Files = @(Get-ChildItem "$root\scripts" -Filter *.ps1); Kind = 'hash' },
    @{ Name = 'Project files (mmp, inf, rss, pkg)'; Files = @(Get-ChildItem "$root\group","$root\sis" -File); Kind = 'slash' }
)
function Kind-Of($file, $kind) { if ($kind -ne 'mixed') { return $kind }; if ($file.Extension -eq '.py') { return 'hash' } else { return 'slash' } }
$rows = @(); $detail = @()
foreach ($g in $groups) {
    $p = 0; $c = 0
    foreach ($f in $g.Files) { $m = Measure-File $f.FullName (Kind-Of $f $g.Kind); $p += $m.Physical; $c += $m.Code; $detail += [pscustomobject]@{ Group = $g.Name; File = $f.FullName.Substring($root.Length + 1); Physical = $m.Physical; Code = $m.Code } }
    $rows += [pscustomobject]@{ Group = $g.Name; Files = @($g.Files).Count; Physical = $p; Code = $c }
}
$rows | Format-Table -AutoSize
$client = ($rows | Where-Object { $_.Group -like 'Client*' }).Code
$backend = ($rows | Where-Object { $_.Group -like 'Backend*' }).Code
$tests = ($rows | Where-Object { $_.Group -like 'Tests*' }).Code
Write-Host ("Application + tests code lines (the scale figure): {0}  (client {1}, backend {2}, tests {3})" -f ($client + $backend + $tests), $client, $backend, $tests)
Write-Host ("Client code lines alone: {0}   (the part written for this edition)" -f $client)
if ($Inventory) { $detail | Sort-Object Group, File | Format-Table -AutoSize | Out-String -Width 220 | Write-Host }
