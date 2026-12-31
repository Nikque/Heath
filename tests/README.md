# Regression harness

v4.5.5-heath.26.2 adds five cases to `tests/protocol-io.py` (`test_extract_empty`, `test_extract_cut_pgn`, `test_extract_incomplete`, `test_book_extract_case`, `test_open_text_trailing`). The last two check mixed-case `book extract` modes and the distinction between a trailing comment and an invalid move.

The harness covers the 17 audit cases, legal-move and exact endgame checks, Cassio, and event handling. Build it with `tests\build-regression.cmd` from a Visual Studio 2022 x64 Developer Command Prompt. It needs Boost 1.92.0 (headers) in `third_party/boost_1_92_0` next to the repository, and the script builds with `/arch:AVX512`: the build runs only on a CPU with AVX-512 (F, BW, CD, DQ, VL). Set `EDAX_EVAL_FILE` to the path of an `eval.dat` of Heath (the one of a release ZIP, 64 slots) before running cases that search positions: `bin/data/eval.dat` of the repository is the one of eval2, read with a warning, and the evaluation is then wrong. Run commands from the repository root.

Examples:

```cmd
set EDAX_EVAL_FILE=C:\path\to\eval.dat
tests\regression.exe edx
tests\regression.exe truncated
tests\regression.exe enhance
tests\regression.exe deviatesave
tests\regression.exe formats
tests\regression.exe gtp
tests\regression.exe core 1
tests\regression.exe core 4
```

v4.5.5-nikque.3 adds `missinglink` (a link to a missing position is skipped by negamax and removed by `book fix`), `mergefile` (a truncated merge source leaves the destination unchanged; a complete one is merged), and `linkstore` (links move between in-place and heap storage without loss).

The final audit of v4.5.5-nikque.8 adds `mergetwice` (a second merge does not take the positions of the first one for duplicated positions; a merge that fails only removes what it added), `negamaxloop` (a link of a damaged book that leads back to its own position does not make the negamax with threads endless) and `learnline` (the first moves of a game to learn are copied without their spaces: a long line is not cut).

`reproducible` checks `book-seed` (the random numbers of a book start from the seed; `auto` and a wrong value leave them to the clock), the check of the links of a new position before its expansion is applied, and that `book-reproducible on` gives the same book (except the save date) with 4 threads, twice, and with 1 thread (`book new 2 52`, `book deviate 2 4`). It uses 4 threads.

`expandredo` searches the second of two expansions before the first, whose new position is a move of the new position of the second: when the first is applied, the second has old links, is searched again, then applied, and the book is the one of `position_expand` (the first, then the second).

Additional case names are listed in `tests/regression.cpp`. Some cases write small `audit-*` files in the current directory. Run them from a disposable checkout if you want to keep the source directory clean. The cases that read `tests/merge-complete-fixture.dat` (`gtp`, `bookio`, `truncated`, `mergefile`, ...) fail with the exit code 2 when it is not in the current directory, as a case does when a file of its own cannot be opened (up to v4.5.5-nikque.26 they crashed).

v4.5.5-heath.26 adds `stoplevel` and `firstlevel` (a search that is stopped reports 100% only when all the moves have been searched), `timeoutalone` and `timeoutline` (the end of the time), `helplock` (a node is not locked while its thread helps another one), `passdepth4` and `feedhash` (the selectivity stored in the hash table), `helpernodes` and `dumpsort` (the output), `ponderlate`, `ponderready` and `ponderstop` (pondering), `lateclock` (the time of a move when the clock is almost over), `cassiopass` and `cassiostop` (Cassio), `ggscut` (a GGS board whose rest comes late), `ggsjoin` (a GGS game resumed after the connection was cut), `feedlarge`, `feedcycle` and `feedmemory` (`book feed-hash` with a large book, with a damaged one, and with too little memory), `exportmemory` (`book deviate ... export` with too little memory), `ponderhit` (the pondering ends while its move is asked), `gamewrite` (games written to pgn and edx files), `textend` (a text game file with a character 26) and `badnet` (damaged `.nn` and `.mpc` files; it needs the `.nn` file of the release next to `eval.dat`). Built with `/DBEFORE_26`, the same file compiles with the sources of v4.5.5-heath.25, where they fail (except `ponderready`, which seldom shows the problem, and `feedmemory`, `exportmemory` and `ponderhit`, which guard what already worked; `ggsjoin` and `feedlarge` are left out). `tests/protocol-io.py` also checks the end of an earlier GGS match told after the start of the next one, and `tests/cassio-eof.py` positions searched again.

To check that `book correct`, `book leaf recalculate`, `book deepen` and `book learn` go on from a book saved before they ended (the progress marks, removed when the command ends; the level given by `book deepen`; the progress file `<book-file>.learn`), run `python tests/book-resume.py <executable> <eval.dat> --form2` (one thread, a few seconds; `--form2`: the marks are kept by a book of form 2; `--old <exe>`: a version without marks reads a book with marks as a damaged book).

To check that `book learn` can be resumed wherever it stops, build `tests/book-learn-stop.cpp` with `tests\build-book-learn-stop.cmd` and add `--stop-exe tests\book-learn-stop.exe` to that command (about 4 minutes, up to 2 threads). This Edax stops at a chosen write to `.store` or `.learn`, or fails a chosen save. The test stops it at every write and checks that the next run skips exactly the lines that the book left on the disk has.

To check Cassio's input thread, including EOF immediately after a command with
no final newline, run `python tests/cassio-eof.py bin/wEdax-x86-64-v4.exe`.
Use `--cwd <directory>` for a working directory containing the Heath release weight at `data/eval.dat`. The repository’s `bin/data/eval.dat` contains eval2 weights.
The same test accepts a Linux executable and needs only Python's standard library.

To check the standard input and the protocols (a last line without a newline, the line `@save ok=<0|1> file=<book>` of the save of the book at the end and the exit code 1 when it fails, the switch to Cassio with `engine-protocol init`, XBoard `go` on a finished game and `analyze`/`exit`, and a GGS login against a local test server: the password is neither printed nor logged, and Edax ends when the server closes the connection), run `python tests/protocol-io.py bin/wEdax-x86-64-v4.exe` (one thread, a few seconds, the same `--cwd` option). The regression cases `gtpclock` (`time_settings` up to 2147483647 s, out-of-range values keep the clock), `gtpregpass` (`reg_genmove` with a forced pass keeps the game) and `ggsturn` (a GGS board update with a bad player on turn keeps the game) cover the rest.

From a native Visual Studio 2022 x86 Developer Command Prompt, run
`tests\build-regression-x86-avx2.cmd`, then set `EDAX_EVAL_FILE` and run
`tests\regression-x86-avx2.exe core 1`. Keep this build's `/O2 /GL` options:
MSVC's x86 optimization of the inlined CRC hash could corrupt a later AVX2
legal-move calculation, causing wrong scores or repeated passes until stack
overflow. The `core` case compares 96 exact searches with an independent solver.

`tests/boost_check.cpp` checks that the Boost headers used by new edax build with
the options of Edax (C++23, no exceptions, no RTTI). It is not part of Edax. The
build files look for Boost in `third_party/boost_1_92_0` next to the repository
(`BOOST_DIR` changes it). With MSVC:
`cl /std:c++23preview /EHs-c- /D _HAS_EXCEPTIONS=0 /GR- /O2 /I <boost> tests\boost_check.cpp`,
then run `boost_check.exe` (exit code 0). With gcc or clang:
`g++ -std=c++23 -fno-exceptions -fno-rtti -O2 -I <boost> tests/boost_check.cpp`.

To check the exact solves against the scores of a problem file (the number of results, the score and the best move of each position), run `python tests/check-solve.py <executable> problem/fforum-1-19.obf --cwd bin` (add `--eval <eval.dat of Heath>`; one thread, level 60; exit code 0 all right, 1 a result differs, 2 the program fails or prints fewer results). The workflow `build.yaml` runs it on every system, and checks that it fails on a copy with a wrong score.

`src/app/harness.cpp` compares the legal moves and the flipped discs of the move generator with a slow generator, on the starting position and on random games. It is a program of its own: the commands to build it are at the top of the file (`harness [games]`, exit code 0 when every move is right).

`regression stabwindow 1 --verify-reference` recomputes the 240 stored exact scores with an independent scalar search. The default `stabwindow` checks the same boards and search windows against the stored scores.
