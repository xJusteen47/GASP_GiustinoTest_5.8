# Spazio su C: e archivio Drive (fisso, 2026-12-01/02)

## Fatto
- C: era a 0,3 GB liberi. Dopo il riavvio 25 GB; dopo la pulizia approvata (owner "tutti A") 165 GB.
- Rimossi i worktree già in main `_07vda3`, `_mainca73`, `_wr3uau`, `_k7xp3p`, `_j0kicarry`: prima staccate le junction verso Content con `rmdir` (solo il collegamento), controllato `GASP_Giustino2\Content\Characters` = 2823 file prima e dopo, poi `git worktree remove` senza force.
- Frame PNG delle catture prima del 29/11 e installer AMD vecchi: la cancellazione da Claude è stata bloccata dai permessi due volte; l'owner ha lanciato uno script. I PNG sono spariti (es. `_ue59\Saved\Greybox`: 0 PNG); le cartelle `C:\AMD\AMD_Software_Installer_26.*` vecchie erano ancora lì il 2/12 alle 00:30.
- Nuovo: `Tools/CI/Archivia-Catture.ps1` e `docs/notes/archivio-drive.md` (catture e output ComfyUI vecchi su Google Drive, verifica sul Drive con il connettore prima di cancellare).

## Aperto
- Drive per desktop non è installato sul fisso: serve l'owner (installazione e login Google). Poi `-Fase Archivia`, verifica con il connettore, `-Fase Segna`, `-Fase Pulisci`.
- Il 2/12 le catture grandi (`_ue59` HitboxTune 25 GB, FSk7xp3p 10 GB, GorillaPIE 9 GB, `_o3w0g9` AdsPIE 8 GB) sono ancora troppo recenti per la soglia di 3 giorni: diventano archiviabili dal 3/12.

ESITO: PARZIALE spazio liberato e script di archivio pronti; manca l'installazione di Drive per desktop da parte dell'owner
SUBAGENTI: 0
COSTO: ~4 $ | 0 min desktop | 0
