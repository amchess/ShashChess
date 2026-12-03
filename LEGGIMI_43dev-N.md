# ShashChess 43-dev-N: i flag della radice su tutti gli helper

Variante della **43** (branch `43`, commit `1178e50`): i file di questa cartella sostituiscono gli omonimi
del branch 43. Non aggiunge opzioni UCI. Il motore si chiama `ShashChess 43-dev-N`; il bench (16 MB, 1
thread) è **2217347** nodi, come la 43.

## Perché

Nella 43, come in 42.3, l'analisi statica della radice la fa un thread solo: l'ultimo helper, o il thread
principale quando è solo. L'analisi guarda re in pericolo, pedoni vicini alla promozione, sacrificio e
fortezza. Da questi flag dipendono il null move spento in tutto l'albero e la futility e il ProbCut "caldi".
Gli altri thread hanno i flag neutri e seguono solo la zona WDL della radice.

Con un thread i flag agiscono quindi su tutta la ricerca, con 4 thread su un quarto, con 16 su un
sedicesimo. Le prove sulle suite fatte finora sono tutte a un thread: non dicono niente dell'analisi con
molti thread.

N dà i flag a tutti gli helper. Il thread principale, che governa il tempo, resta neutro come nella 43,
cioè vicino a Stockfish 19. Gli aggiornamenti della zona durante la ricerca restano all'analista della
radice.

## Quando cambia qualcosa

| Thread | 43 | N |
|---|---|---|
| 1 | il thread principale ha i flag | uguale |
| 2 | l'helper ha i flag, il principale no | uguale |
| 4 | 1 thread su 4 | 3 su 4 |
| n | 1 su n | n − 1 su n |

Con uno o due thread N è la 43, con lo stesso bench e la stessa ricerca. La differenza si vede solo da 3
thread in su.

## Il rischio

Il commento del codice, già in 42.3, spiega perché i flag sono stati dati a un thread solo. Con i flag su
ogni thread, null move e futility di tutto il pool erano guidati dai flag "caldi" della radice, che sono
veri nella maggior parte delle posizioni di partita. Il rischio quindi è nelle partite più che nelle suite.
N tiene fuori il thread principale e rischia meno di O.

## Che cosa ci si aspetta (scritto prima delle prove)

A un thread, nella prova di K, i flag della radice sono risultati neutri sulle posizioni dove agiscono. Non
mi aspetto quindi grandi guadagni neanche con più thread, e non faccio previsioni sul segno.

## Regola di decisione

1. **Suite.** N deve risolvere sulla 325 più della 43 con lo stesso numero di thread, sia nella prova di
   Peter sia in quella del server, con p < 0,05 sulla somma delle due. Altrimenti è scartata, senza match.
2. **Partite.** Se passa, gioca 1040 partite sul server (25'+10", 4 thread) contro 42.3, come la 43. È
   adottata se, posizione per posizione, non risulta peggiore della 43 con p < 0,05.
3. **Se passano sia N sia O** si sceglie N, che tocca meno le partite, a meno che O non risolva sulla 325
   più di N in tutte e due le prove, con p < 0,05 sulla somma.

Se domani la 43 diventa M, la modifica va riportata su M prima delle prove sul server.

## La modifica

In `Worker::start_searching()` (`search.cpp`) la condizione per i flag statici passa da
`if (shashinRootAnalysis)` a `if (shashinRootAnalysis || !is_mainthread())`. Il resto non cambia.

## Come provarla

1. Crea il branch `N` dal branch `43` con questi file.
2. Peter: la 325 a 90" con MultiPV 3 **con più thread**, per esempio 4, insieme a devI con gli stessi thread
   e la stessa hash. Con un thread ripeterebbe la 43. Se può, una seconda passata di devI: con più thread le
   corse variano di più.
3. Server, dopo il match con Stockfish 19 e la prova di M: la suite a 60" con 4 thread (aggiungo a
   `suite43rel.sh` l'opzione per i thread). Con 46 istanze da 4 thread la 325 dovrebbe durare una decina di
   minuti per motore, quindi si possono fare più passate.

## File

| File | Rispetto al branch 43 |
|---|---|
| `src/search.cpp` | flag statici anche agli helper |
| `src/misc.cpp` | nome `43-dev-N` |
| `src/universal.sh`, `src/universal.bat` | eseguibile `ShashChess43-dev-N-universal` |
| `src/benchmark.ps1`, `src/makeModern.bat`, `src/makePopCnt.bat` | nome `43-dev-N` |
