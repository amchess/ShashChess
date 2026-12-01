# ShashChess 43

## Shashin zones searched as intended

ShashChess 43 corrects how the Shashin zone of the root position is turned into search rules. The evaluation, the zone classifier, the UCI options and MCTS are as in 42.3.

- **Each side with its own style.** Shashin's styles belong to a side: the side that is better plays as Tal, the side that is worse as Petrosian. Up to 42.3 the zone of the root, computed for the side to move at the root, was used at every node of the tree, also where the opponent is to move. In 43 those nodes use the opponent's own view: the mirror image of the zone (Tal ↔ Petrosian, Capablanca-Tal ↔ Capablanca-Petrosian), with the two kings swapped in the king-safety flags.
- **Capablanca-Tal keeps its own type.** In this zone (win probability 51–75) none of the Capablanca, Tal or Petrosian rules apply, i.e. the search is the Stockfish one. In 42.3 the zone was always searched as Capablanca: the depth ratio used to remap it divided by the depth of the previous iteration, so from the second iteration on it was at least 1.
- **Total chaos keeps its own type** (the Stockfish search). In 42.3, for the same reason, it was always searched as Low Petrosian.
- **Capablanca-Petrosian is still searched as Low Petrosian**, as in 42.3. Keeping its own type was tested too and solved fewer positions on all three suites below: in this zone (win probability 25–49) the defensive rules help.
- **Quiescence search.** When a capture is pruned by SEE, the best value of the node can now only rise, as in Stockfish. In 42.3, in the tactical cases (High Tal, the reactive zones Capablanca-Petrosian and Low Petrosian, or a king in danger outside a strategic position), it was set to min(alpha, futilityBase) and could drop below a value already found, corrupting the bound returned and stored in the hash table.
- **Bench**: 2217347 nodes (42.3: 2443546).

## Test results

Peter Matan tested ShashChess 43 against 42.3 with his test-suite rater on three suites (positions solved with full points).

| Suite | 43 | 42.3 | Difference | p |
|---|---|---|---|---|
| 4096 positions, 1 s | 2866 | 2800 | +66 | 0.03 |
| 506 positions, 5 s | 387 | 377 | +10 | 0.16 |
| 325 positions, 90 s, MultiPV 3 | 262 | 267 | −5 | 0.46 |

p: exact two-sided binomial test on the positions solved by only one of the two engines. On the 506 the MEA points differ more clearly: 7844 against 7174 (permutation test, p = 0.02).

- **The correction of total chaos alone made no measurable difference**: 43-dev, which is 42.3 with that correction only, solved 2793 positions on the 4096 and 376 on the 506.
- **Where the gain on the 4096 comes from.** The correction of Capablanca-Tal alone gave 44 positions (p = 0.02); the opponent view and the quiescence correction added 29 more, neither significant on its own.
- **Games.** In a match against 42.3 at 25'+10" (4 threads and 2 GB of hash per engine), 1040 games from 130 unbalanced opening positions, where the estimated win probability of the favoured side is between 0.69 and 0.82, each played four times with both colours, 43 scored +5.3 Elo [−2.6; +13.2] (pentanomial model, p = 0.19). No game was won by the unfavoured side.

## Thanks

Many thanks to Peter Matan for the test suites and the quick runs.
