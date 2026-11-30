# crouch-jab 4la8p0: build, test, PIE (desktop, 2026-11-30)

Branch claude/project-thread-4la8p0 @951bbdb2 (a non-crouch move started crouched stands the body up; `FGSTN_CombatTimelineData::bKeepsCrouch`).
Worktree GASP_Giustino2_4la8p0 (sample content junctioned), `_ue59` not touched.

- Build: `Tools/CI/Run-Timed.ps1 -Preset Build -ExtraArgs -NoHotReloadFromIDE` ESITO OK (2172 s, fresh worktree), log `Saved/Logs/ci/build.log`.
- Tests: `-Preset Test -Tests GSTNCombat` + `Check-TestLog.ps1`: PASS 781/781 (Core + NP, GroundCrouch included), log `Saved/Logs/ci/test.log`.
- PIE (KIT_Test_Playtest, capsule, 1 player, `gstn.Combat.Debug.Hitboxes 1`), new sequences in `pie_capture_move.py`:
  `cr_jab_ref` (standing jab), `cr_jab_spam` (crouch held, 5 jabs 40 frames apart), `cr_jab_spam_fast` (crouch held, 10 taps 6 frames apart).
  Out `Saved/CrouchJab/r1/<seq>/frames.jsonl`. Every jab: capsule half height 55 -> 86 on the jab's first frame, back to 55 three frames after
  the timeline ends; jab hitbox world Z 128.1 in all three sequences (standing ref 128.1). The fast spam chains three jabs at standing height.
- Not seen: Combat.State.Crouch (an ASC loose tag) is not in the harness row's tag list, so the tag was not measured; stance proven by the capsule.
- Videos 1x (7 views, hitboxes drawn): `Documents/Unreal Projects/_catture/jab/crouch_jab_spam_4la8p0_1x.mp4`, `crouch_jab_spamfast_4la8p0_1x.mp4`.

ESITO: PASS build OK, GSTNCombat 781/781, crouched-jab hitbox Z = standing 128.1, body crouches between jabs
SUBAGENTI: 0
COSTO: ~3 $ | ~45 min desktop (36 min build) | 0
