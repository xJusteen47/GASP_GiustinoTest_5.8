# Viewport flicker and PIE lag (2026-11-28, desktop via Remote Control, worktree GASP_Giustino2_3dyy2t)

Branch `claude/project-thread-1xhodw`. Full write-up: `docs/notes/perf-step-audit-2026-11-28.md`; fork patches: `Plugins/GASNPP/PATCHES.md` section 6.

- Flicker: not rendering. Lossless desktop capture had no frame-to-frame change; the 144 Hz HDR monitor turns PIE's ~22 irregular fps into
  brightness flicker (owner confirmed 11-28: HDR is the cause, gone with HDR off). Rendering settings are lighter than stock GASP.
- Lag: game thread, NP fixed step 8.1 ms with 11 pawns and growing ~90 us/s, almost all the ability system copying its sync state.
  Fixed in the fork (in place step, montage-only smoothing, cached synced vars and attribute lists, abilities written in place).
- Result (PIE hub, 11 pawns, foreground): 52 -> 108 fps, p95 25.8 -> 11.8 ms, step 8.1 -> 2.0 ms, no drift; 0.17 -> ~0.15 ms per pawn per step.
- Harness (`L_Test_Combat`, listen 3, fresh PIE per scenario, 0 % and 2 %): abilities, forced_rollback, combat_spike, same as the baseline
  build 25a262a1 (1-2 unexpected History / Different Effects reconciles after combat_spike on both). Dedicated server + 2 clients and
  `server_dash` (PATCHES.md "Verifying") not run.
- `np.MaxFixedStepsPerFrame` added, default 0 (owner rule: sim ticks never change). Builds: every round `Run-Timed -Preset Build` ESITO OK.
- Open: owner to judge the local montage video (`_scratch/flicker/fase6/montaggi_c13b66ea.mp4` on the desktop); next wins listed in the audit §5
  (skip unchanged ability state, Mover BP producers in C++, combat history ring).
- Desktop: the fase-5 harness had saved PlayNumberOfClients=3 in the worktree's local settings; put back to 1 / ListenServer. Worktree back on
  fba327af, rebuilt. Two 4K captures (~1.2 GB) left in `_scratch/flicker/` (delete was not permitted).

ESITO: PASS flicker spiegato (monitor HDR) e lag corretto nel fork: 52 -> 108 fps in PIE, deriva eliminata, harness senza regressioni
SUBAGENTI: 0
COSTO: ~25 $ | ~240 min desktop | 0
