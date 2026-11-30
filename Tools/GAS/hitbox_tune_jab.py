# hitbox-tune 2026-11-30 (owner: "tarare la dimensione e la posizione delle hitboxes di jab e dropkick su una base ragionevole").
# Replaces ONLY the attack hitbox tracks of the jab timelines with the two Smash-style boxes of setup_overlord_jab_kit.JAB_BOXES; every other
# track (cancel windows, tags), the frame counts, the montage and the hit numbers stay. The hit data of the new boxes is the old FIRST hitbox's,
# copied as text (damage, knockback, growth, angle, hitstop...).
#   TL_Overlord_Jab1 / TL_Overlord_Jab2  (KIT_Test_Overlord)  setup_guard: edited -> written only with SETUP_FORCE=<name> (backup first)
#   GA_Playtest_GroundHit inline timeline (KIT_Test_Playtest and the four character kits): its 4 test-hit tracks become one jab track on
#     TL_Overlord_Jab1's active frames [6, 9) with JAB_BOXES[1] (same montage AM_OverlordJab1V3 at the same rate 1.041667, so the same frames).
#     Not in the setup ledger: copied to Saved/Backups/HitboxTune/ before the first save.
# Headless: UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
# Env: HITBOX_TUNE_DRY=1 = log only, nothing written. HITBOX_TUNE_ONLY=jab1,jab2,playtest (default all).
# Report: Saved/HitboxTune/hitbox_tune_jab.txt
import os
import shutil
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import setup_guard  # noqa: E402
import timeline_text as tt  # noqa: E402
import setup_overlord_jab_kit as jk  # noqa: E402

DIR = '/Game/GSTN/Characters/Overlord/Moves/Jab'
PLAYTEST_GA = '/Game/GSTN/Characters/Overlord/Moves/Playtest/GA_Playtest_GroundHit'
DRY = os.environ.get('HITBOX_TUNE_DRY') == '1'
ONLY = [s.strip() for s in os.environ.get('HITBOX_TUNE_ONLY', 'jab1,jab2,playtest').split(',') if s.strip()]
SAVED = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
OUT = os.path.join(SAVED, 'HitboxTune', 'hitbox_tune_jab.txt')
_lines = []


def log(msg):
    _lines.append(str(msg))
    unreal.log('[hitbox_tune_jab] %s' % msg)


def retimed(data, n, label):
    """data with its attack hitbox tracks replaced by JAB_BOXES[n] on MOVES[n]'s active frames; None on error"""
    hit, hit_text = tt.hit_data_of_first_attack(data)
    if hit is None:
        log('ERROR: %s has no attack hitbox to take the hit data from' % label)
        return None
    old = tt.tracks(data.export_text(), 'Hitbox')
    log('%s: old hitbox tracks %s; hit data kept %s' % (label, [tt.frames(t) for t in old], hit_text))
    a0, a1 = jk.MOVES[n]['active']
    new = unreal.GSTN_TimelineUtils.remove_attack_hitbox_tracks(data)
    new = unreal.GSTN_TimelineUtils.add_hitbox_track(new, a0, a1 + 1, unreal.GSTN_PartSelector(), jk.jab_hitboxes(jk.JAB_BOXES[n], hit, a1 - a0))
    text = new.export_text()
    after = tt.tracks(text, 'Hitbox')
    if len(after) != 1 or tt.frames(after[0]) != (a0, a1 + 1):
        log('ERROR: %s rebuilt tracks %s' % (label, [tt.frames(t) for t in after]))
        return None
    for key in ('TotalFrames', 'FirstActionableFrame', 'Montage', 'MontagePlayRate'):
        if tt.field(text, key) != tt.field(data.export_text(), key):
            log('ERROR: %s changed %s' % (label, key))
            return None
    if tt.field(tt.first_hitbox(after[0]), 'Data') != hit_text:
        log('ERROR: %s hit data differs after the rebuild: %s' % (label, tt.field(tt.first_hitbox(after[0]), 'Data')))
        return None
    others_before = len(tt.tracks(data.export_text(), 'CancelWindow')) + len(tt.tracks(data.export_text(), 'Tags'))
    others_after = len(tt.tracks(text, 'CancelWindow')) + len(tt.tracks(text, 'Tags'))
    if others_before != others_after:
        log('ERROR: %s lost cancel/tag tracks (%d -> %d)' % (label, others_before, others_after))
        return None
    log('%s: new track [%d, %d) boxes %s' % (label, a0, a1 + 1, jk.JAB_BOXES[n]))
    return new


def tune_tl(guard, n):
    path = '%s/TL_Overlord_Jab%d' % (DIR, n)
    tl = unreal.load_asset(path)
    if not tl:
        log('ERROR: missing ' + path)
        return False
    new = retimed(tl.get_editor_property('data'), n, 'TL_Overlord_Jab%d' % n)
    if new is None:
        return False
    if DRY:
        return True
    if not guard.may_write(path):
        log('ERROR: TL_Overlord_Jab%d kept by setup_guard: rerun with SETUP_FORCE=TL_Overlord_Jab%d' % (n, n))
        return False
    tl.set_editor_property('data', new)
    guard.save_and_record([tl], unreal.EditorAssetLibrary.save_loaded_asset)
    log('saved TL_Overlord_Jab%d' % n)
    return True


def tune_playtest():
    bp = unreal.load_asset(PLAYTEST_GA)
    cls = unreal.BlueprintEditorLibrary.generated_class(bp)
    cdo = unreal.get_default_object(cls)
    data = cdo.get_editor_property('timeline')
    new = retimed(data, 1, 'GA_Playtest_GroundHit')
    if new is None:
        return False
    if DRY:
        return True
    src = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir() + PLAYTEST_GA[len('/Game/'):] + '.uasset')
    dst_dir = os.path.join(SAVED, 'Backups', 'HitboxTune')
    os.makedirs(dst_dir, exist_ok=True)
    dst = os.path.join(dst_dir, os.path.basename(src))
    if not os.path.exists(dst):
        shutil.copy2(src, dst)
    log('backup %s -> %s' % (src, dst))
    cdo.set_editor_property('timeline', new)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    check = unreal.get_default_object(unreal.BlueprintEditorLibrary.generated_class(bp)).get_editor_property('timeline')
    if len(tt.tracks(check.export_text(), 'Hitbox')) != 1:
        log('ERROR: GA_Playtest_GroundHit lost the new track on compile')
        return False
    log('saved GA_Playtest_GroundHit: %s' % unreal.EditorAssetLibrary.save_asset(PLAYTEST_GA, only_if_is_dirty=False))
    return True


def run():
    ok = True
    guard = setup_guard.Guard.for_unreal('hitbox_tune_jab', log=log)
    guard.precheck(['%s/TL_Overlord_Jab%d' % (DIR, n) for n in (1, 2)])
    log('hitbox_tune_jab %s, only %s' % ('DRY RUN' if DRY else 'WRITE', ONLY))
    try:
        for n in (1, 2):
            if 'jab%d' % n in ONLY:
                ok = tune_tl(guard, n) and ok
        if 'playtest' in ONLY:
            ok = tune_playtest() and ok
        log(guard.summary())
    except Exception:
        import traceback
        log(traceback.format_exc())
        ok = False
    log('RESULT: %s' % ('PASS' if ok else 'FAIL'))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as f:
        f.write('\n'.join(_lines) + '\n')
    unreal.log('ESITO: %s' % ('OK' if ok else 'FAIL'))
    return ok


run()
