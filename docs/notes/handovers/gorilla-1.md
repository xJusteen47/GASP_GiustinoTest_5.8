# Gorilla 1: primo nemico medio greybox, sul fisso (2026-11-30, branch claude/project-thread-x0lmid, _ue59)

ESITO: OK, compilato e provato in PIE (listen host + 1 client, L_Test_Hub, giro finale Saved/GorillaPIE/20261130_120248). 6 punti su 7 visti,
il 7 (giudizio dell'owner sui video) è da fare. Testata mai uscita nei giri (il cervello sceglie presa o dropkick).
SUBAGENTI: nessuno.
COSTO: un thread Opus, ~2 h; 7 build, 7 giri setup headless, 6 giri PIE.

## Cosa c'è
- Codice (GSTNEnemy): build fix (`Self` è un nome riservato da UHT); tag nativi (`Enemy.State.GuardOpen(.Left/.Right)`,
  `Combat.Part.Effect.ArmLost.Left/Right`: la ini in Config/Tags non veniva letta); il controller cerca il loadout sul pawn (il PlayerState del hub è
  quello dell'engine, senza componente) e lo applica dopo il BeginPlay; lo spawn mette il pawn sul pavimento con la sua capsula vera (prima
  affondava di 144 cm); il cervello ha `MaxTurnRateDegPerSec` (giro lento), `gstn.Enemy.Debug.Freeze` (statua) e logga perché aspetta.
- Contenuti: `Tools/GAS/setup_enemy_gorilla.py` (rieseguibile), numeri in docs/notes/nemico-medio-gorilla.md "Numeri scelti".
- Regole: `Config/DefaultGSTNCombat.ini` DefaultRules = `GSTN_CombatRules_StandardParts` (standard + PartResolve). Senza, le parti non prendono
  danno. Vale per tutto il progetto; per chi non ha parti è identico ad ApplyDamage. **Da confermare per l'owner** (togliere la riga = come prima).
- Prova: `Tools/GASNPPTest/gorilla_pie.py` (driver PIE), `Tools/GASNPPTest/gorilla_clips.ps1` (mp4).

## Risultati del giro finale (results.json)
1. Spawn e camminata: 548 -> 229 cm in ~1,2 s; il player che gli gira intorno lo lascia indietro fino a 48° (giro medio 33°/s; un picco di 444°/s su un
   frame, da guardare nel video 1).
2. Davanti in guardia: ArmL (nessun rimbalzo). Da dietro: Torso. Durante lo swing destro (guardia destra aperta, braccio destro Intangible): Head.
3. Braccio sinistro rotto dopo 6 jab, destro dopo altri 7; sul client il tag ArmLost c'è e il cubo ArmL_Guard/ArmR_Guard è nascosto. Dopo la rottura il
   cervello non sceglie più lo swing del lato (BlockedTags; dopo la rottura nei log escono solo dropkick, presa e lancio). Il binding ha anche
   IgnoreTags ArmLost, non provato a parte (nessun comando forzato contro il cervello).
4. Senza braccia GrabLocked sparisce; il player lo prende e lo lancia (37 m, picco 6 m: troppo, vedi sotto). Il gorilla fa il dropkick.
5. Il gorilla ti afferra (102 frame tenuto) e ti lancia (Grab -> Throw.Forward nel log del cervello).
6. Riconciliazioni con il gorilla che attacca: 0 mismatch, 0 non spiegate (due finestre, report_reconciles).

Video: `C:\Users\jacop\Documents\Unreal Projects\_catture\gorilla-1\` (tempo reale + _050x).

## Aperti
- Il lancio del gorilla senza braccia lo manda a 26-37 m: Ganondorf F-throw sul suo % alto; peso o crescita da regolare in gioco.
- La tabella di penetrazione del set non viene usata dal percorso del colpo (con durezza 1 e banda propria le braccia rimbalzavano): ora durezza 0
  e tabella di default. Da indagare in GSTNParts se serve una tabella per nemico.
- Team: il controller esiste solo sul server, quindi il client vede il gorilla senza team (NoTeam vs team 1 sul server). Con un player senza team
  la relazione è "nemico" in entrambi i casi e le riconciliazioni sono 0, ma un nemico con team andrebbe messo sul pawn.
- `Plugins/GSTNEnemy/Config/Tags/GSTNEnemy.ini` resta come elenco (non letto): cancellarlo era bloccato dai permessi.
