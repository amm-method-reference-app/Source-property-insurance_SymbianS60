# Pre-publication safety scan. Exit code 0 = nothing found. Read-only: it changes nothing.
# Checks: forbidden file types, oversize files, local paths / personal markers, secret-like strings, credential-looking assignments,
# missing .gitignore entries, missing LICENSE (reported as a note only: the owner chose to publish without one).
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$problems = @(); $warnings = @()
$files = Get-ChildItem $root -Recurse -File -Force | Where-Object { $_.FullName -notmatch '\\\.git\\' }
foreach ($f in $files) {
    $rel = $f.FullName.Substring($root.Length + 1)
    if ($f.Extension -in '.db', '.sqlite', '.pyc', '.pem', '.key', '.pfx', '.p12', '.exe', '.dll', '.jar', '.sis', '.sisx', '.zip', '.log', '.class', '.cod') { $problems += "forbidden file type: $rel" }
    if ($f.Name -match '^\.env' -or $f.Name -match '(?i)id_rsa|credential') { $problems += "credential-like file name: $rel" }
    if ($f.Length -gt 500KB) { $problems += "file over 500 KB: $rel" }
}
$text = $files   # every file is scanned (binary types are already rejected above)
$rules = @(
    @{ Name = 'local user path'; Pattern = '(?i)C:\\Users\\|/Users/[a-z]|/home/[a-z]|AppData|scratch-20\d\d' },
    @{ Name = 'e-mail address (non-example)'; Pattern = '(?i)[a-z0-9._%+-]+@(?!example\.(com|invalid|org))[a-z0-9.-]+\.[a-z]{2,}' },
    @{ Name = 'private key / cloud token'; Pattern = '-----BEGIN [A-Z ]*PRIVATE KEY|AKIA[0-9A-Z]{16}|ghp_[A-Za-z0-9]{20,}|sk-[A-Za-z0-9]{20,}|xox[bp]-' },
    @{ Name = 'hard-coded credential'; Pattern = '(?i)(password|passwd|secret|api[_-]?key|token)\s*[:=]\s*[''"][^''"\s<]{6,}' }
)
foreach ($f in $text) {
    $rel = $f.FullName.Substring($root.Length + 1)
    if ($rel -eq 'scripts\publish-check.ps1') { continue }
    foreach ($r in $rules) {
        $hits = Select-String -Path $f.FullName -Pattern $r.Pattern -ErrorAction SilentlyContinue
        foreach ($h in $hits) {
            $line = $h.Line.Trim()
            if ($r.Name -eq 'hard-coded credential' -and ($rel -eq 'tests\py\support.py' -or $rel -like 'tools\qa\*')) { continue }   # documented test-only value for throw-away databases
            $problems += ("{0}: {1}:{2}: {3}" -f $r.Name, $rel, $h.LineNumber, $line.Substring(0, [Math]::Min(100, $line.Length)))
        }
    }
}
$ign = Join-Path $root '.gitignore'
if (-not (Test-Path $ign)) { $problems += '.gitignore is missing' } else {
    $g = Get-Content $ign -Raw
    foreach ($need in '*.db', 'data/', '__pycache__/', '.env') { if ($g -notmatch [regex]::Escape($need)) { $problems += ".gitignore lacks $need" } }
}
if (-not (Get-ChildItem $root -Filter 'LICENSE*' -File)) { Write-Host 'NOTE: no LICENSE file (by choice): the code is all-rights-reserved by default.' }
$warnings | ForEach-Object { Write-Host "WARNING: $_" }
$problems | ForEach-Object { Write-Host "PROBLEM: $_" }
Write-Host ("publish-check: {0} files scanned, {1} problem(s), {2} warning(s)" -f @($files).Count, @($problems).Count, @($warnings).Count)
if ($problems.Count -gt 0) { exit 1 } else { exit 0 }
