# Guida rapida: pulizia Claude, setup venerdì e workflow personaggi Mii/UEFN

Questa guida raccoglie tutto quello che ti serve fare a mano (su `claude.ai` e venerdì alle 14:00) senza dover tenere aperta la chat di oggi.

---

## 1. Cosa fare SUBITO oggi su claude.ai (2 minuti)

1. **Togli la spunta blu** `"Continua automaticamente i thread di questo progetto al ripristino dei limiti"` nel progetto attuale: evita che venerdì alle 14:00 il vecchio thread lunghissimo riparta da solo bruciando la quota.
2. **NON cancellare a mano le ~200 memorie:** rinomina il progetto attuale in **`ARCHIVIO - GASP vecchio`** (resta come storico in sola lettura).
3. **Crea 2 Progetti Claude nuovi da zero** (zero memorie vecchie, zero `handoffs/`):
   - **`GASP Codice / UE`**
   - **`GASP Arte / Personaggi`**

---

## 2. Configurazione dei 2 nuovi Progetti (copia & incolla)

### Progetto A: `GASP Codice / UE`
**Project Files da caricare (SOLO questi 3 file dal repo):**
1. `docs/notes/regole-progetto.md`
2. `docs/STATO-ATTUALE.md`
3. `docs/INDICE-PROGETTO.md`

*(Non caricare mai `handoffs/`, vecchie `istruzioni-progetto-*` o artefatti `ARCHIVIO`.)*

**Project Instructions (copia e incolla):**
```text
Rispondi a Giustino (xJusteen47) in italiano, sintetico, con passi numerati quando serve azione manuale.
Fonte unica delle regole: `docs/notes/regole-progetto.md`. Stato vivo: `docs/STATO-ATTUALE.md`. Mappa codice: `docs/INDICE-PROGETTO.md`.
Prima di scrivere codice controlla cosa esiste già nell'indice e nei plugin `GSTN*`.
Regole chiave: simulazione GAS-NPP deterministica e rollback-safe; mai toccare GASP stock né file locali owner (`DA_Locomotion_Default`); push solo su `claude/*`; mai inviare `Plugins/EngineOverrides/`, `Plugins/GASNPP/` o `UE_5.9/` a servizi terzi.
Non salvare in memoria stato temporaneo, file WIP, esperimenti o bug del giorno: la memoria del progetto vive solo nei file del repo (`STATO-ATTUALE.md`).
Se una scelta è reversibile applica la consigliata; per scelte di architettura/design/costi proponi 2-3 opzioni a lettera (1A/1B).
```

### Progetto B: `GASP Arte / Personaggi`
**Project Files:** opzionale una nota breve con i riferimenti stile e percorsi in `C:\DateALive_Arte`.

**Project Instructions (copia e incolla):**
```text
Rispondi a Giustino in italiano, sintetico.
Obiettivo: character creator modulare stile Mii / Mario Kart World / DK Bananza / Zelda OOT remake, compatibile con scheletro UEFN e curve facciali ARKit/MetaHuman.
Giustino disegna su carta (front/profilo/3/4) e non scolpisce in Blender: vietato scolpire o spostare vertici via script Python/ICP alla cieca.
Workflow:
1) Corpo: base mesh UEFN (3-4 profili proporzioni), abiti con Data Transfer pesi.
2) Testa base neutra chiusa (1 sola volta): QRemeshify quad simmetrico + normali morbide, niente buchi per bocca/occhi.
3) Moduli viso Mii-style: occhi/sopracciglia 2D su UV (curve ARKit), naso 3D su socket `nose` con normali copiate al bordo, bocca 3D autonoma (labbra+interno+denti) con 6-8 blendshape ARKit + cutout materiale sulla pelle dietro.
4) Capelli, orecchie, caschi e prop: dai disegni multiview (front/profilo/3/4, ombre morbide, senza solchi disegnati) via Tripo Pro (multiview + segmentazione + quad) o test Unreal Canvas.
Non salvare in memoria file di prova o giri intermedi. Chiudi ogni thread dopo 1 obiettivo (max 6-8 immagini).
```

---

## 3. Cosa fare venerdì alle 14:00 (quando tornano i crediti)

1. **NON riaprire il vecchio thread** su FlameFury/anelli F0: i file `.blend` sono già salvi sul disco (`C:\DateALive_Arte\CharacterCreator\10_Personaggi\FlameFury\03_generato\`).
2. Apri un **thread nuovo** dentro **`GASP Arte / Personaggi`** e incolla questo prompt:
```text
Obiettivo unico di questo thread: preparare la testa base neutra chiusa per il Character Creator stile Mii (UEFN + curve ARKit).
Parti SOLO dal file già su disco `owner_modificato 2` (in `C:\DateALive_Arte\...`).
Non fare script di sculpt o ICP: fai solo una pulizia quad simmetrica (`QRemeshify`) della testa nuda chiusa + normali morbide, poi separa/imposta il socket `nose` per i nasi 3D e prepara lo spazio/materiale cutout per la bocca 3D autonoma.
Mostrami 2 render (fronte + 3/4) prima di procedere con i pezzi modulari.
```

---

## 4. Le 4 regole anti-entropia (per non ritrovarsi mai più con 200 memorie)

1. **Sostituisci, non accumulare:** nei Project Files tieni sempre e solo i 3 file sopra; quando aggiorni una decisione in `STATO-ATTUALE.md`, cancella la riga vecchia invece di lasciarla.
2. **Niente memoria per i WIP:** usa la regola nelle istruzioni sopra; se le memorie di progetto superano comunque **15–20 voci**, fai una pulizia mensile da 2 minuti.
3. **1 Progetto = 1 Dominio:** mai mischiare netcode C++/UE e Blender/Tripo nello stesso progetto Claude.
4. **1 Thread = 1 Obiettivo (max 6–8 immagini):** appena chiudi il checkpoint, chiudi la chat e riparti da un thread pulito con un riassunto di 5–10 righe.

---

## 5. Promemoria tecnico di ciò che è già stato sistemato oggi (2026-12-03)

- **Claude Code MCP (`C:\Users\jacop\.claude.json`, backup `.bak-2026-12-03`):**
  - Globali: solo `rider` e `agent-bridge` (rimossi `agy-bridge` e `uthana`).
  - Scope `C:/DateALive_Arte`: `tripo`, `blender`.
  - Scope `GASP_Giustino2_ue59`: `gstn-anim-mcp`, `cascadeur-plus`.
- **Branch `claude/audit-bp-arch-2026-12-03`:**
  - **M1:** governance/doc (`CLAUDE.md`, `STATO-ATTUALE.md`, `BRIEFING-ANTIGRAVITY.md`, `DOVE-METTO-MANO.md`, `Plugins/README.md` + 2 README, `AGENTS.md` in `GASP_Work_Code`), `TargetAllowList: ["Editor"]` su `GSTNCombatDebug`/`GSTNCapture`, `GSTN_GA_Jump` nascosto dai dropdown BP, `.gitignore` aggiornato.
  - **M2:** `NamedTimelines` + `Play Named Timeline And Wait`, `Play Synced Montage And Wait`, Sync Slots rollback-safe (`Set/Get Move Int/Bool`), `UGSTN_GA_TimelineMove`, validazione editor `NamedTimelines` + unit test.
- **Prossimi blocchi in coda (quando vuoi riprenderli):**
  - **M3:** `UGSTN_EnemyArchetype` + ponte StateTree su `GSTNEnemy`, restyling **Menu GSTN Debug a 3 Tab** (`Playtest` / `Tuning` / `All-Legacy`), riordino `L_Test_Hub` a 4 zone/DataLayer.
  - **M4 (con editor su `_ue59`):** spostamento varianti WIP di `Content/GSTN/` in `_Sandbox/`, accorpamento ~45 plugin in ~15–18 plugin multi-modulo e check build Shipping.
