# Tests Results

## ShashChess 43 vs Stockfish 19

All the tests below ran on a server with two Intel Xeon 6972P processors (192 cores), made available by **Intel Italia**, except the runs of Peter Martan on his own machine. Every position, game and result can be downloaded, Peter's runs included: see [Downloads](#downloads).

### 1. Hard Positions Aptitude Test
* **Test Suite:** [325 Hard Positions](https://github.com/amchess/ShashChess/blob/master/tests/Tests2026/325.epd) (courtesy of Peter Martan)
* **Time Control:** 1 minute per position, with [chess-analysis-tool](https://github.com/amchess/chess-analysis-tool)
* **Goal:** Measure the engine's ability to find "hard" moves without aggressive pruning in complex scenarios (tactical & positional).

| Engine | 1 thread | 4 threads |
| :--- | :---: | :---: |
| **ShashChess 43** | **197 and 199** (two runs) | **222 and 222** (two runs) |
| ShashChess 42.3 | 211 | 212 |
| Stockfish 19 | 179 | 198 |

With 4 threads ShashChess 43 solved 24 positions more than Stockfish 19 in each of its two runs (p = 0.001). With one thread it solved 18 and 20 more (p = 0.03 and 0.02).

ShashChess 43 also gains more than any other engine from the extra threads. Going from 1 to 4 threads, 43 solved 25 positions more, Stockfish 19 19 more and 42.3 one more. This comes from the new use of the helper threads: when a pawn is on its 6th or 7th rank, every helper receives the static analysis of the root.

**On other suites** (all compiled by Peter Martan, one thread):

| Suite | Time per position | Run by | ShashChess 43 | Stockfish 19 |
| :--- | :---: | :---: | :---: | :---: |
| [4096 positions](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/positions/4096.csv) | 1 s | Peter Martan | 2858 | 2851 |
| [506 positions](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/positions/506.csv) | 5 s | Peter Martan | 389 (7869 MEA points) | 382 (7378 MEA points) |
| [2048 positions](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/positions/2048.epd) | 60 s | our server | 1930 and 1926 | 1910 |

### 📊 Detailed Analytical Dashboards
The 325 positions with 4 threads, interactive:

* [📈 **ShashChess 43 Analysis Dashboard**](https://amchess.github.io/ShashChess/webpages/43/dashboard_ShashChess43.html)

* [🐟 **Stockfish 19 Baseline Dashboard**](https://amchess.github.io/ShashChess/webpages/43/dashboard_Stockfish19.html)

* [🐟 **Overview**](https://amchess.github.io/ShashChess/webpages/43/overview_dashboard.html)

* [Text report, 4 threads](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/epd/325_4threads_60s/text_report.txt) · [Text report, 1 thread](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/epd/325_1thread_60s/text_report.txt)

---

### 2. Match Play Results
* **Openings:** [130 Nuggets](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/positions/nuggets130.epd), selected on the same server for a research paper submitted to the ICGA Journal. These are unbalanced positions where the favoured side's Pwin (W + D/2 in Stockfish's WDL model) is between 0.69 and 0.82. Each one was played four times with both colours.
* **Games Played:** 1040
* **Time Control:** 25 minutes + 10 seconds increment, 4 threads and 2 GB of hash per engine

| Match | Wins | Losses | Draws | Elo (95% interval) |
| :--- | :---: | :---: | :---: | :---: |
| **ShashChess 43 vs Stockfish 19** | **260** | **250** | **530** | **+3.3 [−4.7; +11.4]** |

* [Games (PGN)](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/match/ShashChess43-dev-S_vs_Stockfish19.pgn): in the file ShashChess 43 is called `ShashChess43-dev-S`, the name of its last test build.
* [All the matches and the results for each Nugget](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/README.md#matches-match)

In every game the side that started better either won or drew, so the match measures how often each engine converts its advantage. ShashChess 43 converted 260 times and Stockfish 19 250.

> **Conclusion:** At non-ultra-rapid time controls, ShashChess 43 finds the solution of more hard positions than Stockfish 19. It is level at 1 second per position, slightly ahead at 5 seconds, and clearly ahead at 1 minute: 24 positions more with 4 threads, p = 0.001. In games at 25'+10" it won more games than it lost against Stockfish 19, 260 to 250. That is +3.3 Elo: level with Stockfish 19 within the margin of error of 1040 games.

### Downloads
Everything is in [tests/TestsShashChess43](https://github.com/amchess/ShashChess/tree/master/tests/TestsShashChess43), described in its [README](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess43/README.md):
* the 130 Nuggets, and the 2048, 4096 and 506 position suites (the 325 is [already in the repository](https://github.com/amchess/ShashChess/blob/master/tests/Tests2026/325.epd));
* the 1040 games of each match, with the cutechess logs;
* the per-position results of our suites, as text, CSV and dashboards;
* Peter Martan's runs: the files of his test-suite rater and its tables.

### Thanks
* **Peter Martan** for the test suites and his runs, published here with his permission.
* **Intel Italia** for the server on which these tests, and the selection of the Nuggets, ran.

---

## ShashChess 42 vs Stockfish 19

### 1. Hard Positions Aptitude Test (Complexity Benchmark)
* **Test Suite:** [325 Hard Positions](tests/Tests2026/325.epd) (courtesy of Peter Martan)
* **Time Control:** 1 Minute per position
* **Goal:** Measure the engine's ability to find "hard" moves without aggressive pruning in complex scenarios (tactical & positional).

| Engine | Solved Positions | Success Rate |
| :--- | :---: | :---: |
| **ShashChess 42** | **199** | **61.2%** |
| Stockfish 19 | 179 | 55.1% |


#### 📊 Detailed Analytical Dashboards
For a granular analysis of each engine's performance on this suite, view the interactive reports:

* [📈 **ShashChess 42 Analysis Dashboard**](https://amchess.github.io/ShashChess/webpages/dashboard_ShashChess42.html)

* [🐟 **Stockfish 19 Baseline Dashboard**](https://amchess.github.io/ShashChess/webpages/dashboard_Stockfish19.html)

* [🐟 **Overview**](https://amchess.github.io/ShashChess/webpages/overview_dashboard.html)

* [Text report](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess42/epd/text_report.txt)

---

### 2. Match Play Results (Strategic Strength)
* **Opening Book:** [50 Selected Nuggets](tests/Tests2026/matches2026/Tests2026.pgn) (courtesy of Afro Ambanelli)
* **Games Played:** 300
* **Time Control:** 25 Minutes + 10 Seconds increment (Classical)

* [Match](https://github.com/amchess/ShashChess/blob/master/tests/TestsShashChess42/match/match.txt)

> **Conclusion:** In a direct confrontation at human tournament time controls, ShashChess 41 defeated Stockfish 18, demonstrating that the "Nugget" optimization strategy yields stronger play in balanced and strategic positions.
