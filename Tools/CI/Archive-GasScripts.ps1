# Move-as-asset phase 5: moves the Tools/GAS scripts that wrote the characters' moves before they became move assets into Tools/GAS/_archive/.
# To run by the owner. Without -Apply it only lists what it would move. Nothing is deleted: the files keep their history (commit the move).
#   .\Tools\CI\Archive-GasScripts.ps1           list
#   .\Tools\CI\Archive-GasScripts.ps1 -Apply    move, then commit (git add -A Tools/GAS)
#
# Why these: each one writes a character's ability class, its inline timeline or timeline asset, or binds a kit of Characters/ to a class. Those
# moves are move assets now (MD_, phase 4: the kits name the moves, the variants hold the timelines, v9 of the down-air is approved with a hash), so
# running one again would put a kit back on the class, change an approved timeline or rebuild a variant by hand. They were one-off steps of
# playtests already applied; kept in the archive as a record of how each move was built. Edit a move in its move editor (MD_), not with these.
# Kept in Tools/GAS: the generic tools (bake_sockets, timeline_text, validate_combat_content, setup_guard), setup_gas_assets, the scripts of test
# content (_Test, _Examples, plugin Test folders: same_class_chain, move_phase2, strike_kinds, minion, double_shot, momentum_slide, reaction_anims,
# playtest_launch_1117) and the move migration tools (move_migration.py, make_move_migration_plan.py, compare_frame_tables.py, validate_characters.py).
param([switch]$Apply)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$gas = Join-Path $root 'Tools\GAS'
$archive = Join-Path $gas '_archive'
$scripts = @(
    # the Overlord's moves, their kits and their timelines
    'setup_overlord_jab_kit', 'hitbox_tune_jab', 'setup_overlord_dair_kit', 'setup_overlord_dair_v10', 'setup_dair_body_capsule',
    'setup_playtest_dair_v9_charge', 'setup_overlord_dropkick_kit', 'setup_dropkick_body_capsule', 'setup_dropkick_hold_until_landed',
    'setup_dropkick_hitboxes', 'setup_dropkick_kick_variant', 'setup_dropkick_tech_bounce', 'setup_dropkick_bounce_window',
    'setup_playtest_dropkick_knockdown', 'setup_overlord_ref_moves', 'setup_overlord_wave_special', 'setup_fthrow_variant',
    'setup_grab_ganon_playtest', 'setup_overlord_kit_grab', 'setup_playtest_fixes_1117', 'setup_playtest_fixes_1117b',
    # every aerial of every kit (capsule and charge of 2026-11-25/26, applied)
    'setup_aerial_body_capsules', 'setup_aerial_charge_hold',
    # the gorilla enemy: its kit names move assets now
    'setup_enemy_gorilla'
)
$moved = 0; $missing = 0
foreach ($name in $scripts) {
    $src = Join-Path $gas "$name.py"
    if (-not (Test-Path -LiteralPath $src)) { $missing++; Write-Host "  missing (already archived?): $name.py"; continue }
    if (-not $Apply) { Write-Host "  would move Tools/GAS/$name.py -> Tools/GAS/_archive/$name.py"; continue }
    New-Item -ItemType Directory -Force $archive | Out-Null
    Move-Item -LiteralPath $src -Destination (Join-Path $archive "$name.py") -Force
    $moved++
}
if ($Apply) { Write-Host "$moved scripts moved to Tools/GAS/_archive, $missing already gone. Commit the move (git add -A Tools/GAS)." -ForegroundColor Cyan }
else { Write-Host "$($scripts.Count) scripts listed, $missing already gone. Nothing changed: run again with -Apply." -ForegroundColor Cyan }
