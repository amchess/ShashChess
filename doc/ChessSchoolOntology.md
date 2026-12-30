# ShashChess – Ontologia della valutazione e Scuole scacchistiche (`.ont`)

## 1. Idea

ShashChess valuta con una rete NNUE, non con una somma di termini classici. La valutazione è
comunque divisa in due parti.

| Parte | Dove | Cambia? |
|---|---|---|
| **Dettagliata**: la rete NNUE, il codice di `evaluate()`, il codice che *riconosce* i fatti della posizione (avamposto, pedone passato, re arroccato…) | `nnue/`, `evaluate.cpp`, `ontology/ont_features.cpp`, `ontology/ont_context.cpp` | No (si estende solo nel codice) |
| **Generica**: la *conoscenza* applicata sopra la rete (quanto pesano le due uscite della rete, le costanti della formula di `evaluate()`, i concetti scacchistici, i principi delle scuole) | ontologia (`ontology/`) + file `.ont` | Nella lettura di ogni scuola, non nella valutazione |

**Una scuola parla solo nella trace.** I suoi principi, i pesi dei concetti (anche quelli delle
uscite della rete) e i valori dei parametri descrivono come la scuola legge la posizione: compaiono
nella sezione THE SCHOOL'S VIEW della trace e nell'export (`ontology`), ma non entrano nella
valutazione, né in ricerca né nella trace. Il motore valuta e gioca secondo la base e l'avatar.

La parte generica è un'**ontologia** (modello a oggetti):

```
Evaluation
 +- Network                       la rete NNUE
 |   +- NetMaterial     (peso)    uscita PSQT ("materiale e posizionamento")
 |   +- NetPositional   (peso)    uscita dei layer stack ("giudizio posizionale")
 |   +- PlacementFeatures         famiglia di input HalfKAv2_hm   -- measures -> Pieces
 |   +- RelationFeatures          famiglia di input FullThreats   -- measures -> Threats
 |   +- PawnPairFeatures          famiglia di input PP_3Wide      -- measures -> PawnStructure
 +- Blend                         param ComplexityOptimism, ComplexityDamping, MaterialPawnWeight,
 |                                      MaterialDivisor, OptimismWeight, Rule50Divisor
 +- Material, Imbalance, PawnStructure > PassedPawns, Pieces > MinorPieces > Knights, Bishops,
 |  MajorPieces > Rooks, Queens, Mobility, KingSafety, Threats, Space, Winnable
 |                                i concetti scacchistici: gli stessi di Alexander
 +- School                        <- concetti e principi delle scuole (solo nella trace)
```

**Differenze rispetto ad Alexander.**
* I **concetti scacchistici** sono gli stessi di Alexander, con gli stessi identificatori, così come
  il vocabolario delle feature e il linguaggio dei principi: **un file `.ont` è portabile** tra i due
  motori. In ShashChess questi concetti non hanno un termine della valutazione da pesare: il loro
  peso agisce sui principi del loro ramo, cioè sul giudizio della scuola nella trace.
* I **concetti della rete** sono propri di ShashChess. Il peso di `NetMaterial` e `NetPositional`
  è l'enfasi della scuola sulle due uscite della rete: la trace lo riporta, `evaluate()` non lo
  applica. Le tre famiglie di input hanno il valore che l'Explainer NNUE misura nella trace
  (attribuzione di Shapley) e servono alla forma verbale.
* I **parametri** sono le costanti della formula di `evaluate()` (concetto `Blend`), con un
  intervallo di validità (per esempio nessun divisore nullo). Una scuola li descrive (export e
  trace), non li cambia.
* Un parametro dell'altro motore (per esempio `RookOnOpenFile` di Alexander) viene segnalato e
  ignorato; tutto il resto della scuola si carica.
* I punteggi dei principi conviene scriverli in `cp` (suffisso `cp`): le unità interne dei due
  motori differiscono (pedone = 208 in ShashChess).
* I fatti usati dalle feature (mappe d'attacco, anello del re, area di mobilità, pedoni passati)
  sono calcolati dalla posizione con le definizioni classiche (`ont_context.cpp`): in Alexander
  vengono dalla valutazione classica.

### Il modello a oggetti (metamodello)

![Class diagram](ChessSchoolOntologyClassDiagram.svg)

Le classi (in `src/ontology/ontology.h`) descrivono *che cosa può esistere* in un'ontologia; le
istanze (l'ontologia base e le scuole) sono dati, caricati a runtime: per questo un concetto nuovo
non è una sottoclasse C++ ma un oggetto, e una scuola si aggiunge senza ricompilare.

| Classe | Ruolo |
|---|---|
| **School** | Un'ontologia completa: concetti, relazioni, principi, valori dei parametri. Le scuole si stratificano con `extends`. Contiene l'ordine di valutazione dei principi. |
| **Concept** | Un concetto scacchistico. Attributi: peso (% mg/eg, propagato lungo `is_a`), forma verbale, `holds` (la condizione per cui il concetto è *realizzato* per un lato), i suoi Parametri. |
| **Relation** | Legame orientato e tipizzato tra due concetti (`RelationKind`): `is_a` (tassonomia, è il `parent`), `part_of` (composizione), `requires` (precondizione), `favours`, `opposes`, oppure una relazione con nome libero. |
| **Parameter** | Una costante della parte dettagliata posseduta da un concetto, legata direttamente alla variabile C++. `School::ParamSet` registra i valori impostati da una scuola. |
| **Principle** | Regola di produzione *defeasible* (rivedibile): `when` → punteggio × `scale` e frase, con eccezione (`except`), precondizioni (`requires`), relazioni tra principi (`overrides`, `group` + `priority`). |
| **Expr** | Le espressioni (condizioni, scale): un piccolo linguaggio tipizzato. Un riferimento a un fatto porta il **lato** (`us`, `them`, `white`, `black`) e, per i conteggi di case, il **colore** (`ColourComplex`: `all`, `light`, `dark`). |
| **DerivedFact** | Un **fatto derivato**: una parola nuova definita da una scuola (blocco `fact`) come espressione di altri fatti, valutata per un lato. Sta nella parte generica: si aggiunge senza ricompilare. |
| **ColourComplex** | Il complesso di colore a cui si restringe un conteggio di case: `holes(them, light)` conta solo le case chiare di `holes(them)`. |
| **FeatureInfo** | Un fatto della posizione (sensore): nome, tipo (`FeatureType`), intervallo di valori, concetto di cui parla, funzione C++ che lo calcola da `EvalContext`, e se è un conteggio di case (`colourable`: il valore è il numero di case che segna) accetta il colore. È l'unico ponte tra parte generica e parte dettagliata: i fatti derivati si costruiscono sopra di esso. |
| **Firing** / **TraceLog** | L'esito di ogni principio in una posizione (applicato, eccezione, scavalcato, bloccato) e lo stato dei concetti per lato: la materia della verbalizzazione. |

### Una scuola estende, non sovrascrive

Ogni scuola parte da una **copia nuova** dell'ontologia base (anche senza `extends`, che è
implicito) e vi applica, nell'ordine, gli strati della sua catena. L'oggetto della base non viene mai
modificato, e la valutazione resta quella della base con qualunque scuola.

| Una scuola può | Una scuola non può |
|---|---|
| aggiungere concetti, relazioni, principi, fatti derivati | togliere concetti della base |
| specializzare pesi, valori dei parametri, forme verbali dei concetti base (pesi e parametri come descrizione: non cambiano la valutazione) | togliere relazioni della base (`unrelate` è rifiutato) |
| togliere o ridefinire ciò che ha aggiunto lei o una scuola da cui deriva (`disable`, `unrelate`, stesso id), salvo i fatti derivati | cambiare la tassonomia (`parent`) dei concetti base |

Al caricamento un `info string` riassume: concetti, relazioni e parametri della base conservati;
concetti, relazioni e principi aggiunti; pesi, parametri e forme verbali specializzati. Un secondo
`info string` ricorda che la scuola parla solo nella trace.

L'ontologia base contiene già alcune relazioni: `Space favours Mobility`, `Mobility favours Threats`,
`Threats opposes KingSafety`, `PassedPawns part_of PawnStructure` e le tre relazioni `measures` che
legano le famiglie di input della rete ai concetti scacchistici.

L'**ontologia base** è il motore originale: nessun principio, tutti i pesi al 100%, tutti i
parametri ai valori originali: `evaluate()` esegue esattamente le operazioni del motore senza
patch, con qualunque scuola, quindi la ricerca e la bench non cambiano.

## 2. Uso

* Opzione UCI **`Chess School`** (stringa, default `base`): `base` oppure il percorso di un file
  `.ont`.
  ```
  setoption name Chess School value examples/Capablanca.ont
  ```
* Comando **`ontology`**: stampa l'ontologia attiva in sintassi `.ont` (con `base` attiva:
  l'ontologia base completa, con tutti i parametri e il vocabolario delle feature; è
  `examples/base.ont`). L'output si può ricaricare così com'è.
* Comando **`eval`** (trace "master", con `UCI_ShowWDL`): con una scuola attiva la trace contiene, subito dopo il *Master's Verdict*,
  la sezione **THE SCHOOL'S VIEW**: l'analisi statica (profondità zero) nelle parole della scuola,
  compresi i concetti realizzati, i principi che si applicano, quelli che non si applicano e perché
  (eccezione, priorità, requisito mancante) e i legami tra i concetti. Poiché l'analisi statica ha
  senso solo in una posizione quiescente, la sezione (come tutta l'analisi statica) viene prodotta
  solo se la posizione lo è (vedi il README, "Quiescence"); nei dettagli tecnici compare il
  blocco `=== CHESS SCHOOL ===` con la tabella dei principi e il loro esito. La forma verbale dei
  concetti della rete usa le due uscite della rete e l'attribuzione alle tre famiglie di input.

Il motore gioca secondo l'**Avatar**: la scuola non cambia la sua valutazione, né con i principi
né con i pesi o i parametri. I pesi di una scuola sono la sua enfasi, che la sezione THE SCHOOL'S
VIEW riporta (EMPHASIS); i suoi parametri compaiono nell'export (`ontology`) e nei dettagli tecnici
della trace.

## 3. Formato del file `.ont`

Testo UTF-8, una direttiva per riga, `#` commento, stringhe tra `"..."`, `\` a fine riga continua
sulla riga successiva. I blocchi `concept` e `principle` terminano con `end`.

### Intestazione
```
school      "Capablanca"
extends     base                 # oppure extends "Scuola-cubana.ont" (relativo al file)
author      "GM ..."
description "..."
verbal_threshold 15              # cp minimi perché un concetto base venga verbalizzato
```
`extends` crea la catena di ereditarietà (`base < scuola cubana < Capablanca < Capablanca 1921`):
il genitore viene applicato per primo, il figlio dichiara solo le differenze. Cicli e catene oltre
16 livelli sono rifiutati. Il file genitore si cerca prima nella cartella del file che lo estende,
poi come è scritto (relativo alla cartella corrente): un file con lo stesso nome altrove non prende
mai il suo posto. Se non si trova, il messaggio dice dove è stato cercato.

### Pesi dei concetti
```
weight NetPositional = 105 100   # percento mg eg (un solo numero: mg = eg); 0..400
weight Pieces        = 105       # vale per Pieces e tutti i suoi figli (prodotto lungo il ramo)
```
I pesi sono l'enfasi della scuola: la sezione THE SCHOOL'S VIEW li riporta, la valutazione non li
applica. Il peso degli altri concetti agisce sui principi del loro ramo, cioè sul giudizio della
scuola; `School` pesa l'intero giudizio dei principi.

### Parametri della formula di `evaluate()`
```
param OptimismWeight = 7000      # base 7675
param Rule50Divisor  = 250       # base 199; intervallo [100, 100000]
```
I sei parametri, con significato, valori base e intervalli, sono in `examples/base.ont`. Un valore
fuori intervallo viene rifiutato con un messaggio. I valori di una scuola la descrivono (export e
dettagli tecnici della trace) e non cambiano la formula.

### Concetti
```
concept Mobility                         # concetto esistente: se ne cambiano gli attributi
  say "{Leader}'s pieces cooperate better ({value} cp)."
end

concept EndgameTechnique parent School   # concetto nuovo (parent di default: School)
  name "Endgame technique"
  doc  "..."
  say  "In the technical phase {Leader} has the clearer path ({value} cp)."
  weight 100 120
end
```
Segnaposto di `say` per i concetti base: `{Leader}`, `{Trailer}`, `{value}` (cp), `{name}`.

Attributi del blocco `concept` per il modello:

```
concept Attack parent School
  holds    king_ring_attackers(us) >= 2   # quando il concetto è realizzato per 'us' (più righe: and)
  requires Development                    # precondizione dei suoi principi (e dei sotto-concetti)
  favours  KingSafety "{Side}'s attack is backed by a safer king."
  opposes  Space                          # (esempio) lavora contro lo spazio dell'avversario
  part_of  Strategy                       # composizione
  relation prepares Initiative "..."      # relazione con nome libero
end
```

`holds none` toglie la condizione ereditata. Senza `holds`, lo stato di un concetto per un lato
viene dal suo termine della valutazione (realizzato se il termine favorisce quel lato di almeno
`verbal_threshold` cp); per `requires` serve un `holds`.

### Relazioni tra concetti (anche fuori dai blocchi)
```
relation PassedPawns favours EndgameTechnique "{Side}'s passed pawns are the trump of the technical phase."
unrelate PassedPawns favours EndgameTechnique      # in una scuola figlia: toglie la relazione
```
Segnaposto: `{Side}`, `{Them}`, `{A}` (sorgente), `{B}` (destinazione). Significato nella trace
(sezione CONNECTIONS BETWEEN THE CONCEPTS), per ogni lato:

| Relazione | Quando viene detta |
|---|---|
| `A favours B` | A e B sono realizzati per lo stesso lato |
| `A opposes B` | A è realizzato per un lato e B per l'altro |
| `A requires B` | A è realizzato ma B no (e nella valutazione i principi di A sono bloccati) |
| `part_of`, altre | se hanno una frase, quando A e B sono realizzati per lo stesso lato |

### Principi
```
principle CAPA-004
  name    "Rook on the seventh rank"
  concept Rooks                          # concetto (base o nuovo) a cui appartiene
  when    rooks_on_seventh(us) >= 1      # condizione; più righe 'when' = AND
  scale   rooks_on_seventh(us)           # moltiplicatore intero (facoltativo, default 1)
  score   20cp 35cp                      # mg eg in cp (portabile), o in unità interne senza 'cp'
  where   rooks_on_seventh(us)           # case per {where} (default: prima feature usata);
                                         # anche con il colore: holes(them, light)
  say     "{Side} controls the seventh rank ({where})."
  source  "Capablanca - Tartakower, New York 1924"
end
disable CAPA-013                         # in una scuola figlia: rimuove un principio ereditato
```

Relazioni tra principi (la conoscenza è *rivedibile*: un principio vale salvo eccezioni o principi
più forti):

```
principle CAPA-002
  ...
  except    knight_outposts(them) >= 1   # eccezione (più righe: or)
end
principle CAPA-007
  group     KingInEndgame                # alternative: vale solo la più forte che si applica
  priority  2                            # (a parità di priorità, la prima definita)
end
principle CAPA-016
  overrides CAPA-009                     # quando si applica, sospende CAPA-009
end
principle CAPA-017
  requires  CAPA-005                     # si applica solo se si applica CAPA-005 (stesso lato)
end                                      # 'requires' accetta anche un concetto con 'holds'
```

Per ogni lato, un principio è valutato così:
1. se `when` è falsa il principio non è pertinente (non compare nella trace);
2. **bloccato** se manca un requisito: un concetto richiesto (dal principio, dal suo concetto o
   dagli antenati del suo concetto, transitivamente) che non è realizzato, o un principio richiesto
   che non si è applicato;
3. **eccezione** se `except` è vera;
4. **scavalcato** se si è applicato un principio che lo sovrascrive (`overrides` o gruppo);
5. altrimenti **applicato**: vale `score × scale` (se la scala è 0 non conta), il giudizio della
   scuola che la trace riporta.

L'ordine di valutazione è calcolato al caricamento (prima ciò da cui un principio dipende); i
principi coinvolti in un ciclo di `requires`/`overrides`/gruppi vengono esclusi con un messaggio.
Una ridefinizione (stesso id) sostituisce *tutto* il principio, gruppo e priorità compresi.
Il principio viene valutato **per entrambi i colori** (`us` = lato valutato, `them` = avversario):
il giudizio netto della scuola è Bianco − Nero. Un principio con lo stesso id di uno ereditato lo
sostituisce. Il punteggio è moltiplicato per i pesi dei concetti del suo ramo (escluso `School`,
che pesa l'intero giudizio).

Segnaposto di `say` per i principi: `{Side}`, `{Them}`, `{value}` (cp del principio per quel
lato), `{where}`, `{scale}`, `{name}`.

`score` con suffisso `cp`: conversione nella scala della trace per un materiale tipico (58 punti);
è approssimata perché la normalizzazione dei cp dipende dal materiale sulla scacchiera.

### Fatti derivati
Una scuola può definire **parole nuove** del linguaggio, come espressioni dei fatti esistenti:
```
fact weight_light
  name    "Weight on the light squares"
  concept Bishops                        # concetto di cui parla (default School)
  type    count                          # flag, count, distance, rank, phase, ply, points
  range   0 12                           # facoltativo: abilita il controllo dei confronti
  doc     "knights and queens act on both colours, bishops only on their own"
  value   knights(us) + queens(us) + bishops(us, light)
end
fact own_holes
  value   if(weight_light(us) - weight_light(them) > 0, holes(them, light), holes(them, dark))
end
```
Un fatto derivato si usa come una feature: `weight_light(us)`, `own_holes(them)`. È valutato per
un lato: nel suo `value`, `us` e `them` sono relativi a quel lato. Regole:
* può usare le feature del vocabolario e i fatti derivati **definiti prima** (nello stesso file o
  negli strati ereditati): niente cicli;
* il nome non può essere quello di una feature del vocabolario, di una funzione o di una parola
  riservata;
* una scuola **non ridefinisce** un fatto che eredita: ne definisce uno con un altro nome (i
  principi ereditati continuano a significare ciò che significavano);
* il colore sta dentro la definizione (`bishops(us, light)`), non nel riferimento;
* `where` vuole una feature con case: un fatto derivato non ha case da mostrare;
* al massimo 64 fatti derivati per scuola; l'export (`ontology`) li riporta prima dei concetti,
  perché un concetto può usarli nel suo `holds`: per questo il `concept` di un fatto può essere
  definito anche più avanti nello stesso file.

### Espressioni
* Numeri interi, `true`, `false`.
* Colore: i conteggi di case (segnati con `*` nell'export del vocabolario) accettano dopo il lato
  un colore, `light`, `dark` o `all`: `holes(them, light)`, `bishops(us, dark)`; anche in `where`.
* Fatti derivati: `nome(lato)` come le feature (vedi sopra).
* Feature: `nome(lato)` con lato `us` (default), `them`, `white`, `black`; le feature globali non
  hanno argomento (`phase`, `open_files`, …).
* Operatori: `+ - * / %`, `< <= > >= == !=` (anche `=`), `and or not` (anche `&& || !`),
  parentesi.
* Funzioni: `min(a,b)`, `max(a,b)`, `abs(a)`, `clamp(x,lo,hi)`, `if(c,a,b)`.
* `phase` va da 128 (mediogioco pieno) a 0 (finale puro).

Il vocabolario completo (78 feature: materiale, struttura pedonale, pezzi, re, attività, colore,
minacce) è in fondo a `examples/base.ont` e nel codice `ontology/ont_features.cpp`. Ogni feature ha
un **tipo** (flag, count, distance, rank, phase, ply, points), un **intervallo**, l'indicazione se è un
conteggio di case (e quindi accetta il colore) e il **concetto** di
cui parla (nell'export: `# indicators:` per ogni concetto, `# about:` per ogni principio). Il
confronto di una feature con una costante viene controllato sul suo intervallo: per esempio
`bishop_pair(us) >= 2` (un flag) produce l'avviso *never true*. Le feature con il lato leggono la
posizione dal punto di vista di quel lato: `small_centre(us)` è il pedone e4 contro d6 per il Bianco
e il pedone e5 contro d3 per il Nero, così una regola scritta per un colore vale anche a colori
invertiti.

### Errori
Ogni errore viene segnalato come `info string Chess School: file:riga: messaggio` e la direttiva
o il principio difettoso viene saltato; se un file della catena non si apre (o c'è un ciclo) si
torna all'ontologia base.

## 4. Dal GM al file: flusso di lavoro

1. **Il GM enuncia il principio** a parole, con le partite da cui lo ricava.
   *«Con pedoni su entrambe le ali, nel finale l'alfiere vale più del cavallo.»*
2. **Si individuano i fatti** nel vocabolario: `bishops`, `knights`, `pawns_both_flanks`, `phase`.
   Se manca un fatto, lo si aggiunge come feature in `ont_features.cpp` (parte dettagliata, una
   funzione di poche righe) e diventa disponibile a tutte le scuole.
3. **Si scrive il blocco** `principle` con condizione, punteggio iniziale prudente e la frase nel
   linguaggio del GM; `source` registra le partite di riferimento.
4. **Si verifica** con `eval` sulle posizioni delle partite: la sezione THE SCHOOL'S VIEW deve dire
   quello che direbbe il GM; la tabella tecnica mostra valore e case.
5. **Si tara** il punteggio sulle scelte di mossa dei maestri (come per la scuola meta-cubana),
   senza toccare il codice: è il giudizio della scuola nella trace, non cambia il gioco del motore.

Per un centinaio di principi conviene un file per scuola con un concetto per capitolo
(`Development`, `EndgameTechnique`, …) e id stabili (`CAPA-001` … `CAPA-100`).

## 5. Note tecniche

* La ricerca non calcola i principi: una scuola non costa nulla in velocità, e la bench, la
  ricerca e le mosse sono identiche con qualunque scuola. Le costanti della formula sono variabili
  globali.
* Nella trace i fatti delle feature (mappe d'attacco, pedoni passati…) si calcolano dalla
  posizione, con le definizioni classiche, e poi le sole feature usate.
* Cambiare scuola durante una ricerca non è previsto; le scuole caricate restano in memoria, quindi
  un thread non legge mai memoria liberata.
* La trace semplice (senza `UCI_ShowWDL`) mantiene il formato di Stockfish: niente quiescenza né
  vista della scuola, e i valori sono quelli del motore.
