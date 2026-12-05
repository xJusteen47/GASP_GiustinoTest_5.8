# Move-as-asset phase 5: moves the _Sandbox assets no game content uses any more out of Content, into Saved\_rimossi\<date>\ (nothing is deleted:
# put a file back to restore it). To run by the owner, with Unreal closed. Without -Apply it only lists what it would move.
#   .\Tools\CI\Remove-MigratedMoveAssets.ps1           list
#   .\Tools\CI\Remove-MigratedMoveAssets.ps1 -Apply    move, then commit the removal yourself (git add -A Content/GSTN/_Sandbox)
#
# The list (52 assets) comes from the Asset Registry referencers on 2026-12-05 (Saved/MoveMigration/fase5_sandbox.tsv, made by the phase 5 thread):
# every asset under Content/GSTN/_Sandbox that nothing outside _Sandbox references. Their timelines and animations live on as copies next to the
# move assets (MD_Overlord_DAir, MD_Overlord_DropkickTB, phase 4); the _Sandbox kits and weapons pointed at classes deleted on 2026-11-24.
# Kept on purpose: AM/AS_OverlordDAirV7, V8, V10 in _Sandbox/Overlord/Moves/DAir, referenced by Content/GSTN/Greybox/ABP_GSTN_GreyboxCapsule.
# No character GA_ is in the list: every one is the Behaviour of a move asset or chained by class from a timeline.
param([switch]$Apply)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location $root
if ($Apply -and (Get-Process -Name 'UnrealEditor*' -ErrorAction SilentlyContinue)) {
    Write-Host 'Unreal is open: close it first.' -ForegroundColor Yellow
    exit 1
}
$bin = Join-Path $root ('Saved\_rimossi\' + (Get-Date -Format 'yyyy-MM-dd') + '-sandbox')
$assets = @(
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_OverlordDAirV10.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_OverlordDAirV10R2.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_OverlordDAirV10R3.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_OverlordDAirV10R4.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_OverlordDAirV7.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_OverlordDAirV8.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_PlaytestTBK5.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_PlaytestTBK6.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_PlaytestTBK7.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_PlaytestTBK8.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_PlaytestTBR2.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_PlaytestTBR3.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/KIT_Test_PlaytestTBR4.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_OverlordDAirV10.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_OverlordDAirV10R2.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_OverlordDAirV10R3.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_OverlordDAirV10R4.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_OverlordDAirV7.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_OverlordDAirV8.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_PlaytestTBK5.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_PlaytestTBK6.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_PlaytestTBK7.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_PlaytestTBK8.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_PlaytestTBR2.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_PlaytestTBR3.uasset',
    'Content/GSTN/_Sandbox/Overlord/Kits/WPN_Test_PlaytestTBR4.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/GA_Overlord_DAirV10.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/GA_Overlord_DAirV10R2.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/GA_Overlord_DAirV10R3.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/GA_Overlord_DAirV10R4.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/GA_Overlord_DAirV7.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/GA_Overlord_DAirV8.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/TL_Overlord_DAirV10.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/TL_Overlord_DAirV10R2.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/TL_Overlord_DAirV10R3.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/TL_Overlord_DAirV10R4.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/TL_Overlord_DAirV7.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/DAir/TL_Overlord_DAirV8.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/GA_Overlord_DropkickTBK5.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/GA_Overlord_DropkickTBK6.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/GA_Overlord_DropkickTBK7.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/GA_Overlord_DropkickTBK8.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/GA_Overlord_DropkickTBR2.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/GA_Overlord_DropkickTBR3.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/GA_Overlord_DropkickTBR4.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/TL_Overlord_DropkickTBK5.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/TL_Overlord_DropkickTBK6.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/TL_Overlord_DropkickTBK7.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/TL_Overlord_DropkickTBK8.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/TL_Overlord_DropkickTBR2.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/TL_Overlord_DropkickTBR3.uasset',
    'Content/GSTN/_Sandbox/Overlord/Moves/Dropkick/TL_Overlord_DropkickTBR4.uasset'

)
$moved = 0; $missing = 0
foreach ($rel in $assets) {
    $src = Join-Path $root $rel
    if (-not (Test-Path -LiteralPath $src)) { $missing++; Write-Host "  missing (already gone): $rel"; continue }
    $dst = Join-Path $bin $rel
    if (-not $Apply) { Write-Host "  would move $rel"; continue }
    New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
    Move-Item -LiteralPath $src -Destination $dst -Force
    $moved++
}
if ($Apply) { Write-Host "$moved moved to $bin, $missing already gone. Check with git status, then commit the removal." -ForegroundColor Cyan }
else { Write-Host "$($assets.Count) assets listed, $missing already gone. Nothing changed: run again with -Apply (Unreal closed)." -ForegroundColor Cyan }
