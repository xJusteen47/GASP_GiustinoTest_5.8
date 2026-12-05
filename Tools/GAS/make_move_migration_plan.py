"""Writes Tools/GAS/move_migration_plan.json (move-as-asset phase 4) from the inventory decisions."""
import json, sys

OUT = sys.argv[1]
C = '/Game/GSTN/Characters'
SB = '/Game/GSTN/_Sandbox/Overlord/Moves'


def cls(folder, name):
    return f'{C}/{folder}/{name}.{name}_C'


def tl(folder, name, root=C):
    return f'{root}/{folder}/{name}.{name}'


def md(folder, name):
    return f'{C}/{folder}/{name}.{name}'


moves = []
rebind = []


def single(folder, ga, *, inline=False, note=''):
    """One move per class: Behaviour = the class itself (kept for equivalence), variant v1 on its TL_ (or its inline timeline copied into one)"""
    base = ga[3:]
    variant = {'label': 'v1', 'state': 'Draft', 'note': note or f'Migrata da {ga} (fase 4)'}
    if inline:
        variant.update({'inlineFrom': cls(folder, ga), 'newTimeline': 'TL_' + base})
    else:
        variant['timeline'] = None  # filled below
    moves.append({'name': 'MD_' + base, 'folder': f'{C}/{folder}', 'kind': 'WithGraph', 'behaviour': cls(folder, ga), 'active': 'v1', 'variants': [variant]})
    return moves[-1]


def asset_single(folder, ga, timeline, note=''):
    m = single(folder, ga, note=note)
    m['variants'][0]['timeline'] = tl(folder, timeline)
    return m


def bind(asset_folder, asset, folder, ga, move_folder=None, move=None):
    rebind.append({'asset': md(asset_folder, asset), 'ability': cls(folder, ga), 'override': '',
                   'move': md(move_folder or folder, move or 'MD_' + ga[3:])})


# Overlord DAir: v9 approved (approved/dair-v9), the _Sandbox versions as Draft variants
dair = {'name': 'MD_Overlord_DAir', 'folder': f'{C}/Overlord/Moves/DAir', 'kind': 'WithGraph', 'behaviour': cls('Overlord/Moves/DAir', 'GA_Overlord_DAirV9'),
        'active': 'v9', 'variants': []}
# The _Sandbox versions V7, V8, V10, V10R2-R4 (owner 2026-12-05: bring them to Characters). Game content may not reference _Sandbox, so their
# sequences and montages are copied next to the move (the montages lost their sequence when the sequences moved to _Sandbox: the copy plays the
# copied sequence again) and their timelines are copied onto the copied montages. The originals in _Sandbox stay
DAIR = f'{C}/Overlord/Moves/DAir'
copies = []
for v in ['V7', 'V8', 'V10']:
    copies.append({'from': f'{SB}/DAir/AS_OverlordDAir{v}.AS_OverlordDAir{v}', 'to': f'{DAIR}/AS_OverlordDAir{v}'})
    copies.append({'from': f'{SB}/DAir/AM_OverlordDAir{v}.AM_OverlordDAir{v}', 'to': f'{DAIR}/AM_OverlordDAir{v}',
                   'segmentAnim': f'{DAIR}/AS_OverlordDAir{v}.AS_OverlordDAir{v}'})
replaceable = []
for label, name, montage in [('v7', 'TL_Overlord_DAirV7', 'V7'), ('v8', 'TL_Overlord_DAirV8', 'V8')]:
    dair['variants'].append({'label': label, 'state': 'Draft', 'copyOf': tl('DAir', name, SB), 'newTimeline': name,
                             'montage': f'{DAIR}/AM_OverlordDAir{montage}.AM_OverlordDAir{montage}', 'note': f'Copia di _Sandbox/{name} (fase 4b)'})
    replaceable.append(f'{DAIR}/{name}')
dair['variants'].append({'label': 'v9', 'state': 'Approved', 'timeline': tl('Overlord/Moves/DAir', 'TL_Overlord_DAirV9'),
                         'note': 'Approvata dall\'owner il 2026-11-24 (tag approved/dair-v9): TL_ lasciata intatta'})
for label, name in [('v10', 'TL_Overlord_DAirV10'), ('v10R2', 'TL_Overlord_DAirV10R2'), ('v10R3', 'TL_Overlord_DAirV10R3'), ('v10R4', 'TL_Overlord_DAirV10R4')]:
    dair['variants'].append({'label': label, 'state': 'Draft', 'copyOf': tl('DAir', name, SB), 'newTimeline': name,
                             'montage': f'{DAIR}/AM_OverlordDAirV10.AM_OverlordDAirV10', 'note': f'Copia di _Sandbox/{name} (fase 4b)'})
    replaceable.append(f'{DAIR}/{name}')
moves.append(dair)
bind('Overlord/Kits', 'WPN_Test_Overlord', 'Overlord/Moves/DAir', 'GA_Overlord_DAirV9', move='MD_Overlord_DAir')
bind('Overlord/Kits', 'WPN_Test_OverlordDAirV9', 'Overlord/Moves/DAir', 'GA_Overlord_DAirV9', move='MD_Overlord_DAir')

# The charged dair: its own class, bound next to the plain one in another kit, so its own move
m = asset_single('Overlord/Moves/DAir', 'GA_Overlord_DAirV9Charge', 'TL_Overlord_DAirV9Charge')
m['name'] = 'MD_Overlord_DAirCharge'
m['variants'][0]['label'] = 'v9'
m['active'] = 'v9'
rebind.append({'asset': md('Overlord/Kits', 'KIT_Test_Playtest'), 'ability': cls('Overlord/Moves/DAir', 'GA_Overlord_DAirV9Charge'), 'override': '',
               'move': md('Overlord/Moves/DAir', 'MD_Overlord_DAirCharge')})

# Dropkick and the tech-bounce dropkick (TB): two moves, bound at the same time by different kits; TB gets the _Sandbox K5-K8 and R2-R4 as variants
asset_single('Overlord/Moves/Dropkick', 'GA_Overlord_Dropkick', 'TL_Overlord_Dropkick')
tb = {'name': 'MD_Overlord_DropkickTB', 'folder': f'{C}/Overlord/Moves/Dropkick', 'kind': 'WithGraph', 'behaviour': cls('Overlord/Moves/Dropkick', 'GA_Overlord_DropkickTB'),
      'active': 'TB', 'variants': [{'label': 'TB', 'state': 'Draft', 'timeline': tl('Overlord/Moves/Dropkick', 'TL_Overlord_DropkickTB'), 'note': 'Migrata da GA_Overlord_DropkickTB (fase 4)'}]}
for label in ['K5', 'K6', 'K7', 'K8', 'R2', 'R3', 'R4']:
    note = f'Copia di _Sandbox/TL_Overlord_DropkickTB{label} (fase 4)'
    if label == 'K7':
        note += '. Bloccata dall\'owner il 2026-11-23, non approvata (nessun tag)'
    tb['variants'].append({'label': label, 'state': 'Draft', 'copyOf': tl('Dropkick', 'TL_Overlord_DropkickTB' + label, SB), 'newTimeline': 'TL_Overlord_DropkickTB' + label, 'note': note})
moves.append(tb)
for kit in ['WPN_Test_Overlord', 'WPN_Test_OverlordDropkick']:
    bind('Overlord/Kits', kit, 'Overlord/Moves/Dropkick', 'GA_Overlord_Dropkick')
bind('Overlord/Kits', 'WPN_Test_PlaytestTB', 'Overlord/Moves/Dropkick', 'GA_Overlord_DropkickTB')

# The ground bounces after the tech-bounce dropkick: four classes (chained by class), one move each
for ga in ['GA_Overlord_DropkickTechBounce', 'GA_Overlord_DropkickTechBounceR2', 'GA_Overlord_DropkickTechBounceR3', 'GA_Overlord_DropkickTechBounceR4']:
    single('Overlord/Moves/Dropkick', ga, inline=True)

single('Overlord/Moves/FThrow', 'GA_Overlord_FThrowV1', inline=True)

# Jab 1 and 2 (TL_ on AM_OverlordJab*V3: jab v12, the approved one, is not in the repository)
jab1 = asset_single('Overlord/Moves/Jab', 'GA_Overlord_Jab1', 'TL_Overlord_Jab1')
# Jab v12 and ftilt v3.1 (owner 2026-11-24 approved the animations; 2026-12-05 option (a): Draft variants to retune, not active, not bound).
# The published montages (Content/AnimPipeline/Published) still point at the _ue59 work folders, so a copy next to the move plays the published
# sequence; the timeline is a start: TL_Overlord_Jab1 (on a 28-frame clip) stretched to the 37 frames of the new clips
PUB = '/Game/AnimPipeline/Published'
JAB = f'{C}/Overlord/Moves/Jab'
FTILT = f'{C}/Overlord/Moves/FTilt'
copies_pub = [
    {'from': f'{PUB}/jab/v12/AM_JabV12_Build.AM_JabV12_Build', 'to': f'{JAB}/AM_OverlordJabV12', 'segmentAnim': f'{PUB}/jab/v12/AS_JabV12_Build.AS_JabV12_Build'},
    {'from': f'{PUB}/ftilt/v31/AM_GanonFTiltV31_Build.AM_GanonFTiltV31_Build', 'to': f'{FTILT}/AM_OverlordFTiltV31',
     'segmentAnim': f'{PUB}/ftilt/v31/AS_GanonFTiltV31_Build.AS_GanonFTiltV31_Build'},
]
START_NOTE = ('Da rifinire, non approvata: timeline di partenza = TL_Overlord_Jab1 riscalata da 28 a 37 frame (finestre, chiavi hitbox, FAF), '
              'bake dei socket tolto. L\'owner ha approvato l\'animazione ({0}), non questi frame')
jab1['variants'].append({'label': 'v12', 'state': 'Draft', 'copyOf': tl('Overlord/Moves/Jab', 'TL_Overlord_Jab1'), 'newTimeline': 'TL_Overlord_JabV12',
                         'montage': f'{JAB}/AM_OverlordJabV12.AM_OverlordJabV12', 'retimeFrames': [28, 37],
                         'note': START_NOTE.format('tag approved/jab-v12')})
moves.append({'name': 'MD_Overlord_FTilt', 'folder': FTILT, 'kind': 'WithGraph', 'behaviour': cls('Overlord/Moves/Jab', 'GA_Overlord_Jab1'), 'active': 'v31',
              'variants': [{'label': 'v31', 'state': 'Draft', 'copyOf': tl('Overlord/Moves/Jab', 'TL_Overlord_Jab1'), 'newTimeline': 'TL_Overlord_FTiltV31',
                            'montage': f'{FTILT}/AM_OverlordFTiltV31.AM_OverlordFTiltV31', 'retimeFrames': [28, 37],
                            'note': START_NOTE.format('tag approved/ftilt-v31') + '. Classe di GA_Overlord_Jab1 (colpo senza logica); non legata in nessun kit'}]})
asset_single('Overlord/Moves/Jab', 'GA_Overlord_Jab2', 'TL_Overlord_Jab2')
bind('Overlord/Kits', 'WPN_Test_Overlord', 'Overlord/Moves/Jab', 'GA_Overlord_Jab1')
bind('Overlord/Kits', 'WPN_Test_Overlord', 'Overlord/Moves/Jab', 'GA_Overlord_Jab2')

# Playtest moves (grab, throws, ground hit, strong)
P = 'Overlord/Moves/Playtest'
for ga in ['GA_Ganon_Playtest_Grab', 'GA_Ganon_Playtest_ThrowCrouchForward', 'GA_Ganon_Playtest_ThrowDown', 'GA_Ganon_Playtest_ThrowForward',
           'GA_Ganon_Playtest_ThrowNeutral', 'GA_Ganon_Playtest_ThrowUp', 'GA_Playtest_GroundHit', 'GA_Playtest_Strong']:
    single(P, ga, inline=True)
for kit in ['KIT_Test_Overlord', 'KIT_Test_Playtest']:
    bind('Overlord/Kits', kit, P, 'GA_Ganon_Playtest_Grab')
for kit in ['WPN_Test_OverlordDropkick', 'WPN_Test_PlaytestTB']:
    bind('Overlord/Kits', kit, P, 'GA_Playtest_GroundHit')

# Reference moves (Ike and Ganon from Smash, TL_ assets)
R = 'Overlord/Moves/Ref'
refs = ['GA_Overlord_RefFSAirIke', 'GA_Overlord_RefFSGanon', 'GA_Overlord_RefNLAirGanon', 'GA_Overlord_RefNSAirIke', 'GA_Overlord_RefNSIke',
        'GA_Overlord_RefNSpWaveH', 'GA_Overlord_RefNSpWaveV']
for ga in refs:
    asset_single(R, ga, 'TL_' + ga[3:])
    bind('Overlord/Kits', 'KIT_Test_Overlord', R, ga)
for ga in ['GA_Overlord_RefFSAirIke', 'GA_Overlord_RefFSGanon', 'GA_Overlord_RefNSpWaveH', 'GA_Overlord_RefNSpWaveV']:
    bind('Overlord/Kits', 'KIT_Test_Playtest', R, ga)

# Gorilla
G = 'Enemies/Gorilla/Moves'
for ga in ['GA_Gorilla_ArmSwingL', 'GA_Gorilla_ArmSwingR', 'GA_Gorilla_DoubleSmash', 'GA_Gorilla_Grab', 'GA_Gorilla_Headbutt']:
    single(G, ga, inline=True)
asset_single(G, 'GA_Gorilla_Dropkick', 'TL_Gorilla_Dropkick')
for ga in ['GA_Gorilla_ArmSwingL', 'GA_Gorilla_ArmSwingR', 'GA_Gorilla_DoubleSmash', 'GA_Gorilla_Headbutt', 'GA_Gorilla_Dropkick']:
    bind('Enemies/Gorilla', 'WPN_Enemy_Gorilla', G, ga)
bind('Enemies/Gorilla', 'KIT_Enemy_Gorilla', G, 'GA_Gorilla_Grab')

plan = {
    'comment': 'Move-as-asset phase 4. Written by the migration thread from the inventory (Saved/MoveMigration/Inventory-before.txt); executed by Tools/GAS/move_migration.py MM_MODE=Migrate. Every move keeps its class as Behaviour (each class has a C++ parent of its own or a graph: equivalence with GSTN_GA_TimelineMove is not provable).',
    # The assets of the approved/* tags and the approved TL_: never saved by the plan
    'protectedPackages': [
        '/Game/GSTN/Characters/Overlord/Moves/DAir/AM_OverlordDAirV9',
        '/Game/GSTN/Characters/Overlord/Moves/DAir/TL_Overlord_DAirV9',
        '/GSTNCombat/Rules/GSTN_CombatRules_Standard',
        '/Game/GSTN/Data/Locomotion/DA_Locomotion_Default',
    ],
    'copyAssets': copies + copies_pub,
    # Timelines an earlier run of this plan made with another montage (never committed): rewritten, never any other TL_
    'replaceable': replaceable,
    'moves': moves,
    'rebind': rebind,
}
json.dump(plan, open(OUT, 'w', encoding='utf-8', newline='\n'), indent=1, ensure_ascii=False)
print(len(moves), 'moves', len(rebind), 'rebinds')
