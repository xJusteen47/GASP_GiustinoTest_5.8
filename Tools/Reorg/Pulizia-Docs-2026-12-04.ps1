# Pulizia docs del 2026-12-04 (owner 1A 2A 3A 4A, piano docs/notes/plans/pulizia-repo-2026-12-04.md).
# Lo lancia l'owner: le regole di Claude Code vietano a Claude `git rm`.
# Toglie dal tree i file elencati in pulizia-2026-12-04-rimozioni.txt e smette di tracciare catture/ e extracted_animator/
# (restano sul disco). Non fa commit e non tocca nient'altro: il commit lo fa il thread dopo aver controllato.
# Tutto resta recuperabile dal branch claude/archivio-pre-pulizia-2026-12-04 (= main 861d4add):
#   git checkout claude/archivio-pre-pulizia-2026-12-04 -- <percorso>
param([switch]$DryRun)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Set-Location $repo
$branch = (git branch --show-current).Trim()
if ($branch -ne 'claude/pulizia-repo-2026-12-04') { throw "Branch sbagliato: $branch (serve claude/pulizia-repo-2026-12-04)" }
$list = Join-Path $PSScriptRoot 'pulizia-2026-12-04-rimozioni.txt'
$n = (Get-Content $list | Where-Object { $_.Trim() }).Count
Write-Host "File da togliere dal tree: $n"
if ($DryRun) { Write-Host 'DryRun: nessuna modifica.'; exit 0 }
git rm -q --pathspec-from-file="$list"
if ($LASTEXITCODE -ne 0) { throw 'git rm fallito' }
git rm -r -q --cached --ignore-unmatch catture extracted_animator
$staged = (git diff --cached --name-only --diff-filter=D | Measure-Object -Line).Lines
Write-Host "ESITO: OK ($staged file tolti dal tree, nessun commit fatto)"
