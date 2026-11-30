# Character creator: strumenti Blender

Strumenti per il contratto F0 (`docs/notes/character-creator-f0-contratto.md`). Girano in Blender 4.2+ o con `bpy`.

- `controllo_anelli.py`: controlla gli anelli tra i pezzi della testa (posizioni, normali d'angolo, UV, pesi, morph
  locali a zero su anello + raccordo, morph globali uguali, numero di vertici uguale tra varianti, bordi aperti).
  `blender --background pezzi.blend --python controllo_anelli.py -- --tol 0.0001 --band 2 --out report.json`.
  Gli oggetti si chiamano `Zona` o `Zona_Variante`; i morph locali iniziano con il nome della zona.
- `test_controllo_anelli.py`: prova lo script su una testa MPFB2 (CC0) divisa nelle 7 zone, con un errore voluto su
  Naso_B. Dopo il taglio le normali vanno trasferite dalla testa intera (Data Transfer, custom normals), altrimenti il
  controllo segnala giustamente normali diverse sugli anelli.
- `mappa_tagli_mpfb.py`: anteprima della mappa dei tagli sulla testa MPFB2 (percorsi assoluti della prova cloud).
