# Archivio delle catture su Google Drive

Owner, 2026-12-02: le immagini e gli asset transitori vanno sul Google One dell'owner (diversi TB), non sul disco C: del fisso. Il 1° dicembre C: è arrivato a 0,3 GB liberi, quasi tutto per frame PNG delle catture in `Saved/`.

## Cosa va su Drive e cosa resta locale

| Su Drive (`GASP_Archivio`) | Resta sul fisso |
|---|---|
| Cartelle di cattura in `<worktree>\Saved\<Nome>` (frame PNG, mp4, log, jsonl) ferme da almeno 3 giorni e grandi almeno 200 MB | DDC, `Intermediate`, `Binaries`, `Content`, worktree attivi, `_ue59` |
| Output ComfyUI più vecchi di 14 giorni | Input ComfyUI (li usa il thread FlameFury), modelli |
| | File in lavorazione, cartelle di servizio di `Saved` (Logs, Config, Backups, Notes, AnimPipeline...) |

Le catture si scrivono sempre prima in `Saved/` sul disco locale: scrivere migliaia di frame direttamente sul disco di Drive è lento. Si archiviano dopo.

## Come si archivia

Script: `Tools/CI/Archivia-Catture.ps1` (spiegazione completa nella testa dello script).

1. `Archivia-Catture.ps1` mostra cosa è archiviabile e i GB. Non scrive niente.
2. `Archivia-Catture.ps1 -Fase Archivia` crea uno zip per cartella (senza compressione) in `Il mio Drive\GASP_Archivio\catture\<AAAA-MM>\<worktree>__<Nome>.zip` e scrive il manifest in `Unreal Projects\_archivio-drive\manifest.csv`, con una copia su Drive. Non cancella niente.
3. **Verifica sul Drive vero.** Drive per desktop in streaming non dice da solo quando l'upload è finito, quindi il thread controlla ogni zip con il connettore Google Drive (`search_files` con `title = '<nome>.zip'`): deve esistere con la stessa dimensione di `BytesZip` nel manifest. Solo allora: `-Fase Segna -Nomi a.zip,b.zip`.
4. `Archivia-Catture.ps1 -Fase Pulisci -Prova`, poi senza `-Prova`. Cancella solo le sorgenti verificate e ancora identiche a quando sono state archiviate (stessi file, stessi byte). Se il permesso di cancellare è bloccato, il thread passa all'owner il comando da lanciare.

Una cattura che serve di nuovo: si scarica lo zip da Drive e lo si estrae in `Saved/`.

## Installazione (una volta, owner)

Drive per desktop in modalità **streaming** (è quella predefinita per "Il mio Drive"; non scegliere "mirroring", che terrebbe una copia di tutto anche su C:). La cache dei file in attesa di upload sta su C: (`%LOCALAPPDATA%\Google\DriveFS`); se C: torna stretto, in Preferenze di Drive si sposta la cartella della cache su F:.
