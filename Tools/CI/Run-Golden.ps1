<#
Run-Golden.ps1 - plays (or records) the golden replays of Tools\GASNPPTest\golden\golden.json, one editor run each, through
Run-Timed.ps1 -Preset Capture with Tools\GASNPPTest\golden_replay_driver.py (roadmap #139 P1, issue #111).

  Run-Golden.ps1                              play every golden: exit 0 only if every playback is "GSTN Replay: RESULT OK"
  Run-Golden.ps1 -Only combattimento          one golden (comma list)
  Run-Golden.ps1 -Allow CombatSim             a refactor that changes one model's state layout on purpose: a playback whose only
                                              diverging streams contain one of these names counts as OK (said in the output)
  Run-Golden.ps1 -Record                      record every golden again (only when the game is MEANT to change: the new files go in the
                                              commit that changes it, with the reason)

A golden is a short listen match (host + 2 clients) with the kits given before frame 1 and input-only actions after it; the playback
feeds the recorded inputs to the server and compares a hash of every model's state, every frame. Output: one line per golden and
Saved\Golden\<name>-<mode>.json (result, detail, mismatches per stream, coverage of the recording). Editor closed, as every Capture.
#>
[CmdletBinding()]
param(
    [switch]$Record,
    [string]$Only = '',
    [string]$Allow = '',
    [double]$MaxMinutes = 8
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$manifest = Get-Content -Raw -LiteralPath (Join-Path $Root 'Tools\GASNPPTest\golden\golden.json') | ConvertFrom-Json
$names = @($manifest.goldens | ForEach-Object { $_.name })
if ($Only) { $names = @($Only.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
$mode = if ($Record) { 'record' } else { 'play' }

# The console splits "py <path>" on spaces and the project folder has one: the driver runs from a copy in %TEMP%
$drv = Join-Path ([IO.Path]::GetTempPath()) 'gstn_golden_replay_driver.py'
if ($drv -match ' ') { Write-Output "ERRORE: la cartella temporanea ha uno spazio ($drv)"; exit 2 }
Copy-Item -LiteralPath (Join-Path $Root 'Tools\GASNPPTest\golden_replay_driver.py') -Destination $drv -Force

$rows = @(); $bad = 0
foreach ($n in $names) {
    if (-not ($manifest.goldens | Where-Object { $_.name -eq $n })) { $rows += "$n : non in golden.json"; $bad++; continue }
    $file = Join-Path $Root "Tools\GASNPPTest\golden\$n.gstnrep"
    if (-not $Record -and -not (Test-Path -LiteralPath $file)) { $rows += "$n : manca $file (registra con -Record)"; $bad++; continue }
    $out = Join-Path $Root "Saved\Golden\$n-$mode.json"
    Remove-Item -LiteralPath $out -ErrorAction SilentlyContinue
    $env:GOLDEN_MODE = $mode; $env:GOLDEN_NAME = $n; $env:GOLDEN_FILE = $file; $env:GOLDEN_OUT = $out; $env:GOLDEN_ALLOW = $Allow
    $log = Join-Path $Root "Saved\Logs\ci\golden-$n-$mode.log"
    & (Join-Path $PSScriptRoot 'Run-Timed.ps1') -Preset Capture -Log $log -Script $drv -MaxMinutes $MaxMinutes | Out-Null
    $code = $LASTEXITCODE
    $why = 'nessun riepilogo (vedi il log)'
    $ok = $false
    if (Test-Path -LiteralPath $out) {
        $s = Get-Content -Raw -LiteralPath $out | ConvertFrom-Json
        $why = $s.why
        $ok = $s.esito -eq 'OK'
    }
    if ($code -ne 0) { $ok = $false }
    if (-not $ok) { $bad++ }
    $rows += "$n $mode : $(if ($ok) { 'OK' } else { 'FAIL' }) - $why (exit $code, log $log.ue.log)"
}
Remove-Item Env:GOLDEN_MODE, Env:GOLDEN_NAME, Env:GOLDEN_FILE, Env:GOLDEN_OUT, Env:GOLDEN_ALLOW -ErrorAction SilentlyContinue
$head = "ESITO: $(if ($bad -eq 0) { 'OK' } else { 'FAIL' }) golden $mode $($names.Count - $bad)/$($names.Count)"
@($head) + $rows | ForEach-Object { Write-Output $_ }
exit $(if ($bad -eq 0) { 0 } else { 1 })
