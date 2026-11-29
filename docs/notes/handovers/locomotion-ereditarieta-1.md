# Handover locomotion-ereditarieta-1: kit locomotion profiles inherit from the generic one (2026-11-28/29)

Branch `claude/project-thread-b2h6cb`, PR #75, based on `claude/project-thread-26hd7a` (PR #73). Owner card answer A (2026-11-28): Blueprint children, field by field.

## What
- `UGSTN_LocomotionProfile` is `Blueprintable`. Generic profile = `BP_Locomotion_Default` (parent the C++ class), per kit `BP_Locomotion_<Kit>` (child of it).
  The kit names it in `FGSTN_LocomotionKitExtension::ProfileClass`; the old `Profile` data asset stays the fallback (`ResolveProfile`).
- Run stages moved into fixed slots `UGSTN_LocomotionProfile::Stages[6]` + `StageCount`: the on-disk check showed a child saves a whole TArray
  as soon as one element differs, so a TArray never inherits element by element. `FGSTN_RunStagesTuning::Stages` (the old list) is no longer
  editable; a data asset saved before (version 0) moves it into the slots on load (`MigrateLegacyStages`, instances only, never a class CDO).
  The tuning (`FromProfile`) is built from the slots. Python reaches the slots through `get_stage` / `set_stage` / `copy_stages_from`.
- Weapon layer `FGSTN_LocomotionWeaponExtension` (in a weapon's Extensions): rows Path / Op (Multiply, Add, Override) / Value on top of
  the kit's profile, e.g. `Stages[0].MaxSpeed x 0.8`. One tuning per loadout weapon built at loadout compile on every machine
  (`FGSTN_LocomotionLoadout::BuildPerWeapon`); the combat tick writes `ActiveWeaponIndex` into `FGSTN_LocomotionAttach::SetActiveWeapon` on
  every simulated frame (scope exit) and on finalize, before Mover ticks. `KitOnly` match rules drop the support layers. Valid paths:
  `UGSTN_LocomotionLayerLibrary::GetChangeablePaths` (the dropdown); restricting them later to an allowlist is one place (owner 2026-11-28).
- `Tools/GAS/locomotion_profile_classes.py`: `convert` (owner's desktop only) makes BP_Locomotion_Default from DA_Locomotion_Default, one child
  per other DA_Locomotion_<X>, an empty child per character folder whose kits used the default, and points every kit's ProfileClass.
  `LOCO_PHASE=check1` then `check2` (two processes) prove inheritance on disk.
- `BP_Locomotion_Default` added to the owner-local guard (`Tools/CI/protected-paths.json`): its first commit needs the owner's unlock.

## Proof (laptop, worktree GASP_Giustino2_b2h6cb at 83189f74)
- Build OK (incremental 198 s), tests 255/255 (GSTNCombat.GAS.Locomotion 5, GAS.Loadout 10, NP 240).
- check2: child Stages[0] 333 inherited, Stages[1] 777 own, height 222 inherited: "inheritance on disk OK". With the TArray (86fb73ef) it was BROKEN.
- The git DA_Locomotion_Default loads with StageCount 3, slots 470/610/850 (old list moved).

## Open
- Convert on the owner's desktop (DA_Locomotion_Default is owner-local), then commit the BP_ and KIT_ assets with GSTN_OWNER_UNLOCK=1.
- Old one-off setup scripts that write `run_stages.stages` on the DA (setup_run_stage_steps, setup_run_start_ramp, reversal_setup...) no longer
  can (the list is read-only): edit the stages in the profile's Stages slots instead.
- Harness `loadout_change` (PR #73 note): kit-level jump differences now come from the per-kit child profile; update its expectation after the convert.

ESITO: PARZIALE codice compilato e provato sul portatile (255/255, eredità su disco OK); manca la conversione sul fisso dell'owner
SUBAGENTI: 0
COSTO: ~6 $ | 0 min desktop | 0
