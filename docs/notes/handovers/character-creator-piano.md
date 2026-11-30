# Handover: character creator modulare (2026-11-27 → 2026-11-30)

Thread "Pianificare il character creator modulare", branch `claude/project-thread-1kpy11`. Fase chiusa dall'owner per i
costi il 2026-11-30.

- Documenti:
  - `docs/notes/character-creator-piano.md` (piano a fasi, esito F1, decisioni);
  - `character-creator-f0-contratto.md` (contratto per l'arte e mappa dei tagli);
  - `character-creator-basi-ricerca.md` (basi aperte e licenze);
  - `character-creator-piano-unico.md` (accordo con la pipeline di stile, stato e ordine di ripresa).
- Strumenti: `Tools/CharacterCreator/` (controllo anelli e test, mappa dei tagli).
- Sul fisso:
  - `GASP_Giustino2\Saved\CharacterCreator\{Basi,F1}\`;
  - progetto di prova `CharacterCreatorSpike59`;
  - nella cartella Basi, `parts\` si può cancellare.
- Decisioni owner: 1B, 2A, 3A; Mutable con morph real-time; testa base neutra; piano unico 1B 2A 3A.
- Lezioni:
  - il desktop non ha rete nella shell remota: i file passano dal cloud (git clone, parti da 20 MB);
  - il browser integrato non salva i download, Chrome sì;
  - il lock IN-USO.txt vale anche per i progetti separati.

ESITO: fase chiusa; piano, contratto, prova F1 e controllo anelli fatti; template v0 in attesa del giudizio dell'owner
SUBAGENTI: 1 (ricerca pagine web) + 1 sessione Remote Control sul fisso (prova F1)
COSTO: stima ~25-35 $ (thread + RC F1), non misurato | ~60 min desktop | 0 token review
