# GSTN Backpack Pickups

> **Merged (decision 2B, 2026-12-04).** This was the plugin `GSTNBackpackPickups`; its module `GSTNBackpackPickups` now lives in the plugin [GSTNBackpack](README.md), unchanged (same module name, so `/Script/GSTNBackpackPickups` asset references still resolve). The plugin GSTNBackpack now lists GSTNPickups; the backpack modules themselves still never name it, only this one does.

- **Purpose**: Bridge between GSTNBackpack and GSTNPickups (modularity-and-tags.md §3.7 rule 3): the backpack pickup payload, so a backpack can lie on the ground and be swapped like a support weapon. Enable it only with both plugins; neither of them names the other.
- **Status**: Experimental, a module of GSTNBackpack
- **Modules**: `GSTNBackpackPickups` (Runtime)
- **Module dependencies**: GSTNCombatCore, GSTNBackpackCore, GSTNPickups
- **Tags**: None (uses tags from GSTNBackpack and GSTNPickups)
