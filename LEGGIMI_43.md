# ShashChess 43: pacchetto di rilascio

La 43 è il branch I (commit `2df6d23`) con il nome `43` e due commenti corretti. Il codice è identico a
quello di I: bench **2217347**.

## Come creare la 43

1. Crea il branch `43` da **`master`** (42.3, commit `076bcfc`), non da I.
2. Copia sopra i 13 file di `src/` di questo pacchetto.
3. Aggiungi `ShashChess-43-release-notes.md` nella radice del repository, accanto a
   `ShashChess-42.3-release-notes.md` o al suo posto, se tieni solo le note dell'ultima versione.
4. Compila con `universal.bat` o `universal.sh`. Deve uscire `ShashChess43-universal` con bench 2217347,
   e il comando `uci` deve rispondere `id name ShashChess 43`.
5. Fai il commit, per esempio "ShashChess 43" con "Bench: 2217347" nel messaggio.

## Perché da master e non da I

Nel commit di I una sostituzione globale "42.3" → "43-dev-I" ha toccato anche 19 file fuori da `src`, e
in tutti la sola differenza da 42.3 è quella sostituzione:

- `README.md`: le prove dell'MCTS risultano nelle note di rilascio di "43-dev-I" invece che di 42.3;
- `ShashChess-42.3-release-notes.md`: titolo e riferimenti diventati "43-dev-I", e anche un numero della
  tabella (42.3 posizioni risolte);
- 17 file di dati in `tests/` e `webpages/`: orari dei PGN (`22:45:42.325` → `22:45:43-dev-I25`), il LOS
  in `cutechess.log`, valori nei report e nelle dashboard.

Partendo da master quei file restano come in 42.3. In `src`, invece, tutte le modifiche di I sono volute,
e sono esattamente i 13 file di questo pacchetto.

## Cosa cambia rispetto a I

- **`misc.cpp` e i cinque script di compilazione:** nome `43` al posto di `43-dev-I`. Sono identici a
  quelli di 42.3 con `43` al posto di `42.3`.
- **`shashin/shashin_manager.cpp`:** un commento sul caso Capablanca-Petrosian. Il rapporto di profondità
  vale almeno 1 dalla seconda iterazione, quindi in pratica la zona è Low Petrosian come in 42.3; farle
  tenere il suo tipo (J) è risultato peggiore. Il codice non cambia.
- **`shashin/shashin_manager.h`:** nel commento della vista dell'avversario, "Up to 43-dev-I" diventa "Up
  to 42.3" (I ha la vista dell'avversario), e i bench delle build diagnostiche sono aggiornati.

## Controlli fatti

- **Compilazione:** nessun avviso; bench 2217347; `id name ShashChess 43`.
- **Build diagnostiche:** con `-DSC43C_OFF` il bench è 2665031; aggiungendo `-DSC43I_QS_ASSIGN` è
  2932436, quello di 43-dev-A. Sono i valori scritti nel commento.
- **I file:** i 13 file sono esattamente quelli di `src` che differiscono da 42.3.

## Le p nelle note di rilascio

Sono i confronti diretti con 42.3, calcolati sui JSON di Peter (4096SC20, 506SC22, 325SC27). Coincidono
con i suoi: +66 sul 4096 con p = 0,03, +10 sul 506 con p = 0,16, −5 sulla 325 con p = 0,46. Sul 506 le note
danno anche i punti MEA, 7844 contro 7174, con il suo test di permutazione (p = 0,02).

## Nota sulle note di rilascio di 42.3

Già in master quattro frasi dicono "42.3" dove, dal contesto, dovrebbe esserci "42.2": "Everything else is
as in 42.3", "In 42.3 the main thread always searched with alpha-beta", "against the previous MCTS
(42.3)" e "the search is the same as in 42.3". Sembra il residuo di una sostituzione precedente. Vale la
pena controllare anche il 42.3 nella riga MultiPV 3 della tabella: è un numero di posizioni e potrebbe
essere stato toccato dalla stessa sostituzione. Se vuoi, si correggono nello stesso commit.
