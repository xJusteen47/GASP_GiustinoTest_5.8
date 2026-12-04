# Accorpamento dei 6 plugin piccoli (decisione 2B dell'owner, 2026-12-04).
# Lo lancia l'owner: le regole di Claude Code vietano a Claude `git rm` e `Remove-Item`.
# Il codice e i README sono gia' spostati nei plugin vicini dal branch claude/accorpa-plugin-2b; qui restano solo i sei
# .uplugin "stub" (nessun modulo, mai abilitati) e le loro cartelle vuote. Lo script li toglie, fa il commit e il push.
#   GSTNBackpackPickups -> GSTNBackpack    GSTNExtensionTest -> GSTNLink + GSTNDefence    GSTNLevelObjects -> GSTNPlatform
#   GSTNSpinScrew       -> GSTNSpinDrill   GSTNPlatformParts -> GSTNParts                 GSTNCapture      -> GSTNAnimation
# Uso (dalla cartella del worktree, editor chiuso):  .\Tools\Reorg\Accorpa-Plugin-2B.ps1   (-DryRun per vedere e basta, -NoPush)
param([switch]$DryRun, [switch]$NoPush)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Set-Location $repo
$branch = (git branch --show-current).Trim()
if ($branch -ne 'claude/accorpa-plugin-2b') { throw "Branch sbagliato: $branch (serve claude/accorpa-plugin-2b)" }
$old = 'GSTNBackpackPickups', 'GSTNExtensionTest', 'GSTNLevelObjects', 'GSTNSpinScrew', 'GSTNPlatformParts', 'GSTNCapture'
$files = @()
foreach ($name in $old) {
    $descriptor = "Plugins/$name/$name.uplugin"
    $tracked = git ls-files -- "Plugins/$name"
    $other = @($tracked | Where-Object { $_ -ne $descriptor })
    if ($other.Count -gt 0) { throw "Plugins/$name contiene ancora file tracciati oltre allo stub: $($other -join ', ')" }
    if ($tracked) {
        $text = Get-Content -Raw $descriptor
        if ($text -notmatch 'MOVED \(decision 2B') { throw "$descriptor non e' lo stub atteso: non lo tocco" }
        $files += $descriptor
    }
}
Write-Host "Stub da togliere: $($files.Count)"; $files | ForEach-Object { Write-Host "  $_" }
if ($DryRun) { Write-Host 'DryRun: nessuna modifica.'; exit 0 }
if ($files.Count -gt 0) {
    git rm -q -- $files
    if ($LASTEXITCODE -ne 0) { throw 'git rm fallito' }
}
# Cartelle rimaste vuote (Source/ vuota, eventuali Binaries/Intermediate vecchi di quei plugin)
foreach ($name in $old) {
    $dir = Join-Path $repo "Plugins\$name"
    if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
}
if ($files.Count -gt 0) {
    git commit -q -m "Delete the six emptied plugin descriptors (decision 2B, run by the owner)" -m "Their modules now live in GSTNBackpack, GSTNLink, GSTNDefence, GSTNPlatform, GSTNSpinDrill, GSTNParts and GSTNAnimation."
    if ($LASTEXITCODE -ne 0) { throw 'commit fallito' }
    if (-not $NoPush) {
        git push -u origin $branch
        if ($LASTEXITCODE -ne 0) { throw 'push fallito' }
    }
}
Write-Host "ESITO: OK ($($files.Count) stub tolti, cartelle vuote cancellate)"
