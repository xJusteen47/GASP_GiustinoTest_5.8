# Piano UX Editor & Stabilita (UX-1 -> UX-4)

Data: 2026-12-04 · Riferimenti: [piano-audit-architettura-m1-m5.md](piano-audit-architettura-m1-m5.md).

## UX-1 — Locomotion Details (`UGSTN_LocomotionProfile`) *(FATTO su `claude/ux1-ux2-locomotion-timeline-2026-12-04`)*
- `IDetailCustomization` per `UGSTN_LocomotionProfile` (`BP_Locomotion_*`, `DA_Locomotion_*`).
- **Tab Bar orizzontale** in cima al Details Panel: `Run Stages | Walk & Skid | Jump & Air | Wall | Bindings / Legacy | All`, nascondendo le categorie fuori tab.
- **Tabella riassuntiva compatta** degli stadi attivi (`1..StageCount`: `MaxSpeed`, `Acceleration`, `TurningStrength`, `ReleaseBrake`, `FramesToNextStage`, `AirControlScale`).
- **Nascondere gli slot `Stages[i >= StageCount]`** mantenendo intatti gli `IPropertyHandle` nativi degli stadi attivi (preserva ereditarieta BP e reset gialli).
- **`EditConditionHides`** su `WallSlide`, `WallBrake`, `WallJump` quando `bWallFromProfile == false`.

## UX-2 — Timeline Editor, Hitbox, Gruppi & Hurtbox *(FATTO su `claude/ux1-ux2-locomotion-timeline-2026-12-04`)*
- **`EditConditionHides`** sui campi opzionali di `FGSTN_TimelineTrack_Hitbox` e `FGSTN_HitboxSpec`.
- **Layout `GSTN_TimelineEditor_Layout_v3`:** colonna destra al 32% con soli 2 stack verticali (sopra `Details` 65%, sotto `[Hitboxes | Frame Data]` a tab 35%).
- **`SGSTN_TimelineDetails` a tab:** sostituito lo splitter a 3 sezioni con 3 tab orizzontali (`Track / Group | Hitbox | Key`) + `SWidgetSwitcher` + ricerca (`bAllowSearch = true`).
- **Pulizia tracce `Hurtbox`:** nascosti tutti i campi solo-attacco su Track (`bOverrideStrike`, `StrikeKind`, `HardSurfaceBehaviour`, `SweepDeflection`, `bHasRicochetResponse`, `RicochetResponse`) e `FGSTN_HitboxSpec` (`HitGroup`, `MaxTargetsPerGroup`, `RehitIntervalFrames`, `bSweepBetweenFrames`, `Data`, `RelationshipVariants`, `ReachAxis`, `bScaleExtentWithReach`, `Zone`).
- **Outliner Hitbox:** pulsante **`+ Hitbox`** direttamente nella barra superiore di `SGSTN_HitboxOutliner`.

## UX-3 — Stabilita Presented vs Simulated & Debug Draw *(PROSSIMO BLOCCO)*
- **DepthMarker (`UGSTN_DepthSubjectAdapter_Mover`):** eliminare il fallback brusco a `Simulated` nei singoli frame di cambio stato / rollback / hitstop mantenendo l'ultima posa smoothed valida.
- **Audit lettori posa presentata:** verificare coerenza tra capsula simulata, capsula ridotta/crouch, camera (`GSTN_CameraAnchor`, `GSTN_CameraComponent`), `DepthMarker` e `Presentation`.
- **Debug Draw puliti di default:** impostare a `0` di default `gstn.Launch.Debug.Arrow`, `gstn.Launch.Debug.Zoom`, `gstn.Launch.Debug.Effects`, `gstn.Combat.Debug.HitRing` + pulsante "Spegni tutti i Debug Draw" in `GSTN Debug Options` + test automatico anti-regressione su CVar `*.Debug.*` accese di default.
- **Test di regressione stabilita:** test dedicati per Landing dopo Hitstop prolungato (`UGSTN_FallingMode`), Crouch + DAir / capsule height, CameraAnchor.

## UX-4 — Kit Move-Map & Validazione Hurtbox/PartSet *(DA FARE)*
- **`IDetailCustomization` su `UGSTN_PrimaryKitDefinition`:** tabella riepilogativa "Mappa Mosse" (`Comando | Ground/Air | Ability | Sorgente: Kit/Weapon`) in cima al Details Panel con evidenza di conflitti o slot vuoti.
- **Data Validation coerenza volumi:** validator che verifica `HurtboxSet` presente e coerente con `PartSet` e scala capsula su `BP_*` / `UGSTN_EnemyArchetype`.

## Nota tecnica — Flicker giallo/seppia/HDR intermittente solo in Unreal Editor
- **Osservazione chiave dell'owner:** succede **solo su questo progetto** durante **lag/stutter** (in particolare gli stutter legati al bug di architettura di Mover, poi sparito riducendo gli stutter; mai su Fortnite, mai su GASP standard né sui template default).
- **Meccanismo dello stutter → flicker giallo/seppia:** quando uno stutter fa scendere i frame dell'Editor sotto la soglia VRR/G-Sync (LFC) o fa staccare temporaneamente il Multi-Plane Overlay (MPO) di Windows 11 sulle finestre Slate multiple (inclusa `GSTN Debug Options`), Windows/GPU disattiva e riattiva per 1–2 frame la LUT/profilo colore (**Luce notturna / ACM / gamma HDR**), dando l'effetto esatto di "accendi e spegni di giallore/seppia". Non deve succedere nemmeno quando l'Editor lagga (es. shader compile / asset save).
- **Fix definitivo (anche durante lag/stutter):**
  1. **NVIDIA Control Panel → Gestisci impostazioni 3D → Impostazioni programma → `UnrealEditor.exe`:** imposta **Tecnologia monitor = Aggiornamento fisso** (disattiva G-Sync/VRR sull'editor anche se attivo in finestra).
  2. Windows 11 → *Schermo → Luce notturna* OFF e *Gestisci automaticamente il colore delle app (ACM)* OFF.
  3. Se persiste durante gli stutter: disabilitare Windows MPO (`OverlayTestMode=5` in `HKLM\SOFTWARE\Microsoft\Windows\Dwm`) o `r.HDR.EnableHDROutput=0` in `ConsoleVariables.ini` locale.
- **4 sospetti lato progetto da verificare se si vuole eliminare anche il trigger residuo:**
  1. **Finestra floating `GSTN Debug Options` / `hub_startup.py`** (finestra secondaria con ticker sempre attiva su D3D12/MPO).
  2. **Override rendering in `Config/DefaultEngine.ini` + `GSTN_RenderProfile.cpp`** (`r.DynamicGlobalIlluminationMethod=0`, `r.AutoExposure.ExtendDefaultLuminanceRange=True`, `r.EyeAdaptationQuality=0`).
  3. **`UGSTN_PlaytestCameraModifier`** (`AddCachedPPBlend` / TiltShift).
  4. **Illuminazione `L_Test_Hub` vs `DefaultLevel`.**
