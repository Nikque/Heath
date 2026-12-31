# Heath (formerly newedax): tests and measurements

Tests and measurements done for each version, moved without changes from the former README-NIKQUE.en.md.

For what changed, see the [release notes](../../RELEASE-NOTES.md). "Above" and "below" in the text refer to positions in the former document.

## v4.5.5-heath.26.2

Tests of the fixes to reading and saving games and to the log files, on Windows 11 with a Ryzen 9 9950X and on Linux (x86-64-v3 and v4, GCC 11).

| What was checked | Result |
|---|---|
| 152 regression tests (30 added in this version) | On Windows, 149 passed; the other 3 are for Linux only. On Linux, all passed but the 2 for Windows only or AVX-512 only |
| Reading 25 forms of game files of 5 types (line ends, Ctrl-Z in the middle and at the end) | The same as in the previous release, but for a Ctrl-Z in the middle |
| A book or an evaluation file as the log file | Not written; a warning is printed |
| Loading and saving books with extreme values and damaged books, against the previous release | The same. heath.25 also reads the books saved by this version |
| The book saved after each book command, against the previous release (1 and 4 threads) | The same |
| Search nodes (midgame positions at levels 16 and 18, fforum-20-39, 1 thread) | The same as in heath.26.1 |

---

## v4.5.5-heath.26.1

Tests of what happens when a save fails, and of GGS. Windows 11 on a Ryzen 9 9950X, and Linux (x86-64-v3, GCC 14).

| Checked | Result |
|---|---|
| 122 regression tests (23 new ones, which make writes fail, memory run out, two programs save at the same time and GGS lines arrive in parts) | Passed. On Linux, 121 passed: the other one is for Windows only |
| Tests of learning and analyzing books | Passed |
| 23 files of games and books, written before and after the fixes | The same but for the time of the save |
| Node counts with one thread (midgame at levels 16 and 18, fforum-20-39) | The same as in heath.26 |

## v4.5.5-heath.26

100% reported by a search that is stopped (the main fix of this version):

- 104 positions with 20 to 26 empties (4 positions where a wrong score had been found, and 100 random ones) were stopped during an exact search at level 60. They were stopped by the time limit in 3 ways (`-game-time 1`, `-game-time 3`, `-move-time 1`), and by `stop` during `hint 1` (after 0.05, 0.2 and 0.5 s). The right scores are those of searches without a time limit.

| Version | Threads | Reported as 100% | Wrong score | Result lines that could not be read |
|---|---:|---:|---:|---:|
| v4.5.5-heath.25 | 1 | 199 | 4 | 0 |
| v4.5.5-heath.25 | 4 | 322 | 3 | 44 |
| This version | 1 | 171 | 0 | 0 |
| This version | 4 | 294 | 0 | 0 |

- The same test was run with the PGO executable of this version. It reported 100% 319 times, always with the right score.
- In the 44 lines that could not be read, an extra line about the end of the time was mixed into the result line.
- With the node count as the clock, 3 positions were stopped 304 times at slightly different points (regression case `stoplevel`). v4.5.5-heath.25 gave 1 wrong final result and 2 wrong progress lines. This version gave none.

Search results (one thread, AVX-512 executable, the same evaluation data as v4.5.5-heath.25):

- Exact solves of fforum-20-39: depth, selectivity, score and expected line are the same as in v4.5.5-heath.25 for the 20 positions. The total node count went from 88,844,139 to 88,844,434 (19 positions the same, +295 in one position).
- 60 midgame positions at level 18: depth, selectivity, score and expected line are the same for the 60 positions. The total node count went from 591,024,581 to 591,083,177 (51 positions the same, +0.01% in total).
- The change of the node counts comes only from the fix of the value at depth 4 of positions without a legal move. In a build without that fix, the node counts of the 80 positions were also the same.
- 2,000 positions with 20 to 24 empties were solved exactly with 4 threads (PGO executable). No score was wrong.
- 12 Windows builds (x64, x64-v2, x64-v3, x64-v4, K10, x86, x86-sse, x86-mmx, x86-avx2 and 3 builds with clang) gave the same scores and node counts on fforum-20-39 and on 12 midgame positions (level 16).

Speed (`wEdax-x86-64-v4.exe` of v4.5.5-heath.25 and of this version, both built with PGO in the same way; medians of the ratios of the times of alternating runs, v4.5.5-heath.25 = 1; other work was running on the Windows PC):

| Positions | Threads | Runs | Ratio |
|---|---:|---:|---:|
| 12 midgame positions, level 16 | 1 | 24 | 1.000 ± 0.003 |
| Exact solves of fforum-20-39 | 1 | 24 | 1.003 ± 0.003 |
| Exact solves of 12 positions with 20 to 24 empties | 4 | 16 | 1.006 |
| 12 midgame positions, level 16 | 4 | 16 | 1.000 |

- With one thread, the two programs ran at the same time on separate cores, the cores were exchanged after each run, and the ratio of the CPU cycles was taken (mean over the pairs of exchanged runs, with its standard error). With 4 threads, the programs ran one after the other on the same cores, and the figure is the median of the ratios of the times.

Book, game files and Cassio:

- After 5 series of book commands (combinations of `new`, `deviate`, `deviate2`, `correct`, `negamax`, `deepen`, `fill`, `enhance`, `fix`, `prune`, `leaf recalculate`, `link` and `sort`, one thread), the saved files were the same as those of v4.5.5-heath.25 except for the time of the save.
- `book feed-hash`: with 3 books and 5 positions each, the scores, lines and node counts of the searches after it were compared before and after this change. They were the same in 14 of the 15 combinations. In the other one, more than 8 million positions are gone through, and the results changed. With a book of 19.1 million positions, it had not ended after 50 s; it now ends in about 8.5 s.
- Game files: an edx file of 13,422,772 games (more than 2 GB) was taken as read to its end. The previous version took it as not read completely.
- The output of 166 Cassio commands (28 positions, each searched several times with other bounds, depths and selectivities) was the same except for the times.

Tests:

- 117 regression items (`regression`, `book-learn`, `book-analyze`) were run in 4 builds: AVX-512, 32-bit SSE2, the settings of `wEdax-x86.exe`, and the same switched to its code for processors without SSE2. All 468 passed. On Linux (g++ 14, x86-64-v3), the 94 cases of `regression` passed too.
- Of the 25 cases added in this version, 19 fail with the sources of v4.5.5-heath.25. `ponderready` (the pondered position seen before it is set) did not show the problem in v4.5.5-heath.25 either. `feedmemory`, `exportmemory` and `ponderhit` pass with v4.5.5-heath.25 too. `feedlarge` and `ggsjoin` test code added in this version.
- `export` of `book deviate`, `deviate2` and `deviate3` was run with 40 limits of memory (`exportmemory`, 120 runs). When the memory was too little, the former file was kept; otherwise all the lines were written.
- API tests of the DLL: 292 checks, no failure (also with `libedax-x64-v4.dll` built with PGO).
- `tests/protocol-io.py` (13 tests) and `tests/cassio-eof.py` (8 tests) passed on Windows and on Linux (g++ 14, x86-64-v3).
- GGS (a local test server): when a board message was cut and its rest was sent 3 s later, v4.5.5-heath.25 did not play the move in any of 8 trials; this version played it in all 8. When the next match started during the search of the old one, the time before the next match was read went from 57.7 s to 0.1 to 0.5 s. In 10 games played from 40 empties with 1 s left, v4.5.5-heath.25 exceeded the time in 5; this version stayed within the time in all 10. In 3 other games, played while other programs used most of the processors of the PC, this version exceeded the time in 2.
- GGS (a local test server), with a game resumed after a reconnection: the start of the match is not sent, only the board of the game that goes on.
  - When the end of an earlier match was sent late, v4.5.5-heath.25 opened itself to new matches during the game in all 3 trials. This version did so once, at the end of the current match, in all 3.
  - When one of the moves told was changed, or the last 1 to 3 moves were left out, v4.5.5-heath.25 went on with another board than the server's in all 12 trials. This version played on the board of the server in all 12.
- On Linux, when a text was sent just after the GGS connection was lost, v4.5.5-heath.25 was ended by SIGPIPE in 3 of 3 trials. This version ended with exit code 0 in all 3.
- With the memory limited to 180 MB so that `.nnlo` could not be loaded, v4.5.5-heath.25 printed one warning and searched without one of its networks. This version waits 5 s, then ends with the reason.

Builds: 14 `vc-*` targets on Windows (x64, x86, ARM64, DLL), 4 clang targets, and 3 targets with g++ 13 and g++ 14 on Linux (x86-64, v3 and v4) were built. `vc-x86-avx2` could not be built in v4.5.5-heath.25. `vc-x86-mmx` still gives its former warnings (C4730, C4799).

Evaluation data: `eval.dat` and the four files next to it are the same as in the ZIP of v4.5.5-heath.25 (checked by SHA-256).

Not checked: building and running on macOS, running on Android and on Windows on ARM, and play on the real GGS server.

## v4.5.5-heath.25

Speed of the released v4.5.5-heath.24 and of the PGO builds of this version (one thread; time to search to the same depth, heath.24 = 1):

| Executable | 32 midgame positions, level 18 | Exact solves (fforum-20-39) |
|---|---|---|
| `wEdax-x86-64-v4.exe` | 0.93 | 1.01 |
| `wEdax-x86-64-v3.exe` | 0.92 | 1.01 |
| `wEdax-x86-64.exe` | 0.88 | 0.96 |
| `wEdax-x86-sse.exe` | 0.84 | 0.97 |
| `wEdax-x86.exe` | 0.34 | 0.78 |

- How it was measured, the number of runs and the state of the PC: the programs of the released heath.24 ZIP and PGO programs built from the source of this version (`26940e9`) were run one after the other, 10 times each, with the same evaluation files (the five files of heath.24), 1 thread and `-h 21`. The table gives the median of the ratios of the times. Four programs ran at the same time on separate physical cores; `wEdax-x86.exe` ran after them. Other work was running on the Windows PC. The node counts were all the same as heath.24. The ratio of each run varied widely for the midgame of `-v4` (0.82 to 1.13) and of `-v3` (0.83 to 1.05); for the midgame of `wEdax-x86-64.exe`, `wEdax-x86-sse.exe` and `wEdax-x86.exe` all 10 runs were below 1.

Before and after the work on the speed (Windows, 64 slots):

- Commit `3811706`, before the work on the speed, and commit `26940e9` of this version were both built with PGO. All ten builds used `/LTCG:PGO`, with every function optimized by PGO.
- In all five executables, the depth, score, node count and line of each position were the same as with `3811706`, on 32 midgame positions at levels 16 and 18 and on the exact solves of fforum-20-39.
- The node counts are 20,635,266 at level 16, 33,791,557 at level 18 and 88,844,139 on fforum-20-39, the same as in the record of v4.5.5-heath.24. There were 0 wrong moves or scores on fforum-20-39.
- `-nnue-selftest 20000`: 0 differences in all five executables.
- With an NNUE of width 32, the self test also had 0 differences, and the midgame at level 18 searched 32,082,026 nodes, as with `3811706` (five executables).
- With `-nnue-stats on`, the midgame at level 18 also searched 33,791,557 nodes (five executables).
- With 4 threads (`-n 4`), fforum-20-39 had 0 errors with both `wEdax-x86-64-v4.exe` and `wEdax-x86.exe`.
- The 92 regression cases (`regression`, `book-learn`, `book-analyze`) were run with four builds without PGO: AVX-512, 32-bit SSE2, the settings of `wEdax-x86.exe`, and the same switched to the code for processors without SSE2. All 368 cases passed.

Speed gained by the work on the speed (PGO builds of `3811706` and `26940e9`; ratio of CPU cycles, below 1 when `26940e9` is faster; four single-thread runs side by side, on a Windows PC with other programs running):

| Case | Pairs | Median | Quartiles | Pairs faster |
|---|---|---|---|---|
| Noise: the same `-v4` executable twice, midgame level 18 | 8 | 0.9794 | 0.9026 to 1.0206 | 5/8 |
| Noise: the same `-v3` executable twice, midgame level 18 | 6 | 1.0442 | 0.9254 to 1.0854 | 2/6 |
| `-v4`, midgame level 16 | 10 | 0.9543 | 0.9066 to 0.9745 | 10/10 |
| `-v4`, midgame level 18 | 10 | 0.9625 | 0.9276 to 1.0059 | 7/10 |
| `-v4`, fforum-20-39 | 8 | 0.9759 | 0.9676 to 0.9937 | 7/8 |
| `-v3`, midgame level 16 | 8 | 1.0202 | 0.9947 to 1.0458 | 2/8 |
| `-v3`, midgame level 18 | 10 | 1.0060 | 0.9153 to 1.0481 | 5/10 |
| `-v3`, fforum-20-39 | 6 | 0.9726 | 0.9677 to 0.9803 | 6/6 |
| `wEdax-x86-64.exe`, midgame level 18 | 6 | 0.9381 | 0.8800 to 1.0181 | 5/6 |
| `wEdax-x86-sse.exe`, midgame level 18 | 6 | 0.9289 | 0.8479 to 0.9596 | 6/6 |
| `wEdax-x86.exe`, midgame level 18 | 6 | 0.9193 | 0.8330 to 0.9604 | 6/6 |

- The midgame values of `-v3` are within the noise of the same executable run twice. This measurement does not tell whether it became slower.
- The measurements made during the work on the speed gave 0.9071 for `-v4` in the midgame at level 18. Why it differs from the 0.9625 of this table was not investigated.

Memory (measured during the work on the speed: PGO builds of `3811706` and `26940e9`, 32 midgame positions at level 18, peak working set; not checked separately):

| Executable | `3811706` | `26940e9` |
|---|---|---|
| `wEdax-x86-64-v4.exe` | 285.2 MiB | 257.5 MiB |
| `wEdax-x86-64-v3.exe` | 271.1 MiB | 257.6 MiB |
| `wEdax-x86-64.exe` | 270.9 MiB | 257.6 MiB |
| `wEdax-x86-sse.exe` | 271.7 MiB | 258.3 MiB |
| `wEdax-x86.exe` | 271.9 MiB | 258.3 MiB |

The NNUE of the executables without AVX2 (commit `8c8027a`):

- With the three forms of the NNUE of `wEdax-x86.exe` (SSE2, MMX, 32-bit integers), the self test had 0 differences, and the node counts were those of v4.5.5-heath.24.
- An intermediate PGO build from `bd7dce8` was timed on the same positions and depths, with the released v4.5.5-heath.23 = 1 (December 20):

| Executable | Midgame level 18: heath.24 | Midgame level 18: intermediate build | Exact solves: heath.24 | Exact solves: intermediate build |
|---|---|---|---|---|
| `wEdax-x86.exe` | 3.21 | 1.17 | 1.22 | 0.97 |
| `wEdax-x86-sse.exe` | 1.37 | 1.26 | 0.97 | 1.01 |
| `wEdax-x86-64.exe` | 1.53 | 1.40 | 1.05 | 1.08 |
| `wEdax-x86-64-v3.exe` (without this change) | 1.44 | 1.42 | 1.03 | 1.02 |
| `wEdax-x86-64-v4.exe` (without this change) | 1.32 | 1.38 | 1.02 | 1.02 |

- The intermediate build does not have the work on the speed (`023132c` to `26940e9`).

The pruning on processors without SSE2 (commit `dacfbbb`):

- Checked on a processor with SSE2, with a build whose check of the processor at start was changed to "no SSE2". On 6 positions at depth 12, it searched 29,656,342 nodes before the fix and 1,853,155 after it.
- The machine code of `wEdax-x86.exe` of the released v4.5.5-heath.23 also has a place where 6 MMX instructions follow `emms` (not checked by running it).
- Not checked on a real processor without SSE2.

The second initialization of the DLL (commit `3811706`):

- A DLL built with AddressSanitizer called `libedax_initialize` again after `libedax_terminate`. Before the fix, a read of freed memory (`heap-use-after-free`) was reported. After it, 5 initializations gave 0 reports and the same scores.
- The regression tests of `3811706` also passed all 368 cases with the four builds.

`score-decimals`:

- In midgame positions, decimals were shown for 182 of 185 positions at level 18, and 152 of 165 at level 21. Otherwise the score stays whole.
- Compared with searches of all moves in 1/128 disc from the start, at depths 4 to 6, 66 to 81% were exactly the same, the mean difference was 0.07 to 0.14 discs, and the largest 6.64 discs. The cause of the largest difference was not investigated.
- Which of two moves differing only in the decimals is better was not checked.
- With `on`, the node counts of 200 positions at levels 16, 18 and 21 were the same as with `off`.

- The three DLLs (built with PGO from `b38def0`; the program source is the same as `26940e9`): 0 failures in the 292 API checks of `tests/libedax_test.c` for all three. They read `eval.dat` and its four files from a folder with a Japanese name, and the exact solve of 20 positions took 977,625,014 nodes, the same as heath.24. `libedax-x64-v4.dll` and the one of heath.24, run one after the other 4 times each on one logical CPU: the ratio of the times is 1.01.

Evaluation data: the SHA-256 of `eval.dat` and of its four files are those of the ZIP of v4.5.5-heath.24 (checked in the records of the builds used for the comparisons).

Released source `939ff9a`: the only difference from `26940e9` is the type `_MM_PERM_ENUM` given to the argument of `_mm512_shuffle_epi32` at one place of the AVX-512 code (the Linux build with GCC failed without it; the values are the same). The five executables and three DLLs of the ZIP were built again with PGO from `939ff9a`, with the same node counts as above, no wrong move or score, no difference in the self-check and no failure in the API test.

Not checked: whether the programs run correctly on a real processor without SSE2 and their speed there, a separate measurement of the lower memory use, the speed with 4 or more threads, ThreadSanitizer, complete runs of GGS, GTP, Cassio and XBoard, whether the Android and ARM programs run correctly on devices and their speed, and the programs on macOS.

## v4.5.5-heath.24

The error by the parity of the search depth:

- 100 positions were taken from the `bookdist-1.0.3` book for each number of empty squares. The score of each position was added to the score of the position after its best move. Without an error, the mean of this sum is 0. Each search used one thread and started with a new hash table.

| Version and level | 42 to 48 empties | 36 to 41 empties | 29 to 35 empties |
|---|---|---|---|
| This version, level 18 | -2.11 | -1.71 | -1.49 |
| v4.5.5-heath.23, level 18 | -1.61 | -1.59 | -1.40 |
| v4.5.5-nikque.36, level 18 | -1.39 | -1.58 | -1.78 |
| This version, level 17 | +2.37 | +1.93 | +1.86 |

- The other levels were measured on 400 positions with 29 to 48 empties. The even levels (2 to 16, 20, 22, 24) gave -2.28 to -1.58, the odd levels (1 to 15, 19, 21) +1.84 to +3.44.
- With 22 to 27 empties at level 18, where both positions are searched to the end of the game, the sum was 0.00 to +0.14.

`book-leaf-parity`:

- In small books (levels 3, 4 and 12; up to 10,610 positions), the scores of all positions and links were compared with a separately written negamax. There were 0 differences. This covers `on` and `off`, 1, 2 and 4 threads, and a book made with `off` and negamaxed again with `on`.
- `off` was compared with the source before this change, using `book deviate 3 6` with `book-reproducible on` (level 12, an intermediate save at 8,745 positions). The only difference was 1 byte of the time of the save.
- How many leaves are selected differently in a large real book was not measured.

The evaluation and the NNUE:

- On positions not used to set the constants, the mean difference from the reference scores was within ±0.03 discs for every number of empties from 25 to 42, and within ±0.06 discs from 7 to 24.
- The scores of 2,016 positions were the same for all 8 symmetries of the board.
- On 100 positions not used to fit `eval.dat.mpc` (73% selectivity), the mean error of selective searches to the end of the game went from -0.34 to -0.22 discs, with 1.84 times as many nodes.
- Raising `nnue-lazy` from 5 to 10 changed the mean score of 2,000 positions by +0.02 discs, and took about 1.19 times as long for the same depth. The default stays at 5.

Builds and tests (Windows, 64 slots):

- The 92 regression cases (`regression`, `book-learn`, `book-analyze`) had 0 failures, with builds without PGO.
- The five executables gave the same node counts: 20,635,266 on 32 midgame positions at level 16, 33,791,557 at level 18, and 88,844,139 on the exact solves of fforum-20-39. There were 0 wrong moves or scores on fforum-20-39.
- The NNUE code of each instruction set was compared with the reference code (`-nnue-selftest 20000`): 0 differences in all five executables.
- Without the four files, and with the `eval.dat` of v4.5.5-heath.23, the node counts were the same as with the released v4.5.5-heath.23 (`wEdax-x86-64-v4.exe`; 24,979,334 in the midgame at level 16, 94,129,565 on fforum-20-39).
- The three DLLs had 0 failures in the 292 API checks. They also read `eval.dat` and its four files from a folder with a Japanese name.

Speed (the released v4.5.5-heath.23 against the PGO builds of this version; one thread, 5 runs each in turn, on a Windows PC with other programs running):

| Executable | 32 midgame positions, level 18 | Exact solves (fforum-20-39) |
|---|---|---|
| `wEdax-x86-64-v4.exe` | 1.78 → 2.20 s (1.24 times) | 1.48 → 1.52 s (1.02 times) |
| `wEdax-x86-64-v3.exe` | 1.89 → 2.64 s (1.40 times) | 1.66 → 1.62 s (0.98 times) |
| `wEdax-x86-64.exe` | 2.25 → 3.48 s (1.55 times) | 2.08 → 2.16 s (1.04 times) |
| `wEdax-x86-sse.exe` | 3.05 → 4.11 s (1.35 times) | 2.83 → 2.78 s (0.98 times) |
| `wEdax-x86.exe` | 3.44 → 11.36 s (3.30 times) | 3.06 → 3.84 s (1.26 times) |

- The times are the medians of 5 runs. The ratios of single runs vary, for example from 1.13 to 1.51 with `-v3`.
- They were measured with an earlier build of this version that differs only in help texts and comments.
- In the midgame at level 18, heath.23 searched 45,473,602 nodes and this version 33,791,557. Fewer nodes are needed for the same depth, but `-v4` searches 0.60 times as many nodes per second, so it takes longer.
- In the midgame at level 18 (`-h 21`, one thread, `-v4`), heath.23 used 182 MB of memory and this version 298 MB (millions of bytes).

Games against v4.5.5-heath.23:

- `wEdax-x86-64-v4.exe` of the released v4.5.5-heath.23 played that of this version. Each used the evaluation data of its own ZIP, at level 16 with one thread, `-h 22` and no book.
- The openings were 1,536 positions after 10 moves, each played twice with the colors exchanged. The mean of one game was +1.62 discs for this version, with a standard error of 0.07 (computed on pairs of games). Pairs won, drawn and lost: 1,010, 246 and 280.
- No games with equal time were played against heath.23.

When some of the four files are missing (checked with `wEdax-x86-64-v4.exe`):

| Files in place | Result |
|---|---|
| `eval.dat` only | Runs with no warning |
| All but `eval.dat.tilt` | Runs without the NNUE, with a warning |
| `eval.dat` of heath.23 and the four files of this version | Does not start |

Not checked: the strength against heath.23 with equal time, the effect on a real book grown with this version, whether the Android and ARM programs run correctly on devices and their speed, and the programs on macOS.

## v4.5.5-heath.23

- The fix is the same as in nikque.36 of the C version. Tests with one thread, the AVX-512 build (x86-64-v4), gcc 13 without PGO, on Intel Ice Lake (a Google Cloud n2-highcpu-4).
- fforum-40-59 with 64 slots (level 60): the previous version searched 26,293,113,890 nodes in 587.0, 582.9, 579.8, 581.7 s. The ordering before heath.20 searched 25,250,316,943 nodes in 560.7, 557.9, 555.8, 555.4 s. This version searched 25,256,484,980 nodes in 557.8, 558.0, 555.7, 555.5 s, 0.956 times as long as the previous version. Every version had 0 errors.
- 20 midgame positions (20 to 40 empty squares, level 18) searched the same nodes as the previous version (64 slots 29,676,080, 48 slots 26,241,472).
- The nodes of fforum-20-39 (level 60) grew from 92,469,515 to 94,129,565 (1.8%) with 64 slots, and from 93,641,453 to 94,692,420 (1.1%) with 48 slots, with 0 errors.
- The speed of fforum-40-59 with 48 slots, of the Windows PGO builds and on AMD CPUs was not measured.

## v4.5.5-heath.22

- The fix is `08ef4dd`. In the AVX-512 builds, `eval_open()` frees the original weight table after `eval_load()`. The three checks of `tests/regression.cpp` that compare the original weight table call `eval_load()` after `eval_close()`.
- The tests used the AVX-512 build (64 slots) without PGO. With the 399 positions of nikque.35 and a full board, this version and the source of the previous version (`fac8e01`) gave the same depth, score, node count and principal variation everywhere.
- Regression tests (`tests/regression.cpp`): the 7 tests of the evaluation (`evalslots`, `evalmobility`, `evalform2mob`, `evalbadconv`, `evalform2`, `bookform2`, and one of `core`) exited with 0 for both versions, with the same output. The other 61 tests also exited with 0.
- Memory (the 40 positions with 52 empty squares, level 16, working set during the search, 64 slots): 273.7 MB → 175.1 MB. The peak, while the weights are read, is 219.5 MB.
- The memory of the 48 slots and the speed were not measured.

## v4.5.5-heath.21

- Windows tests with synthetic inputs covered game-file import, book learning and resumption, in-place OBF replacement, book backups and protocols.
- The backup fallback was exercised by injecting unsupported-operation errors into the same implementation. Its behavior on real Linux, macOS and Android filesystems was not tested.
- Large production books and playing strength were not measured.
- On 2026-11-26, the 64-slot and 48-slot ZIPs (`edax-4.5.5-heath.21-64.zip`, `-48.zip`) were replaced. In both, all 5 Windows executables and the 3 DLLs are PGO builds. In the ZIPs as first released, 4 executables (`-v3`, `wEdax-x86-64.exe`, `wEdax-x86-sse.exe`, `wEdax-x86.exe`) were PGO builds, and `wEdax-x86-64-v4.exe` and the 3 DLLs were built without PGO.
- The PGO build of `wEdax-x86-64-v4.exe` uses the same profile as the other 4. The PGO build of the DLLs follows the procedure of the C version: it was trained with `bench 20` and the API tests of `tests/libedax_test.c`.
- fforum-20-39 (1 thread): the new `-v4` and the other 4 executables of the ZIP had no errors. The position counts, 92,469,515 with 64 slots and 93,641,453 with 48 slots, were the same for all 5.
- DLLs: for the 3 DLLs of each build, the 292 API tests had no failures.
- With the 48-slot `-v4` DLL, the first run had 1 failure, the check at line 766 of `tests/libedax_test.c` (a stopped hint has fewer than 3 moves). The 3 runs repeated in an empty folder had no failures. The DLL without PGO, before the replacement, also failed this check in 1 run of 3. It is an existing instability of the test, which depends on whether the stop arrives in time.
- The speed difference from the PGO builds was not measured.

## v4.5.5-heath.20

- This version with no option and the engine of the matches with the five options (`-time-ext 1 -sort-eval-shift 1,0,0 -sort-min-depth 7 -pc-dev 2,0.04,0.75 -pc-mob 2.219,-0.184,-0.350,0,0,0,0,0,0 -pc-slope 1.3,12 -pc-end 0.85`) were compared with one thread. The scores, the nodes and the principal variations were the same, position by position.
  - 20 positions of the midgame (level 16): 15,399,727 nodes.
  - 25 positions of 26 empties (level 21): 1,747,334,603 nodes. The version before, without the five options, searched 2,121,150,718.
- The games: one thread (4 for lazy), no book, two games a position filled at random, one with each color. They were played with the engine of the matches (the five changes given as options), not with the release programs; the first item shows that both search the same. The time a game is that of each side. The discs a game and the z come from the disc differences, the Elo from the results. The judgement is the z of the discs a game: with z +1.0 or more, as many games are added; taken if the added games are plus and both together have z +1.96 or more.

| Comparison | Time a game | Set | Games | Discs a game | z | Elo |
|---|---|---|---|---|---|---|
| `-pc-slope 1.3,12 -pc-end 0.85` / none | 30 s | first | 2,000 | +0.136 [+0.052, +0.220] | +3.18 | +1.4 [-1.0, +3.7] |
| same | 30 s | added | 2,000 | +0.143 [+0.064, +0.222] | +3.53 | +1.4 [-0.7, +3.4] |
| same | 30 s | both | 4,000 | +0.140 [+0.082, +0.197] | +4.74 | +1.4 |
| all five / `-pc-slope` alone | 180 s | first | 1,000 | +0.192 [+0.077, +0.307] | +3.28 | +7.3 [+3.0, +11.6] |
| same | 180 s | added | 1,000 | +0.170 [+0.062, +0.278] | +3.10 | -2.1 [-6.9, +2.7] |
| same | 180 s | both | 2,000 | +0.181 [+0.102, +0.260] | +4.51 | +2.6 |
| `-lazy auto` / `-lazy 0` (4 threads) | 30 s | first | 2,000 | +0.084 [-0.015, +0.183] | +1.66 | -0.2 [-3.1, +2.7] |

- `-pc-dev`, `-pc-mob` and `-time-ext 1` alone did not reach the line of a default (z: `-pc-dev` +0.86, `-pc-mob` +0.51, `-time-ext 1` +0.23). They were taken together, with the options of the order of the moves.
- The other ways to share the time (`-time-model 1`, `-time-ext-hard`, `-time-sep`, `-time-close`) and `-corr` gained nothing in the games; they are deleted.

- The version with `probcut-model` deleted and the version before (`refit` the default) were compared with no option and one thread: the scores, the nodes and the principal variations were the same, position by position, on the 20 midgame positions (level 16) and the 25 positions of 26 empties (level 21). With `-probcut-model` on the command line, the program shows its usage and ends.

- The Windows programs of the distributions (five for each of the 64 and the 48 slots) solved fforum-20-39 with no wrong move or score. They searched 92,469,514 positions (64 slots) and 93,641,453 (48 slots), the same for the five programs of a slot count.
- The libedax test (292 checks) of the DLLs (three for each slot count) passed with no failure. In the first run, with four tests at the same time, the `libedax-x64-v4.dll` of the 48 slots had one failure. The same DLL was run 22 more times (12 of them with four at the same time) with no failure. The failed check was not recorded, and its cause was not checked.
- The 7 jobs of the GitHub CI (release binaries) passed.
- The Android programs were only built.

Not checked: the effect of the five changes in games with several threads or shorter times, 32 threads, a large real book, an Android device, the Linux and macOS versions, the use from a GUI.

---

## v4.5.5-heath.20-pre1

- The tests of regressions (62/62), libedax (292 checks), book analysis (11/11), resuming, and book and base (557 checks) passed with no failure.
- The test that stops `book learn` at each write and resumes it passed with no failure.
- With the default settings, the number of positions searched on 20 midgame positions (level 14) was that of the previous version (9,130,128).
- The exact solves of fforum-20-39 had no wrong move or score (95,514,431 positions searched).
- `-pc-r`, `-pc-dev`, `-pc-mob`, `-pc-gate`, `-corr`, `-lmr`, `-lazy`, `-sort-eval-shift` and `-sort-min-depth` were each run alone, with no abnormal end.
- fforum-20-39 was solved exactly with the following two combinations, with no wrong move or score and no abnormal end.
  - `-pc-r`, `-pc-end`, `-pc-dev`, `-pc-mob`, `-corr`, `-lmr`, `-sort-eval-shift` and `-sort-min-depth` (one thread)
  - `-lazy`, `-split-probe`, `-lmr` and `-corr` (four threads)
- `-pc-end` was also run alone, with no abnormal end.
- `stop`, and `?` of XBoard, sent just before a search began were never lost in 90 runs each. A `ping` just after `go` in NBoard was never lost in 60 runs.
- `book deviate`, `deviate2` and `book enhance` made the same books with one and four threads and `book-reproducible on`.

Not checked: the time settings, `-split-probe` alone, playing strength, 32 threads, large production books, Android devices, the Linux and macOS builds, and use from a GUI.

---

## v4.5.5-heath.19

- Exact solves with one thread (`-n 1 -l 60 -solve`) were timed alternately with heath.18 (AMD Ryzen 9 9950X, one logical CPU while other work used every CPU). fforum-40-59: heath.18 took 505.3, 503.2, 506.3 and 506.0 s (505.2 s on average, 28.63 billion positions searched), heath.19 took 495.7, 496.3, 496.1 and 496.7 s (496.2 s, 25.81 billion), 0.982 times. fforum-20-39 searched 95,514,431 positions instead of 107,293,233. Both had zero move and score errors.
- heath.18 built from source searched as many positions as the released `wEdax-x86-64-v4.exe` (107,293,233 on fforum-20-39).
- On 20 midgame positions (14 to 18 random moves from the start, level 14) the number of positions searched was the same as with heath.18 (9,130,128).
- The five executables, three DLLs, and the Android arm64-v8a and armeabi-v7a builds were made for both the 64-slot and 48-slot configurations. The five executables solved fforum-20-39 with zero move and score errors, each searching 95,514,431 positions with 64 slots and 94,150,533 with 48 slots. All 281 API checks passed for each of the three DLLs in both configurations. For Android, the ELF architectures and the library API symbol were checked. The seven evaluation tools that contain the search (selfplay3, label, playout, gen, leafgen, evcheck, trans2rec) were rebuilt.

The speed with many threads, production books, playing strength, and operation on Android devices remain untested.

---

## v4.5.5-heath.18

- The five executables in each of the 64-slot and 48-slot Heath builds solved 24 synthetic endgame positions scored by an independent implementation with zero move or score errors. All seven Cassio EOF cases passed.
- All 281 API checks passed for each of the three DLLs.
- The x86-64-v4 executable was retested for all seven issues. The checks covered database summaries, an estimate with known error, GTP at game end and a legal pass, `q` in XBoard, GTP, and NBoard, a local GGS mock, and both help entries.
- For trials with totals of 2 and 4, `estimate` returned a mean of 3 and an error of 0.7071068.
- Android executables and shared libraries were built for arm64-v8a and armeabi-v7a in both slot configurations. ELF architectures and the library API symbol were checked.

Production books, playing strength, communication with a live GGS server, and operation on Android devices remain untested.

---

## v4.5.5-heath.17

- The previous build returned an incorrect upper bound of +8 for a position whose exact score is +10. The fixed build returned +10.
- The five executables in each of the 64-slot and 48-slot builds gave the expected moves and scores on 20 FForum positions and the expected scores on 1,205 exact-endgame positions. All seven Cassio EOF cases passed for each executable.
- All 281 API checks passed for each of the three DLLs in each of the 64-slot and 48-slot builds.
- The BMI2 final-move kernel matched an independent implementation on 71,168 positions. The evaluation setup, incremental evaluation and paired stability regression cases passed.
- The 64-slot and 48-slot Windows x86-64-v4 builds passed the 54 existing regression cases and four new ones. Both slot configurations compiled for ARM with either SVE or NEON evaluation updates.

Playing strength, a production book, and SVE behavior and speed on hardware remain untested.

---

## v4.5.5-heath.16

Checks:

- `tests/book-resume.py` (new, 41 checks, one logical CPU): `book correct` with 1 and 2 threads (marked positions with a wrong score are not searched again, the marks go, a third run finds the wrong scores), `book deepen`, `book leaf recalculate3`, `book learn` (also a run stopped as soon as its progress file was written, then a new run on the book saved to `.store`), the marks kept by a book saved in form 2 and read again, and v4.5.5-newedax.15 reading a book with marks as a damaged book.
- The 14 book suites of the C version (1 thread, without `book-reproducible`; the 64-slot build and `eval.dat`), with a build of this source and with v4.5.5-newedax.15: the same files except the save date in 13 suites; S3 (`book learn` with the random seed of the clock) differs from run to run, and with `-book-seed 1` both give the same books.
- `tests/regression.cpp`: the 54 cases pass (64 slots, AVX-512).
- The release programs (64 and 48 slots, with the `eval.dat` of their build, that of v4.5.5-newedax.13): in each build, the 5 Windows programs give at level 12 on 40 midgame positions the same values, node counts and lines as v4.5.5-newedax.15; fforum-20-39 (1 thread) the same scores and moves, and at `-l 60` 0 wrong move and 0 wrong score; the 1,205 positions of the fix of v4.5.5-newedax.15 at `-l 60`: 0 wrong score; `tests/cassio-eof.py` (7 cases) and `tests/nboard-ponder.py` pass; the 3 DLLs of each build pass the 281 API checks.
- The eval tools: 16 programs built with `tools/eval/build-evtools.ps1` (x64 AVX-512, Boost 1.92).
- Not checked: a real book, real Android devices, Windows ARM64.

### Moved from the release notes

**Checked**: `tests/book-resume.py` (41 checks, also in form 2); the 14 book suites of the C version give the same books as v4.5.5-newedax.15 (except the save date; with `-book-seed 1` for the suite that learns with a random seed from the clock); `tests/regression.cpp` (54 cases); the release programs of both builds give the same values, node counts and lines as v4.5.5-newedax.15.

## v4.5.5-newedax.15

Checks:

- The cause, found on the positions of the new `eval.dat` work whose exact scores disagreed between a parent and its children: with the score of each search stored in the hash table recorded and searched again exactly afterwards, every wrong score came from one entry, of depth 15, selectivity 0 and score = beta, stored by a node that passed. With probcut, the hash table or the hack of that entry turned off, the wrong scores were gone; with ETC, the stability cutoff or the PV extension turned off, they stayed.
- 1,205 positions (17 to 20 empties, most of them 17; the exact scores of an independent solver without hash table): 504 of them were wrong before the fix with the eval of that work, 285 with the `eval.dat` of the 64 slots; 0 after it, with 1 and 4 threads and hash tables of 2^20 and 2^24. 1,936 positions of 16 empties: 5 wrong before, 0 after. 1,640 positions of 17 to 22 empties taken at random: the same scores before and after, 0.011% more nodes.
- The same 1,205 positions with other engines (1 thread, hash table 2^20, the `eval.dat` of Edax 4.5.5): Edax 4.5.5 and 4.5.6 of Toshihiko Okuhara (edax-reversi-AVX, and its master of 2026-11-03) 267 wrong, 0 with this fix; Edax 4.6 and 4.7 of Richard Delorme 0 (their hack stores a node as exact only when its depth is more than its empties, which does not happen).
- The release programs (64 and 48 slots, with the `eval.dat` of their build, that of v4.5.5-newedax.13): in each build, the 5 Windows programs give at level 12 on 40 midgame positions the same values, node counts and lines as v4.5.5-newedax.14; on fforum-20-39 (1 thread, default level) the same scores and moves (77,808,331 nodes with the 64 slots, as v4.5.5-newedax.14; 73,019,237 with the 48 slots, 33 more), 0 wrong moves and scores with `-l 60`, and 0 wrong scores on the 1,205 positions above with `-l 60`. The 7 Cassio cases pass with the 10 programs; the 6 DLLs pass 281 API checks with 0 failures; `tests/nboard-ponder.py` passes (57 checks in each build). Android (NDK r27d): no error, the same 8 warnings as v4.5.5-newedax.14.
- `tests/regression.cpp`: the 54 cases pass with the 64 and the 48 slots (AVX-512).
- The eval tools: 16 programs built with `tools/eval/build-evtools.ps1` (x64 AVX-512, Boost 1.92) without an error.
- Not checked: real Android devices, Windows ARM64.

### Moved from the release notes

**Checked**: 1,205 positions whose exact scores were wrong (most of them with 17 empties; the scores of an independent solver): all right now, with 1 and 4 threads and hash tables of 2^20 and 2^24; the release programs below.

## v4.5.5-newedax.14

Checks:

- The release programs (64 and 48 slots, with the `eval.dat` of their build, which is that of v4.5.5-newedax.13): in each build, the 5 Windows programs give at level 12 on 40 midgame positions (no option) the same values, node counts and lines as the engine with which the weights were measured (the same check as for v4.5.5-newedax.13); on fforum-20-39 (1 thread, default level) the same answers and node counts as that engine (77,808,331 nodes with the 64 slots, 73,019,204 with the 48 slots, as v4.5.5-newedax.13), and 0 wrong moves and 0 wrong scores with `-l 60` (exact). The 7 Cassio cases pass with the 10 programs; the 6 DLLs pass 281 API checks with 0 failures. Android (NDK r27d): no error; 8 warnings, all the same one (`-Wdeprecated-volatile`: the `++` and `--` of the new `volatile int` counter of the NBoard `go` commands, which is only read and written under a lock; the generated code does the same).
- `tests/nboard-ponder.py` (2 threads), with the `wEdax-x86-64-v4.exe` of each build (57 checks with the 64 slots, 55 with the 48: 2 depend on the moves the build plays): after the move of its own `go` sent back with `move`, Edax ponders (its process uses the CPU) under `-ponder on`; `ping` does not stop the pondering; the opponent's move guessed, given by `set game` or by `move`, goes on with the search pondered (`[switch from pondering to thinking]` of `-info`), another move stops it; a `go` followed at once by a `ping` is answered at once (0.00 to 0.23 s); `set game` of the same game keeps the hash tables under `-keep-hash on`, of a new game cleans them; `set ponder off` stops the pondering, `set ponder on` and `set keep-hash on` switch them on; with `-ponder off` and with no option, no pondering and `set game` cleans the hash tables; with no option, at depth 12 with 1 thread, the moves and scores of 14 positions are those of the `wEdax-x86-64-v4.exe` of v4.5.5-newedax.13.
- The Edax protocol, as nikque GUI uses it (`setboard`, `level`, `go`; `setboard` and `hint 60` on the person's turn, then `stop`): with `keep-hash on`, the hash tables are not cleaned by the `setboard` of the next positions (6 cleanings without it, 0 with it). An engine without the setting (v4.5.5-newedax.13) answers `keep-hash on` with the warning `Unknown command` and goes on.
- `tests/regression.cpp`: the 54 cases pass with the 64 and the 48 slots (AVX-512).
- The eval tools: 16 programs built with `tools/eval/build-evtools.ps1` (x64 AVX-512, Boost 1.92) without an error.
- Not checked: the strength with and without the pondering (no games), NBoard GUI itself, real Android devices, Windows ARM64.

### Moved from the release notes

- Tests: `tests/nboard-ponder.py` (57 checks of the above, with the standard error of `-info`).

**Checked**: see the tests below: the checks of `tests/nboard-ponder.py`, and the release programs give the same results and node counts as those of v4.5.5-newedax.13.

## v4.5.5-newedax.13

Checks:

- The weights and the engine: in each build (64 and 48 slots), the 5 Windows release programs give at level 12 on 40 midgame positions, with no option (the default probcut model `refit`), the same values, node counts and lines as the engine with which the weights were measured (2026-11-13, `-probcut-model refit`). Before the release builds, the same check passed on builds with AVX-512, AVX2, no SIMD flag and `/fp:fast` (the cl options of the release), with `-probcut-model refit` and with no option.
- fforum-20-39 (1 thread): at the default level, the 10 Windows programs give the same answers and node counts as the engine with which the weights were measured (77,808,331 nodes with the 64 slots, 73,019,204 with the 48 slots; they differ from those of v4.5.5-newedax.12, as the evaluation changed). There, the position 18 is searched at 22@98% (not exactly) and gives h3 (−22) in place of g2 (−20), with both builds, as that engine does. With `-l 60` (exact), the 10 programs give 0 wrong moves and 0 wrong scores. The 7 Cassio cases pass with the 10 programs. The 6 DLLs pass 281 API checks with 0 failures with the `eval.dat` of their build. Android (NDK r27d): no warning, no error.
- `tests/regression.cpp`: the 54 cases pass with the 64 and the 48 slots, built with AVX-512 and for 32-bit x86 without SSE (as `wEdax-x86.exe`). The cases of the files of form 1 now make their file from the 13 groups of Edax 4.5 of the `eval.dat` of form 2, and `evalslots` counts the extra weights of the file (with the `eval.dat` of this version, 5 cases failed before these changes of the tests).
- Fixed before the release: the 48-slot `wEdax-x86.exe` (32-bit, no SSE) stopped in its PGO run: without SIMD, the 48 slots used the update of Edax 4.5 square by square, which does not know the shapes of this version. It now uses the update of the 64 slots (the regression cases above check it).
- The eval tools: 16 programs built with `tools/eval/build-evtools.ps1` (x64 AVX-512, Boost 1.92) without an error.
- Strength: see the table of the release notes. The games were played with builds of the same source (the PGO build of the 64 slots, `refit`), from random openings, each played with both colours, without a book; the weights of the release are those of the measures.
- Not checked: real Android devices, Windows ARM64, the speed of the books, the time and memory on a real book.

## v4.5.5-newedax.12

Checks:

- Before and after the changes (the tests of the C version): on test books with 1 and 4 threads, the book commands (76 cases) write the same files and give the same answers, the analysis commands (20,046) give the same answers, and 25 cases of the other commands give the same output (but the time and the line numbers of the book source). The new checks of the bugs fail with the code before the fixes, but a few that cannot hit the bug on purpose (checked with test copies of the code). The gcc 11.4 build (WSL) gives as many warnings as before, and its library passes 251 checks (all but the checks for Windows only) with 0 failures.
- With the released `wEdax-x86-64-v3.exe`: the `book reduce` tests (500 cases), the 14 tests of damaged books and wrong words and the earlier tests of the analysis commands (3 small books, the real `book deviate` family, 40,000 random graphs of positions, the background thread, the lines of `book bestlines` and `book findline`) find nothing wrong. The 19 unit tests of the analyses (`tests/book-analyze.cpp`) pass (the 16 earlier ones with the numbers of the previous version). The tests of the precision stages (502,470 moves of 200 random books) and of the hint (24 cases) find nothing wrong.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.27 (its released files) (except the time).
- Search: the 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as the same check of v4.5.5-newedax.11: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs pass 281 API checks with 0 failures with both `eval.dat`. Android (NDK r27d): no warning.
- The 14 eval tools: built with `tools/eval/build-evtools.ps1` (x64 AVX-512) without an error or a warning. The C tools and their records are not at hand, so they were compared with the tools of newedax.11 (built from its source, and those of its ZIP) on the same inputs: in 26 cases of `tools/eval/compare_c.py`, the files written, the standard output (but the times) and the standard error are the same. `tools/eval/test_evtools.py`: 25 tests pass, and the one that needs an AVX2 build is skipped (the same with the tools of newedax.11). With a folder name of 1,100 characters, `sprepair`, `bookdump` and `w2dat2` end with `file name too long` (the tools of newedax.11 all crashed (the stack check, `0xC0000409`)). No real book was used: the inputs were made from a synthetic book, test books and self-play records.
- The search, the evaluation, the book learning and the file format are not changed. The node counts above check that the search is the same.
- Size (against v4.5.5-newedax.11): the 5 Windows programs −1,536 to +1,024 bytes, the 3 DLLs +1,024 to +2,560 bytes, the Android programs −808 and +352 and libraries +424 and +1,112 bytes (the fixes and the rearranged code); 11 eval tools have the same size, `leafgen` +1,024, `selfplay3` and `sprepair` +512 bytes.
- Speed: not measured.

### Moved from the release notes

- Tests: `tests/libedax_test.c` has 281 checks (61 more, 28 of them on Windows only), `tests/book-analyze.cpp` 3 more tests, `tests/regression.cpp` the new cases of the C version. The case `evalmobility` of `tests/regression.cpp` passes with the `eval.dat` of newedax, which holds mobility weights (its file without mobility weights is written from the weights of the 61 plies alone; before, it always failed with that `eval.dat`).

**Checked**: as for the C version, before and after the changes, on test books with 1 and 4 threads, the book commands (76 cases) write the same files and give the same answers, the analysis commands (20,046) give the same answers, and 25 cases of the other commands give the same output (but the time and the line numbers of the book source). The 281 checks of the test of libedax and the unit tests of the analyses pass; the gcc 11 build (WSL) gives the same warnings as before, and its library passes 251 checks (all but the checks for Windows only). 6,880 answers are the same as those of the C version v4.5.5-nikque.27. The eval tools give the same outputs as those of newedax.11 for the same inputs in 26 cases (both those built from its source and those of its ZIP; no real book among the inputs).

## v4.5.5-newedax.11

Checks:

- The test of the export: the lines written are compared with sets computed apart in Python (the positions with a leaf to expand, the ends, all the positions of the lines): on 41 positions of 3 test books, the 4,545 cases (3 commands, 5 ranges, 3 kinds) are all the same; every line can be played from the start, its moves follow the walk, and with `book deviate2` and `book deviate3` its total loss is the smallest. The mark `export=1` in the first answer is there.
- With the released `wEdax-x86-64-v3.exe`: the `book reduce` tests (500 cases), the 14 tests of damaged books and wrong words and the earlier tests of the analysis commands (3 small books, the real `book deviate` family, 40,000 random graphs of positions, the background thread, the lines of `book bestlines` and `book findline`) find nothing wrong; the unit tests of the analyses (`tests/book-analyze.cpp`) pass.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.26 (except the time).
- Search: the 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as the same check of v4.5.5-newedax.10: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs pass 220 API checks with 0 failures with both `eval.dat`. Android (NDK r27d): no warning.
- The search, the evaluation, the book learning and the file format are not changed (only the export and its mark in `book_analyze.cpp`, the reading of the command and `help book` in `edax.cpp`, and the function of libedax are new).
- Size (against v4.5.5-newedax.10): the 5 Windows programs +3,584 to +9,728, the 3 DLLs +20,480 to +22,016, the Android programs +7,464 and +3,656 and libraries +8,552 and +4,400 bytes (the functions of the export).
- The eval tools (`tools/eval`) are not changed, and their tests were not run again. The speed was not measured.

### Moved from the release notes

**Checked**: the same test of the export as the C version (4,545 cases on 3 test books).

## v4.5.5-newedax.10

Checks:

- The test of the order of the terms (the tests of the C version, `tests/book-analyze.cpp`): with `umigame-order`, the numbers and the `exact` marks are all the same when the terms are put in random orders before they are sorted. The earlier tests pass too, with the same numbers as the C version (39 in the test of dropped terms of `umigame-large` included); so do the tests of the precision stages (502,470 moves) and of the hint (24 cases).
- The tests of the analysis commands (the comparisons on 3 small books, the real `book deviate` family, 40,000 random graphs of positions, the background thread, the lines of `book bestlines` and `book findline`) all pass with the released `wEdax-x86-64-v3.exe`; so do the `book reduce` tests, 500 cases, and the 14 tests of damaged books and wrong words.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.25 (except the time).
- Search: the 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as v4.5.5-newedax.9: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs: 206 API checks, 0 failures, with both `eval.dat`. The 14 eval2 tools: built and tested without failure (compared with the C tools, only the seconds of a progress line of `label` differ; the files made are the same). No program, DLL or Android binary holds a folder of the build machine. The 4 Android binaries: no warning (not run on a device).
- The search, the evaluation, the book learning and the file format are not changed (only the order in which `book_analyze.cpp` drops the terms of an umigame number is changed).
- Size (against v4.5.5-newedax.9): `wEdax-x86-64-v4.exe` (no PGO) the same size, the 4 PGO programs −512 to +512 bytes, the 3 DLLs the same size; the Android programs +32 and +16 bytes, the libraries +32 and +16 bytes.
- The speed was not measured.

### Moved from the release notes

**Checked**: the tests of the C version (`tests/book-analyze.cpp`, `umigame-order` included) all pass, with the same numbers as the C version.

## v4.5.5-newedax.9

Checks:

- The tests of what is taken over (the tests of the C version, `tests/book-analyze.cpp`): the umigame numbers, the numbers of positions, `book levels` and `book missing` taken over are those found from each position alone, with the same numbers as the C version; the tests of the precision stages (502,470 moves) and of the hint (24 cases) pass. With a test build, the `@` lines of the commands of the GUI in 5 conditions on each position of 10 games of 2 test books are all the same as those of a program built from the source of v4.5.5-newedax.8 and as those of the C version.
- The tests of the analysis commands (the comparisons on 3 small books, the real `book deviate` family, 40,000 random graphs of positions, the background thread, the lines of `book bestlines` and `book findline`) all pass with the released `wEdax-x86-64-v3.exe`; so do the `book reduce` tests, 500 cases, and the 14 tests of damaged books and wrong words.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.24 (except the time).
- Search: the 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as v4.5.5-newedax.8: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs: 206 API checks, 0 failures, with both `eval.dat`. The 14 eval2 tools: built and tested without failure (compared with the C tools, only the seconds of a progress line of `label` differ; the files made are the same). No program, DLL or Android binary holds a folder of the build machine. The 4 Android binaries: no warning (not run on a device).
- The search, the evaluation, the book learning and the file format are not changed (only the code of `book_analyze.cpp` that finds the umigame numbers, the numbers of positions, `book levels` and `book missing` is changed).
- Size (against v4.5.5-newedax.8): `wEdax-x86-64-v4.exe` (no PGO) +1,536 bytes, the 4 PGO programs +512 to +2,560 bytes, the 3 DLLs the same size; the Android programs +1,488 and +848 bytes, the libraries +1,504 and +864 bytes.
- The speed was not measured.

### Moved from the release notes

**Checked**: with the tests of the C version (`tests/book-analyze.cpp`), the answers taken over are those found from each position alone, for every move. The `@` lines of the same commands as v4.5.5-newedax.8 (2 test books, 5 conditions) are the same as those of newedax.8 and of the C version.

## v4.5.5-newedax.8

Checks:

- The tests of the stages taken over and of the hint (the tests of the C version, `tests/book-analyze.cpp`): for 502,470 moves of 200 random books, the stages taken over are those walked from each position alone; the same on 2 test books (about 4.78 million moves on the book of 409,494 positions); the 24 cases of the hint pass. The answers of `book moveinfo` are the same as those of v4.5.5-newedax.7 and of the C version (2 test books, each position of 2 games, 3 bases).
- The tests of the analysis commands (the comparisons on 3 small books, the real `book deviate` family, 40,000 random graphs of positions, the background thread, the lines of `book bestlines` and `book findline`) all pass with the released `wEdax-x86-64-v3.exe`; so do the `book reduce` tests, 500 cases, and the 14 tests of damaged books and wrong words.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.23 (except the time).
- Search: the 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as v4.5.5-newedax.7: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs: 206 API checks, 0 failures, with both `eval.dat`. The 14 eval2 tools: built and tested without failure (compared with the C tools, only the seconds of a progress line of `label` differ; the files made are the same). No program, DLL or Android binary holds a folder of the build machine. The 4 Android binaries: no warning (not run on a device).
- The search, the evaluation, the book learning and the file format are not changed (the code changed finds the precision stages of `book moveinfo`, and writes the warning of an unknown command).
- Size (against v4.5.5-newedax.7): `wEdax-x86-64-v4.exe` (no PGO) +4,096 bytes, the 4 PGO programs +2,560 to +4,096 bytes, the 3 DLLs the same size; the Android programs +2,544 and +4,352 bytes, the libraries +2,392 and +4,368 bytes.
- The speed was not measured.

### Moved from the release notes

**Checked**: with the same tests as the C version (`tests/book-analyze.cpp`), the stages taken over are the stages walked from each position alone, for every move (200 random books and 2 test books). The answers of `book moveinfo` are the same as those of v4.5.5-newedax.7 and of the C version (2 test books, each position of 2 games, 3 bases).

## v4.5.5-newedax.7

Checks:

- The tests of `book reduce` and `book reducecount` (the tests of the C version) all agree, 546 cases (with 4 threads and 1 thread, with the count first, with the settings changed). The books saved after `book reduce` with the executables of v4.5.5-newedax.5 and of this version are the same byte for byte in 54 cases, with the count first too (but for the save date). The tests of damaged books and wrong words (14 cases) pass.
- The tests of the analysis commands (the comparisons on 3 small books, the real `book deviate` family, 40,000 random graphs of positions, the background thread, the lines of `book bestlines` and `book findline`) all pass with the released `wEdax-x86-64-v3.exe`; so do the `book reduce` tests, 500 cases, and the 14 tests of damaged books and wrong words.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.22 (except the time).
- Search: the 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as v4.5.5-newedax.6: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs: 206 API checks, 0 failures, with both `eval.dat`. The 14 eval2 tools: built and tested without failure, and the files made in the 26 comparisons with the C tools are all the same. No program, DLL or Android binary holds a folder of the build machine. The 4 Android binaries: no warning (not run on a device).
- The search, the evaluation, the book learning and the file format are not changed (the code changed runs only when `book reduce` or `book reducecount` is typed, or reads their settings).
- Size (against v4.5.5-newedax.6): `wEdax-x86-64-v4.exe` (no PGO) +6,144 bytes, the 4 PGO programs +3,584 to +4,608 bytes, the 3 DLLs +1,024 to +1,536 bytes. Android programs +3,512 and +6,408 bytes, libraries +3,624 and +6,552 bytes.
- With the real 29 GB book, the speed of `book reducecount` was measured with the C version only (the nikque.22 section).

## v4.5.5-newedax.6

Checks:

- The tests of `book reduce` and `book reducecount` (the tests of the C version) all agree, 546 cases, with 4 threads and with 1 thread. The books saved after `book reduce` with the executables of v4.5.5-newedax.5 and of this version are the same byte for byte in 54 cases (but for the save date). The tests of a damaged book and of wrong words (the 14 cases of the C version) all pass.
- The tests of the analysis commands (the comparisons on 3 small books, the real `book deviate` family, 40,000 random graphs of positions, the background thread, the lines of `book bestlines` and `book findline`) all pass with the released `wEdax-x86-64-v3.exe`; so do the `book reduce` tests, 500 cases, and the 14 tests of damaged books and wrong words.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.21 (except the time).
- Search: the 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as v4.5.5-newedax.5: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs: 206 API checks, 0 failures, with both `eval.dat`. The 14 eval2 tools: built and tested without failure (against the C tools, only the seconds of the progress line of `label` differ; the files made are the same; one test of the tools ran out of time once while the CPU was busy, and passed when run again). No program, DLL or Android binary holds a folder of the build machine. The 4 Android binaries: no warning (not run on a device).
- The search, the evaluation, the book learning and the file format are not changed (the code changed runs only when `book reduce` or `book reducecount` is typed).
- Size (against v4.5.5-newedax.5): `wEdax-x86-64-v4.exe` (no PGO) +8,704 bytes, the 4 PGO programs +4,608 to +5,120 bytes, the 3 DLLs the same size. Android programs +4,144 and +7,216 bytes, libraries +4,144 and +7,216 bytes.
- Not checked with the 29 GB real book.

## v4.5.5-newedax.5

Checks:

- The tests of `book reduce` and `book reducecount` (the tests of the C version: 3 small books made for the tests, compared with a computation written apart) all agree, 529 cases.
- The tests of the analysis commands (the comparisons on 3 small books, the real `book deviate` family, 40,000 random graphs of positions, the background thread, the lines of `book bestlines` and `book findline`) all pass with the released `wEdax-x86-64-v3.exe`; so do the `book reduce` tests, 500 cases.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.20 (except the time).
- Search: the 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as v4.5.5-newedax.4: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs: 206 API checks, 0 failures, with both `eval.dat`. The 14 eval2 tools: built and tested without failure (against the C tools, only the seconds of the progress line of `label` differ; the files made are the same). No program, DLL or Android binary holds a folder of the build machine. The 4 Android binaries: no warning (not run on a device).
- Speed: the search, the evaluation, the book learning and the file format are not changed (the code added runs only when a new command is typed). The speed of the new commands was not measured.
- Size (against v4.5.5-newedax.4): `wEdax-x86-64-v4.exe` (no PGO) +7,680 bytes, the 4 PGO programs +3,072 to +4,096 bytes, the 3 DLLs the same size. Android programs +3,120 and +7,056 bytes, libraries +3,248 and +7,104 bytes.
- Not checked with the 29 GB real book.

## v4.5.5-newedax.4

Checks:

- The tests of the analysis commands (the comparisons on 3 small books, 164 runs of the real `book deviate`, 40,000 random graphs of positions, the background thread) all pass.
- The answers of 10 commands on the same positions (6,880 answers) are all the same as those of the C version v4.5.5-nikque.19 (except the time).
- Search: 17 positions with 1 thread, level 14 and no book give the same depths, scores, node counts (7,676,900 in all) and principal variations as v4.5.5-newedax.2 (whose search v4.5.5-newedax.3 keeps). The 5 Windows release programs solve fforum-20-39 with 1 thread with the same results and node counts as v4.5.5-newedax.3: 78,733,223 with the `eval.dat` of eval2, 77,639,567 with that of Edax 4.5; the 7 Cassio cases pass. The 3 DLLs: 206 API checks, 0 failures, with both `eval.dat`. The 14 eval2 tools: built and tested without failure (against the C tools, only the seconds of the progress line of `label` differ; the files made are the same). No program, DLL or Android binary holds a folder of the build machine. The 4 Android binaries: no warning (not run on a device).
- Speed and memory of the new commands (a test book of 19.1 million positions, 1 thread, alternating with the C version): the number of positions from the start 5.03 s (C version 5.92 s), umigame numbers with loss 2/4 1.62 s (1.82 s), `book missing` deviate2 2 4 0.30 s (0.36 s). The analyses take 83 MB more memory (C version 86 MB); the book alone takes 880 MB (C version 1,235 MB). No command was slower than in the C version.
- Size (against v4.5.5-newedax.3): `wEdax-x86-64-v4.exe` (no PGO) +60,416 bytes, the 4 PGO programs +39,936 to +41,472 bytes, the 3 DLLs the same size. Android programs +31,568 and +52,288 bytes, libraries +32,032 and +53,152 bytes (the unused analysis code stays).
- Not checked with the 29 GB real book.

## v4.5.5-newedax.3

### Speed and memory (2026-10-19 to 20, measured)

One thread (one logical CPU, CPU cycles, 16 to 48 alternating pairs, ratio to the C version v4.5.5-eval2.6; in parentheses with the eval.dat of Edax 4.5, ratio to v4.5.5-nikque.18; the same node counts). Above 1, new edax is slower:

| Executable | fforum-20-39 | 30 middle-game positions (level 18) |
|---|---|---|
| `wEdax-x86-64-v4.exe` (no PGO) | 1.000 | **0.961 to 0.969** (0.979 to 0.981) |
| `wEdax-x86-64-v3.exe` (PGO) | 0.996 to 1.007 (0.998) | **1.008 to 1.011** (1.014 to 1.021) |
| `wEdax-x86-64.exe` (PGO) | 0.999 to 1.005 (1.002) | 1.000 to 1.005 (1.004) |
| `wEdax-x86-sse.exe` (PGO) | 0.990 to 0.991 (0.989) | 0.934 to 0.936 (0.953) |
| `wEdax-x86.exe` (PGO) | 0.921 to 0.926 (0.988) | 0.992 to 0.998 (0.985) |

32 threads (32 logical CPUs, book commands, ratio of the times to the C version v4.5.5-eval2.6, 6 rounds in the order A B B A):

| Command | `-v4` | `wEdax-x86-64.exe` | `-v3` |
|---|---|---|---|
| suite F (the `book deviate` family, level 21) | 0.978 | 0.987 | 0.999 |
| `book learn` (30 games, level 18) | 0.993 | 0.998 | **1.014** |
| `book fill 2` (level 12, a book of 270,000 positions) | 0.949 | 0.988 | **1.010** |
| `book fill2 2` | 0.960 | 0.990 | 1.006 |
| `book leaf expand` | 0.976 | 1.001 | 1.007 |
| `book fill2 2 5 5` | 0.978 | 0.999 | **1.013** |
| `book import` (a text book of 4 million positions) | 0.966 | 0.966 | 0.976 |

- **`wEdax-x86-64-v3.exe` stays about 1 % slower than the C version** (one-thread middle game, 32-thread `book learn` and `fill`). In its PGO build, 3 functions (the flips among them) stay called instead of inlined, and the evaluation function, with the same machine code, takes longer than in the C version. None of 9 tried changes helped (`docs/port/MEASURE-2.md`, chapter 2). On a CPU with AVX-512, use `wEdax-x86-64-v4.exe` (faster than the C version).
- Peak memory: the same as the C version or less (`book import` 614 -> 545 MiB).
- Loading a book of 34.7 million positions (made by the C version) from an HDD: 0.914 times the time of the C version, CPU time 8.3 -> 3.8 s, peak memory 3,243 -> 1,667 MiB.
- The eval2 tools: `w2dat2` and `label` about 0.7 % slower than the C tools (cause not found); the others the same or faster.

### Checks

- The 5 Windows executables: one-thread `-solve` of fforum-20-39 gives the same depths, scores, node counts and lines as v4.5.5-eval2.5 with `bin/data/eval.dat` (eval2; 78,733,223), and as v4.5.5-nikque.17 with the `eval.dat` of Edax 4.5 (77,639,567). The 7 Cassio cases pass.
- The 3 DLLs: 206 API checks, 0 failures each, with both `eval.dat`. The same machine code as v4.5.5-newedax.2.
- The books of 14 test suites (the machine code of `wEdax-x86-64-v4.exe`, one thread and 32 threads): the same as the records; only the one-thread run of S3 with the default settings differs, as its book seed is the clock (as before).
- The 14 eval2 tools: all tests pass; on 26 cases their outputs are the same as those of the C tools.
- Android (NDK r27d, armeabi-v7a and arm64-v8a): built without warnings, the same size as v4.5.5-newedax.2; not run on a device.
- None of the 26 executables, libraries, tools and Android binaries holds a folder of the build machine (`tests/check-build-paths.py`).
- Size: `-v4` 824,832, `-v3` 698,368, `wEdax-x86-64.exe` 715,264, `wEdax-x86-sse.exe` 642,560, `wEdax-x86.exe` 692,224 bytes (the 4 PGO builds 48 to 144 KB smaller than in v4.5.5-newedax.2); the DLLs the same. Against the C version v4.5.5-eval2.6: the 4 PGO builds +18 to 30 KB, `-v4` +163 KB (no PGO).
- The released `-v3`, `wEdax-x86-sse.exe` and `wEdax-x86.exe` differ a little from the measured builds (a PGO build changes from a build to the next), so the released ones were measured again against the C version (the table above). `-v4`, `wEdax-x86-64.exe` and the DLLs have the machine code of the measured ones.

## v4.5.5-newedax.2

### Speed and memory (2026-10-19, measured)

Windows, the released `wEdax-x86-64-v4.exe` against each other, 32 threads (32 logical CPUs), the `config.ini` of the release. Ratio of the times (the newer one / the one compared; below 1 is faster): the mean and standard deviation of 6 rounds in the order A B B A.

| Command | against v4.5.5-newedax.1 | against the C version v4.5.5-eval2.6 |
|---|---|---|
| suite F (`book deviate`, `deviate2`, `deviate3`, `enhance`, level 21) | 1.006 ± 0.014 | **0.985 ± 0.012** |
| `book learn` (30 games, level 18) | 0.997 ± 0.009 | 1.001 ± 0.022 |
| `book fill 2` (level 12, a book of 270,000 positions) | 0.988 ± 0.009 | **0.959 ± 0.008** |
| `book fill2 2` | 0.999 ± 0.012 | **0.973 ± 0.011** |
| `book leaf expand` | 0.991 ± 0.012 | **0.967 ± 0.010** |
| `book fill2 2 5 5` | 0.987 ± 0.013 | 0.979 ± 0.024 |
| `book import` (a text book of 4 million positions) | 0.996 ± 0.020 | **0.963 ± 0.010** |
| fforum-20-39 (`-solve`) | — | 0.995 ± 0.028 |
| 30 middle-game positions (level 18, `-solve`) | — | 0.986 ± 0.011 |

- With 32 threads and `wEdax-x86-64-v4.exe`, **no case slower than v4.5.5-newedax.1 or than the C version was found** (every difference is within the standard deviation or faster; the 1.006 of suite F against newedax.1 has a median of 1.002, 3 of the 6 rounds slower). The C version is a PGO build, new edax is not.
- Peak memory: the same as v4.5.5-newedax.1 (±1 MiB); the same as the C version v4.5.5-eval2.6 or less (`book import`: 614 MiB → 544 MiB).
- **With one thread, the 4 executables other than `wEdax-x86-64-v4.exe` are slower than the C version** (one logical CPU, CPU cycles, 16 alternating pairs, ratio to the C version v4.5.5-eval2.6, the same node counts):

  | Executable | fforum-20-39 | 30 middle-game positions (level 18) |
  |---|---|---|
  | `wEdax-x86-64-v4.exe` | 1.000 | 0.966 |
  | `wEdax-x86-64-v3.exe` | **1.008** | **1.017** |
  | `wEdax-x86-64.exe` | **1.008** | **1.025** |
  | `wEdax-x86-sse.exe` | **1.010** | **1.116** |
  | `wEdax-x86.exe` | 0.936 | **1.047** |

  The releases of the C version are PGO builds, new edax is not. Without PGO on both sides (the same options), new edax is as fast or faster (middle game: `-v3` 0.992, `wEdax-x86-64.exe` 0.998). A PGO build of new edax narrows the gap, but the middle game is still slower than the C version (`-v3` 1.008, `wEdax-x86-64.exe` 1.013, `wEdax-x86-sse.exe` 1.026): PGO inlines other functions into their callers than in the C version (`get_moves` and `search_eval_1` are inlined into `NWS_shallow` in the C version, seen by sampling); this is presumably the cause (not checked). The next version fixes it.
- `wEdax-x86.exe` (32-bit, no SSE) is as fast as in v4.5.5-newedax.1 (0.9995, one logical CPU, 40 pairs).
- Size: the Windows executables are 74 to 173 KB larger than those of the C version v4.5.5-eval2.6, the DLLs about 27 KB. Most of it comes from the build without PGO (without PGO on both sides: about 32 KB larger: the new features such as the files of form 2, the sort and the tables of Boost).

### Checks

- The 5 Windows executables: one-thread `-solve` of fforum-20-39 gives the same depths, scores, node counts and lines as v4.5.5-eval2.5 with `bin/data/eval.dat` (eval2; 78,733,223 nodes), and as v4.5.5-nikque.17 with the `eval.dat` of Edax 4.5 (77,639,567). The 7 Cassio cases pass.
- The 3 DLLs: 206 API checks, 0 failures each, with both `eval.dat`.
- The 14 eval2 tools: 26 tests pass; on 26 cases their outputs are the same as those of the C tools.
- No executable, library or tool holds a folder of the build machine.
- Android (NDK r27d, armeabi-v7a and arm64-v8a): built without warnings; not run on a device.
- Size: the same as v4.5.5-newedax.1 (`libedax-x64.dll` 512 bytes smaller). Android: 288 to 448 bytes larger (the code of the fixes).

## v4.5.5-newedax.1

Checks:

- With the same options as the C version v4.5.5-nikque.17 (no PGO): no case slower than the C version in fforum-20-39 (1 and 32 threads), fforum-40-59, 30 middle-game positions (levels 18 and 21), suite F, or the start (`docs/port/MEASURE-1.md`).
- The same books as the C version in 14 test suites (with the same random seed), the same C API of libedax and Cassio protocol; 53 regression cases.

Not checked yet (also for newedax.2): builds other than MSVC on Windows and the Android NDK, an Android device, AddressSanitizer and ThreadSanitizer, real books of billions of positions, a review by a second reader.
