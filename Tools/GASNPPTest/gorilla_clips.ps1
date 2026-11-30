<#
gorilla_clips.ps1 - the mp4s of a gorilla_pie.py run: one per clip at real speed (60 fps) and one at half speed, plus results.json and
log.txt, copied to the output folder (default the owner's captures folder _catture\gorilla-1 next to the project).

  .\Tools\GASNPPTest\gorilla_clips.ps1 -Run Saved\GorillaPIE\20261130_103000 [-Out "C:\...\_catture\gorilla-1"]
#>
param(
    [Parameter(Mandatory = $true)][string]$Run,
    [string]$Out
)
$ErrorActionPreference = 'Stop'
$runDir = (Resolve-Path $Run).Path
if (-not $Out) { $Out = Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent | Split-Path -Parent) '_catture\gorilla-1' }
New-Item -ItemType Directory -Force $Out | Out-Null
foreach ($clip in Get-ChildItem (Join-Path $runDir 'clips') -Directory | Sort-Object Name) {
    $frames = @(Get-ChildItem $clip.FullName -Filter 'f*.png').Count
    if ($frames -lt 2) { Write-Output "$($clip.Name): $frames frames, skipped"; continue }
    $in = Join-Path $clip.FullName 'f%04d.png'
    $real = Join-Path $Out "$($clip.Name).mp4"
    $slow = Join-Path $Out "$($clip.Name)_050x.mp4"
    & ffmpeg -y -loglevel error -framerate 60 -i $in -c:v libx264 -pix_fmt yuv420p -crf 20 $real
    & ffmpeg -y -loglevel error -framerate 30 -i $in -c:v libx264 -pix_fmt yuv420p -crf 20 $slow
    Write-Output "$($clip.Name): $frames frames -> $real (+ _050x)"
}
foreach ($f in 'results.json', 'log.txt') {
    if (Test-Path (Join-Path $runDir $f)) { Copy-Item (Join-Path $runDir $f) (Join-Path $Out $f) -Force }
}
