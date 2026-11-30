# Combat root (standing root) - resume point 2026-11-30

Owner decision 11-30 (card 1A): every combat volume uses ONE standing root = actor + R*(Standing.Offset - Applied.Offset)
(R = actor orientation; Applied.HalfHeight 0 = no change). Plan: /mnt/project-files/jab-crouch/revisione-combat-root.md.
Branch based on claude/project-thread-4la8p0 (jab fix, no PR opened yet; not in main). Paused for usage limit; resume on the LAPTOP.

## What the code survey found (no code changed yet)
- Hitboxes: `GSTN_CombatSimAttacker.cpp:207` `ReadOwnPose(In.Root, In.Up)` = Mover location (capsule centre). Change only this caller to a new
  `ReadCombatRoot`; keep ReadOwnPose (ledge probe, pushback, victim reactions) on the actor.
- Hurtboxes: snapshot `GSTN_CombatSimSnapshot.cpp:~101` writes `Out.Transform` = capsule centre. Entry.Transform has ~100 readers in other
  plugins (Link placers/watchdog, Minion, Projectile, Held, Backpack) that move actors from it: do NOT redefine it.
  Plan: add `FVector CombatRootOffset` to `FGSTN_SnapshotEntry` (GSTN_StepSnapshot.h:228) + `GetCombatRoot()`; use it in the attacker tick hurt
  tests (`GSTN_CombatTick_Attacker.cpp` 365-552, `Victim.Transform` in Overlap/SweptOverlap/PassesOpening/StabOnly/ShapeCenter/OutwardNormal),
  victim `GSTN_CombatTick_Victim.cpp:184-187`, debug draw `GSTN_CombatDebugDraw.cpp:110`, broadphase centre `GSTN_CombatWorldSubsystem.cpp:38/99`.
- Lag comp: add the offset to `FGSTN_EntityHistoryRecord` (record at WorldSubsystem.cpp:412, lerp at :451), copy in `GSTN_LagCompensation.cpp` BuildOverlay.
- Applied: read the body capsule modifier from the tracker sync state exactly as `ResolveSnapshotPushbox` does (Snapshot.cpp ~255); factor
  that loop into a static `FGSTN_BodyCapsuleModifier::FindAppliedIn(const FMoverSyncState&)` next to `IsCrouchedIn`.
- Baked bone hurtboxes (FGSTN_HurtboxPose) are root-relative data, so they need the standing root too (confirmed).
- Data to convert: `FGSTN_GroundCrouchKitExtension::CrouchHurtboxShapes` (GSTN_GroundCrouch.h:89, authored on the crouched centre: add
  (55 - standing hh) shift in defaults/asset); `Tools/GAS/setup_dropkick_hitboxes.py` re-run with DROPKICK_BODY_OFFSET=0.
- Docs: fix the Body Capsule header line "Hurtboxes and hitboxes do not use it". Test: capsule change leaves hitbox/hurtbox world positions unchanged.

ESITO: survey done, no code yet. SUBAGENTI: none. COSTO: small (cloud reading only).
