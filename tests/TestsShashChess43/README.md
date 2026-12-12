# ShashChess 43: test data

This folder holds all the positions, games and results behind the release notes of ShashChess 43:
- the tests of our server, a machine with two Intel Xeon 6972P processors (192 cores) and 1.5 TB of memory made available by **Intel Italia**;
- the runs of **Peter Martan** on his own machine, published with his permission.

## Engines

ShashChess 43 was chosen among a few candidate builds. The files keep the names the builds had during the tests.

| Name in the files | What it is |
|---|---|
| `ShashChess43-dev-S`, `SC43S-4T`, `ShashChess43devS-MPV3-4T` | **ShashChess 43** as released. The release adds the experience fixes, which are off in all these tests. |
| `SC43R`, `ShashChess43devR`, `ShashChess43devR-MPV3` (one thread) | **ShashChess 43 with one thread**: with one or two threads the release and this build search the same. |
| `ShashChess43-dev-R`, `SC43R-4T`, `ShashChess43devR-MPV3-4T` | candidate R: the static analysis of the root on every helper thread, and null move without the sacrifice flag |
| `ShashChess43-dev-N`, `SC43N-4T`, `ShashChess43devN-MPV3-4T` | candidate N: the static analysis of the root on every helper thread |
| `ShashChess43devO-MPV3-4T`, `ShashChess43devP-MPV3-4T` | candidates O and P: the static analysis on every thread, or on every helper only with a pawn on its 6th or 7th rank |
| `ShashChess43-dev-I`, `SC43-4T`, `SC43`, `ShashChess43devI` | 43 with the helper threads arranged as in 42.3 ("old threads"). In `match/ShashChess43-dev-I_vs_Stockfish19.pgn` it is called `ShashChess43`. |
| `ShashChess42.3`, `SC42.3`, `SC42.3-4T` | ShashChess 42.3 |
| `Stockfish19`, `Stockfish 19`, `SF19-4T` | Stockfish 19 |

Suffixes:
- `-4T`: 4 threads (no suffix: one thread);
- `-bis` or `-R2`: a second, identical run of the same engine;
- `-MPV3`: MultiPV 3.

Peter's files also contain other engines from his earlier tests.

## Positions (`positions/`)

| File | Positions | Source |
|---|---|---|
| [`nuggets130.epd`](positions/nuggets130.epd) | 130 opening positions of the matches | selected on the same Intel Italia server, for a research paper submitted to the ICGA Journal |
| [`../Tests2026/325.epd`](../Tests2026/325.epd) | 325 hard positions | Peter Martan (the file already in the repository) |
| [`2048.epd`](positions/2048.epd) | 2048 positions, with MEA points (`c0`) | Peter Martan |
| [`4096.csv`](positions/4096.csv), [`506.csv`](positions/506.csv) | 4096 and 506 positions | Peter Martan, taken from his rater files |

- **The Nuggets** are unbalanced positions: the favoured side's Pwin, W + D/2 in Stockfish's WDL model, is between 0.69 and 0.82 (`Pwin` in the file; `DeltaWDL` is the difference in Pwin between the best and the second-best move). Each one was played four times with both colours, so every match has 1040 games.
- **The two CSV files:**
  - the solutions are in UCI notation, as in Peter's rater: `bm_uci`, `am_uci`, and `c0_uci` with the MEA points of each move;
  - a position without `c0` gives 10 points for a `bm` move.

## Our server: suites (`epd/`)

The tests ran with [chess-analysis-tool](https://github.com/amchess/chess-analysis-tool):
- 60 s per position, 256 MB of hash per thread;
- one position per engine instance, 184 threads busy at a time;
- a position counts as solved when the engine's final move is one of the moves given in the EPD.

| Folder | Threads | Engines |
|---|---|---|
| [`epd/325_4threads_60s`](epd/325_4threads_60s) | 4 | 43 (two runs), candidates N and R, the old threads, 42.3 and Stockfish 19. For reference also 42.3, 43-dev-I and Stockfish 19 with one thread. |
| [`epd/325_1thread_60s`](epd/325_1thread_60s) | 1 | 43 (two runs), 43-dev-I (two runs), 42.3 and Stockfish 19 |
| [`epd/2048_1thread_60s`](epd/2048_1thread_60s) | 1 | 43 (two runs), 43-dev-I (two runs), 42.3 and Stockfish 19 |

Each folder contains:
- `text_report.txt`: every position with the move of every engine;
- `solved.csv`: one row per position with 1 for solved and 0 for not solved, and a column for a pawn on its 6th or 7th rank, where the 4-thread gain comes from;
- `overview_dashboard.html` and the `dashboard_*.html` pages: interactive views of the same data;
- `engine_comparison.json`: the pairwise comparisons of the tool.

| Suite, 60 s | 43 | 43 with old threads | 42.3 | Stockfish 19 |
|---|---|---|---|---|
| 325, 1 thread | 197 and 199 | 200 and 199 | 211 | 179 |
| 325, 4 threads | 222 and 222 | 207 and 207 | 212 | 198 |
| 2048, 1 thread | 1930 and 1926 | 1913 and 1906 | 1918 | 1910 |

## Our server: matches (`match/`)

All six matches used the same settings:
- cutechess-cli 1.5.1, 25'+10", 4 threads and 2 GB of hash per engine, 47 games at a time;
- Syzygy tablebases for both engines, and tablebase adjudication with up to 6 pieces;
- adjudication of a draw after move 40, when both engines evaluate the position within ±0.10 for 10 moves;
- adjudication of a loss after 5 moves with evaluations beyond ±10.00;
- at most 200 moves per game.

For each match there are the PGN of the 1040 games and the cutechess log. [`match/nuggets_results.csv`](match/nuggets_results.csv) gives, for every Nugget, the points ShashChess scored out of 8 in each match.

| Match | ShashChess wins | Losses | Draws | Points | Elo, 95% interval (pentanomial) | p |
|---|---|---|---|---|---|---|
| [43 (dev-S) vs Stockfish 19](match/ShashChess43-dev-S_vs_Stockfish19.pgn) | 260 | 250 | 530 | 525 | +3.3 [−4.7; +11.4] | 0.42 |
| [dev-R vs Stockfish 19](match/ShashChess43-dev-R_vs_Stockfish19.pgn) | 231 | 249 | 560 | 511 | −6.0 [−14.1; +2.1] | 0.14 |
| [dev-N vs Stockfish 19](match/ShashChess43-dev-N_vs_Stockfish19.pgn) | 236 | 250 | 554 | 513 | −4.7 [−12.4; +3.0] | 0.23 |
| [dev-I vs Stockfish 19](match/ShashChess43-dev-I_vs_Stockfish19.pgn) | 244 | 245 | 551 | 519.5 | −0.3 [−8.0; +7.3] | 0.93 |
| [dev-N vs 42.3](match/ShashChess43-dev-N_vs_ShashChess42.3.pgn) | 247 | 241 | 552 | 523 | +2.0 [−5.9; +9.9] | 0.62 |
| [dev-I vs 42.3](match/ShashChess43-dev-I_vs_ShashChess42.3.pgn) | 249 | 233 | 558 | 528 | +5.3 [−2.6; +13.3] | 0.19 |

The two games with the same Nugget and the same round, one with each colour, form a pair. The interval and p come from the pentanomial model on the 520 pairs. In every match against Stockfish 19 the side that started better never lost.

## Peter Martan's runs (`peter/`)

Each run has the JSON file of Peter's test-suite rater and the table it printed. The JSON keeps, for every engine and position, the history of the engine's best move with the time of each change. The 4096 JSON is zipped because of its size (51 MB).

| Run | Positions | Time | Threads | 43 | 42.3 | Stockfish 19 |
|---|---|---|---|---|---|---|
| [`4096_1s_1thread`](peter/4096_1s_1thread.txt) | 4096 | 1 s | 1 | 2858 | 2800 | 2851 |
| [`506_5s_1thread`](peter/506_5s_1thread.txt) | 506 | 5 s | 1 | 389 (7869 MEA points) | 377 (7174) | 382 (7378) |
| [`325_90s_MultiPV3_1thread`](peter/325_90s_MultiPV3_1thread.txt) | 325 | 90 s, MultiPV 3 | 1 | 258 | 267 | |
| [`325_90s_MultiPV3_4threads`](peter/325_90s_MultiPV3_4threads.txt) | 325 | 90 s, MultiPV 3 | 4 (7 instances, SMT) | 263 | | |

In the 4-thread run, 43 with the old threads solved 248 positions, and candidate N 271 and 261 in two runs. Stockfish 19 is left out of the 325 rows. In the 1-thread run its entry is not marked MultiPV 3, unlike all the other engines, so it may have run with different settings. It was not in the 4-thread run.

**How Peter's tables count a position as solved.** The engine's answer is the last move it held for at least a minimum time before the time limit; moves reported after the limit do not count. The minimum is 0.1 s on the 4096, 0.5 s on the 506 and 10 s on the 325, and with these values the JSON files give exactly the counts of the tables. A position is solved with full points when that move has the highest MEA points of the position.

## Statistics

- **Suites:** exact two-sided binomial test on the positions solved by only one of the two engines. MEA points: permutation test on the per-position differences.
- **Matches:** pentanomial model on the game pairs. Two versions are compared on the same Nuggets with a t-test on the 130 per-Nugget score differences.

## Credits

- **Peter Martan:** the 325, 2048, 4096 and 506 position suites, and his runs.
- **Intel Italia:** the server on which our tests and the selection of the Nuggets ran.
- **The Nuggets:** selected for a research paper submitted to the ICGA Journal.
