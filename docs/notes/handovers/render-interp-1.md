# Render decoupling: draw between the last two sim ticks (2026-11-28, desktop via Remote Control, worktree GASP_Giustino2_ehhteg)

Branch `claude/project-thread-ehhteg`, PR #71 (stacked on #70). Audit: `docs/notes/render-decoupling-audit-2026-11-28.md`; fork patches
`Plugins/GASNPP/PATCHES.md` section 8.

- Cause: the synced montage clock ran at render speed clamped to the latest tick, which is never ahead of real time, so the pose moved only
  on frames that ran a tick (~40 % frozen at 105 fps) and sat a tick ahead of the smoothed root.
- Fix: one clock (`FFixedTickState::GetPresentationAlpha()`); montages show NP's interpolated time (also proxies); projectiles and scripted
  platforms drawn between their last two poses; wall anim layer reads the presented velocity. `np.Montage.LogPresented 1` for checks.
- Build OK (382 s, then 75 s incremental). Automation 43/43 PASS (new `GSTNCombat.NP.MontageSync.InterpolatedPresentation`).
- Capture (L_Test_Hub, 4 jabs, ~101-103 fps, two runs): 0 frozen frames out of 178 and 183, 0 backwards; on the 37-38 % of frames with no
  new tick the pose still moved. Hand bones read per engine frame: moved on every frame. The 60 fps desktop screen recording still shows
  ~1 still frame in 3 for the whole viewport: a recording/windowed-viewport artifact, not proved.
- Harness (`L_Test_Combat`, listen 3): abilities and forced_rollback OK; combat_spike failed 2 of 7 runs (burst of ~70 Mover reconciles,
  hitstop spread 6-11 cm), the other 5 passed like #70. Nothing changed here feeds the simulation (presentation only), but not proved:
  A/B with the #70 build, alternating, still to run.
- Desktop: worktree kept at 33789152 (Content junctions to _ue59, Binaries copied from 3dyy2t); `_scratch\render-interp\` holds logs,
  analyses, videos and scripts.

A/B 11-29 (desktop, main 9830e73e vs eb182eb0 = that main + this PR, combat_spike 10 runs each, alternating): the ~70 Mover reconcile
burst happens on main too (A 3/10, B 2/10), PASS 4/10 on both; every first PIE after an editor start fails on combat/asc reconciles on both.
Not this PR: a separate diagnosis on main. B: tests 46/46, abilities and forced_rollback CMP 6/6, capture at ~100 fps with the 60 Hz sim:
0 frozen of 176, 0 backwards. Results: desktop `_scratch\render-interp\AB_main_vs_71.txt`.

ESITO: PASS posa e oggetti interpolati a ogni frame (0 % frame fermi a ~100 fps); la raffica di riconciliazioni Mover in combat_spike c'e' anche su main
SUBAGENTI: 0
COSTO: ~30 $ | ~3 h desktop/portatile | 0
