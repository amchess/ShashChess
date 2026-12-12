# Dati dei test di ShashChess 43: dove va ogni cosa

Questo file è solo per te: non va nel repository.

## Nel repository, sul branch master

GitHub Pages pubblica dal master, e la pagina del wiki punta ai file sul master.

| Cartella del pacchetto | Dove va | Che cosa contiene |
|---|---|---|
| `tests/TestsShashChess43/` | `tests/TestsShashChess43/` | posizioni, partite, risultati delle suite, prove di Peter, un README in inglese |
| `webpages/43/` | `webpages/43/` | i tre dashboard per GitHub Pages: 43, Stockfish 19 e la panoramica |

**Il contenuto di `tests/TestsShashChess43/`:**
- **`positions/`:** le 130 pepite e le suite di Peter da 2048 (EPD), 4096 e 506 posizioni. La 4096 e la 506 sono in CSV, prese dai suoi file JSON, con le mosse in notazione UCI. Se Peter ti manda gli EPD originali, possono sostituire i CSV. La 325 non serve: è già in `tests/Tests2026/325.epd`, identica a quella usata nelle prove.
- **`epd/`:** i risultati del server sulla 325 a 1 e 4 thread e sulla 2048 a 1 thread, cioè report, CSV e dashboard.
- **`match/`:** i PGN e i log dei 6 match, più i punti per ogni pepita.
- **`peter/`:** le sue quattro prove, ciascuna con il JSON del suo rater e la tabella. Il JSON della 4096 è compresso perché pesa 51 MB.

**Il README spiega i nomi dei motori nei file:**
- `SC43S-4T`, `ShashChess43-dev-S` e `ShashChess43devS-MPV3-4T` sono la 43;
- `SC43R` e `ShashChess43devR` sono la 43 a un thread;
- le altre sigle sono le varianti provate.

Il README spiega anche come si ottengono i conteggi di Peter dai JSON. Li ho verificati: con il tempo minimo di stabilità che usa lui, cioè 0,1 s, 0,5 s e 10 s, tornano esattamente.

**Il server non compare.** Nei PGN ho sostituito il nome del server nel campo `Site` con "Intel Italia test server". Il nome del server e i percorsi non compaiono in nessun file del pacchetto.

## Nel wiki

`wiki/Tests-Results.md` sostituisce la pagina [Tests Results](https://github.com/amchess/ShashChess/wiki/Tests-Results). In cima c'è la nuova sezione su ShashChess 43, con i link ai file e ai dashboard. Sotto c'è la sezione di ShashChess 42, invariata a parte i livelli dei titoli. I link funzionano dopo il push dei file sul master, e le pagine di GitHub Pages possono comparire qualche minuto dopo.

## Le pepite

Nel README, nel wiki e nelle note di rilascio le pepite risultano selezionate sulla macchina di Intel Italia per un paper sottoposto all'ICGA Journal. Non ho messo titolo né autori, perché il paper non è ancora pubblicato. Quando esce, basta aggiungere il riferimento in quelle tre righe.
