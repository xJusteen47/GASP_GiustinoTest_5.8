# Render decoupling audit (2026-11-28)

Owner rule (11-28): graphics fully decoupled from gameplay. The simulation ticks at a fixed 62.5 Hz (NP, sync backend, rollback) and never
changes; whatever is drawn must move on every rendered frame at any frame rate, by drawing between the last two simulated states.

**The common clock.** Everything a character shows sits at one time: the last two ticks blended by the time NP has left over after them,
`FFixedTickState::GetPresentationAlpha()` (accumulator over the dilated step the tick loop consumes). That is one tick behind the
simulation, the standard fixed-step interpolation. Mover's smoothed root, the synced montages, projectiles and scripted platforms use it;
simulated proxies use NP's interpolation time (`FFixedTickState::Interpolation`), which moves every frame too.

## Finding that opened the thread

At ~105 fps the attack pose (the glove) stood still on ~30 % of the captured frames. Cause, from the code (`UNetMontageSimulator::
PresentMontageTime` / `ComputePresentedTime`): the presentation clock advanced at render speed and was clamped to the **latest** tick. The
latest tick is never ahead of real time, so the clock always sat on it and the pose changed only on frames that ran a tick (expected dead
frames 1 - 62.5/105 = 40 %). Under 62.5 fps every frame ran a tick, so it never showed. The pose was also a tick ahead of the smoothed root.

## What was checked and its state

| Visual | Driven by | State |
|---|---|---|
| Character root / capsule visual | Mover `VisualComponentOffset` smoothing (`FinalizeSmoothingFrame`) | Interpolated already. Alpha now uses the dilated step. |
| Synced montage pose (attacks, reactions played as synced montages) | `UNetMontageSimulator` presentation | **Fixed**: shows NP's interpolated montage time; proxies too (`FinalizeInterpolatedProxyFrame`). Blend never plays backwards (loop wraps, restarts). Test `GSTNCombat.NP.MontageSync.InterpolatedPresentation` (30 to 240 fps). |
| Anim graph (locomotion, motion matching) | Ticks every rendered frame | Moves every frame. Inputs: the GASP ABP reads velocity in Blueprint (not checked here, binary); the wall layer now reads `GetPresentedVelocity()` (**fixed**). |
| Camera | `UGSTN_PawnRigComponent`: presented pivot and `GetPresentedVelocity()` | Interpolated already (PR #49). |
| Greybox capsule, depth marker, combat debug shapes (`FollowMesh`) | `GetPresentedTransform()` | Interpolated already. Depth marker airborne flag reads sim velocity (a threshold, no motion). |
| GSTN projectiles (`AGSTN_Projectile`) | Closed form of the frame number | **Fixed**: drawn between the last two frames by the presentation alpha (was the integer frame: a 16 ms staircase). |
| Fork projectiles (`ASyncedProjectileBase`) | `FinalizeInterpolatedFrame` with render time | Already per frame. |
| Scripted platforms (enemies on rails) | Owner moved at the pose point, once per tick | **Fixed**: owner drawn on the path at the presentation time each frame; colliders stay on the simulated pose. |
| Minions (host batch, T0 interpolated) | `FGSTN_MinionInterpolator` on NP's interpolation time | Interpolated already. |
| Held objects | Hand socket of the shown mesh (smoothed) | Per frame. Fallback without hand attach (`HoldTransform` of the actor) steps with the root: open, minor (debug cvar). |
| Hit VFX, cues, events | Discrete events from the presented state | Not continuous motion; spawned on the frame the event is presented. |

## Rollback corrections

A correction changes the latest state; the root keeps NP's correction smoothing. The montage follows the blend forward and snaps when the
simulation really went back (a correction to an earlier time, a loop); a forward restart holds its first pose until the blend reaches it.

## Open

- GASP ABP velocity inputs (Blueprint): switch any read of the sim velocity to `GetPresentedVelocity` when the ABP is next edited
  (shared Blueprint, owner first).
- Held object fallback transform: use the holder's presented transform (needs a Mover-aware adapter, GSTNHeld has no Mover dependency).
- The 60 Hz thread may change the step fields: interpolation reads only `GetPresentationAlpha()`, so it follows.
