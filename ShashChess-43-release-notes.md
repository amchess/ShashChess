# ShashChess 43

## Shashin zones searched as intended

ShashChess 43 corrects how the Shashin zone of the root position is turned into search rules, no longer turns null move off for a sacrifice alone, and gives the static analysis of the root to all the helper threads when a pawn is close to promotion. The evaluation, the zone classifier, the UCI options and MCTS are as in 42.3.

- **Each side with its own style.** Shashin's styles belong to a side: the side that is better plays as Tal, the side that is worse as Petrosian. Up to 42.3 the zone of the root, computed for the side to move at the root, was used at every node of the tree, also where the opponent is to move. In 43 those nodes use the opponent's own view: the mirror image of the zone (Tal ↔ Petrosian, Capablanca-Tal ↔ Capablanca-Petrosian), with the two kings swapped in the king-safety flags.
- **Capablanca-Tal keeps its own type.** In this zone (win probability 51–75) none of the Capablanca, Tal or Petrosian rules apply, i.e. the search is the Stockfish one. In 42.3 the zone was always searched as Capablanca: the depth ratio used to remap it divided by the depth of the previous iteration, so from the second iteration on it was at least 1.
- **Total chaos keeps its own type** (the Stockfish search). In 42.3, for the same reason, it was always searched as Low Petrosian.
- **Capablanca-Petrosian is still searched as Low Petrosian**, as in 42.3. Keeping its own type was tested too and solved fewer positions on all three suites below: in this zone (win probability 25–49) the defensive rules help.
- **Quiescence search.** When a capture is pruned by SEE, the best value of the node can now only rise, as in Stockfish. In 42.3, in the tactical cases (High Tal, the reactive zones Capablanca-Petrosian and Low Petrosian, or a king in danger outside a strategic position), it was set to min(alpha, futilityBase) and could drop below a value already found, corrupting the bound returned and stored in the hash table.
- **Null move: a sacrifice alone no longer turns it off.** When the static analysis of the root finds king danger, a pawn near promotion or a sacrifice, null move is turned off in the whole tree. In game positions the sacrifice alone was the main reason: in the 130 opening positions of our matches it turned off 29.6% of the null moves Stockfish would try. In 43 only king danger and pawns near promotion turn null move off; the other uses of the sacrifice flag (LMR, small ProbCut, singular extensions) stay.
- **The helper threads use the static analysis of the root when a pawn is close to promotion.** The static analysis of the root (sacrifices, pawns near promotion, king danger, fortress, mobility) drives several search rules, null move among them. In 42.3 only one thread received it: the main thread when it searches alone, otherwise the last helper, so with 4 threads three threads out of four searched without it. In 43, when a pawn is on its 6th or 7th rank at the root, every helper thread receives it; otherwise only the last helper does, as in 42.3. The main thread, which drives time management, stays neutral as before. Giving it to every helper in every position solved no more positions and cost depth in games (see the test results). With one or two threads nothing changes; with "MCTS by Shashin" the threads keep the roles they had in 42.3.
- **Bench**: 2452941 nodes (42.3: 2443546).

## Experience

- **A position finds its experience whatever its halfmove clock.** The experience was stored under the transposition-table key, which from 14 halfmoves without a capture or a pawn move changes every 8 halfmoves. So the same position had separate entries for each group of the clock, and Show Experience, the Experience Book and the search only found the group of the current clock; in a repetition cycle the clock grows by 4 a round, so the position moved from group to group. Now the experience uses the plain position key. Entries saved with a clock below 14 are found as before; those saved with a clock of 14 or more are no longer found.
- **Moves that are not legal in the position are ignored.** An experience entry with an illegal move (another position with the same key, or a corrupt entry: a move of the other side was found in a real file) could be the best one. The Experience Book picked it, discarded it and searched instead of playing a book move, and the search used its value as the experience of the position. Now only legal moves are considered, as Show Experience already did.

## Test results

All the positions, games and results are in the repository, in `tests/TestsShashChess43`, with Peter Martan's runs.

p: exact two-sided binomial test on the positions solved by only one of the two engines, unless stated otherwise.

### One thread

Peter Martan tested ShashChess 43 against 42.3 with his test-suite rater on three suites (positions solved with full points), with one thread per engine. With one thread the change to the helper threads does nothing, so these results hold for 43 as released.

| Suite | 43 | 42.3 | Difference | p |
|---|---|---|---|---|
| 4096 positions, 1 s | 2858 | 2800 | +58 | 0.05 |
| 506 positions, 5 s | 389 | 377 | +12 | 0.08 |
| 325 positions, 90 s, MultiPV 3 | 258 | 267 | −9 | 0.15 |

On the 506 the MEA points differ more clearly: 7869 against 7174 (permutation test, p = 0.01), the highest score of all the ShashChess versions in Peter's table.

- **The correction of total chaos alone made no measurable difference**: 43-dev, which is 42.3 with that correction only, solved 2793 positions on the 4096 and 376 on the 506.
- **Where the gain on the 4096 comes from.** The correction of Capablanca-Tal alone gave 44 positions (p = 0.02); the opponent view and the quiescence correction added 29 more, neither significant on its own.
- **The null-move change**, against 43 without it: −8 positions on the 4096, +2 on the 506 (MEA points 7869 against 7844) and −4 on the 325 in Peter's runs, all within noise. On our server, at 60 s with two runs each, it gained 37 positions on a 2048-position suite (p = 0.015) and lost 3 on the 325.

### Four threads

The change to the helper threads matters from three threads up, so it was tested with 4 threads on the 325 positions, the suite with the hardest positions. "Old threads" is 43 with the threads arranged as in 42.3.

| 325 positions, 4 threads | 43 | Old threads | 42.3 | Stockfish 19 |
|---|---|---|---|---|
| Peter Martan, 90 s, MultiPV 3 | 263 | 248 | | |
| Our server, 60 s | 222 and 222 (two runs) | 207 and 207 | 212 | 198 |

- **43 against the old threads**: +15 in Peter's run (p = 0.02), +15 and +15 on the server (p = 0.02 in both runs).
- **The gain comes from the 167 positions with a pawn on its 6th or 7th rank**, where the static analysis turns null move off: all 15 positions in Peter's run, 27 of 30 on the server. On the other 158 positions the two arrangements solve the same. Giving the static analysis to every helper in every position (tested as 43-dev-N) solved no more: 271 and 261 in Peter's runs, 221 and 222 on the server.
- **With the old threads the extra threads hardly helped.** Going from 1 to 4 threads on the server, Stockfish 19 gained 19 positions (179 → 198), 42.3 one (211 → 212) and the old threads 7 (200 → 207). 43 gained 25 (197 → 222).
- **Against Stockfish 19**, with 4 threads on the server, 43 solved 24 positions more (39 against 15, p = 0.001).
- **Noise.** Two identical 4-thread runs differ in about 8–11% of the positions (26 of 325 in Peter's two runs of 43-dev-N, 36 or 37 in each of the server's four pairs of runs), so differences of up to about ±10 solved positions between two single runs are within chance.

### Games

Matches at 25'+10" with 4 threads and 2 GB of hash per engine: 1040 games from 130 unbalanced opening positions, where the estimated win probability of the favoured side (Pwin = W + D/2 in Stockfish's WDL model) is between 0.69 and 0.82, each played four times with both colours (pentanomial model). The 130 positions were selected on the same server for a research paper submitted to the ICGA Journal.

| Opponent | 43 | Static analysis on every helper (43-dev-N) | Old threads |
|---|---|---|---|
| Stockfish 19 | +3.3 Elo [−4.7; +11.4], p = 0.42 | −4.7 Elo [−12.4; +3.0], p = 0.23 | −0.3 Elo [−8.0; +7.3], p = 0.93 |
| 42.3 | | +2.0 Elo [−5.9; +9.9], p = 0.62 | +5.3 Elo [−2.6; +13.3], p = 0.19 |

- **Against Stockfish 19, 43 won more games than it lost**: 260 wins, 250 losses and 530 draws. Statistically this is still a level result.
- **The side that started better never lost**, in any of the matches against Stockfish 19. So the result measures how often each engine converts its advantage: 43 converted 260 times and Stockfish 250. With the static analysis on every helper the count was 236 against 250, with the old threads 244 against 245.
- **Depth.** In the same time, from move 21 to move 60, ShashChess searched 2–3 plies less deep than Stockfish with the static analysis on every helper, 1.5–2 plies with 43 and 1–2 plies with the old threads.
- **Position by position**, 43 against 43-dev-N: +8.0 Elo [−3.7; +19.7], p = 0.18; against the old threads: +3.7 Elo [−7.1; +14.5], p = 0.50.
- **The null-move change in games.** It was played with the static analysis on every helper (43-dev-R): −6.0 Elo [−14.1; +2.1] against Stockfish 19, and −1.3 Elo against 43-dev-N position by position (p = 0.80). It made no measurable difference.
- **What the matches can measure.** None of the differences between the versions is significant: 1040 games cannot measure a few Elo. The choices rest on the suites, on how each change works, and on the direction of the matches.

### Against Stockfish 19, in short

| Test | Time | Threads | 43 | Stockfish 19 | Difference | p |
|---|---|---|---|---|---|---|
| 4096 positions, Peter Martan's runs | 1 s | 1 | 2858 | 2851 | +7 | 0.84 |
| 506 positions, Peter Martan's runs | 5 s | 1 | 389 | 382 | +7 | 0.38 |
| 2048 positions, our server | 60 s | 1 | 1930 and 1926 | 1910 | +20 and +16 | 0.07 and 0.16 |
| 325 positions, our server | 60 s | 1 | 197 and 199 | 179 | +18 and +20 | 0.03 and 0.02 |
| 325 positions, our server | 60 s | 4 | 222 and 222 | 198 | +24 and +24 | 0.001 and 0.001 |
| 1040 games, our server | 25'+10" | 4 | 260 wins, 530 draws | 250 wins | +3.3 Elo [−4.7; +11.4] | 0.42 |

Where 43 has two numbers, they are two runs, each compared with the single run of Stockfish 19. On the 506 the MEA points are 7869 against 7378 (permutation test, p = 0.07).

- **On hard positions 43 is ahead from a few seconds per move.** It is level with Stockfish 19 at 1 s per position. At 5 and 60 s it solves more positions in every test, significantly on the 325: p ≤ 0.03 with one thread and p = 0.001 with 4 threads.
- **In games it is level.** At 25'+10" it won more games than it lost, but the margin is within chance.

## Thanks

Many thanks to Peter Martan for the test suites, the quick runs, the 4-thread runs that brought the thread problem to light and checked the last candidates, and the report on the experience file.

Many thanks to Intel Italia for the machine on which all the tests of our server ran, suites and matches, and on which the opening positions of the matches were selected: a server with two Intel Xeon 6972P processors, 192 cores in all.
