# Jab with crouch held, and the combat root review (2026-11-30)

Owner 20:14Z: spamming jab with crouch held does no crouch jab, yet the hitbox drops. Owner 20:18Z chose **1A**: the crouch is a modifier
that picks the move; a standing jab stands the body up, no hurtbox shift. Asked for a short architecture review of this class of bugs.

## Cause (from code + the owner's video)

1. No grounded crouch attack exists: `Command.Attack.CrouchNeutral` falls back to the jab (playtest-fixes-1117b).
2. Between two jabs the character is out of a move for a few frames: with crouch held it crouches (`FGSTN_GroundCrouchKitExtension`,
   capsule half height 55).
3. The next jab starts crouched. `bKeepStanceDuringMoves` (default on) kept the crouch capsule for the whole move.
4. Hitboxes (`ReadOwnPose` → `In.Root`) and hurtboxes (snapshot `Out.Transform`) are placed from the **actor = capsule centre**. The capsule
   centre dropped by (standing half height − 55); the mesh stays on the floor (the modifier offsets it back), so the clip shows a standing
   punch while every combat volume sits lower.

## Fix in this branch

`FGSTN_CombatTimelineData::bKeepsCrouch` (default off): only a crouch move keeps the crouch stance. Every other move started crouched stands
the body up (`HoldsStance(..., bMoveKeepsCrouch)`, read in `UGSTN_CombatSimComponent::ProjectGroundCrouch` from the running timeline).
Tests: `GSTNCombat.Core.GroundCrouch.Holds` (+4 checks).

## Architecture review: who places the combat volumes

| Thing | Placed from | Changes with the capsule? |
|---|---|---|
| Movement capsule (Mover collision) | Body capsule modifier (crouch, Body Capsule tracks) | yes, by design |
| Mesh | actor − `Applied.Offset` (mesh offset back) | no |
| Pushbox | mesh root (`ResolveSnapshotPushbox`) | no |
| Hitboxes (Root and baked sockets) | actor = capsule centre | **yes** |
| Hurtboxes (set, movement, crouch) | actor = capsule centre | **yes** |
| Camera | actor; patched by `UGSTN_CameraAnchorComponent` | patched |

So every capsule change (crouch, dair tuck, knockdown, dropkick body capsule, grounded restore) silently moves hitboxes, hurtboxes and the
camera away from the drawn body. Each case was patched on its own: the camera anchor (11-17), the dropkick hitbox script compensating the
Body Capsule offset (hitbox-tune 11-30, `DROPKICK_BODY_OFFSET`), the crouch hurtbox authored relative to the crouched centre, now this jab.
The Body Capsule header even says "Hurtboxes and hitboxes do not use it (they follow the bones)", which is not what the code does.

**Proposal (owner decision, architecture):** one *combat root* for every combat volume: the **standing root** = mesh root + the pawn's
standing capsule offset (`actor − Applied.Offset + Standing.Offset`, upright yaw). With no capsule change it equals today's actor, so
authored data stays valid as is; with any capsule change the volumes stay on the drawn body. The capsule becomes collision only.

Work: one helper next to `ReadOwnPose` used by the attacker tick, the snapshot (hurtboxes), lag compensation; re-run the dropkick hitbox
script with `DROPKICK_BODY_OFFSET=0`; convert the crouch hurtbox default from the crouched centre to the standing root; fix the Body Capsule
doc; a test that a capsule change leaves hitbox/hurtbox world positions unchanged. Rollback-safe (Applied is Mover sync state). Estimate:
one thread, a build and the harness checks on the desktop.

ESITO: jab fix written (built/tested on the desktop: see below); combat root refactor proposed, waiting for the owner.
SUBAGENTI: none (Remote Control session for build/test).
COSTO: see thread.
